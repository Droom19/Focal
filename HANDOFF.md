# Handoff

Latest state for whoever picks up next. Overwrite this file at the end of each phase.

## 2026-12-10 — end of Phase 2 (Claude Code + Codex)
**Finished:** Agenda fully functional and a scientific calculator.

**Agenda**
- `src/ui/TodayPage.*`: unified `taskRow` (done check on every row, time, category, duration,
  edit, delete); Agenda switch Today / Pending; `fillPending` groups Overdue / Today /
  Tomorrow / dates.
- `src/data/DataStore.*`: `pendingOccurrences(today, overdueDays=60, aheadDays=7)`.
- Sync with Planner is structural: both read/write `DataStore::tasks`, refresh on `changed()`.

**Calculator**
- `src/models/Calculator.*` (Codex), `src/ui/CalculatorPage.*` (Claude), wired in
  `MainWindow` (new `CalculatorIndex` before `RewardsIndex`, Ctrl+Shift+C), glyph
  `Ui::Glyph::Calculator`.
- Operator keys (÷ × − + √) are filled slate, "=" is amber (owner's request).

**Build/test:** `build.ps1 -Test` (new) runs ctest. Suites: tst_focus 9, tst_tasks 5,
tst_calculator 84 checks — all pass.

**Reviews:** Codex review of Claude's UI found 3 issues, all fixed: result stayed selected so an
operator replaced it; 12-digit format lost digits (now 15); docs named a removed test target.
Claude reviewed Codex's parser: no issues.

**Verified in the app** (sandboxed test data): Agenda Today/Pending rendering and checks;
calculator 2+3=5 then ×4=20, preview `sin(30)+2^10*3%` = 31.22, `sqrt(-1)` → "Math error".

**Testing tip:** in UI Automation, hidden pages' widgets are not exposed, and sidebar nav
buttons are CheckBox controls; invoke the nav button first, then the page's buttons.

**Next:** Phase 3 (companions) — see `TASKS.md`. Source sheets in `assets/companions_local/`.
