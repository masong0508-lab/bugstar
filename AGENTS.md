# Bugstar development instructions

The owner requested continued development directly on `main` on 29 November 2026.

- Work from the latest `main`, commit reviewed changes, and push to `main` without opening new pull requests unless the owner asks for one.
- Use ordinary fast-forward pushes. If the remote advances, inspect and integrate the new commits before pushing; do not force-push over other work.
- Preserve existing gameplay, recovered content, original historical refs, and save compatibility. Reconcile older features selectively when their assumptions conflict with the current game.
- Verify changed behavior with relevant production-code tests and builds. Distinguish local/CI/emulator evidence from physical-device testing, and measured performance from estimates.
- Record the changes, remaining work, and exact build revision in project documentation so another session can continue without discarding progress.
