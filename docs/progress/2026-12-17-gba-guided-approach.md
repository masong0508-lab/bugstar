# Bugstar GBA: choose targets both ways and keep the last approach visible

Base: `0cb17dbcb797456aeb447a5b004c78aaee1efee5`.

* Hold Select and press L for the previous available surface target, or R
  for the next. The old control advanced whichever shoulder was pressed.
  Targets still skip unavailable optional goals and preserve scanner requirements.
  Pressing Select and the shoulder together now consumes Select correctly;
  releasing the chord no longer flips the camera.
* Keep the arrow during the old gap between three terrain cells and A-button
  range, and even closer if A would activate a different object. The arrow
  yields only to the selected object's actual button hint, or at effectively
  zero range. Race checkpoint behavior is unchanged.
* The field guide and control table now explain previous/next. No save fields
  or target unlock requirements changed.

Host regression: `ASAN_OPTIONS=detect_leaks=0 python3 tests/surface_guide_runtime.py`
covers both directions, skipped optional modes, range/hint handover, racing,
all twelve local-job types and the scanner. Field Guide and flight/dungeon
objectives also passed. No physical GBA hardware test.

## Native verification

Exact retail ROM `Bugstar-GBA-Guided-Approach.gba`, SHA-256
`b2e175460e58d0d0457e9547ee10d59a7b483d34ac48714f34b66eaf23c5d1ab`.
GCC 12.2.1 ARM7TDMI build with regenerated assets and standard gbafix;
IWRAM stack headroom was 6,412 bytes. No generated content is committed.

mGBA 0.11 (7a12d6d): booted a blank save, accepted both creators, dismissed
the opening and entered actual surface play. Hold Select+R from replay frames
1500 to 1519 selected ship; Select+L from 1550 to 1569 selected the dungeon door.
Both key releases kept third-person view. Walking the same surface showed an
active guide sprite through the former blind range (replay frames 2035–2054,
2.976 to 1.907 cells). The arrow handed over to the interaction hint nearby;
pressing A at frame 2100 entered the dungeon. No game state was injected.
