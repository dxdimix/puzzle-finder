// 別写真から切り出した疑似ピースで正答率を測る
const fs=require('fs');require('../docs/core.js');const T='t/',R=process.argv[2],a=+process.argv[3],b=+process.argv[4];const M=JSON.parse(fs.readFileSync(T+'cases.json'));
(async()=>{const e=await Core.engine(fs.readFileSync(__dirname+'/../docs/engine.wasm'));e.init(fs.readFileSync(T+R+'.rgba'));
for(let i=a;i<b&&i<M.length;i++){const m=M[i],p=Core.prepare(fs.readFileSync(`${T}c${i}.rgba`),m.w,m.h,m.area),r=Core.finish(e,p,Core.runCoarse(e,p,Core.poses('full')));console.log(i,Math.hypot(r[0].x-m.x,r[0].y-m.y)<10?'OK':'NG','lv'+Core.level(r),r[0].score.toFixed(2),(r[0].score-(r[1]?r[1].score:0)).toFixed(2));}})();
