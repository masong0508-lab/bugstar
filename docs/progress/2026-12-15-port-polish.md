# Inventory, movement and GBA memory

The retail build uses revision `761d8df50dcd11c398f51d95a02aa2885922f1c2`, based on `5e4957676058dcc1300422f4428bd0f490b165b1`. Its SHA-256 is `8a20543413232abc1c4e544a31e8e3fad8fdbf96409276e4d43f9b3c29c4e6e2`.

## Changes

- Crumbs, potions and restorative gems stay in the bag when the relevant meter is full. Identification items still reveal their effects. Removing an earlier item preserves the selected item. The HUD now shows slots 1 through 120 and bounds long gear names before appending them.
- Dungeon movement skips idle axes and duplicate corner cells. Separation and ray setup avoid shifting negative signed values. Coil normalization skips unnecessary digit counting.
- Travel reuses the computed warp distance and formats the fixed universe total once per voyage. Synchronous travel menus keep large scratch strings off the stack.
- On GBA, the linker keeps hot rendering tables and interrupt state in internal RAM. Other zero-initialized data moves to external RAM, which startup already clears. Title, startup and kart entry functions have their own stack frames.

## Local verification

Using Arm GNU GCC 14.2.1 and devkitPro gba-tools `054d507`, run `python3 gen.py` first, as in CI. From a clean tree run `SOURCE_DATE_EPOCH=1797333218 make` to reproduce the debug menu build timestamp. A clean export produced identical ROM bytes. The linker left 6,148 bytes between the end of static data and the system stack top, up from 1,420 using the same compiler. This is a static allowance. Runtime use depends on the call path.

All 67 standalone host regression scripts passed, including Android activity, touch, lifecycle and save checks. The collision test matched 3,124,485 cases and reduced map reads from 8,827,766 to 4,992,494 in that fixture. Coil matched all 13,140 Python reference cases. These counts do not measure frame rate.

In mGBA 0.10.5 the retail game reached the Garden, kept a crumb when full and loaded both a new save and one made on the parent revision. Separate diagnostic builds passed the in-game save suite and exercised a blind warp, universe travel and the long-range chart.

Linux passed input, pacing and eight world-seed checks. Two 4,501-frame runs produced identical screenshots and saves. Windows x64 cross-compiled. NDK r27d built the Android game and SDL libraries for arm64-v8a, armeabi-v7a, x86 and x86_64.

## Remaining checks

Test sustained dungeon and late-game chart sessions on physical GBA hardware. Exercise the Windows executable on Windows and an installed Android package on devices, including suspend and resume. The local Android check covered native libraries and host tests. No APK was packaged.
