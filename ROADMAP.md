# Roadmap

Phases run in order; each ends with build + tests + docs update (`HANDOFF.md`, `CHANGELOG.md`).

| Phase | Scope | Status |
|---|---|---|
| 0 — Audit | Architecture review, shared docs | **Done** (2026-12-10) |
| 1 — Critical fixes | Partial focus sessions, checkpoints, crash recovery, stats, tests | **Done** (2026-12-10) |
| 2 — Productivity tools | Agenda fully functional (create/edit/delete/complete, duration, category) synced with Planner; scientific calculator | Next |
| 3 — Virtual companions | Sprite processing, animation engine, state machine, shop section, 2000★ original companion | Pending (needs PNG files) |
| 4 — Backend & accounts | Analysis + proposal first; no paid service without the owner's OK | Pending |
| 5 — Social | Groups, accountability rooms, weekly leaderboard, referrals (150★) | Blocked on Phase 4 |
| 6 — Discord | Rich Presence (optional, privacy settings), referral sharing | Pending |
| 7 — Polish | UI consistency, performance, docs | Pending |

## Notes per phase
**Phase 2.** Agenda already writes to `DataStore::tasks` (same as Planner), so sync is structural;
the remaining work is UX: inline complete/edit/delete in Agenda rows, a pending-list view, duration
shown in the row. Calculator: hand-written recursive-descent parser (no script engine / eval).

**Phase 3.** Sheets received in chat (11 characters) are previews, not files in the repo. Observed:
white (not transparent) backgrounds, frames of uneven size and spacing, props (desks, laptops,
pillows) baked into some frames, irregular row counts. Plan: offline tool that keys out the
background, cuts frames by connected components, normalizes to a fixed cell with a foot anchor,
writes `atlas.png` + `animations.json`. Load one character at a time. Existing `RoamingPet` lane
logic is reused; drawing becomes sprite-based.

**IP risk.** The 11 requested characters are third-party IP. The repo and the release are
**public**, so committing or shipping these sprites is distribution. Decision pending
(see `DECISIONS.md` D-005): keep them in a git-ignored local folder for private prototyping.

**Phase 4/5.** Today Focal is offline-only. Groups, leaderboards and referrals with
anti-cheat require a server: points are stored in a local JSON file the user can edit, so
"manipulación local de puntos" cannot be prevented client-side. The server must be the
authority for referral rewards and shared stats.
