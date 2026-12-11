# Backend & accounts proposal (Phase 4)

Status: **proposal — waiting for the owner's choice.** Nothing has been contracted or created.

## Where Focal is today
- 100 % offline. All data in one local JSON file. No accounts, no network code.
- Stars live in that file, so anyone can edit them. **Referral rewards, leaderboards and group
  stats cannot be made cheat-proof on the client alone**: a server has to be the authority.
- Good news for sync: focus sessions already have unique ids (`FocusSession::id`), so uploading
  them is idempotent (a retry never counts a session twice).

## What the social features need
| Need | Why |
|---|---|
| Accounts + sign-in | groups, invitations, referrals belong to a person |
| Server database | members, shared stats, weekly leaderboard, referral ledger |
| Server-side rules | only the server grants referral stars; users read only what members share |
| Upload queue | works offline; sends sessions/status when online again |
| Invite codes / links | `FOCAL-7KQ2` codes; links via a `focal://join/<code>` Windows protocol |

## Options
| | **Supabase** (recommended) | Firebase | Self-hosted (PocketBase on a VPS) |
|---|---|---|---|
| Data model | PostgreSQL (relational: groups, members, ledger fit naturally) | Document store | SQLite |
| Auth | Email, magic link, Google, Discord | Email, Google… | Email, OAuth |
| Privacy rules | Row Level Security in SQL | Security rules | Rules in Go/JS |
| Server logic | SQL functions / Edge Functions (referral checks) | Cloud Functions (needs paid plan) | Hooks |
| Realtime (live status) | Yes (websocket) | Yes | Yes |
| Free tier | 500 MB DB, 50k monthly users; pauses after 7 days idle | 1 GB, 50k reads/day | Free VPS tiers exist, but you maintain it |
| When it grows | Pro ~US$25/month | Pay as you go | VPS ~US$5/month + your time |
| Qt client | Plain REST + WebSocket (QNetworkAccessManager, Qt WebSockets) | REST | REST |

**Recommendation: Supabase free tier.** Relational data matches groups/leaderboards/referrals,
SQL row-level security handles "share only what I choose", and server functions keep referral
stars out of the client's hands. Cost is $0 until real growth.

## Design sketch
- Tables: `profiles`, `groups`, `group_members(role, share_stats, share_tasks, share_status)`,
  `focus_sessions(id uuid pk, user, start, seconds, completed)`, `status(user, state, updated)`,
  `referrals(code, inviter, invitee unique, state)`, `star_ledger(id, user, delta, reason)`.
- Weekly leaderboard = view over `focus_sessions` for the current ISO week; history kept.
- Referral (150★): granted by a server function only when the invitee's account is verified,
  is not the inviter, has a different device id, has not been referred before, and reaches
  e.g. 60 real focus minutes in 7 days. The ledger row id makes the reward idempotent; the app
  adds ledger stars it hasn't applied yet.
- Plausibility checks on uploads: max 16 h focus per day, sessions ≤ 4 h, no future dates.
- Privacy: each member chooses what to share (stats, tasks, status); RLS enforces it.
- Offline: local JSON stays the source for personal data; social views show "last synced".
- Users who never sign in keep the app exactly as today.

## What the owner must decide / do
1. Pick the option (recommended: Supabase free).
2. Create the account/project yourself (Claude doesn't create accounts or enter credentials).
   Then share only the **project URL and the public "anon" key** (safe to ship in the app).
3. Optional later: a domain for web invite links (~US$12/year); not needed for codes.
