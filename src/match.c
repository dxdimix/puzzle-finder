// ピース照合エンジン。見本画像とピース画像の正規化相互相関(ZNCC)を、
// 粗い段階はFFTで全位置・全角度、細かい段階は候補の周辺だけ直接計算する。
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define API __attribute__((visibility("default")))
typedef struct{float r,i;}C;
static int FW,FH,RW,RH,HW,HH,PW,PH; static float cr;       // cr: 粗い見本 / 細かい見本 の縮尺
static float *hi; static C *S1,*S2,*Sb,*A,*B,*D,*E_,*G,*tw; static unsigned char*piece;
static float *q;
API void* alloc(int n){return malloc(n);}
API void release(void*p){free(p);}
static void mktw(void){int n=2048;tw=malloc(sizeof(C)*n);for(int i=0;i<n/2;i++){double a=-2*M_PI*i/n;tw[i].r=cos(a);tw[i].i=sin(a);}}
// 縦に並んだ v 列をまとめて長さ n のFFT（Stockham）。x[n][v]
static void fftv(C*x,C*y,int n,int v,int inv){
  C*a=x,*b=y;int l=n/2,m=1;
  while(l>=1){
    for(int j=0;j<l;j++){C w=tw[j*(2048/(2*l))];if(inv)w.i=-w.i;
      for(int k=0;k<m;k++){
        C*p=a+(size_t)(k+j*m)*v,*q_=a+(size_t)(k+j*m+l*m)*v,*o=b+(size_t)(k+2*j*m)*v,*o2=b+(size_t)(k+2*j*m+m)*v;
        for(int t=0;t<v;t++){float dr=p[t].r-q_[t].r,di=p[t].i-q_[t].i;o[t].r=p[t].r+q_[t].r;o[t].i=p[t].i+q_[t].i;
          o2[t].r=dr*w.r-di*w.i;o2[t].i=dr*w.i+di*w.r;}}}
    C*s=a;a=b;b=s;l/=2;m*=2;}
  if(a!=x)memcpy(x,a,sizeof(C)*(size_t)n*v);}
static void transp(const C*a,C*b,int h,int w){for(int y0=0;y0<h;y0+=16)for(int x0=0;x0<w;x0+=16)for(int y=y0;y<y0+16;y++)for(int x=x0;x<x0+16;x++)b[(size_t)x*h+y]=a[(size_t)y*w+x];}
static C*tmp1,*tmp2;
#define BL 16
static void cols(C*x,int h,int w,int inv){for(int c=0;c<w;c+=BL){for(int y=0;y<h;y++)memcpy(tmp1+y*BL,x+(size_t)y*w+c,sizeof(C)*BL);fftv(tmp1,tmp2,h,BL,inv);for(int y=0;y<h;y++)memcpy(x+(size_t)y*w+c,tmp1+y*BL,sizeof(C)*BL);}}
// 空間(FH×FW)→周波数(転置 FW×FH)。rows: 中身のある行数
static void fwd(C*x,C*out,int rows){cols(x,FH,FW,0);transp(x,out,FH,FW);cols(out,FW,FH,0);}
static void bwd(C*f,C*out){cols(f,FW,FH,1);transp(f,out,FW,FH);cols(out,FH,FW,1);}
// 見本を登録。rgba: 細かい見本(W×H)、small: 粗い見本
API void init(unsigned char*rgba,int W,int H,unsigned char*small,int w,int h,int fw,int fh){
  if(!tw)mktw();HW=W;HH=H;RW=w;RH=h;FW=fw;FH=fh;cr=(float)w/W;
  hi=malloc(sizeof(float)*4*W*H);for(int i=0;i<W*H;i++)for(int c=0;c<4;c++)hi[i*4+c]=c<3?rgba[i*4+c]:1;
  size_t n=(size_t)FW*FH;C**all[]={&S1,&S2,&A,&B,&D,&E_,&G};for(int i=0;i<7;i++)*all[i]=calloc(n,sizeof(C));
  int mx=FW>FH?FW:FH;tmp1=malloc(sizeof(C)*BL*mx);tmp2=malloc(sizeof(C)*BL*mx);q=malloc(sizeof(float)*n);
  double mu[3]={0};for(int i=0;i<w*h;i++)for(int c=0;c<3;c++)mu[c]+=small[i*4+c];for(int c=0;c<3;c++)mu[c]/=w*h;
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){unsigned char*p=small+(y*w+x)*4;float r=(p[0]-mu[0])/64,g=(p[1]-mu[1])/64,b=(p[2]-mu[2])/64;
    size_t k=(size_t)y*FW+x;A[k]=(C){r,g};B[k]=(C){b,r*r+g*g+b*b};}
  fwd(A,S1,FH);fwd(B,S2,FH);}
API unsigned char* piece_buf(int w,int h){PW=w;PH=h;free(piece);return piece=malloc(w*h*4);} // RGBA、A=マスク
static float bil(const unsigned char*p,float x,float y,float*o){ // ピースの双一次補間。戻り値=マスク
  int x0=(int)floorf(x),y0=(int)floorf(y);if(x0<0||y0<0||x0>=PW-1||y0>=PH-1)return 0;float fx=x-x0,fy=y-y0;
  const unsigned char*a=p+(y0*PW+x0)*4,*b=a+PW*4;float w0=(1-fx)*(1-fy),w1=fx*(1-fy),w2=(1-fx)*fy,w3=fx*fy;
  for(int c=0;c<3;c++)o[c]=a[c]*w0+a[4+c]*w1+b[c]*w2+b[4+c]*w3;return (a[3]*w0+a[7]*w1+b[3]*w2+b[7]*w3)/255;}
static float win[4]={-1e9f,1e9f,-1e9f,1e9f}; // 中心位置を探す範囲（粗い見本の x0,x1,y0,y1）
API void window_(float a,float b,float c,float d){win[0]=a;win[1]=b;win[2]=c;win[3]=d;}
// 粗探索: 1つの角度・縮尺について全位置を調べ、上位 k 個を out(score,x,y) に返す。sc=ピース画素→粗い見本画素
API int coarse(float sc,float deg,int k,float*out){
  float th=deg*M_PI/180,c=cosf(th)/sc,s=sinf(th)/sc;int R=(int)ceilf(hypotf(PW,PH)*sc/2)+1,S=2*R+1;if(S>=FH)return 0;
  size_t n=(size_t)FW*FH;memset(A,0,n*sizeof(C));memset(B,0,n*sizeof(C));
  double sm=0,mu[3]={0};static float t[512*512*4];if(S>512)return 0;
  for(int y=0;y<S;y++)for(int x=0;x<S;x++){float dx=x-R,dy=y-R,o[3];float*T=t+(y*S+x)*4;
    float m=bil(piece,PW*.5f-.5f+c*dx+s*dy,PH*.5f-.5f-s*dx+c*dy,o);m=m>.8f;T[3]=m;if(m){for(int i=0;i<3;i++){T[i]=o[i]/64;mu[i]+=T[i];}sm++;}}
  if(sm<60)return 0;for(int i=0;i<3;i++)mu[i]/=sm;double tv=0;
  for(int y=0;y<S;y++)for(int x=0;x<S;x++){float*T=t+(y*S+x)*4;if(!T[3])continue;for(int i=0;i<3;i++){T[i]-=mu[i];tv+=T[i]*T[i];}
    size_t z=(size_t)y*FW+x;A[z]=(C){1,T[0]};B[z]=(C){T[1],T[2]};}
  fwd(A,D,S);fwd(B,E_,S);
  // 実数2本を詰めた変換をほどきながら積をとる
  for(int u=0;u<FW;u++){int u2=(FW-u)&(FW-1);for(int v=0;v<FH;v++){int v2=(FH-v)&(FH-1);size_t z=(size_t)u*FH+v,z2=(size_t)u2*FH+v2;
    C a=D[z],a2=D[z2],b=E_[z],b2=E_[z2];
    C m={(a.r+a2.r)/2,(a.i-a2.i)/2},r={(a.i+a2.i)/2,-(a.r-a2.r)/2},g={(b.r+b2.r)/2,(b.i-b2.i)/2},l={(b.i+b2.i)/2,-(b.r-b2.r)/2};
    C p=S1[z],p2=S1[z2],w=S2[z],w2=S2[z2];
    C fr={(p.r+p2.r)/2,(p.i-p2.i)/2},fg={(p.i+p2.i)/2,-(p.r-p2.r)/2},fb={(w.r+w2.r)/2,(w.i-w2.i)/2};
    #define CJ(x,y) (C){x.r*y.r+x.i*y.i,x.i*y.r-x.r*y.i}
    C o1=CJ(fr,r),o2=CJ(fg,g),o3=CJ(fb,l);G[z]=(C){o1.r+o2.r+o3.r,o1.i+o2.i+o3.i};A[z]=CJ(p,m);B[z]=CJ(w,m);}}
  bwd(G,D);bwd(A,G);bwd(B,A); // D=分子, G=(ΣR,ΣG), A=(ΣB,Σ二乗)
  float nn=n,inv=1/(nn);
  int X=RW-S+R,Y=RH-S+R; // 外へ R/2 はみ出す位置まで許す
  int mg=R*9/10;int w=RW+2*mg-S+1,h=RH+2*mg-S+1;if(w<1||h<1)return 0;(void)X;(void)Y;
  for(int y=0;y<h;y++){int yy=(y-mg)&(FH-1);for(int x=0;x<w;x++){size_t z=(size_t)yy*FW+((x-mg)&(FW-1));
    float a=G[z].r*inv,b=G[z].i*inv,d=A[z].r*inv,e=A[z].i*inv,va=e-(a*a+b*b+d*d)/sm;q[y*w+x]=va>1e-3*sm?D[z].r*inv/sqrtf(va*tv):0;}}
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){int X_=x-mg+R,Y_=y-mg+R;if(X_<win[0]||X_>win[1]||Y_<win[2]||Y_>win[3])q[y*w+x]=-1;}
  int f=0;for(;f<k;f++){int bi=0;float bv=-1;for(int i=0;i<w*h;i++)if(q[i]>bv){bv=q[i];bi=i;}
    if(bv<=-1)break;int x=bi%w,y=bi/w;out[f*3]=bv;out[f*3+1]=x-mg+R;out[f*3+2]=y-mg+R;
    for(int j=y-4;j<=y+4;j++)for(int i=x-4;i<=x+4;i++)if(i>=0&&j>=0&&i<w&&j<h)q[j*w+i]=-1;}
  return f;}
// 1姿勢の一致度（細かい見本）。p=(縮尺,角度,縦横比,ゆがみ,x,y)。はみ出した画素の割合ぶん減点
static float eval(const float*P,float st){
  float sc=P[0],th=P[1]*M_PI/180,c=cosf(th),s=sinf(th),as=P[2],sh=P[3],cx=P[4],cy=P[5];
  double n=0,out=0,a[3]={0},b[3]={0},ab=0,aa=0,bb=0;
  float hx=PW*sc*.5f,hy=PH*sc*.5f;
  for(float v=-hy;v<hy;v+=st)for(float u=-hx;u<hx;u+=st){float o[3];if(bil(piece,PW*.5f-.5f+u/sc,PH*.5f-.5f+v/sc,o)<.8f)continue;
    float U=u*as+v*sh,V=v/as+u*sh,x=cx+c*U-s*V,y=cy+s*U+c*V;int x0=(int)floorf(x),y0=(int)floorf(y);if(x0<0||y0<0||x0>=HW-1||y0>=HH-1){out++;continue;}
    float fx=x-x0,fy=y-y0;float*p=hi+(y0*HW+x0)*4,*p2=p+HW*4;n++;
    for(int i=0;i<3;i++){float r=(p[i]*(1-fx)+p[4+i]*fx)*(1-fy)+(p2[i]*(1-fx)+p2[4+i]*fx)*fy;a[i]+=r;b[i]+=o[i];aa+=r*r;bb+=o[i]*o[i];ab+=r*o[i];}}
  if(n<50||out>n*.3)return -1;double va=aa,vb=bb,co=ab;for(int i=0;i<3;i++){va-=a[i]*a[i]/n;vb-=b[i]*b[i]/n;co-=a[i]*b[i]/n;}
  return co/sqrt(va*vb+1e-6)*(1-.35*out/(n+out));}
// 候補 p=(score,縮尺,角度,縦横比,ゆがみ,x,y) を山登りで微調整。座標は細かい見本
API float refine(float*p,float st,int fine){
  float d[6]={fine?.01f:.03f,fine?1.f:3.f,fine?.015f:.04f,fine?.015f:.04f,fine?.7f:2.f,fine?.7f:2.f};float b=eval(p+1,st);
  for(int it=0;it<3;it++){for(int rep=0;rep<6;rep++){int ch=0;for(int k=5;k>=0;k--)for(int g=-1;g<=1;g+=2){float t[6];memcpy(t,p+1,24);
      if(k==0)t[0]*=1+g*d[0];else t[k]+=g*d[k];if(t[2]<.85f||t[2]>1.18f||fabsf(t[3])>.15f)continue;
      float e=eval(t,st);if(e>b){b=e;ch=1;memcpy(p+1,t,24);}}
      if(!ch)break;}for(int k=0;k<6;k++)d[k]/=2;}
  return p[0]=b;}
