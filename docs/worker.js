// 1スレッド分の計算係。依頼を受けて結果を返すだけ
importScripts('core.js', 'engine.js');
let e;
onmessage = async ({ data: { id, fn, a } }) => {
  try {
    let r;
    if (fn === 'init') { Core.setup(a.count, a.aspect); e = await Core.engine(Uint8Array.from(atob(ENGINE_B64), c => c.charCodeAt(0))); e.init(a.ref); }
    else if (fn === 'segment') r = e.segment(a.px, a.w, a.h);
    else if (fn === 'prepare') r = Core.prepare(a.px, a.w, a.h, a.area, a.flats);
    else if (fn === 'coarse') r = Core.runCoarse(e, a.p, a.list);
    else if (fn === 'warp') r = Core.warp(a.px, a.w, a.h, a.q, a.W, a.H);
    else if (fn === 'finish') r = Core.finish(e, a.p, a.c);
    postMessage({ id, r });
  } catch (x) { postMessage({ id, err: String(x && x.message || x) }); }
};
