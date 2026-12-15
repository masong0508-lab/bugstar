#!/bin/bash
# Run after pc/build.sh. Always start from an empty staging directory.
set -eu
cd "$(dirname "$0")"
root=$(mktemp -d)
name=BUGSTAR-PC-linux64
d="$root/$name"
mkdir -p "$d/data" "$d/lib" out
install -m755 bugstar_pc "$d/BUGSTAR"
sdl=$(ldd "$d/BUGSTAR" | awk '/libSDL2-2.0.so.0 => /{print $3; exit}')
test -f "$sdl"
install -m644 "$sdl" "$d/lib/libSDL2-2.0.so.0"
cp /usr/share/doc/libsdl2-2.0-0/copyright "$d/SDL2-COPYING.txt"
echo portable > "$d/portable.txt"
cat > "$d/README.txt" <<'GUIDE'
BUGSTAR for Linux x86-64

Extract the entire archive to a writable folder. Start ./BUGSTAR from that folder.
Keep lib/ beside the game. A desktop Linux installation with graphics and sound
libraries is required. The supplied SDL library uses the system display drivers.

Move with the arrow keys or WASD. X or Space is A. Z or K is B.
Enter is Start. Tab is Select. Q and E are the shoulder buttons.
Esc opens settings and controls. F11 switches fullscreen. F12 saves a screenshot.

Keep a backup of data/ when updating. It contains your save and settings.
Copy it to the new folder before you start the new game.
GUIDE
tar -C "$root" -czf "out/$name.tar.gz" "$name"
mkdir "$root/extracted"
tar -xf "out/$name.tar.gz" -C "$root/extracted"
cd "$root/extracted/$name"
resolved=$(ldd ./BUGSTAR | awk '/libSDL2-2.0.so.0 => /{print $3; exit}')
test "$resolved" -ef "$PWD/lib/libSDL2-2.0.so.0"
printf 'shot 30\n' > smoke.txt
./BUGSTAR --headless --script smoke.txt --frames 60 --out smoke > smoke.log
grep 'end frame' smoke.log
test -s smoke_000030.ppm
