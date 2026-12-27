// 実写ピース4個（位置は目視で確認済み）が正しく出るかの確認。node test_real.js
const fs=require('fs');require('../docs/core.js');const T='t/',N=process.argv[2]||'photo',W=+process.argv[3]||2576,H=+process.argv[4]||2242,sw=+process.argv[5]||640,sh=+process.argv[6]||557;
(async()=>{const e=await Core.engine(fs.readFileSync(__dirname+'/../docs/engine.wasm'));e.init(fs.readFileSync(T+'ref2.rgba'));
const seg=e.segment(fs.readFileSync(T+N+'_s.rgba'),sw,sh);const c=Core.cut(fs.readFileSync(T+N+'.rgba'),W,H,seg,sw,sh);console.log(seg.n,c.pieces.length);
for(const q of c.pieces){const t=Date.now(),p=Core.prepare(q.px,q.w,q.h,q.area,q.flats);console.log('flats',q.flats.map(f=>[f.a.toFixed(0),f.h.toFixed(2),f.len.toFixed(2)].join(' ')));for(const mode of q.flats.length?['edge','full']:['full']){const r=Core.finish(e,p,Core.runCoarse(e,p,Core.poses(mode,p)));console.log(q.w,q.h,'lv',Core.level(r),r.map(v=>[v.score.toFixed(2),v.deg|0,v.x|0,v.y|0].join(' ')),(Date.now()-t)/1e3+'s',mode);}}})();
