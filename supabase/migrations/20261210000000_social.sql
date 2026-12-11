-- Focal social backend: profiles, focus sync, groups (accountability rooms),
-- weekly leaderboard, presence, shared tasks and referrals.
--
-- Security model: Row Level Security on every table and explicit grants.
-- Clients only read and write their own rows; anything involving other people
-- (joining a group, the board, referral rewards) goes through SECURITY DEFINER
-- functions that check membership and each member's sharing choices. Stars
-- from referrals are granted only by the server (star_ledger).
-- All "today" / "this week" boundaries are UTC.

-- ---------------------------------------------------------------------------
-- Profiles (one per account, created automatically on sign-up)
-- ---------------------------------------------------------------------------
create table public.profiles (
    id                 uuid primary key references auth.users on delete cascade,
    username           text check (char_length(username) between 1 and 32),
    avatar_url         text,
    daily_goal_minutes int  not null default 50 check (daily_goal_minutes between 5 and 600),
    referral_code      text not null unique
                       default upper(substr(md5(gen_random_uuid()::text), 1, 8)),
    device_hash        text unique,   -- hashed install id: one account per install for referrals
    created_at         timestamptz not null default now()
);

create function public.handle_new_user() returns trigger
language plpgsql security definer set search_path = public as $$
begin
    insert into public.profiles (id, username, avatar_url)
    values (new.id,
            left(coalesce(nullif(trim(new.raw_user_meta_data ->> 'full_name'), ''),
                          nullif(trim(new.raw_user_meta_data ->> 'name'), ''),
                          nullif(split_part(coalesce(new.email, ''), '@', 1), ''),
                          'Focal user'), 32),
            new.raw_user_meta_data ->> 'avatar_url');
    return new;
end $$;

create trigger on_auth_user_created
    after insert on auth.users
    for each row execute function public.handle_new_user();

-- ---------------------------------------------------------------------------
-- Focus sessions synced from the app (FocusSession::id makes uploads idempotent)
-- ---------------------------------------------------------------------------
create table public.focus_sessions (
    id         uuid primary key,
    user_id    uuid not null default auth.uid() references auth.users on delete cascade,
    started_at timestamptz not null,
    ended_at   timestamptz not null,
    seconds    int not null check (seconds between 60 and 14400),   -- 1 min .. 4 h
    completed  boolean not null default false,
    created_at timestamptz not null default now(),
    -- focused time can't exceed the time between start and end (pauses only shrink it)
    check (ended_at >= started_at),
    check (seconds <= extract(epoch from (ended_at - started_at)) + 60)
);
create index focus_sessions_user_time on public.focus_sessions (user_id, ended_at);

-- Plausibility: nothing from the future, at most 16 h of focus per UTC day.
create function public.check_focus_session() returns trigger
language plpgsql security definer set search_path = public as $$
declare day_total int;
begin
    if exists (select 1 from public.focus_sessions where id = new.id) then
        return new;   -- a re-upload; ON CONFLICT DO NOTHING skips it
    end if;
    if new.ended_at > now() + interval '10 minutes' then
        raise exception 'session ends in the future';
    end if;
    select coalesce(sum(seconds), 0) into day_total
      from public.focus_sessions
     where user_id = new.user_id
       and (ended_at at time zone 'utc')::date = (new.ended_at at time zone 'utc')::date;
    if day_total + new.seconds > 16 * 3600 then
        raise exception 'more than 16 hours of focus in one day';
    end if;
    return new;
end $$;

create trigger focus_session_check
    before insert on public.focus_sessions
    for each row execute function public.check_focus_session();

-- ---------------------------------------------------------------------------
-- Groups (accountability rooms) and members with their sharing choices
-- ---------------------------------------------------------------------------
create table public.groups (
    id          uuid primary key default gen_random_uuid(),
    name        text not null check (char_length(name) between 1 and 40),
    invite_code text not null unique default upper(substr(md5(gen_random_uuid()::text), 1, 6)),
    owner       uuid not null default auth.uid() references auth.users on delete cascade,
    created_at  timestamptz not null default now()
);

create table public.group_members (
    group_id     uuid not null references public.groups on delete cascade,
    user_id      uuid not null default auth.uid() references auth.users on delete cascade,
    role         text not null default 'member' check (role in ('owner', 'member')),
    share_stats  boolean not null default true,
    share_tasks  boolean not null default false,
    share_status boolean not null default true,
    competes     boolean not null default true,   -- may sit out the weekly ranking
    joined_at    timestamptz not null default now(),
    primary key (group_id, user_id)
);

create function public.is_member(g uuid) returns boolean
language sql security definer stable set search_path = public as $$
    select exists (select 1 from public.group_members where group_id = g and user_id = auth.uid());
$$;

-- ---------------------------------------------------------------------------
-- Live status and optionally shared pending tasks
-- ---------------------------------------------------------------------------
create table public.presence (
    user_id    uuid primary key default auth.uid() references auth.users on delete cascade,
    state      text not null check (state in ('focusing', 'studying', 'break', 'online', 'offline')),
    updated_at timestamptz not null default now()
);

create table public.shared_tasks (
    user_id uuid not null default auth.uid() references auth.users on delete cascade,
    id      text not null,               -- PlannerTask::id
    title   text not null check (char_length(title) <= 200),
    due     date,
    done    boolean not null default false,
    primary key (user_id, id)
);

-- ---------------------------------------------------------------------------
-- Referrals and the server-side star ledger
-- ---------------------------------------------------------------------------
create table public.referrals (
    invitee     uuid primary key references auth.users on delete cascade,   -- referred once, ever
    inviter     uuid not null references auth.users on delete cascade,
    created_at  timestamptz not null default now(),
    rewarded_at timestamptz,
    check (invitee <> inviter)
);

create table public.star_ledger (
    id         uuid primary key default gen_random_uuid(),
    user_id    uuid not null references auth.users on delete cascade,
    delta      int not null,
    reason     text not null,
    source     text not null unique,     -- e.g. 'referral:<invitee>': paid only once
    created_at timestamptz not null default now()
);

-- ---------------------------------------------------------------------------
-- Privileges: nothing for anonymous users; signed-in users get exactly the
-- operations their RLS policies allow.
-- ---------------------------------------------------------------------------
revoke all on public.profiles, public.focus_sessions, public.groups, public.group_members,
    public.presence, public.shared_tasks, public.referrals, public.star_ledger from anon, authenticated;

grant select on public.profiles, public.focus_sessions, public.groups, public.group_members,
    public.presence, public.shared_tasks, public.referrals, public.star_ledger to authenticated;
grant update (username, avatar_url, daily_goal_minutes) on public.profiles to authenticated;
grant insert on public.focus_sessions to authenticated;
grant update (name) on public.groups to authenticated;
grant update (share_stats, share_tasks, share_status, competes) on public.group_members to authenticated;
grant delete on public.group_members to authenticated;
grant insert, update, delete on public.presence, public.shared_tasks to authenticated;

-- ---------------------------------------------------------------------------
-- Row Level Security
-- ---------------------------------------------------------------------------
alter table public.profiles       enable row level security;
alter table public.focus_sessions enable row level security;
alter table public.groups         enable row level security;
alter table public.group_members  enable row level security;
alter table public.presence       enable row level security;
alter table public.shared_tasks   enable row level security;
alter table public.referrals      enable row level security;
alter table public.star_ledger    enable row level security;

-- Other members' names and avatars come only through group_board().
create policy "own profile" on public.profiles to authenticated
    using (id = auth.uid()) with check (id = auth.uid());

create policy "own sessions" on public.focus_sessions for select to authenticated
    using (user_id = auth.uid());
create policy "add own sessions" on public.focus_sessions for insert to authenticated
    with check (user_id = auth.uid());

create policy "members see their groups" on public.groups for select to authenticated
    using (public.is_member(id));
create policy "owner renames group" on public.groups for update to authenticated
    using (owner = auth.uid()) with check (owner = auth.uid());

create policy "members see members" on public.group_members for select to authenticated
    using (public.is_member(group_id));
create policy "change own sharing" on public.group_members for update to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());
create policy "leave group" on public.group_members for delete to authenticated
    using (user_id = auth.uid());

create policy "own presence" on public.presence to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());

create policy "own shared tasks" on public.shared_tasks to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());

create policy "see own referrals" on public.referrals for select to authenticated
    using (inviter = auth.uid() or invitee = auth.uid());

create policy "see own stars" on public.star_ledger for select to authenticated
    using (user_id = auth.uid());

-- ---------------------------------------------------------------------------
-- Group functions
-- ---------------------------------------------------------------------------
create function public.create_group(group_name text) returns public.groups
language plpgsql security definer set search_path = public as $$
declare g public.groups;
begin
    if auth.uid() is null then raise exception 'sign in first'; end if;
    insert into public.groups (name, owner) values (trim(group_name), auth.uid()) returning * into g;
    insert into public.group_members (group_id, user_id, role) values (g.id, auth.uid(), 'owner');
    return g;
end $$;

create function public.join_group(code text) returns public.groups
language plpgsql security definer set search_path = public as $$
declare g public.groups;
begin
    if auth.uid() is null then raise exception 'sign in first'; end if;
    select * into g from public.groups where invite_code = upper(trim(code));
    if not found then raise exception 'invite code not found'; end if;
    if (select count(*) from public.group_members where group_id = g.id) >= 30 then
        raise exception 'this group is full';
    end if;
    insert into public.group_members (group_id, user_id) values (g.id, auth.uid())
        on conflict do nothing;
    return g;
end $$;

-- Dashboard + weekly ranking. Only real focus seconds count (paused time is
-- never uploaded); the week starts Monday 00:00 UTC and resets without
-- deleting history. Hidden stats are neither shown nor used for ordering.
create function public.group_board(g uuid)
returns table (user_id uuid, username text, avatar_url text, state text,
               today_seconds int, week_seconds int, daily_goal int,
               goal_percent int, tasks_done_today int, rank int, competes boolean)
language plpgsql security definer stable set search_path = public as $$
declare
    day_start  timestamptz := date_trunc('day',  now() at time zone 'utc') at time zone 'utc';
    week_start timestamptz := date_trunc('week', now() at time zone 'utc') at time zone 'utc';
begin
    if not public.is_member(g) then raise exception 'not a member of this group'; end if;
    return query
    with m as (
        select gm.user_id, gm.share_stats, gm.share_status, gm.competes
          from public.group_members gm where gm.group_id = g
    ), stats as (
        select m.user_id,
               coalesce(sum(fs.seconds) filter (where fs.ended_at >= day_start
                                                  and fs.ended_at < day_start + interval '1 day'), 0)::int as today,
               coalesce(sum(fs.seconds) filter (where fs.ended_at >= week_start
                                                  and fs.ended_at < week_start + interval '7 days'), 0)::int as week
          from m left join public.focus_sessions fs on fs.user_id = m.user_id
         group by m.user_id
    ), visible as (
        select m.*, s.today, s.week,
               case when m.share_stats then s.week end as shown_week
          from m join stats s on s.user_id = m.user_id
    )
    select v.user_id, p.username, p.avatar_url,
           case when not v.share_status then null
                when pr.updated_at < now() - interval '3 minutes' then 'offline'
                else pr.state end,
           case when v.share_stats then v.today end,
           v.shown_week,
           p.daily_goal_minutes,
           case when v.share_stats then least(100, v.today * 100 / (p.daily_goal_minutes * 60)) end,
           case when v.share_stats then (select count(*)::int from public.shared_tasks t
                                          where t.user_id = v.user_id and t.done
                                            and t.due = (now() at time zone 'utc')::date) end,
           case when v.competes and v.share_stats
                then (rank() over (partition by (v.competes and v.share_stats)
                                   order by v.shown_week desc nulls last))::int end,
           v.competes
      from visible v
      join public.profiles p on p.id = v.user_id
      left join public.presence pr on pr.user_id = v.user_id
     order by v.shown_week desc nulls last, p.username;
end $$;

-- Pending shared tasks of a member, if they chose to share them.
create function public.member_tasks(g uuid, member uuid)
returns setof public.shared_tasks
language sql security definer stable set search_path = public as $$
    select t.* from public.shared_tasks t
     where public.is_member(g)
       and exists (select 1 from public.group_members gm
                    where gm.group_id = g and gm.user_id = member and gm.share_tasks)
       and t.user_id = member and not t.done;
$$;

-- ---------------------------------------------------------------------------
-- Referrals: 150 stars for the inviter, paid by the server once the new
-- account has focused a real hour within its first 7 days.
-- ---------------------------------------------------------------------------
create function public.try_pay_referral(who uuid) returns void
language plpgsql security definer set search_path = public as $$
declare r public.referrals; signed_up timestamptz; total int;
begin
    perform pg_advisory_xact_lock(hashtext('referral:' || who::text));   -- one payout check at a time
    select * into r from public.referrals where invitee = who and rewarded_at is null;
    if not found then return; end if;
    select created_at into signed_up from public.profiles where id = who;
    if now() > signed_up + interval '7 days' then return; end if;
    select coalesce(sum(seconds), 0) into total
      from public.focus_sessions
     where user_id = who
       and ended_at between signed_up and signed_up + interval '7 days'
       and created_at <= signed_up + interval '7 days';
    if total >= 3600 then
        insert into public.star_ledger (user_id, delta, reason, source)
        values (r.inviter, 150, 'Friend joined Focal', 'referral:' || who)
        on conflict (source) do nothing;
        update public.referrals set rewarded_at = now() where invitee = who;
    end if;
end $$;

create function public.redeem_referral(code text, device text) returns text
language plpgsql security definer set search_path = public as $$
declare inviter_id uuid; inviter_device text; me public.profiles;
begin
    if auth.uid() is null then raise exception 'sign in first'; end if;
    if coalesce(trim(device), '') = '' then raise exception 'device id required'; end if;
    select * into me from public.profiles where id = auth.uid();
    if me.created_at < now() - interval '7 days' then
        raise exception 'referral codes are for new accounts';
    end if;
    select id, device_hash into inviter_id, inviter_device
      from public.profiles where referral_code = upper(trim(code));
    if inviter_id is null then raise exception 'referral code not found'; end if;
    if inviter_id = auth.uid() then raise exception 'you cannot refer yourself'; end if;
    if inviter_device = device then raise exception 'this device belongs to the inviter'; end if;
    -- device_hash is UNIQUE: a second account from the same install fails here.
    update public.profiles set device_hash = device
     where id = auth.uid() and (device_hash is null or device_hash = device);
    if not found then raise exception 'this account is linked to another device'; end if;
    insert into public.referrals (invitee, inviter) values (auth.uid(), inviter_id);   -- once, ever
    perform public.try_pay_referral(auth.uid());   -- already focused an hour? pay now
    return 'pending';
end $$;

-- The app registers its device id once after signing in (also for inviters).
create function public.register_device(device text) returns void
language plpgsql security definer set search_path = public as $$
begin
    if auth.uid() is null or coalesce(trim(device), '') = '' then return; end if;
    update public.profiles set device_hash = device where id = auth.uid() and device_hash is null
       and not exists (select 1 from public.profiles where device_hash = device);
end $$;

create function public.pay_referral_after_session() returns trigger
language plpgsql security definer set search_path = public as $$
begin
    perform public.try_pay_referral(new.user_id);
    return new;
end $$;

create trigger referral_reward
    after insert on public.focus_sessions
    for each row execute function public.pay_referral_after_session();

-- ---------------------------------------------------------------------------
-- Function privileges: signed-in users only; internal helpers not callable.
-- ---------------------------------------------------------------------------
revoke execute on function public.is_member(uuid), public.create_group(text), public.join_group(text),
    public.group_board(uuid), public.member_tasks(uuid, uuid), public.redeem_referral(text, text),
    public.register_device(text), public.try_pay_referral(uuid), public.handle_new_user(),
    public.check_focus_session(), public.pay_referral_after_session() from public, anon;
grant execute on function public.is_member(uuid), public.create_group(text), public.join_group(text),
    public.group_board(uuid), public.member_tasks(uuid, uuid), public.redeem_referral(text, text),
    public.register_device(text) to authenticated;
