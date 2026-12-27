"""箱の写真から、ゆがみのない見本画像(reference)を作る。
使い方: python3 make_reference.py 箱全体.jpg 出力.png [拡大写真.jpg ...]
四隅はコード内の CORNERS（全体写真の画素）で大まかに指定し、黒い枠線の内側を自動検出して曲がりも補正する。"""
import cv2,numpy as np,sys
CORNERS=np.float32([[30,152],[1966,143],[1988,1418],[45,1463]])*2576/2059
W,H,PAD=3000,2000,60
def rectify(full):
  T=np.float32([[PAD,PAD],[W+PAD,PAD],[W+PAD,H+PAD],[PAD,H+PAD]])
  M=cv2.getPerspectiveTransform(CORNERS,T)
  a=cv2.warpPerspective(full,M,(W+2*PAD,H+2*PAD),flags=cv2.INTER_CUBIC)
  g=cv2.GaussianBlur(cv2.cvtColor(a,cv2.COLOR_BGR2GRAY),(0,0),1.5).astype(float)
  def edge(strip): # strip[外→内, 辺方向]: 黒枠の内側の位置
    n=strip.shape[1];xs=[];ys=[]
    for x in range(20,n-20,20):
      p=np.median(strip[:,x-20:x+20],1)
      d=p[6:]-p[:-6]; dark=np.argmin(p[8:PAD+40])+8
      seg=d[max(dark-3,0):dark+22]; 
      if p[dark]<75: xs.append(x);ys.append(max(dark-3,0)+int(np.argmax(seg))+3)
    xs=np.array(xs);ys=np.array(ys,float);k=abs(ys-PAD)<16;xs,ys=xs[k],ys[k]
    for _ in range(4):
      c=np.polyfit(xs,ys,2);r=abs(np.polyval(c,xs)-ys);k=r<max(2.5*np.median(r),1.5);xs,ys=xs[k],ys[k]
    print('edge',len(xs),'resid',round(float(np.median(r)),2),'pos',[round(float(np.polyval(c,v))) for v in (PAD,n/2,n-PAD)]);return c
  h,w=g.shape;D=PAD+50
  t=edge(g[:D]);b=edge(g[::-1][:D]);l=edge(g[:,:D].T);r=edge(g[:,::-1][:,:D].T)
  X,Y=np.meshgrid(np.arange(W)/(W-1),np.arange(H)/(H-1));px=PAD+X*W;py=PAD+Y*H
  mx=np.polyval(l,py)*(1-X)+(w-1-np.polyval(r,py))*X; my=np.polyval(t,px)*(1-Y)+(h-1-np.polyval(b,px))*Y
  # 補間を1回で済ませるため元写真の座標へ戻す
  q=cv2.perspectiveTransform(np.dstack([mx,my]).astype(np.float32).reshape(-1,1,2),np.linalg.inv(M)).reshape(H,W,2)
  return cv2.remap(full,q[...,0],q[...,1],cv2.INTER_CUBIC,borderMode=cv2.BORDER_REPLICATE)
def add_closeup(ref,img):
  """拡大写真を見本に重ね、より細かい部分を置き換える"""
  s=cv2.SIFT_create(40000);g=lambda i:cv2.cvtColor(i,cv2.COLOR_BGR2GRAY)
  best=None
  for sc in (1,.6,.35):
    i=cv2.resize(img,None,fx=sc,fy=sc,interpolation=cv2.INTER_AREA)
    k,d=s.detectAndCompute(g(i),None);kr,dr=s.detectAndCompute(g(ref),None)
    m=[a for a,b in cv2.FlannBasedMatcher(dict(algorithm=1,trees=5),dict(checks=80)).knnMatch(d,dr,k=2) if a.distance<.75*b.distance]
    if len(m)<30: continue
    P=np.float32([k[a.queryIdx].pt for a in m])/sc;Q=np.float32([kr[a.trainIdx].pt for a in m])
    M,o=cv2.findHomography(P,Q,cv2.USAC_MAGSAC,6)
    if best is None or o.sum()>best[0]: best=(int(o.sum()),M,P[o[:,0]>0],Q[o[:,0]>0])
  if not best or best[0]<60: print('位置合わせ失敗');return ref
  n,M,P,Q=best
  # 箱の反りによる残りのずれを、格子ごとの平均ずれで補正
  p2=cv2.perspectiveTransform(P[:,None],M)[:,0];e=Q-p2;gw,gh=W//50,H//50
  num=np.zeros((gh,gw,2),np.float32);den=np.zeros((gh,gw),np.float32)
  for (x,y),v in zip(p2,e):
    i,j=int(y//50),int(x//50)
    if 0<=i<gh and 0<=j<gw: num[i,j]+=v;den[i,j]+=1
  den2=cv2.GaussianBlur(den,(0,0),2.5);off=cv2.GaussianBlur(num,(0,0),2.5)/(den2[...,None]+1e-3)
  off=cv2.resize(off,(W,H),interpolation=cv2.INTER_LINEAR)
  X,Y=np.meshgrid(np.arange(W,dtype=np.float32),np.arange(H,dtype=np.float32))
  q=cv2.perspectiveTransform(np.dstack([X,Y]).reshape(-1,1,2)-off.reshape(-1,1,2),np.linalg.inv(M)).reshape(H,W,2).astype(np.float32)
  dens=np.sqrt(abs(np.linalg.det(np.linalg.inv(M)[:2,:2])))
  a=cv2.remap(img,q[...,0],q[...,1],cv2.INTER_AREA if dens>2 else cv2.INTER_CUBIC)
  h,w=img.shape[:2];ok=((q[...,0]>8)&(q[...,1]>8)&(q[...,0]<w-8)&(q[...,1]<h-8)).astype(np.uint8);ok[den2.repeat(50,0).repeat(50,1)[:H,:W]<.05]=0
  al=np.clip(cv2.distanceTransform(cv2.copyMakeBorder(ok,1,1,1,1,cv2.BORDER_REPLICATE),cv2.DIST_L2,5)[1:-1,1:-1]/60,0,1)[...,None]
  lo=lambda z:cv2.GaussianBlur(z.astype(np.float32),(0,0),40)
  oo=ok[...,None].astype(np.float32);a=a.astype(np.float32);gain=(lo(ref*oo)+1)/(lo(a*oo)+1) # 明るさをそろえる
  print('重ね合わせ',n,'点, 残差',round(float(np.median(np.linalg.norm(e,axis=1))),1),'解像度比',round(float(dens),2),'範囲',round(float(ok.mean()),2))
  return np.clip(ref*(1-al)+a*gain*al,0,255).astype(np.uint8)
if __name__=='__main__':
  ref=rectify(cv2.imread(sys.argv[1]))
  for f in sys.argv[3:]: ref=add_closeup(ref,cv2.imread(f))
  cv2.imwrite(sys.argv[2],ref)
