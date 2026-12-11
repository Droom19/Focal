# Focal — Privacy Policy

_Last updated: December 10, 2026_

Focal is a desktop productivity app made by a student. This page explains what data it keeps and where.

## Without an account (default)
- Everything you create in Focal (tasks, habits, focus sessions, flashcards, settings, profile
  pictures) is stored **only on your computer**, in `%APPDATA%\Focal`.
- Nothing is sent anywhere. You can delete it at any time (Settings → Erase all data, or delete the folder).
- **Guest sessions** store nothing at all.

## With an account (optional: Groups, leaderboard, referrals)
If you sign in (email or Discord), Focal stores on its server (Supabase):
- your account email and display name / avatar (from Discord, if you use it),
- your focus sessions (start, end, focused minutes) and daily goal,
- your live status (focusing, on a break, online) and, **only if you enable it**, your upcoming tasks,
- your groups, invite and referral codes, and a hashed device id used only to prevent referral abuse.

Members of your groups see only what you choose to share in each group (stats, status, tasks).
Nobody else can read your data. Passwords are handled by Supabase Auth and never seen by Focal.
To delete your account and server data, contact the developer through the GitHub repository.

## Discord status (optional, off by default)
If you turn on "Show my activity on Discord", Focal tells the Discord app on your computer what you
are doing (e.g. "Focusing"). Task names are shared only if you allow it. Nothing is stored by Focal.

## Contact
https://github.com/Droom19/Focal/issues
