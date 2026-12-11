-- Weekly history of a group: for each finished week (Monday 00:00 UTC), every
-- competing member's real focus time and their place. The current week is
-- not included (it's on the live board). Only members who share their stats
-- and take part in the ranking are listed, and only for weeks since they joined.
create function public.group_week_history(g uuid, how_many int default 12)
returns table (week_start date, user_id uuid, username text, avatar_url text,
               week_seconds int, place int)
language plpgsql security definer stable set search_path = public as $$
declare
    this_week timestamptz := date_trunc('week', now() at time zone 'utc') at time zone 'utc';
    n int := least(greatest(coalesce(how_many, 12), 1), 52);
begin
    if not public.is_member(g) then raise exception 'not a member of this group'; end if;
    return query
    with m as (
        select gm.user_id, gm.joined_at
          from public.group_members gm
         where gm.group_id = g and gm.share_stats and gm.competes
    ), w as (
        select gs as ws
          from generate_series(this_week - n * interval '7 days', this_week - interval '7 days',
                               interval '7 days') gs
    ), totals as (
        select w.ws, m.user_id,
               coalesce(sum(fs.seconds), 0)::int as secs
          from w
          join m on w.ws + interval '7 days' > m.joined_at          -- weeks since joining
          left join public.focus_sessions fs
                 on fs.user_id = m.user_id
                and fs.ended_at >= w.ws and fs.ended_at < w.ws + interval '7 days'
         group by w.ws, m.user_id
    )
    select (t.ws at time zone 'utc')::date, t.user_id, p.username, p.avatar_url, t.secs,
           (rank() over (partition by t.ws order by t.secs desc))::int
      from totals t
      join public.profiles p on p.id = t.user_id
     where t.secs > 0
     order by t.ws desc, t.secs desc;
end $$;

revoke execute on function public.group_week_history(uuid, int) from public, anon;
grant execute on function public.group_week_history(uuid, int) to authenticated;
