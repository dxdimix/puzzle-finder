-- パズルどこ？: 名前＋4桁の番号のアカウントと、パズルの履歴
create table public.puzzle_users (
  id bigint generated always as identity primary key,
  name text not null check (length(name) between 1 and 12),
  name_key text not null unique,            -- 全角半角・大文字小文字の違いをそろえた名前
  pin_hash text not null,
  fails int not null default 0,
  locked_until timestamptz,
  created_at timestamptz not null default now()
);
create table public.puzzle_sessions (
  token_hash text primary key,
  user_id bigint not null references public.puzzle_users on delete cascade,
  used_at timestamptz not null default now()
);
create index puzzle_sessions_user on public.puzzle_sessions (user_id);
create table public.puzzle_members (
  user_id bigint not null references public.puzzle_users on delete cascade,
  board_id bigint not null references public.puzzle_boards on delete cascade,
  code text not null,                       -- 別の端末でも開けるように招待コードを持つ
  joined_at timestamptz not null default now(),
  primary key (user_id, board_id)
);
create index puzzle_members_board on public.puzzle_members (board_id);
alter table public.puzzle_boards add column owner_user bigint references public.puzzle_users on delete set null, add column finished_at timestamptz;
create index puzzle_boards_owner on public.puzzle_boards (owner_user);
alter table public.puzzle_users enable row level security;
alter table public.puzzle_sessions enable row level security;
alter table public.puzzle_members enable row level security;
revoke all on public.puzzle_users, public.puzzle_sessions, public.puzzle_members from anon, authenticated;

-- 内部用（外からは呼べない）
create function public.puzzle_me(p_token text) returns bigint language sql stable security definer set search_path = '' as $$
  select user_id from public.puzzle_sessions where token_hash = encode(sha256(convert_to(coalesce(p_token,''),'UTF8')),'hex')
$$;
create function public.puzzle_session(p_user bigint) returns text language plpgsql security definer set search_path = '' as $$
declare t text := encode(extensions.gen_random_bytes(24),'hex');
begin
  insert into public.puzzle_sessions (token_hash, user_id) values (encode(sha256(convert_to(t,'UTF8')),'hex'), p_user);
  delete from public.puzzle_sessions where user_id = p_user and token_hash not in (select token_hash from public.puzzle_sessions where user_id = p_user order by used_at desc limit 20);
  return t;
end $$;

create function public.puzzle_signup(p_name text, p_pin text) returns jsonb language plpgsql security definer set search_path = '' as $$
declare n text := btrim(normalize(coalesce(p_name,''), NFKC)); u bigint;
begin
  if length(n) not between 1 and 12 or n ~ '[[:cntrl:]]' then return '{"error":"bad_name"}'; end if;
  if coalesce(p_pin,'') !~ '^[0-9]{4}$' then return '{"error":"bad_pin"}'; end if;
  perform pg_advisory_xact_lock(727002);
  if exists (select 1 from public.puzzle_users where name_key = lower(n)) then return '{"error":"taken"}'; end if;
  if (select count(*) from public.puzzle_users where created_at > now() - interval '1 day') >= 200 then return '{"error":"too_many"}'; end if;
  insert into public.puzzle_users (name, name_key, pin_hash) values (n, lower(n), extensions.crypt(p_pin, extensions.gen_salt('bf', 8))) returning id into u;
  return jsonb_build_object('token', public.puzzle_session(u), 'name', n);
end $$;

-- 失敗回数を残すため、例外ではなく結果として返す
create function public.puzzle_login(p_name text, p_pin text) returns jsonb language plpgsql security definer set search_path = '' as $$
declare u public.puzzle_users;
begin
  select * into u from public.puzzle_users where name_key = lower(btrim(normalize(coalesce(p_name,''), NFKC))) for update;
  if u.id is null then return '{"error":"no_user"}'; end if;
  if u.locked_until > now() then return jsonb_build_object('error','locked','minutes', ceil(extract(epoch from u.locked_until - now())/60)); end if;
  if u.pin_hash <> extensions.crypt(coalesce(p_pin,''), u.pin_hash) then
    update public.puzzle_users set fails = fails + 1, locked_until = case when (fails + 1) % 5 = 0 then now() + case when fails + 1 >= 20 then interval '24 hours' when fails + 1 >= 10 then interval '1 hour' else interval '10 minutes' end end where id = u.id;
    return '{"error":"wrong"}';
  end if;
  update public.puzzle_users set fails = 0, locked_until = null where id = u.id;
  return jsonb_build_object('token', public.puzzle_session(u.id), 'name', u.name);
end $$;

create function public.puzzle_logout(p_token text) returns void language sql security definer set search_path = '' as $$
  delete from public.puzzle_sessions where token_hash = encode(sha256(convert_to(coalesce(p_token,''),'UTF8')),'hex')
$$;

-- 自分のパズル一覧（進行中と過去）。ログインが切れていれば null
create function public.puzzle_mine(p_token text) returns jsonb language plpgsql security definer set search_path = '' as $$
declare u bigint := public.puzzle_me(p_token);
begin
  if u is null then return null; end if;
  update public.puzzle_sessions set used_at = now() where token_hash = encode(sha256(convert_to(p_token,'UTF8')),'hex');
  return coalesce((select jsonb_agg(jsonb_build_object('code', m.code, 'name', b.name, 'count', b.pieces, 'w', b.w, 'h', b.h, 'mine', b.owner_user is not distinct from u,
      'people', (select count(*) from public.puzzle_members x where x.board_id = b.id),
      'placed', (select count(*) from public.puzzle_pieces p where p.board_id = b.id and p.placed and not p.deleted),
      'created', b.created_at, 'updated', b.updated_at, 'finished', b.finished_at) order by b.updated_at desc)
    from public.puzzle_members m join public.puzzle_boards b on b.id = m.board_id where m.user_id = u), '[]');
end $$;

create function public.puzzle_join(p_token text, p_code text, p_owner text default null) returns boolean language plpgsql security definer set search_path = '' as $$
declare u bigint := public.puzzle_me(p_token); b bigint;
begin
  if u is null then raise exception 'login'; end if;
  select id into b from public.puzzle_boards where code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex');
  if b is null then return false; end if;
  if (select count(*) from public.puzzle_members where user_id = u) >= 300 then raise exception 'full'; end if;
  insert into public.puzzle_members (user_id, board_id, code) values (u, b, p_code) on conflict do nothing;
  if p_owner is not null then update public.puzzle_boards set owner_user = u where id = b and owner_user is null and owner_hash = encode(sha256(convert_to(p_owner,'UTF8')),'hex'); end if;
  return true;
end $$;

-- 一覧から外す。p_all=true は作った人だけが使え、全員の記録を消す
create function public.puzzle_remove(p_token text, p_code text, p_all boolean) returns boolean language plpgsql security definer set search_path = '' as $$
declare u bigint := public.puzzle_me(p_token); b bigint;
begin
  if u is null then raise exception 'login'; end if;
  select id into b from public.puzzle_boards where code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex');
  if p_all then delete from public.puzzle_boards where id = b and owner_user = u;
  else delete from public.puzzle_members where user_id = u and board_id = b; end if;
  return found;
end $$;

create function public.puzzle_finish(p_token text, p_code text, p_done boolean) returns boolean language plpgsql security definer set search_path = '' as $$
declare u bigint := public.puzzle_me(p_token);
begin
  if u is null then raise exception 'login'; end if;
  update public.puzzle_boards b set finished_at = case when p_done then coalesce(finished_at, now()) end, updated_at = now()
  where code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex') and exists (select 1 from public.puzzle_members m where m.board_id = b.id and m.user_id = u);
  return found;
end $$;

revoke all on function public.puzzle_me(text), public.puzzle_session(bigint) from public, anon, authenticated;
revoke all on function public.puzzle_signup(text,text), public.puzzle_login(text,text), public.puzzle_logout(text), public.puzzle_mine(text), public.puzzle_join(text,text,text), public.puzzle_remove(text,text,boolean), public.puzzle_finish(text,text,boolean) from public, authenticated;
grant execute on function public.puzzle_signup(text,text), public.puzzle_login(text,text), public.puzzle_logout(text), public.puzzle_mine(text), public.puzzle_join(text,text,text), public.puzzle_remove(text,text,boolean), public.puzzle_finish(text,text,boolean) to anon;
