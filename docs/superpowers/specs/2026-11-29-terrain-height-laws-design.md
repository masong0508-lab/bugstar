# Terrain height-law optimization

## Intent

Continue the owner's authorized Bugstar improvement pass directly on main. Reduce world-generation work shared by GBA, desktop, and Android while preserving every generated height, RNG result, current campaign feature, and save format.

## Approach

The current generator applies spikes/obsidian, terraces, and cliffs to a 128 by 128 byte height map. Terraces repeat a variable integer division for every cell. These operations depend only on each byte height and the current law settings.

Use a 256-entry remap only when terraces are active, preserving the original spikes -> terraces -> cliffs order and each intermediate byte conversion. Reuse the existing 33 by 33 octave-grid scratch after its last octave use. Apply the result in one map sweep. When terraces are inactive, retain the current direct transforms; the initial native measurement found a universal LUT would slow simple cliff-only worlds. This conditional choice is the implementer's optimization decision, not a new gameplay rule.

Alternatives considered: leave all loops unchanged (safe but retains 16,384 divisions); use a LUT for all modified worlds (slower for cheap single transforms); conditional terrace remapping (selected, preserves fast ordinary cases).

## Constraints

- No extra permanent or stack arrays, save fields, dependencies, art changes, or per-frame work.
- Preserve generated maps and RNG exactly, including obsidian fallback, crater and volcano order, city flattening, landing field, and the PC tiny-world hook before `land_smooth()`.
- Preserve original direct behavior on non-terraced worlds.
- Push only reviewed, locally verified changes directly to main; final CI must be checked on the pushed revision.

## Verification

Exercise the actual production C transforms exhaustively against independent legacy byte rules. Count real line execution with GCC coverage to show the terrace transform falls from 16,384 cells to 256 possible heights. Compare seeded full-generation maps and RNG and existing rendered seed fixtures. Report host timings as host measurements, not device FPS. Build GBA, Windows, and Android through their existing workflows.
