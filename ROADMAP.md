# Roadmap

Phases run in order; each ends with build + tests + docs update (`HANDOFF.md`, `CHANGELOG.md`).

| Phase | Scope | Status |
|---|---|---|
| 0 — Audit | Architecture review, shared docs | **Done** (2026-12-10) |
| 1 — Critical fixes | Partial focus sessions, checkpoints, crash recovery, stats, tests | **Done** (2026-12-10) |
| 2 — Productivity tools | Agenda fully functional (create/edit/delete/complete, duration, category) synced with Planner; scientific calculator | **Done** (2026-12-10) |
| 3 — Virtual companions | Sprite processing, animation engine, state machine, shop section, 2000★ original companion | **Done** (2026-12-10) except the original character's art |
| 4 — Backend & accounts | Analysis + proposal first; no paid service without the owner's OK | Proposal written; **waiting for the owner** |
| 5 — Social | Groups, accountability rooms, weekly leaderboard, referrals (150★) | Blocked on Phase 4 |
| 6 — Discord | Rich Presence (optional, privacy settings), referral sharing | Rich Presence done; needs the Discord application ID. Referral sharing waits for Phase 5 |
| 7 — Polish | UI consistency, performance, docs | Pending |

## Notes per phase
**Phase 2.** Agenda already writes to `DataStore::tasks` (same as Planner), so sync is structural;
the remaining work is UX: inline complete/edit/delete in Agenda rows, a pending-list view, duration
shown in the row. Calculator: hand-written recursive-descent parser (no script engine / eval).

**Phase 3.** Source sheets: `assets/companions_local/*.png` (11 characters, git-ignored, from the
owner's `Focal_Chibi_Sprites.zip`). Measured on arrival (2026-12-10): all RGBA, 1536x1024 or
1448x1086. Background is not cleanly transparent: zero_two has **no** fully transparent pixel
(background alpha ~45-89, worst case), and rem (8 % transparent / 65 % semi), hatsune_miku,
rimuru_tempest, megumin and tatsumaki have large semi-transparent haze. guts, doomguy,
caitlyn, kurisu_makise and mai_sakurajima are the cleanest. Also: frames of uneven size and
spacing, props (desks, laptops, pillows) baked into some frames, irregular row counts. Plan: offline tool that keys out the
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
