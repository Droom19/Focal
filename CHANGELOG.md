# Changelog

## Unreleased — Phase 2 (2026-12-10)
### Added
- Agenda: done check on every row, "Today / Pending" switch. Pending shows overdue one-off
  tasks and everything unfinished for the next 7 days, grouped by day.
- Scientific calculator page (sidebar, Ctrl+Shift+C): + − × ÷, %, parentheses, powers,
  square/cube/nth roots, log, log base b, ln, factorial, abs, exp, scientific notation, π, e,
  Ans, sin/cos/tan and inverses in Degrees or Radians, live preview, history, copy.
- `build.ps1 -Test` runs all unit tests.
### Changed
- Priorities and Agenda rows share one layout.

## Unreleased — Phase 0 + 1 (2026-12-10)
### Fixed
- Focus time is no longer lost when a focus block ends before the candle burns down. Skip,
  Reset and closing Focal now record the real focused time (pauses excluded); blocks under
  1 minute are ignored.
- A focus block in progress is saved every 30 s and on pause; after a crash, its time up to
  the last save is recorded once on the next start.
### Changed
- Pomodoro "Completed sessions" list is now "Today's sessions"; blocks ended early show
  "(ended early, N min)" with a grey dot.
- Daily/weekly totals sum seconds, so short partial blocks add up correctly.
- "Pomodoro pro" badge counts completed candles only.
### Added
- `focal_tests` (Qt Test): partial recording, no duplicates, crash recovery, old saves, erase.
- Shared docs: PROJECT_CONTEXT, ROADMAP, TASKS, DECISIONS, CHANGELOG, HANDOFF.

## 1.0.0
- Agenda/Priorities Add buttons (87ed87f), alarm output selector, silent-alarm fix, zero-progress
  first run, initial public release.
