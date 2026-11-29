#!/usr/bin/env bash
# Run in a single process: emulator-runner invokes each script line separately.
set -euo pipefail
apk=${1:?APK path required}
pkg=org.bugstar.app
activity="$pkg/.BugstarActivity"
finish() {
    adb logcat -d > android-boot.log || true
    adb exec-out screencap -p > android-last.png || true
}
trap finish EXIT
app_pid() {
    adb shell ps | tr -d '\r' | awk -v p="$pkg" '$NF==p && !found {print $2;found=1}'
}
current_log() {
    local tag=$1 pid instance
    pid=$(app_pid)
    [[ "$pid" =~ ^[0-9]+$ ]] || return 1
    if [[ "$tag" == BUGSTAR_UI || "$tag" == BUGSTAR_PAD ]]; then
        # SDLActivity can recreate native gameplay without changing PID. Old
        # geometry/actions from that same process must not satisfy new taps.
        instance=$(adb logcat -d -v brief -s BUGSTAR_BOOT:I '*:S' |
            awk -v pid="$pid" '$0 ~ ("/BUGSTAR_BOOT\\( *" pid "\\):")' |
            sed -nE 's/.* instance=([0-9]+).*/\1/p' | tail -1)
        [[ "$instance" =~ ^[0-9]+$ ]] || return 1
        adb logcat -d -v brief -s "$tag:I" '*:S' |
            awk -v tag="$tag" -v pid="$pid" -v instance="$instance" \
                '$0 ~ ("/" tag "\\( *" pid "\\):") && $0 ~ (" instance=" instance "([[:space:]]|$)")'
    else
        adb logcat -d -v brief -s "$tag:I" '*:S' | awk -v tag="$tag" -v pid="$pid" '$0 ~ ("/" tag "\\( *" pid "\\):")'
    fi
}
wait_log() {
    local tag=$1 pattern=$2 line limit=${3:-60}
    for ((n=0;n<limit;n++)); do
        line=$(current_log "$tag" | grep -F "$pattern" | tail -1 || true)
        if [[ -n "$line" ]]; then printf '%s\n' "$line"; return 0; fi
        sleep 1
    done
    echo "Timed out: $tag / $pattern" >&2
    return 1
}
field() {
    local line=$1 key=$2 value
    value=$(printf '%s\n' "$line" | sed -nE "s/.* ${key}=(-?[0-9]+).*/\\1/p")
    [[ "$value" =~ ^-?[0-9]+$ ]] || { echo "Missing $key: $line" >&2; return 1; }
    printf '%s\n' "$value"
}
tap_drawable() {
    local x=$1 y=$2 dw=$3 dh=$4 view left top vw vh
    view=$(wait_log BUGSTAR_VIEW 'surface left=')
    left=$(field "$view" left); top=$(field "$view" top)
    vw=$(field "$view" w); vh=$(field "$view" h)
    ((dw>0 && dh>0 && vw>0 && vh>0))
    adb shell input tap "$((left+x*vw/dw))" "$((top+y*vh/dh))"
}
reveal_pad() {
    # A real finger restores the pad if Android reports an attached gamepad.
    # Touch empty game space using the Activity's observed surface bounds.
    local view left top w h
    view=$(wait_log BUGSTAR_VIEW 'surface left=')
    left=$(field "$view" left); top=$(field "$view" top)
    w=$(field "$view" w); h=$(field "$view" h)
    ((w>0 && h>0))
    adb shell input tap "$((left+w/2))" "$((top+h/4))"
}
foreground() {
    adb shell dumpsys activity activities | grep -Ei 'mResumedActivity|topResumedActivity' | grep -F "$pkg" >/dev/null
}
instance_log() {
    local tag=$1 pid=$2 instance=$3
    adb logcat -d -v brief -s "$tag:I" '*:S' |
        awk -v tag="$tag" -v pid="$pid" -v instance="$instance" \
            '$0 ~ ("/" tag "\\( *" pid "\\):") && $0 ~ (" instance=" instance "([[:space:]]|$)")'
}
fresh_pad_after() {
    local epoch=$1 pid=$2 poll boot mode instance poked=-1
    for ((poll=0;poll<60;poll++));do
        [[ "$(app_pid)" == "$pid" ]] || { echo 'Tutorial navigation lost its native process' >&2;return 1; }
        boot=$(current_log BUGSTAR_BOOT | grep -F 'first rendered game frame' | tail -1 || true)
        if [[ -n "$boot" ]];then
            instance=$(field "$boot" instance)
            if ((poked!=instance)) && foreground;then reveal_pad;poked=$instance;fi
            mode=$(current_log BUGSTAR_PAD | grep -F 'mode w=' | tail -1 || true)
            if [[ -n "$mode" ]] && (( $(field "$mode" instance)==instance && $(field "$mode" epoch)>epoch )) && foreground;then
                printf '%s\n' "$mode";return 0
            fi
        fi
        sleep 1
    done
    echo 'No fresh live-instance touch pad after the tutorial acknowledgement' >&2;return 1
}
dismiss_tutorial() {
    local help=$1 pid instance current before action mode epoch w h footer attempt poll
    pid=$(app_pid)
    [[ "$pid" =~ ^[0-9]+$ ]] || { echo 'Tutorial has no live native process' >&2;return 1; }
    for ((attempt=0;attempt<4;attempt++));do
        instance=$(field "$help" instance)
        w=$(field "$help" w);h=$(field "$help" h);footer=$(field "$help" footer)
        mode=$(current_log BUGSTAR_PAD | grep -F 'mode w=' | tail -1 || true)
        epoch=0;if [[ -n "$mode" ]];then epoch=$(field "$mode" epoch);fi
        # Count only this window's acknowledgements BEFORE tapping. PLAY may
        # succeed just before replacement; an older hit must never satisfy it.
        before=$(instance_log BUGSTAR_UI "$pid" "$instance" | grep -Fc 'touch menu action page=7 hit=-3 ' || true)
        tap_drawable "$((w/2))" "$((h-footer/2))" "$w" "$h"
        for ((poll=0;poll<60;poll++));do
            [[ "$(app_pid)" == "$pid" ]] || { echo 'Tutorial navigation lost its native process' >&2;return 1; }
            current=$(field "$(wait_log BUGSTAR_BOOT 'first rendered game frame')" instance)
            action=$(instance_log BUGSTAR_UI "$pid" "$instance" |
                grep -F 'touch menu action page=7 hit=-3 ' | tail -n "+$((before+1))" | head -1 || true)
            if [[ -n "$action" ]];then
                printf '%s\n' "$action" >&2
                fresh_pad_after "$epoch" "$pid" >&2 || return 1
                printf '%s\n' "$epoch";return 0
            fi
            if ((current!=instance));then break;fi
            sleep 1
        done
        if ((current<=instance));then echo 'PLAY tap failed in the current native instance' >&2;return 1;fi
        # No acknowledgement: Android dropped the old-window touch. Pending
        # help must reappear and receive a genuine new-instance PLAY tap.
        help=$(wait_log BUGSTAR_UI 'touch menu page=7 ') || return 1
    done
    echo 'Activity kept changing during genuine tutorial navigation' >&2;return 1
}
open_main_menu() {
    local epoch=$1 menu mode attempt fresh poll w h x y
    for ((attempt=0;attempt<4;attempt++));do
        menu=$(current_log BUGSTAR_UI | grep -F 'touch menu page=0 ' | tail -1 || true)
        if [[ -n "$menu" ]];then printf '%s\n' "$menu";return 0;fi
        if foreground;then reveal_pad;fi
        fresh=0
        for ((poll=0;poll<20;poll++));do
            mode=$(current_log BUGSTAR_PAD | grep -F 'mode w=' | tail -1 || true)
            if [[ -n "$mode" ]] && (( $(field "$mode" epoch)>epoch )) && foreground;then fresh=1;break;fi
            sleep 1
        done
        if (( !fresh ));then continue;fi
        w=$(field "$mode" w);h=$(field "$mode" h);x=$(field "$mode" x);y=$(field "$mode" y)
        tap_drawable "$x" "$y" "$w" "$h"
        menu=$(wait_log BUGSTAR_UI 'touch menu page=0 ' 5 || true)
        if [[ -n "$menu" ]];then printf '%s\n' "$menu";return 0;fi
    done
    echo 'Could not open current-instance options through its drawn touch pad' >&2;return 1
}
navigate_video() {
    local menu=$1 attempt poll instance current action video w h header row
    for ((attempt=0;attempt<4;attempt++));do
        instance=$(field "$menu" instance)
        w=$(field "$menu" w);h=$(field "$menu" h)
        header=$(field "$menu" header);row=$(field "$menu" row)
        tap_drawable "$((w/2))" "$((header+row+row/2))" "$w" "$h"
        for ((poll=0;poll<60;poll++));do
            current=$(field "$(wait_log BUGSTAR_BOOT 'first rendered game frame')" instance)
            if ((current!=instance));then break;fi
            action=$(current_log BUGSTAR_UI | grep -F 'touch menu action page=0 hit=1 ' | tail -1 || true)
            video=$(current_log BUGSTAR_UI | grep -F 'touch menu page=1 ' | tail -1 || true)
            if [[ -n "$action" && -n "$video" ]] &&
                    (( $(field "$action" instance)==instance && $(field "$video" instance)==instance ));then
                printf '%s\n%s\n' "$action" "$video";return 0
            fi
            sleep 1
        done
        # Android can replace the surface between the draw and input tap.
        # Retry only after a proven native instance change, using new geometry.
        if ((current==instance));then echo 'Options tap failed in the current native instance' >&2;return 1;fi
        menu=$(open_main_menu 0) || return 1
    done
    echo 'Activity kept changing during genuine options navigation' >&2;return 1
}
adb install -r "$apk"
adb shell pm clear "$pkg"
adb logcat -c
adb shell am start -W -n "$activity"
wait_log BUGSTAR_BOOT 'first rendered game frame'
wait_log BUGSTAR_RENDER 'opaque menu: game composition bypassed'
adb shell ps | grep "$pkg"
help=$(wait_log BUGSTAR_UI 'touch menu page=7 ')
adb exec-out screencap -p > android-boot.png
epoch=$(dismiss_tutorial "$help")
# Require a real pad draw after PLAY, not its startup/pre-tutorial position.
menu=$(open_main_menu "$epoch")
navigate_video "$menu"
adb exec-out screencap -p > android-touch-menu.png
resume_instance=$(field "$(wait_log BUGSTAR_BOOT 'first rendered game frame')" instance)
adb shell input keyevent KEYCODE_HOME
wait_log BUGSTAR_LIFE "background pause instance=$resume_instance"
adb shell am start -W -n "$activity"
wait_log BUGSTAR_LIFE "foreground resume instance=$resume_instance"
adb shell ps | grep "$pkg"
adb exec-out screencap -p > android-resume.png
echo 'Android boot, genuine touch tutorial/options navigation, and Home/resume PASS'
# The debug-only explicit request calls Activity.recreate() on the UI thread.
# Unlike a settings database write, this delivers real framework teardown on
# API 21 too. Require two complete same-process cycles with live touch input.
for cycle in 1 2; do
    old_pid=$(app_pid)
    old_instance=$(field "$(wait_log BUGSTAR_BOOT 'first rendered game frame')" instance)
    adb shell am start -W -n "$activity" -a "$pkg.RECREATE_FOR_TEST"
    wait_log BUGSTAR_LIFE "native resources closed instance=$old_instance"
    fresh=0
    for ((poll=0;poll<60;poll++)); do
        [[ "$(app_pid)" == "$old_pid" ]] || { echo 'Activity recreation lost its native process' >&2; exit 1; }
        boot=$(current_log BUGSTAR_BOOT | grep -F 'first rendered game frame' | tail -1 || true)
        # Do not rescue a replacement that closes itself to the launcher.
        # Framework recreation must resume it automatically in this process.
        if [[ -n "$boot" ]] && (( $(field "$boot" instance)>old_instance )) && foreground; then fresh=1;break;fi
        sleep 1
    done
    ((fresh==1)) || { echo 'Activity replacement did not resume automatically' >&2; exit 1; }
    reveal_pad
    mode=$(wait_log BUGSTAR_PAD 'mode w=')
    w=$(field "$mode" w);h=$(field "$mode" h)
    tap_drawable "$(field "$mode" x)" "$(field "$mode" y)" "$w" "$h"
    menu=$(wait_log BUGSTAR_UI 'touch menu page=0 ')
    w=$(field "$menu" w);h=$(field "$menu" h);footer=$(field "$menu" footer)
    tap_drawable "$((w/2))" "$((h-footer/2))" "$w" "$h"
    wait_log BUGSTAR_UI 'touch menu action page=0 hit=-3'
    wait_log BUGSTAR_PAD 'mode w='
done
adb exec-out screencap -p > android-recreated.png
echo 'Android same-process Activity destroy/recreate, fresh frames and genuine touch controls twice PASS'
if [[ -n "${2:-}" ]]; then
    # Install the single-ABI APK over the universal APK without clearing the
    # saved data. This proves same-run signing and standalone installability.
    adb shell am force-stop "$pkg"
    adb install -r "$2"
    adb logcat -c
    adb shell am start -W -n "$activity"
    wait_log BUGSTAR_BOOT 'first rendered game frame'
    reveal_pad
    wait_log BUGSTAR_PAD 'mode w='
    adb shell ps | grep "$pkg"
    echo 'Lightweight standalone APK upgrade, retained settings and boot PASS'
fi
# The transfer test uses the same installed debug app and real startup path.
bash tests/android_save_emulator.sh
