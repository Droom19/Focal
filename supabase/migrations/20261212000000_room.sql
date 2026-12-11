begin;

alter table public.presence add column if not exists ends_at timestamptz;

drop function if exists public.group_board(uuid);
create function public.group_board(g uuid)
returns table (user_id uuid, username text, avatar_url text, state text,
               today_seconds int, week_seconds int, daily_goal int,
               goal_percent int, tasks_done_today int, rank int, competes boolean,
               ends_at timestamptz, is_owner boolean, joined_at timestamptz)
language plpgsql security definer stable set search_path = public as $$
declare
    day_start  timestamptz := date_trunc('day',  now() at time zone 'utc') at time zone 'utc';
    week_start timestamptz := date_trunc('week', now() at time zone 'utc') at time zone 'utc';
begin
    if not public.is_member(g) then raise exception 'not a member of this group'; end if;
    return query
    with m as (
        select gm.user_id, gm.share_stats, gm.share_status, gm.competes, gm.role, gm.joined_at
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
           v.competes,
           case when v.share_status and pr.updated_at >= now() - interval '3 minutes'
                     and pr.state in ('focusing', 'break') then pr.ends_at end,
           v.role = 'owner',
           v.joined_at
      from visible v
      join public.profiles p on p.id = v.user_id
      left join public.presence pr on pr.user_id = v.user_id
     order by v.shown_week desc nulls last, p.username;
end $$;

create function public.group_tasks(g uuid, day date)
returns table (user_id uuid, id text, title text, done boolean)
language plpgsql security definer stable set search_path = public as $$
begin
    if not public.is_member(g) then raise exception 'not a member of this group'; end if;
    return query
    select t.user_id, t.id, t.title, t.done
      from public.shared_tasks t
      join public.group_members gm on gm.user_id = t.user_id
     where gm.group_id = g and gm.share_tasks and t.due = $2
     order by t.user_id, t.done, t.title;
end $$;

revoke execute on function public.group_board(uuid), public.group_tasks(uuid, date) from public, anon;
grant execute on function public.group_board(uuid), public.group_tasks(uuid, date) to authenticated;

commit;
