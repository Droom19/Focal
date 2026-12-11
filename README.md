# Focal

Focal is a calm, all-in-one productivity app for Windows, written in **C++17 with Qt 6 Widgets**.
It combines a Pomodoro timer, study streaks, flashcards, habits, a deep work log and a monthly planner,
plus a small reward system that keeps you motivated.

## Features

- **Today**: your hub. Today's priorities and agenda, a focus card that controls the Pomodoro, and a week calendar.
  Every activity can be checked off, edited or deleted right there; the Agenda's **Pending** view lists
  overdue and upcoming unfinished activities. Agenda and Planner share the same tasks.
- **Study**
  - *Pomodoro*: an animated candle that burns down with the remaining time (Focus / Short break / Long break, custom durations, soft chime).
    Ending a block early still counts the real focused time (pauses excluded), and a block in progress
    survives a crash or power cut.
  - *Streak*: a daily focus goal, current and best streak, today's progress ring and a 3-month heatmap.
  - *Flashcards*: decks and cards, import from `.txt`/`.csv` (`question;answer` or tab-separated, as Quizlet exports them) with a preview, and spaced repetition (Hard / Good / Easy, simplified SM-2).
- **Habits & Deep Work**: weekly habit check-ins with completion %, a deep work stopwatch with a 1–5 rating, notes and weekly stats.
- **Planner**: a monthly calendar with colored categories, repeating tasks (daily, weekly on chosen days, monthly) and a "You have N things today" reminder.
  Double-click a task to edit it, or right-click for more options.
- **Rewards**: earn 25 ★ for every task, habit, focus session, deep work session and finished review.
  Spend 500 ★ on new app icons, color palettes, or a companion (dog, cat, bear or bunny). Your companion walks
  along a free lane at the bottom of the window with its own personality: it waves, naps, follows your cursor,
  celebrates your stars and can be dragged. A "Redeem code" button unlocks the whole shop.
- **Profile**: avatar and banner (animated GIF/WebP supported), display name, username, status note, bio,
  name color and presence. Click your user bar for a profile card with badges you earn by using the app.
  The banner fades in behind the top of the Today hub.
- **Calculator**: a scientific calculator page (Ctrl+Shift+C): powers, roots, logs, factorial, %,
  trigonometry in degrees or radians, scientific notation, keyboard input and history.
- **Groups** (optional, needs an account): sign in with email or Discord, create a group or join one
  with a code, and see your friends' live status, today's and this week's focus, goal progress and
  shared tasks. A weekly ranking resets every Monday, and a log of past weeks shows who was the most
  locked in. Each member chooses what to share. Invite friends with your referral code: you get
  150 ★ when they complete a real hour of focus in their first week.
- **Discord status** (optional): show "Focusing" or "Taking a break" with a countdown on your Discord profile.
- **Guest session**: try Focal on example data without saving anything (welcome screen or Settings).
- **Two app styles**: *Minimal* (calm and light) or *Groovy* (dark and vibrant, with a profile hero in the sidebar).
- **Settings**: Pomodoro durations, daily goal, 12 alarm sounds plus your own MP3/WAV files, volume,
  app style, interface size, name, reset to demo data, erase all data.
- **Any screen size**: the window resizes freely from small laptops (960×620) to 4K monitors, and pages
  scroll when space is short. Press **F11** for full screen (Esc to leave). On very large screens,
  Settings → *Interface size* (90–200%) enlarges everything. Drawings are vector-based and icons are
  rendered for high-DPI screens, so nothing gets blurry.

On first launch, Focal asks for your name and daily goal and starts fresh, with no progress yet.
To explore every screen with realistic example data, use **Settings → Reset to demo data**.

## How to run

1. Unzip **Focal.zip**.
2. Open the `Focal` folder and double-click **Focal.exe**.

No installation is needed: all Qt libraries and plugins are included. Requires Windows 10 or 11 (64-bit).
Data is saved automatically to `%APPDATA%\Focal\focal-data.json`, never next to the .exe.

## Building from source

Requires Qt 6.8 (MinGW 64-bit + Qt Multimedia), MinGW 13.1, CMake and Ninja installed in `C:\Qt`
(for example with `aqtinstall`). Then run:

```powershell
.\build.ps1            # Release build in .\build
.\build.ps1 -Test      # also runs the unit tests
.\build.ps1 -Package   # also runs windeployqt and creates Focal.zip
```

Online features use a Supabase project (schema in `supabase/migrations`). Animated character
companions are optional packs loaded from a `companions` folder and are not part of this repository.

## Project structure

```
src/
  main.cpp        app startup, theme, window (re)building
  Theme.*         all colors, sizes and fonts in one place, plus the palettes
  models/         plain data + logic: Settings, FocusSession, Flashcard (SM-2), Habit,
                  DeepWorkSession, PlannerTask (repeats), PomodoroTimer, Rewards
  data/           DataStore (JSON load/save, queries, stars) and DemoData
  ui/             one class per screen or custom widget (QPainter widgets: CandleWidget,
                  ProgressRing, HeatmapWidget, MonthGrid, FlipCard, PetWidget)
resources/        icon (.ico/.png), check mark, chime sound, .qrc and .rc files
tools/            generate_assets.py: creates the icon and sound with plain Python
```
