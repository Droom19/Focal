# Changelog

## 1.1.0 — 2026-12-10
### Added
- Optional accounts on Supabase (email or Discord sign-in), "Groups" page: accountability rooms
  with live status, today/week focus, goal %, shared tasks, weekly ranking (Monday reset), per-group
  privacy toggles; referrals (150★ paid by the server after a friend's first real hour), share on Discord.
- Sync: focus sessions (idempotent), presence, shared tasks, referral stars applied once.
- Guest session (welcome screen or Settings): example data, nothing is saved, own window.
- Discord Rich Presence is live (application ID set). PRIVACY.md and TERMS.md.
- Weekly log per group: past weeks, podium, "Most locked in", weeks won.
- Version shown in Settings.
### Removed
- The 2000★ "Original companion" slot (owner's decision).

### Phase 3
### Added
- Animated companions (private build): characters in the sidebar that study during focus, sit on
  breaks, nap when you're away, celebrate completed tasks and candles, do their special move when
  the daily goal is reached, and react to clicks. One loaded at a time; idle when minimized.
- Rewards: "Special companions" section with previews; 2000★ original companion slot.
- Settings: Companion section (show, size, walking, activity, reduce motion).
- `tools/spritecut`: cleans sprite sheets (haze removal, color key), cuts and normalizes frames.
- Discord Rich Presence (off by default; activates once the Discord application ID is set):
  focusing/break/deep work status, optional countdown, task names only if allowed.
- `BACKEND_PROPOSAL.md`: options for accounts, groups, leaderboards and referrals.
### Changed
- Calculator: digits in light slate, operators in slate, √ next to the operators (owner's request).
- The animal pets section is now called "Pets".

### Phase 2
### Added
- Agenda: done check on every row, "Today / Pending" switch. Pending shows overdue one-off
  tasks and everything unfinished for the next 7 days, grouped by day.
- Scientific calculator page (sidebar, Ctrl+Shift+C): + − × ÷, %, parentheses, powers,
  square/cube/nth roots, log, log base b, ln, factorial, abs, exp, scientific notation, π, e,
  Ans, sin/cos/tan and inverses in Degrees or Radians, live preview, history, copy.
- `build.ps1 -Test` runs all unit tests.
### Changed
- Priorities and Agenda rows share one layout.

### Phases 0 + 1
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
