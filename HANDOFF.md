# Handoff

Latest state for whoever picks up next. Overwrite this file at the end of each phase.

## 2026-12-10 — end of Phase 3 (Claude Code + Codex)
**Finished:** companion system (see PROJECT_CONTEXT "Companions").

**New files:** `src/models/CompanionPack.*`, `src/ui/CompanionStage.*`, `tests/tst_companion.cpp`,
`tools/spritecut/main.cpp` (CMake target `spritecut`, EXCLUDE_FROM_ALL).
**Changed:** `Rewards.*` (RewardKind::Companion, dynamic catalog, 2000★ constant),
`RewardsPage.cpp` (section, previews, coming-soon card), `MainWindow.*` (stage in sidebar,
celebrations, goal detection), `Settings.h` (5 fields), `Dialogs.*` (Codex), `build.ps1`
(private package), `.gitignore`.

**Local only (never commit):** `assets/companions_local/` = 11 source sheets, `processed/<id>/`
packs, `write-companions.ps1` (frame → animation map). `Focal-Companions.zip`.

**Testing:** 4 suites pass (`build.ps1 -Test`). In the app (sandboxed data): Megumin in the
sidebar, studies when Focus starts; shop lists all 11 with previews + 2000★ card.

**Open:** art for the original 2000★ companion (owner to generate a sheet like the others).

**Next:** Phase 4 — backend/accounts analysis and proposal; nothing paid without the owner.
