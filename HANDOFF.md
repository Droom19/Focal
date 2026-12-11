# Handoff

Latest state for whoever picks up next. Overwrite this file at the end of each phase.

## 2026-12-10 — Claude Code → next owner
**Finished:** Phase 0 (audit, these docs) and Phase 1 (focus-time fix).

**Bug fixed:** `PomodoroTimer::finishStage` only stored a session when the candle burned down;
Skip/Reset/closing discarded the time, and nothing was persisted mid-block.

**Modified files**
- `src/models/FocusSession.h` — id, start, seconds, completed; back-compatible JSON.
- `src/models/PomodoroTimer.h/.cpp` — `focusedMs`, `checkpoint` (30 s precise timer + on pause),
  `recordFocus`, `recordProgressOnQuit` (retries the save); Reset/Skip record partial time.
- `src/data/DataStore.h/.cpp` — `activeFocus` (persisted), `checkpointFocus`,
  `recordActiveFocus` (dedup by id, ≥ 60 s), `focusMinutesByDay` sums seconds.
- `src/main.cpp` — crash recovery after load; record on quit.
- `src/ui/PomodoroPage.cpp` — "Today's sessions", early blocks marked.
- `src/ui/ProfileCard.cpp` — badge counts completed blocks only.
- `src/data/DemoData.cpp`, `CMakeLists.txt` (`focal_tests`), `tests/tst_focus.cpp`.

**Testing**
- Build: clean (Release, MinGW).
- `focal_tests`: 9/9 pass (7 cases + init/cleanup).
- Codex review (read-only): 2 findings — early-firing coarse checkpoint timer; quit-time save
  with no retry. Both fixed and rebuilt.
- Not verified by hand in the running app yet (the owner's Focal held the single-instance lock).
  Manual check: start focus, wait 2 min, Pause 1 min, Reset → "Today's focus" +2 min,
  session shows "(ended early, 2 min)", stars unchanged.

**Next steps:** Phase 2 — see `TASKS.md` (T-201..T-205). Waiting on the owner for D-005
(third-party character sprites) before Phase 3.
