# Tasks

One owner per active task. Before starting, set yourself as owner here and commit; do not edit
files listed under another owner's active task without coordinating in `HANDOFF.md`.

## Active
| ID | Task | Owner | Files |
|---|---|---|---|
| — | (none) | — | — |

## Next up (Phase 2)
| ID | Task | Suggested owner |
|---|---|---|
| T-201 | Agenda rows: complete checkbox, edit, delete, duration + category shown | Claude Code |
| T-202 | Agenda "pending" view (today + overdue undone tasks) | Claude Code |
| T-203 | Scientific calculator: parser + tests (`src/models/Calculator`) | Codex |
| T-204 | Calculator page/dialog UI, keyboard input, history, copy | Claude Code |
| T-205 | Cross-review of T-201..T-204 | the other tool |

## Known bugs / gaps
- Deep Work in progress (`activeDeepWork`) is still memory-only: a crash loses it. Fix like `activeFocus`.
- `PomodoroTimer` behaviour (pause exclusion, Skip/Reset recording) has no automated test yet; it needs an injectable clock.
- Friends reported "can't add to Agenda" — fixed by Add buttons in 87ed87f, not confirmed by them.

## Done
| ID | Task | Owner | Commit |
|---|---|---|---|
| T-001 | Project audit + shared docs | Claude Code | see CHANGELOG |
| T-101 | Record partial focus blocks, checkpoint, crash recovery, dedup | Claude Code | see CHANGELOG |
| T-102 | Tests: `tests/tst_focus.cpp` (7 cases) | Claude Code | see CHANGELOG |
| T-103 | Review of T-101 | Codex | see HANDOFF |
