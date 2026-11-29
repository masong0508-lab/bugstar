#!/usr/bin/env bash
# Two complete SDL games connect WHILE their options menu is open.
# A socket-only test misses this because plat_frame pauses world time and
# previously starved HELLO/READY during the menu's event loop.
set -euo pipefail
cd "$(dirname "$0")/.."
GAME="${1:-./bugstar_pc}"
mkdir -p out/lan_lobby/host out/lan_lobby/client
printf 'pause_unfocus=0\nvsync=0\n' > out/lan_lobby/host/settings.ini
printf 'pause_unfocus=0\nvsync=0\n' > out/lan_lobby/client/settings.ini
rm -f out/lan_lobby/{host,client}.log out/lan_lobby/{host,client}.png
# Both games enter flight offline. Open the lobby at frame 150, then use
# its ordinary controls for port selection, host/join and confirmation.
for side in host client; do
    {
        printf '160 nop\n0 dump\n'
        printf '0 key down Down\n0 key down Left\n' # port 33779
        printf '0 key down Down\n0 key down Down\n' # CREATE GAME
        if [[ "$side" == client ]]; then printf '0 key down Down\n'; fi # JOIN FRIEND
        printf '0 key down Return\n0 dump\n'
        if [[ "$side" == host ]]; then printf '0 key down Down\n'; fi
        printf '0 key down Down\n0 key down Return\n' # I AM READY
        printf '0 wait-lan-ready\n0 dump\n0 shot out/lan_lobby/%s.png\n' "$side"
        printf '0 key down Escape\n0 key down Escape\n'
        printf '0 wait-lan-live\n0 dump\n90 nop\n0 quit\n'
    } > "out/lan_lobby/${side}-events.txt"
done
host_pid=''
cleanup(){ if [[ -n "$host_pid" ]]; then kill "$host_pid" 2>/dev/null || :; fi; }
trap cleanup EXIT
env SDL_AUDIODRIVER=dummy BUGSTAR_LAN_BOOT=1 BUGSTAR_LAN_TRACE=1 \
    BUGSTAR_MENU=10 BUGSTAR_MENU_FRAME=150 BUGSTAR_EVENTS=out/lan_lobby/host-events.txt \
    timeout -k 3 45 "$GAME" --window --video-driver dummy --no-audio \
    --no-vsync --size 480 320  \
    --data out/lan_lobby/host > out/lan_lobby/host.log 2>&1 &
host_pid=$!
# Join only after host has actually opened the paused SDL menu.
for ((i=0;i<120;i++)); do
    if grep -q 'lan: lobby entered role 1' out/lan_lobby/host.log; then break; fi
    sleep 0.1
done
grep -q 'lan: lobby entered role 1' out/lan_lobby/host.log || {
    echo 'LAN lobby: host never entered the actual paused options page'
    tail -80 out/lan_lobby/host.log;exit 1; }
env SDL_AUDIODRIVER=dummy BUGSTAR_LAN_BOOT=1 BUGSTAR_LAN_TRACE=1 \
    BUGSTAR_MENU=10 BUGSTAR_MENU_FRAME=150 BUGSTAR_EVENTS=out/lan_lobby/client-events.txt \
    timeout -k 3 45 "$GAME" --window --video-driver dummy --no-audio \
    --no-vsync --size 480 320  \
    --data out/lan_lobby/client > out/lan_lobby/client.log 2>&1 || {
        echo 'LAN lobby: guest game exited unsuccessfully'
        tail -80 out/lan_lobby/client.log; exit 1; }
wait "$host_pid" || { echo 'LAN lobby: host game failed'; tail -80 out/lan_lobby/host.log; exit 1; }
host_pid=''
for side in host client; do
    log="out/lan_lobby/${side}.log"
    grep -Eq 'EV dump: menu=1 page=10 .*lan_role=0 .*lan_ready=0' "$log"
    grep -Eq 'EV dump: menu=1 page=10 .*lan_role=[12] .*lan_ready=0' "$log"
    grep -Eq 'lan: (lobby )?peer CONNECTED' "$log" || {
        echo "LAN lobby: ${side} could not connect across two game processes"
        tail -90 "$log";exit 1; }
    grep -Eq 'EV dump: menu=1 page=10 .*lan_connected=1 .*lan_ready=1 lan_peer_ready=1 lan_live=0' "$log" || {
        echo "LAN lobby: ${side} did not see BOTH Ready peers while combat paused"
        tail -90 "$log";exit 1; }
    # SDL event injection is processed before pc_mp_frame updates ACTIVE,
    # so the first menu=0 dump legitimately says lan_live=0. Require the
    # actual game tick AFTER both menus closed and the handshake propagated.
    grep -q 'lan: flight resumed both pilots active role' "$log" || {
        echo "LAN lobby: ${side} never resumed ACTIVE co-op after returning to flight"
        tail -90 "$log";exit 1; }
    grep -Eq 'lan: raider HP [0-9]+ wins [0-9]+ phase 1 .*frame ' "$log" || {
        echo "LAN lobby: ${side} never resumed real in-game mission state"
        tail -90 "$log";exit 1; }
    test -s "out/lan_lobby/${side}.png" || {
        echo "LAN lobby: ${side} did not render actual lobby screenshot";exit 1; }
done
grep -q 'lan: lobby peer CONNECTED' out/lan_lobby/host.log || {
    echo "LAN lobby: host did not establish the real UDP connection during its paused menu";exit 1; }
echo "LAN SDL lobby: two games connected while PAUSED, both confirmed Ready, resumed flight PASS"
