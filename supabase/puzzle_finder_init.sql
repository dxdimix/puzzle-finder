-- ピースの場所さがし: 招待コードを知っている人だけが使える共有パズル
create table public.puzzle_boards (
  id bigint generated always as identity primary key,
  code_hash text not null unique,           -- 招待コードそのものは保存しない
  owner_hash text not null,
  name text not null check (length(name) between 1 and 40),
  pieces int not null check (pieces between 48 and 3000),
  w numeric not null check (w between 5 and 200),
  h numeric not null check (h between 5 and 200),
  rev bigint not null default 0,
  created_at timestamptz not null default now(),
  updated_at timestamptz not null default now()
);
create table public.puzzle_images (
  board_id bigint primary key references public.puzzle_boards on delete cascade,
  jpeg_base64 text not null check (length(jpeg_base64) <= 6000000)
);
create table public.puzzle_pieces (
  board_id bigint not null references public.puzzle_boards on delete cascade,
  id text not null check (length(id) between 1 and 60),
  no int not null,
  data jsonb,
  pick int not null default 0 check (pick between 0 and 2),
  placed boolean not null default false,
  deleted boolean not null default false,
  rev bigint not null,
  updated_at timestamptz not null default now(),
  primary key (board_id, id)
);
create index puzzle_pieces_rev on public.puzzle_pieces (board_id, rev);

alter table public.puzzle_boards enable row level security;
alter table public.puzzle_images enable row level security;
alter table public.puzzle_pieces enable row level security;
revoke all on public.puzzle_boards, public.puzzle_images, public.puzzle_pieces from anon, authenticated;
comment on table public.puzzle_boards is 'puzzle-finder: 直接アクセス不可。puzzle_* 関数だけが窓口';

create function public.puzzle_create(p_code text, p_owner text, p_name text, p_pieces int, p_w numeric, p_h numeric, p_image text)
returns void language plpgsql security definer set search_path = '' as $$
declare v bigint;
begin
  if p_code is null or p_code !~ '^[A-Za-z0-9_-]{22,64}$' or p_owner is null or p_owner !~ '^[A-Za-z0-9_-]{22,64}$' then raise exception 'bad_code'; end if;
  if p_image is null or left(p_image, 4) <> '/9j/' then raise exception 'bad_image'; end if;
  perform pg_advisory_xact_lock(727001);
  if (select count(*) from public.puzzle_boards where created_at > now() - interval '1 day') >= 100 then raise exception 'too_many'; end if;
  insert into public.puzzle_boards (code_hash, owner_hash, name, pieces, w, h)
  values (encode(sha256(convert_to(p_code,'UTF8')),'hex'), encode(sha256(convert_to(p_owner,'UTF8')),'hex'), p_name, p_pieces, p_w, p_h) returning id into v;
  insert into public.puzzle_images values (v, p_image);
end $$;

create function public.puzzle_open(p_code text) returns jsonb language sql stable security definer set search_path = '' as $$
  select jsonb_build_object('name', b.name, 'count', b.pieces, 'w', b.w, 'h', b.h, 'image', i.jpeg_base64)
  from public.puzzle_boards b join public.puzzle_images i on i.board_id = b.id
  where b.code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex')
$$;

-- 変更を送り(p_items)、前回(p_since)以降の変更を受け取る
create function public.puzzle_sync(p_code text, p_since bigint, p_items jsonb default '[]')
returns jsonb language plpgsql security definer set search_path = '' as $$
declare b bigint; r bigint; x jsonb; n int; out jsonb; more boolean;
begin
  select id, rev into b, r from public.puzzle_boards where code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex');
  if b is null then return null; end if;
  if jsonb_typeof(p_items) <> 'array' or jsonb_array_length(p_items) > 40 then raise exception 'bad_items'; end if;
  if jsonb_array_length(p_items) > 0 then
    update public.puzzle_boards set rev = rev + 1, updated_at = now() where id = b returning rev into r; -- 行ロックで順番を保証
    for x in select * from jsonb_array_elements(p_items) loop
      if exists (select 1 from public.puzzle_pieces where board_id = b and id = x->>'id') then
        update public.puzzle_pieces set pick = coalesce((x->>'pick')::int, pick), placed = coalesce((x->>'placed')::boolean, placed),
          deleted = deleted or coalesce((x->>'deleted')::boolean, false),
          data = case when deleted or coalesce((x->>'deleted')::boolean, false) then null else data end, rev = r, updated_at = now()
        where board_id = b and id = x->>'id';
      elsif not coalesce((x->>'deleted')::boolean, false) then
        if jsonb_typeof(x->'data') is distinct from 'object' or length((x->'data')::text) > 200000 then raise exception 'bad_piece'; end if;
        if (select count(*) from public.puzzle_pieces where board_id = b and not deleted) >= 4000 then raise exception 'full'; end if;
        n := (x->>'no')::int;
        if n is null or n < 1 or exists (select 1 from public.puzzle_pieces where board_id = b and no = n and not deleted) then
          select coalesce(max(no), 0) + 1 into n from public.puzzle_pieces where board_id = b; end if; -- 別の人と番号が重なったら次の番号
        insert into public.puzzle_pieces (board_id, id, no, data, pick, placed, rev)
        values (b, x->>'id', n, x->'data', coalesce((x->>'pick')::int, 0), coalesce((x->>'placed')::boolean, false), r);
      end if;
    end loop;
  end if;
  -- 一度に返す量を抑えるため、変更番号の区切りで最大100件程度ずつ返す
  with c as (select * from public.puzzle_pieces where board_id = b and rev > p_since order by rev, id limit 100),
       lim as (select max(rev) m, count(*) k from c)
  select coalesce(jsonb_agg(jsonb_build_object('id', p.id, 'no', p.no, 'data', p.data, 'pick', p.pick, 'placed', p.placed, 'deleted', p.deleted) order by p.rev, p.id), '[]'),
         coalesce(max(lim.k), 0) = 100, case when coalesce(max(lim.k), 0) = 100 then max(lim.m) else r end
  into out, more, r
  from public.puzzle_pieces p, lim where p.board_id = b and p.rev > p_since and p.rev <= lim.m;
  return jsonb_build_object('rev', r, 'items', out, 'more', more);
end $$;

create function public.puzzle_delete(p_code text, p_owner text) returns boolean language plpgsql security definer set search_path = '' as $$
begin
  delete from public.puzzle_boards where code_hash = encode(sha256(convert_to(p_code,'UTF8')),'hex') and owner_hash = encode(sha256(convert_to(p_owner,'UTF8')),'hex');
  return found;
end $$;

revoke all on function public.puzzle_create(text,text,text,int,numeric,numeric,text), public.puzzle_open(text), public.puzzle_sync(text,bigint,jsonb), public.puzzle_delete(text,text) from public, authenticated;
grant execute on function public.puzzle_create(text,text,text,int,numeric,numeric,text), public.puzzle_open(text), public.puzzle_sync(text,bigint,jsonb), public.puzzle_delete(text,text) to anon;

