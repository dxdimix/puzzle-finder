// ピース数・縦横を変えて、見本自身から切り出したピースが正しい場所に戻るかの動作確認（精度の測定ではない）
const fs=require('fs');require('../docs/core.js');const S=fs.readFileSync('t/ref_full.rgba'),W=1500,H=1000;
(async()=>{for(const [n,a] of [[108,1.41],[300,1.46],[500,.72],[1000,.667],[2000,1.4]]){const {HI}=Core.setup(n,a);const q=a>1?[[0,0],[W-1,0],[W-1,H-1],[0,H-1]]:[[0,H-1],[0,0],[W-1,0],[W-1,H-1]];const ref=Core.warp(S,W,H,q,...HI);
const e=await Core.engine(fs.readFileSync(__dirname+'/../docs/engine.wasm'));e.init(ref);let ok=0;const T=8;
for(let i=0;i<T;i++){const w=90,h=86,x=30+Math.random()*(HI[0]-60),y=30+Math.random()*(HI[1]-60),t=Math.random()*6.28,k=.44,px=new Uint8ClampedArray(w*h*4);let area=0;
for(let v=0;v<h;v++)for(let u=0;u<w;u++){const U=(u-w/2)*k,V=(v-h/2)*k,X=Math.round(x+U*Math.cos(t)-V*Math.sin(t)),Y=Math.round(y+U*Math.sin(t)+V*Math.cos(t)),o=(v*w+u)*4;if(X<0||Y<0||X>=HI[0]||Y>=HI[1])continue;for(let c=0;c<3;c++)px[o+c]=ref[(Y*HI[0]+X)*4+c]*.85+Math.random()*25;px[o+3]=255;area++;}
const p=Core.prepare(px,w,h,area,[]),r=Core.finish(e,p,Core.runCoarse(e,p,Core.poses('full',p)));ok+=Math.hypot(r[0].x-x,r[0].y-y)<8;}console.log(n,HI,Core.LO,ok+'/'+T);}})();
