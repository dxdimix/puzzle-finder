// 照合の共通処理。ブラウザのワーカーと Node のテストの両方から使う。
(function (g) {
  // ピース1個が細かい見本で約38.7画素四方になるよう、見本の大きさをピース数と縦横比から決める
  let HI = [1500, 1000], LO = [510, 340], FFT = [512, 512]; const PIECE = 1500, SIDE = Math.sqrt(PIECE);
  function setup(count, aspect) { const w = SIDE * Math.sqrt(count * aspect), h = w / aspect, p2 = v => { let n = 256; while (n < v + 24) n *= 2; return n; };
    HI = [Math.round(w), Math.round(h)]; LO = [Math.round(w * .34), Math.round(h * .34)]; FFT = [Math.max(256, p2(LO[0]) - (p2(LO[0]) === 1024 && LO[0] <= 510 ? 512 : 0)), p2(LO[1])]; return { HI, LO }; }
  const SCALES = [0.9, 1, 1.11], STEP = 6, ER = 0.035;

  // 面積平均の縮小（アルファ付き）。src: RGBA
  function shrink(src, w, h, W, H) {
    if (W >= w || H >= h) return bilinear(src, w, h, W, H);
    const out = new Uint8ClampedArray(W * H * 4), sx = w / W, sy = h / H;
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const x0 = x * sx, x1 = x0 + sx, y0 = y * sy, y1 = y0 + sy; let r = 0, G = 0, b = 0, a = 0, t = 0;
      for (let j = y0 | 0; j < y1 && j < h; j++) { const wy = Math.min(j + 1, y1) - Math.max(j, y0);
        for (let i = x0 | 0; i < x1 && i < w; i++) { const k = (j * w + i) * 4, v = wy * (Math.min(i + 1, x1) - Math.max(i, x0)), A = v * src[k + 3];
          r += src[k] * A; G += src[k + 1] * A; b += src[k + 2] * A; a += A; t += v; } }
      const o = (y * W + x) * 4; if (a > 0) { out[o] = r / a; out[o + 1] = G / a; out[o + 2] = b / a; } out[o + 3] = a / t;
    }
    return out;
  }
  function bilinear(src, w, h, W, H) {
    const out = new Uint8ClampedArray(W * H * 4);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const X = Math.max(0, Math.min(w - 1.001, (x + .5) * w / W - .5)), Y = Math.max(0, Math.min(h - 1.001, (y + .5) * h / H - .5));
      const i = X | 0, j = Y | 0, fx = X - i, fy = Y - j; let a = 0, c = [0, 0, 0];
      for (const [dx, dy, v] of [[0, 0, (1 - fx) * (1 - fy)], [1, 0, fx * (1 - fy)], [0, 1, (1 - fx) * fy], [1, 1, fx * fy]]) {
        const k = ((j + dy) * w + i + dx) * 4, A = v * src[k + 3]; a += A; for (let q = 0; q < 3; q++) c[q] += src[k + q] * A; }
      const o = (y * W + x) * 4; if (a > 0) for (let q = 0; q < 3; q++) out[o + q] = c[q] / a; out[o + 3] = a;
    }
    return out;
  }
  // ガウスぼかしに近い3回の平均ぼかし
  function blur(a, w, h, sigma) {
    const r = Math.max(1, Math.round((Math.sqrt(4 * sigma * sigma + 1) - 1) / 2)), n = 2 * r + 1; let s = a, t = new Float32Array(w * h);
    for (let p = 0; p < 3; p++) for (let dir = 0; dir < 2; dir++) {
      const L = dir ? h : w, M = dir ? w : h, d = dir ? w : 1, e = dir ? 1 : w;
      for (let m = 0; m < M; m++) { let v = 0; const o = m * e; for (let i = 0; i < r && i < L; i++) v += s[o + i * d];
        for (let i = 0; i < L; i++) { if (i + r < L) v += s[o + (i + r) * d]; if (i - r - 1 >= 0) v -= s[o + (i - r - 1) * d]; t[o + i * d] = v / n; } }
      const q = s === a ? new Float32Array(w * h) : s; s = t; t = q;
    }
    return s;
  }
  // 明るさのムラや反射に強い表現へ変換: (局所的な明るさの差, 赤-緑, 黄-青)
  function feature(px, w, h, sigma) {
    const n = w * h, l = new Float32Array(n), m = new Float32Array(n), out = new Uint8ClampedArray(n * 4);
    for (let i = 0, k = 0; i < n; i++, k += 4) { m[i] = px[k + 3] > 127 ? 1 : 0; l[i] = (px[k] + 2 * px[k + 1] + px[k + 2]) / 4 * m[i]; }
    const bl = blur(l, w, h, sigma), bm = blur(m, w, h, sigma);
    for (let i = 0, k = 0; i < n; i++, k += 4) { const r = px[k], gg = px[k + 1], b = px[k + 2];
      out[k] = ((r + 2 * gg + b) / 4 - bl[i] / Math.max(bm[i], 1e-3)) * .8 + 128; out[k + 1] = (r - gg) * 1.2 + 128; out[k + 2] = ((r + gg) / 2 - b) * 1.2 + 128; out[k + 3] = px[k + 3]; }
    return out;
  }
  async function engine(bytes) {
    const { instance } = await WebAssembly.instantiate(bytes, {}); const x = instance.exports; x._initialize();
    const put = (p, a) => new Uint8Array(x.memory.buffer).set(a, p), fp = x.alloc(400);
    const f32 = () => new Float32Array(x.memory.buffer, fp, 100);
    return {
      init(ref) { const f = feature(ref, HI[0], HI[1], 15), s = shrink(f, HI[0], HI[1], LO[0], LO[1]); const a = x.alloc(f.length), b = x.alloc(s.length);
        put(a, f); put(b, s); x.init(a, HI[0], HI[1], b, LO[0], LO[1], FFT[0], FFT[1]); x.release(a); x.release(b); },
      segment(px, w, h) { const a = x.alloc(w * h * 4), b = x.alloc(w * h * 4); put(a, px); const n = x.segment(a, w, h, b); const L = new Int32Array(x.memory.buffer, b, w * h).slice(); x.release(a); x.release(b); return { n, L }; },
      setPiece(p) { put(x.piece_buf(p.w, p.h), p.px); },
      window(b) { x.window_(...(b || [-1e9, 1e9, -1e9, 1e9])); },
      coarse(sc, deg, k = 3) { const n = x.coarse(sc, deg, k, fp), v = f32(), r = []; for (let i = 0; i < n; i++) r.push([v[i * 3], v[i * 3 + 1], v[i * 3 + 2]]); return r; },
      refine(c, st, fine) { const v = f32(); v.set(c); x.refine(fp, st, fine); return Array.from(f32().slice(0, 7)); },
    };
  }
  // 切り抜いたピース(RGBA, A=形)を照合用の2つの大きさに整える。area: 形の画素数
  function prepare(px, w, h, area, flats) {
    const base = Math.sqrt(PIECE / area), long = Math.max(w, h) * base * 1.13;
    const make = L => { const k = L / Math.max(w, h), W = Math.max(8, Math.round(w * k)), H = Math.max(8, Math.round(h * k)); return { px: shrink(ft, w, h, W, H), w: W, h: H, k }; };
    const ft = feature(px, w, h, 15 / base);
    return { base, flats: flats || [], lo: make(long * LO[0] / HI[0]), hi: make(long) };
  }
  // まっすぐな辺（パズルの外周）を探す。輪郭が1本の直線に、ピースの幅の7割以上続けて接していれば直線とみなす
  function flats(L, sw, sh, s) {
    const pts = [], u = Math.sqrt(s.n), cx = (s.x0 + s.x1) / 2, cy = (s.y0 + s.y1) / 2;
    for (let y = s.y0; y <= s.y1; y++) for (let x = s.x0; x <= s.x1; x++) { const i = y * sw + x; if (L[i] === s.id && (L[i - 1] !== s.id || L[i + 1] !== s.id || L[i - sw] !== s.id || L[i + sw] !== s.id)) pts.push([x - cx, y - cy]); }
    const all = [];
    for (let a = 0; a < 360; a += 1) { const c = Math.cos(a * Math.PI / 180), n = Math.sin(a * Math.PI / 180); let h = -1e9; for (const p of pts) h = Math.max(h, p[0] * c + p[1] * n);
      const t = []; for (const p of pts) if (p[0] * c + p[1] * n > h - Math.max(1.6, u * .03)) t.push(p[1] * c - p[0] * n); t.sort((p, q) => p - q);
      let best = 0, st = t[0]; for (let i = 1; i <= t.length; i++) if (i === t.length || t[i] - t[i - 1] > Math.max(2.5, u * .05)) { best = Math.max(best, t[i - 1] - st); st = t[i]; } all.push({ a, h: h / u, len: best / u }); }
    const r = []; for (const f of all.filter(f => f.len > .7).sort((p, q) => q.len - p.len)) if (!r.some(g => Math.abs(((f.a - g.a + 540) % 360) - 180) < 45)) r.push(f);
    // 同じくらい長く接する角度が続くときは中央をとる
    for (const f of r) { const g = all.filter(q => q.len > f.len - .06 && Math.abs(((q.a - f.a + 540) % 360) - 180) < 8); f.a += g.reduce((m, q) => m + ((q.a - f.a + 540) % 360) - 180, 0) / g.length; }
    return r.slice(0, 2);
  }
  // mode: 'edge'=外周だけ / 'full'=全体 / 'fine'=全体を角度と大きさをずらして追加
  function poses(mode, p) {
    const r = [];
    if (mode === 'edge') { const q = LO[0] / HI[0], T = 18, f = p.flats[0]; // f.h: 中心から直線の辺までの距離（ピースの幅=1）
      for (const [side, dir] of [[180, 0], [270, 1], [0, 2], [90, 3]]) for (const s of [.88, .94, 1, 1.06, 1.13]) for (const d of [-4, 0, 4]) {
        const D = f.h * SIDE * s, w = [-1e9, 1e9, -1e9, 1e9]; const at = [D, D, HI[0] - D, HI[1] - D][dir], o = dir % 2 * 2; w[o] = (at - T) * q; w[o + 1] = (at + T) * q; r.push([s, side - f.a + d, w, 6]); }
    } else { const S = mode === 'fine' ? [.84, .95, 1.055, 1.18] : SCALES; for (const s of S) for (let a = 0; a < 360; a += STEP) r.push([s, a + (mode === 'fine' ? STEP / 2 : 0)]); }
    return r;
  }
  function runCoarse(e, p, list) { e.setPiece(p.lo); const q = LO[0] / HI[0], out = [];
    for (const [s, a, w, k] of list) { e.window(w); for (const c of e.coarse(p.base * s / p.lo.k * q, a, k)) out.push([c[0], p.base * s / p.hi.k, a, 1, 0, c[1] / q, c[2] / q]); } return out; }
  const near = (a, b, d) => Math.hypot(a[5] - b[5], a[6] - b[6]) < d;
  function nms(c, d, ang) { const r = []; for (const x of c) if (!r.some(y => near(x, y, d) && (!ang || Math.abs(((x[2] - y[2] + 540) % 360) - 180) < 20))) r.push(x); return r; }
  // 粗い候補をまとめて微調整し、上位3件を返す
  function finish(e, p, cands) {
    e.setPiece(p.hi); const by = (a, b) => b[0] - a[0];
    let c = nms(cands.sort(by), 8, true).slice(0, 80).map(v => e.refine(v, 2, 0)).sort(by);
    c = nms(c, 14, false).slice(0, 5).map(v => e.refine(v, 1, 1)).sort(by); c = nms(c, 14, false).slice(0, 3);
    return c.map(v => ({ score: v[0], scale: v[1] * p.hi.k, deg: ((v[2] % 360) + 360) % 360, as: v[3], sh: v[4], x: v[5], y: v[6] })); // scale: 元の画素→見本画素
  }
  const apart = (r, d) => r.filter((x, i) => !r.slice(0, i).some(y => Math.hypot(x.x - y.x, x.y - y.y) < d));
  // 外周だけの結果 a と全体の結果 b を合わせる。直線の辺があるので外周の候補を優先する
  function join(a, b, bonus) { return apart([...a.map(v => ({ v, k: v.score + bonus })), ...b.map(v => ({ v, k: v.score }))].sort((p, q) => q.k - p.k).map(o => o.v), 14).slice(0, 3); }
  // 写真の四隅 q(左上,右上,右下,左下) で囲んだ部分を W×H の長方形に引き伸ばす
  function warp(src, w, h, q, W, H) {
    const [a, b, c, d] = q, dx1 = b[0] - c[0], dx2 = d[0] - c[0], dx3 = a[0] - b[0] + c[0] - d[0], dy1 = b[1] - c[1], dy2 = d[1] - c[1], dy3 = a[1] - b[1] + c[1] - d[1], D = dx1 * dy2 - dx2 * dy1;
    const g = (dx3 * dy2 - dx2 * dy3) / D, k = (dx1 * dy3 - dx3 * dy1) / D, A = b[0] - a[0] + g * b[0], B = d[0] - a[0] + k * d[0], E = b[1] - a[1] + g * b[1], F = d[1] - a[1] + k * d[1], out = new Uint8ClampedArray(W * H * 4);
    for (let y = 0; y < H; y++) { const v = (y + .5) / H; for (let x = 0; x < W; x++) { const u = (x + .5) / W, z = g * u + k * v + 1, X = Math.max(0, Math.min(w - 1.01, (A * u + B * v + a[0]) / z)), Y = Math.max(0, Math.min(h - 1.01, (E * u + F * v + a[1]) / z)), i = X | 0, j = Y | 0, fx = X - i, fy = Y - j, p = (j * w + i) * 4, r = p + w * 4, o = (y * W + x) * 4;
      for (let t = 0; t < 3; t++) out[o + t] = (src[p + t] * (1 - fx) + src[p + 4 + t] * fx) * (1 - fy) + (src[r + t] * (1 - fx) + src[r + 4 + t] * fx) * fy; out[o + 3] = 255; } }
    return out;
  }
  function level(r) { const m = r[0].score - (r[1] ? r[1].score : 0); return m >= .1 && r[0].score >= .5 ? 2 : m >= .06 && r[0].score >= .45 ? 1 : 0; }
  // 写真の画素とラベルから、ピースごとの切り抜きを作る
  function cut(photo, W, H, seg, sw, sh) {
    const k = W / sw, st = []; for (let i = 1; i <= seg.n; i++) st.push({ id: i, x0: 1e9, y0: 1e9, x1: -1, y1: -1, n: 0 });
    for (let y = 0; y < sh; y++) for (let x = 0; x < sw; x++) { const l = seg.L[y * sw + x]; if (!l) continue; const s = st[l - 1]; s.n++; s.x0 = Math.min(s.x0, x); s.x1 = Math.max(s.x1, x); s.y0 = Math.min(s.y0, y); s.y1 = Math.max(s.y1, y); }
    const res = [], big = Math.max(0, ...st.map(s => s.n)), full = [];
    for (const s of st) { if (s.n < big * .3 && st.length > 1) continue; // ごみ・端で切れたかけら
      const edge = s.x0 < 2 || s.y0 < 2 || s.x1 > sw - 3 || s.y1 > sh - 3; if (edge) { full.push(s); continue; }
      const fl = flats(seg.L, sw, sh, s);
      const x0 = Math.floor(s.x0 * k), y0 = Math.floor(s.y0 * k), w = Math.min(W - x0, Math.ceil((s.x1 + 1) * k) - x0), h = Math.min(H - y0, Math.ceil((s.y1 + 1) * k) - y0), px = new Uint8ClampedArray(w * h * 4); let area = 0;
      // 輪郭の影や厚みを除くため、形をひとまわり内側に削る（ピースの幅の約2.5%）
      const er = Math.max(1, Math.round(Math.sqrt(s.n) * ER)), inn = new Set(); for (let y = s.y0; y <= s.y1; y++) for (let x = s.x0; x <= s.x1; x++) { let ok = 1; for (let j = -er; j <= er && ok; j++) for (let i = -er; i <= er; i++) if (i * i + j * j <= er * er + 1 && seg.L[(y + j) * sw + x + i] !== s.id) { ok = 0; break; } if (ok) inn.add(y * sw + x); }
      const at = (i, j) => i >= 0 && j >= 0 && i < sw && j < sh && inn.has(j * sw + i) ? 1 : 0;
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const X = (x0 + x + .5) / k - .5, Y = (y0 + y + .5) / k - .5, i = Math.floor(X), j = Math.floor(Y), fx = X - i, fy = Y - j;
        const v = (at(i, j) * (1 - fx) + at(i + 1, j) * fx) * (1 - fy) + (at(i, j + 1) * (1 - fx) + at(i + 1, j + 1) * fx) * fy, a = v > .55, o = (y * w + x) * 4, q = ((y0 + y) * W + x0 + x) * 4;
        px[o] = photo[q]; px[o + 1] = photo[q + 1]; px[o + 2] = photo[q + 2]; px[o + 3] = a ? 255 : 0; area += a; }
      area = Math.max(area, s.n * k * k); // 大きさの推定には削る前の面積を使う
      const f = Math.min(1, 520 / Math.max(w, h)), W2 = Math.round(w * f), H2 = Math.round(h * f); // 照合に必要な細かさまで縮小
      res.push(f < 1 ? { px: shrink(px, w, h, W2, H2), w: W2, h: H2, x0, y0, W: w, H: h, area: area * f * f, flats: fl } : { px, w, h, x0, y0, W: w, H: h, area, flats: fl }); }
    return { pieces: res.sort((a, b) => (a.y0 + a.H / 2 - b.y0 - b.H / 2 > a.H * .6 ? 1 : b.y0 + b.H / 2 - a.y0 - a.H / 2 > a.H * .6 ? -1 : a.x0 - b.x0)), cutOff: full.length };
  }
  g.Core = { setup, get HI() { return HI; }, get LO() { return LO; }, warp, join, engine, prepare, poses, runCoarse, finish, level, cut, shrink };
})(typeof self !== 'undefined' ? self : globalThis);
