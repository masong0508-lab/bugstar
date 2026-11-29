# Bugstar content recovery and builds — 2026-11-28

## Goal and baseline

Continue the user's existing game, integrate the outstanding pull requests, and preserve newer gameplay, saves, and native/handheld behavior. The shared baseline is `cf3723f771bb0afdfc496136bfeecef52f6775cb`; the GBC baseline is `475c0754ab6b6d3fd6687da2c63998e38f75eb0e`.

## Integration plan

1. Repair the Android regression gate. The main build failed because its touch-menu test expected an obsolete exact spelling of a guard. Execute the current production drawing function, verify all visibility states in PC and Android builds, and verify Android reports fresh options-button coordinates after a menu/background/focus transition. Keep geometry and input checks.
2. Reconcile shared PRs #1 (LAN Ready/reconnect), #3 (isolated GBA link foundation), and #14 (story, memories, chapter scenes and boss telegraphs) with current main. Keep both ancestries and all newer save, journal, hive, colony, mining, kart and mobile fixes. Review the resolved differences, not just the old PR descriptions.
3. Reconcile GBC PRs #2 (serial diagnostic) and #3 (in-flight guide) with current main. Preserve the latest station courier and campaign progression. Test link diagnostics with paired emulators and include current gameplay in the guide.
4. Inventory unmerged historical backup branches. Preserve the original branches and document any unique content that is incompatible with current save/gameplay semantics rather than replacing newer files wholesale.
5. Run relevant host behavior tests and actual game/capture checks. Push the original PR branches; inspect all push and PR workflow runs at their exact heads, including Android. Merge reviewed, verified changes, then build final main for GBA, GBC, Windows and Android.
6. Deliver matching artifacts with source revisions, checksums, validation evidence, and remaining platform limitations. Desktop/emulator evidence does not establish physical phone or cable performance.

## Evidence and decisions

- Reproduced the Android failure in `tests/android_touch_menu_runtime.py` on the baseline. The production guard already correctly suppresses drawing during background/focus loss; remove no production protection to satisfy the old test.
- The replacement executes 13,568 row-hit checks over 33 display/text profiles, 64 visibility combinations in each of PC and Android modes, and Android resume/resize/three-button/six-button reporting. Deliberately removing background suppression, focus suppression, or the visibility reset makes the new checks fail.
- Open PR feature content is absent from current main; old commit counts alone are insufficient because many already integrated branches were squash merged.
- The GBA serial driver remains an isolated foundation and diagnostic, as designed by PR #3. This integration does not imply a playable retail cable mode.
- The GBC `wip-main` branch labels itself as a backup not for main. Its single per-room opened-chest bit conflicts with current independently rewarded evidence and treasure chests; retain the backup while preserving current semantics.
- Audited the shared `gbaPCN` branch and the `wip-gbaH`, `wip-gbaK`, `wip-gbaPCE`, `wip-gbaPCN`, `wip-gbaPCP`, `wip-gbaPCS`, `wip-gbaPCT`, `wip-gbaPCW`, and `wip-gbaS` backups. Their substantive facts, giant numbers, kart, design, dungeon renderer, colony, aftermath, boarding, and ship-level features already exist on main. The historical `pc/tests/warship.txt` timed input script has been superseded by current asserted combat/save tests. Keep all backup refs; no wholesale restoration is needed.
