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

## Features implemented
Today hub (priorities, agenda with Add, focus card, week strip, banner), Pomodoro candle,
Streak + heatmap, Flashcards (SM-2, Quizlet/CSV import), Habits, Deep Work, Planner
(categories, repeats), Rewards shop (icons, palettes, one pet, code 1908), Profile (avatar,
animated banner, card), 12 alarm sounds + MP3 upload + output device, Settings, onboarding,
interface scale / full screen.

## Not present yet
No backend, accounts, network code, or multi-user data. See `ROADMAP.md`.
