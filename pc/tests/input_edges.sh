#!/bin/bash
# SDL queue regression. A whole press/release pair lands in one pump.
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d)
cat > "$d/events" <<'KEYS'
90 tap X
0 dump
0 dump
1 mouse 480 320
1 click L 1
1 dump
1 tap Escape
2 click L 0
1 tap Escape
1 dump
1 mouse 480 320
1 click R 1
1 focus 0
2 focus 1
1 dump
1 tap Escape
2 key down Return
2 dump
1 key up Return
1 tap Return
0 dump
0 dump
1 quit
KEYS
save="$d/Pip's Garden/data"
SDL_AUDIODRIVER=dummy BUGSTAR_EVENTS="$d/events" timeout 60 ./bugstar_pc --video-driver dummy --no-audio --no-vsync --fast --data "$save" --stop 2>"$d/err.txt"
test -d "$save/screenshots" && test -s "$save/settings.ini" || exit 1
python3 - "$d/err.txt" <<'PY'
import re,sys
from pathlib import Path
rows=[x for x in Path(sys.argv[1]).read_text().splitlines() if x.startswith('EV dump')]
keys=[int(re.search(r'keys=([0-9a-f]+)',s)[1],16) for s in rows]
assert keys==[1,0,1,0,0,0,8,0],rows
assert all("menu=0" in x for x in rows)
assert all(" b=0 " in rows[i] for i in (3,4)),rows
print('Fast taps, held menu confirmation, mouse release during options and focus loss PASS')
PY
