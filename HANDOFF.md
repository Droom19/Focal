# Handoff

Latest state for whoever picks up next. Overwrite this file at the end of each phase.

## 2026-12-10 — Phases 4, 5, 6 (Claude Code + Codex)
**Backend:** Supabase project `uyjbkajsxxgizfdyxydv` (free). Schema applied by the owner from
`supabase/migrations/20261210000000_social.sql`. Email auth on (confirmation required);
**Discord auth still off** — owner must add the Discord Client ID + Secret in Supabase
(Authentication → Providers → Discord) and the redirect `http://127.0.0.1:53682/callback` in
Authentication → URL Configuration → Redirect URLs. The app checks `/auth/v1/settings` and says so.

**New code:** `src/net/SupabaseClient.*`, `src/net/SyncService.*` (Claude), `src/ui/SocialPage.*`
(Codex), guest mode (`DataStore::setEphemeral`, `--guest`, welcome-screen button, Settings button),
`tools/iconexport`. Discord `ClientId` = 1580766251746066739.

**Reviews:** Codex reviewed the SQL (8 fixes) and the client/sync (10 findings; fixed: refresh races
via session generation, clear session only on invalid refresh token, OAuth attempt guard + full
request line + exact path, stale replies after account switch, transient upload errors not settled,
history ownership per account (`since`), tasks upsert-then-prune, ledger ids in Rewards::credited,
newest-first ledger fetch). Not fixed: surfacing disk failures of account.bin (low risk).

**Verified:** build + 5 test suites; REST rejects anonymous access; Groups sign-in card; guest
session leaves the data file untouched. **Not verified live:** sign-in, groups, board, referrals
(need a confirmed account) — T-405.
