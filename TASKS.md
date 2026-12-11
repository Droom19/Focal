# Tasks

One owner per active task. Before starting, set yourself as owner here and commit; do not edit
files listed under another owner's active task without coordinating in `HANDOFF.md`.

## Active
| ID | Task | Owner | Files |
|---|---|---|---|
| T-301 | Sprite pipeline: key out background, cut frames, atlas + JSON | Claude Code | `tools/`, `assets/companions_local/` |

## Next up (Phase 3)
| ID | Task | Suggested owner |
|---|---|---|
| T-302 | Animation engine + character state machine (`src/models/Companion*`) | Claude Code |
| T-303 | Companion widget replacing the drawn pet in the bottom lane | Claude Code |
| T-304 | Shop: "Special companions" section, 2000★ original character, configurable prices | Claude Code |
| T-305 | Companion settings (enable, character, size, movement, intensity, reduce motion) | Codex |
| T-306 | Cross-review of Phase 3 | the other tool |

## Known bugs / gaps
- Deep Work in progress (`activeDeepWork`) is still memory-only: a crash loses it. Fix like `activeFocus`.
- `PomodoroTimer` behaviour (pause exclusion, Skip/Reset recording) has no automated test yet; it needs an injectable clock.
- Calculator history lasts for the app run only (not saved to disk).

## Done
| ID | Task | Owner |
|---|---|---|
| T-001 | Project audit + shared docs | Claude Code |
| T-101 | Record partial focus blocks, checkpoint, crash recovery, dedup | Claude Code |
| T-102 | Tests: `tests/tst_focus.cpp` | Claude Code |
| T-103 | Review of T-101 (2 fixes applied) | Codex |
| T-201 | Agenda rows: done check, edit, delete, duration, category | Claude Code |
| T-202 | Agenda "Pending" view + `tests/tst_tasks.cpp` | Claude Code |
| T-203 | Calculator parser + `tests/tst_calculator.cpp` | Codex |
| T-204 | Calculator page, keyboard, history, copy, Ctrl+Shift+C | Claude Code |
| T-205 | Cross-review: Codex reviewed T-201/202/204 (3 fixes), Claude reviewed T-203 | both |
