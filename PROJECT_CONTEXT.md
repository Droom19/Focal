# Project context — Focal

Shared context for every tool working on this repo (Claude Code, ChatGPT/Codex).
Read this, `TASKS.md` and `HANDOFF.md` before changing anything.

## What Focal is
A Windows desktop productivity app (C++17, Qt 6.8.3 Widgets, MinGW 13.1, CMake + Ninja).
English UI. Single user, fully offline. Data lives in one JSON file:
`%APPDATA%\Focal\focal-data.json` (+ `media\` for avatar, banner, custom sounds).

## Build, test, package
```powershell
.\build.ps1             # Release build into .\build (Focal.exe + tst_*.exe)
.\build.ps1 -Test       # build + run every test suite with ctest
.\build.ps1 -Package    # windeployqt -> dist\Focal, then Focal.zip
```
Release: GitHub `Droom19/Focal`, release `v1.0.0`, asset `Focal.zip` (updated with `gh release upload --clobber`).

## Architecture
| Layer | Folder | Notes |
|---|---|---|
| Design tokens | `src/Theme.h/.cpp` | Every color/size; QSS built from tokens. Modes Minimal / Groovy, palettes. |
| Models | `src/models/` | Plain structs with `toJson`/`fromJson`; `PomodoroTimer` (QObject, lives outside the window); `SoundPlayer`; `Rewards`. |
| Data | `src/data/DataStore` | Owns all lists, atomic save (QSaveFile), retry timer, backups, `changed()` signal. Screens edit public lists then `commit()`. |
| UI | `src/ui/` | One page per sidebar entry, custom-painted widgets (candle, heatmap, ring, pet). |
| Tests | `tests/` | Qt Test, one executable per `tests/tst_*.cpp` (`focal_test()` in CMake); no UI code linked. |

Key invariants
- `main.cpp`: single instance (QLockFile), load → recover → onboarding → window. The window is rebuilt on appearance changes; `PomodoroTimer` and `DataStore::activeDeepWork` survive that.
- A new install starts with zero progress (demo only via Settings → Reset to demo data).
- Stars: 25 per action (`StarsPerAction`), each task/habit day paid once (`rewards.credited`).
- Agenda (Today) and Planner both read/write `DataStore::tasks` — one source of truth.

## Focus time accounting (since Phase 1)
- `FocusSession { id, start, end, seconds, completed, label }`. Old saves (`minutes` only) load as completed.
- Running time only (monotonic `QElapsedTimer`), pauses excluded.
- The block in progress is `DataStore::activeFocus`, written to disk every 30 s and on pause.
- Ending a block early (Skip, Reset, closing Focal) records it if ≥ 60 s (`MinRecordedFocusSeconds`); a candle that burns down is `completed` and earns stars. Time ≠ reward.
- On startup a leftover `activeFocus` (crash) is recorded once; dedup by `id`.
- All stats come from `DataStore::focusMinutesByDay()` (sums seconds per day, then minutes), which includes Deep Work.

## Agenda (since Phase 2)
- Today page: Priorities = today's untimed tasks; Agenda = today's timed tasks (switch "Today")
  or `DataStore::pendingOccurrences` (switch "Pending": one-off tasks overdue up to 60 days,
  plus everything unfinished from today to +7 days). One row builder `TodayPage::taskRow`
  (check, time, title, category, duration, edit, delete) for every list.
- Completion is per day (`PlannerTask::completed`), through `DataStore::setTaskDone`, which
  pays stars once per task-day.

## Calculator (since Phase 2)
- `src/models/Calculator` (written by Codex): recursive-descent parser, no eval. Errors are
  thrown as QString internally and returned in `CalcResult`. `format()` uses 15 significant digits.
- `src/ui/CalculatorPage`: sidebar page (index `CalculatorIndex`, before Rewards), Ctrl+Shift+C,
  live preview, history for the app run (static), copy last result, Degrees/Radians.

## Companions (since Phase 3)
- Packs: folder with `atlas.png`, `frames.json` (from `tools/spritecut`) and `companion.json`
  (name, description, special, price, animations `{frames, fps, loop}`). Loaded by
  `CompanionPack` from `<exe>/companions` or `%APPDATA%/Focal/companions`; invalid frames are
  dropped and listed in `problems`; missing animations fall back (`resolve`).
- Shop: installed packs become `RewardKind::Companion` items (`companion.<id>`), price from the
  pack; `companion.original` always costs 2000 (`OriginalCompanionPrice`); until its pack exists
  a "Coming soon" card is shown. Equipped item = `rewards.pets[0]` (animal pet OR companion).
- `CompanionStage`: sidebar free space (never covers UI). States IDLE, WALKING, RUNNING, JUMPING,
  SITTING, SLEEPING, STUDYING, CELEBRATING, REACTING, SPECIAL with priorities; studies during
  focus, sits on breaks, sleeps after 8 min without input, celebrates stars, special move on
  daily goal, reacts to clicks. Only the equipped atlas is loaded; 1 tick/s when minimized.
- Settings: `companionVisible/Size/Movement/Intensity`, `reduceMotion` (dialog by Codex).
- **Sprites are never in git or the public zip**: sources and processed packs live in
  `assets/companions_local/` (ignored). `build.ps1 -Package` makes the public `Focal.zip` and,
  on a PC that has the packs, the private `Focal-Companions.zip`.
- Re-process sheets: `cmake --build build --target spritecut`, then
  `spritecut <sheet.png> assets/companions_local/processed/<id>` (QT_QPA_PLATFORM=offscreen),
  then `assets/companions_local/write-companions.ps1` (frame → animation map).

## Discord Rich Presence (since Phase 6, partial)
- `src/models/DiscordPresence`: talks to the Discord desktop app over the local pipe
  `discord-ipc-0` (QLocalSocket, Qt Network); no SDK. Off by default; does nothing if Discord
  isn't running. Throttled to 1 update / 5 s, retries the pipe every 30 s only while enabled.
- Shares: "Focusing" / "Taking a break" / "Deep work" / "Planning with Focal", optional countdown
  (`discordShowTimer`), task names only with `discordShowNames` (off by default).
- Needs the owner's Discord **Application ID** in `DiscordPresence::ClientId` (empty = the
  Settings section shows "not set up in this build"). Upload an art asset named `focal` there.

## Backend (Supabase, since Phase 4)
- Project `uyjbkajsxxgizfdyxydv` (free plan). Schema: `supabase/migrations/20261210000000_social.sql`
  (applied by the owner in the SQL editor on 2026-12-10). RLS on every table + explicit grants;
  group data, board and referrals only through SECURITY DEFINER functions.
- `src/net/SupabaseClient`: Auth (email/password, Discord OAuth with PKCE via loopback
  `http://127.0.0.1:53682/callback`), PostgREST, RPC. Publishable key in the source (public by
  design). Session encrypted with DPAPI in `%APPDATA%/Focal/account.bin`; refreshed on demand.
- `src/net/SyncService`: uploads focus sessions by id (idempotent), presence every 60 s and on
  timer changes, shared task snapshot, daily goal, device id, applies `star_ledger` rows once
  (ids kept in `sync-state.json` per account). Offline-first: failures just retry later.
- `src/ui/SocialPage` ("Groups" in the sidebar, by Codex): sign in/up, Discord button, groups,
  accountability room board, sharing toggles, referrals (copy / share on Discord / redeem).
- Never put a secret / service_role key in the app or the repo.

## Features implemented
Today hub (priorities, agenda with Add, focus card, week strip, banner), Pomodoro candle,
Streak + heatmap, Flashcards (SM-2, Quizlet/CSV import), Habits, Deep Work, Planner
(categories, repeats), Rewards shop (icons, palettes, one pet, code 1908), Profile (avatar,
animated banner, card), 12 alarm sounds + MP3 upload + output device, Settings, onboarding,
interface scale / full screen.

## Not present yet
No backend, accounts, network code, or multi-user data. See `ROADMAP.md`.
