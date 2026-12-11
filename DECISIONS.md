# Decisions

Short records: what was decided, why. Newest last. Don't reverse one without adding a new entry.

**D-001 — Local JSON storage.** All data in one JSON file in AppData, saved atomically with
QSaveFile, backups on damage. Simple, offline, no dependencies.

**D-002 — New installs start at zero.** The owner chose "always start at zero"; demo data only
from Settings → Reset to demo data.

**D-003 — Audio uses the Windows Media Foundation backend** (`QT_MEDIA_BACKEND=windows`); the
FFmpeg backend produced silence on some USB devices.

**D-004 — Focus time is separate from the candle reward (2026-12-10).** Every focus block with
≥ 60 s of running time is recorded, finished or not; only a fully burned candle is `completed`
and earns stars. Rationale: the candle is gamification, not a requirement for progress. The
60 s floor avoids noise from accidental starts. Stats sum seconds per day.

**D-005 — Third-party characters are prototype-only (proposed, 2026-12-10).** The repo and
release are public. Sprites of existing anime/game characters stay out of git (local, ignored
folder) and out of `Focal.zip` until licensing is resolved; shipped companions must be
original. Applied: the owner's sheets live in `assets/companions_local/` (git-ignored);
`build.ps1 -Package` must never copy that folder.

**D-007 — Companions live in the sidebar's free space (2026-12-10).** The bottom pet lane is
44 px, too short for chibis; the sidebar gap between the menu and the profile bar is unused, so
the character never covers buttons, text or the timer. Animal pets keep the bottom lane.

**D-008 — Two builds (2026-12-10, owner's request).** GitHub and the public release contain
everything except the chibis. A private `Focal-Companions.zip` (same app + `companions/`) is
built locally for the owner and friends and is never uploaded to the public repo/release.

**D-006 — No backend services contracted without the owner's approval.** Phase 4 starts with
a written proposal (options, costs, free tiers).
