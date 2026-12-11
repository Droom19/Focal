# Tasks

One owner per active task. Before starting, set yourself as owner here and commit; do not edit
files listed under another owner's active task without coordinating in `HANDOFF.md`.

## Active
| ID | Task | Owner | Files |
|---|---|---|---|
| — | (none) | — | — |

## Next up
| ID | Task | Suggested owner |
|---|---|---|
| T-307 | Art for the original 2000★ companion (owner generates the sheet; then spritecut + JSON) | Owner + Claude Code |
| T-404 | Owner enables Discord login in Supabase (Client ID + Secret) and adds the redirect URL | Owner |
| T-405 | Live end-to-end test with real accounts (needs a confirmed account) | Claude Code + owner |
| T-602 | Owner creates the Discord application, gives its Application ID; set `DiscordPresence::ClientId` | Owner + Claude Code |
| T-603 | Referral sharing via Discord (needs Phase 5 referral codes) | — |

## Known bugs / gaps
- Deep Work in progress (`activeDeepWork`) is still memory-only: a crash loses it. Fix like `activeFocus`.
- `PomodoroTimer` behaviour (pause exclusion, Skip/Reset recording) has no automated test yet; it needs an injectable clock.
- Calculator history lasts for the app run only.
- Sheets with frames that could not be cut cleanly (left out of the animations): hatsune_miku 18, 27-29;
  kurisu_makise 51; megumin 56; tatsumaki 22; zero_two 13; doomguy 46, 47, 49 (effect split).
  Regenerate those rows with more spacing if they are wanted.
- Caitlyn has no jump frames (uses happy). No "sad" animation is ever triggered on purpose (no guilt).
- Changing "Show my companion" for animal pets applies after the window is rebuilt (e.g. restart).

## Done
| ID | Task | Owner |
|---|---|---|
| T-001 | Project audit + shared docs | Claude Code |
| T-101..103 | Partial focus time, recovery, tests, review | Claude Code / Codex |
| T-201..205 | Agenda, pending view, calculator, cross-review | Claude Code / Codex |
| T-301 | spritecut: haze/color-key cleanup, blob cutting, normalized atlas | Claude Code |
| T-302 | CompanionPack + CompanionStage state machine | Claude Code |
| T-303 | Companion in the sidebar, reactions to stars, goal, focus, idle, clicks | Claude Code |
| T-304 | Shop "Special companions", 2000★ original slot, configurable prices | Claude Code |
| T-305 | Companion settings in the Settings dialog | Codex |
| T-306 | Cross-review of Phase 3 (9 findings, all fixed) | Codex |
| T-400 | Backend proposal written (`BACKEND_PROPOSAL.md`); owner chose Supabase free | Claude Code |
| T-401 | Supabase schema + RLS + functions (Codex review: 8 fixes), applied by the owner | Claude Code / Codex |
| T-402 | SupabaseClient (auth, Discord PKCE, REST) + SyncService | Claude Code |
| T-501 | Groups page: account, rooms, board, sharing, referrals | Codex |
| T-600 | Discord Rich Presence client + privacy settings + tests | Claude Code |
| T-601 | Discord section in Settings | Codex |
