// ピースの切り抜き。写真のふち＝下敷きの色とみなし、色の混合分布で背景とピースを分ける。
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define API __attribute__((visibility("default")))
#define K 5
typedef struct{float w,m[3],iv[6],ld;}Gs;
static float lpdf(const Gs*g,int k,const float*x){float b=-1e9;for(int i=0;i<k;i++){if(g[i].w<=0)continue;float a=x[0]-g[i].m[0],c=x[1]-g[i].m[1],d=x[2]-g[i].m[2];const float*v=g[i].iv;
  float q=v[0]*a*a+v[3]*c*c+v[5]*d*d+2*(v[1]*a*c+v[2]*a*d+v[4]*c*d);float l=logf(g[i].w)+g[i].ld-.5f*q;if(l>b)b=l;}return b;}
static int fit(Gs*g,const float*x,const unsigned char*sel,int n,int want,float minw){ // k-means→共分散
  static float c[K][3];int cnt=0;for(int i=0;i<n;i++)cnt+=sel[i]==want;if(cnt<200)return 0;
  int step=cnt/8000+1,k=0;
  // 初期中心: 最も遠い点を順に（外れ値を避け平均から開始）
  double m[3]={0};for(int i=0;i<n;i++)if(sel[i]==want)for(int t=0;t<3;t++)m[t]+=x[i*3+t];for(int t=0;t<3;t++)c[0][t]=m[t]/cnt;
  for(k=1;k<K;k++){float bd=-1;int bi=0;int z=0;for(int i=0;i<n;i++)if(sel[i]==want&&(z++%step)==0){float d=1e9;for(int j=0;j<k;j++){float e=0;for(int t=0;t<3;t++){float q=x[i*3+t]-c[j][t];e+=q*q;}if(e<d)d=e;}if(d>bd){bd=d;bi=i;}}
    for(int t=0;t<3;t++)c[k][t]=x[bi*3+t];}
  double s[K][10];for(int it=0;it<10;it++){memset(s,0,sizeof s);int z=0;for(int i=0;i<n;i++)if(sel[i]==want&&(z++%step)==0){const float*p=x+i*3;int b=0;float bd=1e9;for(int j=0;j<K;j++){float e=0;for(int t=0;t<3;t++){float q=p[t]-c[j][t];e+=q*q;}if(e<bd){bd=e;b=j;}}
      double*q=s[b];q[0]++;q[1]+=p[0];q[2]+=p[1];q[3]+=p[2];q[4]+=p[0]*p[0];q[5]+=p[0]*p[1];q[6]+=p[0]*p[2];q[7]+=p[1]*p[1];q[8]+=p[1]*p[2];q[9]+=p[2]*p[2];}
    for(int j=0;j<K;j++)if(s[j][0]>0)for(int t=0;t<3;t++)c[j][t]=s[j][1+t]/s[j][0];}
  double tot=0;for(int j=0;j<K;j++)tot+=s[j][0];
  for(int j=0;j<K;j++){double N=s[j][0];g[j].w=N/tot;if(N<12||g[j].w<minw){g[j].w=0;continue;}double a=s[j][1]/N,b=s[j][2]/N,d=s[j][3]/N;g[j].m[0]=a;g[j].m[1]=b;g[j].m[2]=d;double e=12;
    double A=s[j][4]/N-a*a+e*3,B=s[j][5]/N-a*b,C=s[j][6]/N-a*d,D=s[j][7]/N-b*b+e*.5,E=s[j][8]/N-b*d,F=s[j][9]/N-d*d+e*.5;
    double c0=D*F-E*E,c1=C*E-B*F,c2=B*E-C*D,det=A*c0+B*c1+C*c2;g[j].iv[0]=c0/det;g[j].iv[1]=c1/det;g[j].iv[2]=c2/det;g[j].iv[3]=(A*F-C*C)/det;g[j].iv[4]=(B*C-A*E)/det;g[j].iv[5]=(A*D-B*B)/det;g[j].ld=-.5*log(det);}
  return 1;}
static void box(const float*in,float*out,int w,int h,int ch,int r){ // 平均ぼかし
  float*t=malloc(sizeof(float)*w*h*ch);for(int y=0;y<h;y++)for(int c=0;c<ch;c++){double s=0;int n=0;for(int x=-r;x<w;x++){if(x+r<w){s+=in[(y*w+x+r)*ch+c];n++;}if(x-r-1>=0){s-=in[(y*w+x-r-1)*ch+c];n--;}if(x>=0)t[(y*w+x)*ch+c]=s/n;}}
  for(int x=0;x<w;x++)for(int c=0;c<ch;c++){double s=0;int n=0;for(int y=-r;y<h;y++){if(y+r<h){s+=t[((y+r)*w+x)*ch+c];n++;}if(y-r-1>=0){s-=t[((y-r-1)*w+x)*ch+c];n--;}if(y>=0)out[(y*w+x)*ch+c]=s/n;}}free(t);}
static void morph(unsigned char*m,int w,int h,int r,int er){float*a=malloc(4*w*h),*b=malloc(4*w*h);for(int i=0;i<w*h;i++)a[i]=m[i]>0;
  // 円形: 距離で判定（小半径なので直接）
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){int v=er;for(int j=-r;j<=r&&v==er;j++)for(int i=-r;i<=r;i++){if(i*i+j*j>r*r+r)continue;int X=x+i,Y=y+j;int q=(X<0||Y<0||X>=w||Y>=h)?0:a[Y*w+X]>0;if(q!=er){v=!er;break;}}b[y*w+x]=v;}
  for(int i=0;i<w*h;i++)m[i]=b[i]>0;free(a);free(b);}
static int label(const unsigned char*m,int*L,int w,int h,int*st){ // 4近傍ラベリング
  memset(L,0,4*w*h);int n=0;for(int i=0;i<w*h;i++)if(m[i]&&!L[i]){n++;int s=0;st[s++]=i;L[i]=n;while(s){int p=st[--s],x=p%w,y=p/w;int q[4]={x?p-1:-1,x<w-1?p+1:-1,y?p-w:-1,y<h-1?p+w:-1};for(int k=0;k<4;k++)if(q[k]>=0&&m[q[k]]&&!L[q[k]]){L[q[k]]=n;st[s++]=q[k];}}}return n;}
static void gauss(float*a,int w,int h,int ch,float sg){int r=(int)((sqrtf(4*sg*sg+1)-1)/2+.5f);if(r<1)r=1;for(int i=0;i<3;i++)box(a,a,w,h,ch,r);}
// 背景とみなした画素だけの加重平均で、場所ごとの下敷きの色を推定する（背景がない所は広い範囲から補う）
static void local(const float*v,const float*bg,float*out,int w,int h,int ch,float sg){int n=w*h;float*a=malloc(4*n*ch),*b=malloc(4*n),*d=calloc(n,4);memset(out,0,4*n*ch);float wt=1;
  for(int k=0;k<3;k++,sg*=3,wt*=1e-3f){for(int i=0;i<n;i++){b[i]=bg[i];for(int c=0;c<ch;c++)a[i*ch+c]=v[i*ch+c]*bg[i];}gauss(a,w,h,ch,sg);gauss(b,w,h,1,sg);
    for(int i=0;i<n;i++){float g=b[i]<1e-5f?0:1;d[i]+=wt*b[i]*g;for(int c=0;c<ch;c++)out[i*ch+c]+=wt*a[i*ch+c]*g;}}
  for(int i=0;i<n;i++)for(int c=0;c<ch;c++)out[i*ch+c]/=d[i]+1e-12f;free(a);free(b);free(d);}
static void fill(unsigned char*m,int w,int h,int*L,int*st){int n=w*h;for(int i=0;i<n;i++)m[i]=!m[i];int k=label(m,L,w,h,st);unsigned char*e=calloc(k+1,1);int*ar=calloc(k+1,4);
  for(int i=0;i<n;i++)if(L[i]){ar[L[i]]++;int X=i%w,y=i/w;if(!X||!y||X==w-1||y==h-1)e[L[i]]=1;}
  for(int i=0;i<n;i++)m[i]=!(L[i]&&(e[L[i]]||ar[L[i]]>n/12));free(e);free(ar);}
// 下敷きの色は「その場所の色 × 明るさ(影)」で説明できる。説明できない画素をピースとする
static void refine_bg(const unsigned char*rgba,unsigned char*fg,int w,int h){
  int n=w*h,S=(w>h?w:h);float u640=S/640.f;float*x=malloc(12*n),*b=malloc(12*n),*bg=malloc(4*n),*d=malloc(4*n),*d2=malloc(4*n),*v=malloc(4*n),*Q=malloc(4*n),*T=malloc(4*n);int*L=malloc(4*n),*st=malloc(4*n);
  for(int i=0;i<n;i++)for(int c=0;c<3;c++)x[i*3+c]=rgba[i*4+c];box(x,x,w,h,3,(int)(2*u640+.5f));
  for(int it=0;it<3;it++){
    for(int i=0;i<n;i++)bg[i]=fg[i];box(bg,bg,w,h,1,(int)(18*u640));int cnt=0;for(int i=0;i<n;i++){bg[i]=bg[i]<1e-4f;cnt+=bg[i]>0;}if(cnt<n/50)break;
    local(x,bg,b,w,h,3,22*u640);
    for(int i=0;i<n;i++){float*p=x+i*3,*q=b+i*3;float t=(p[0]*q[0]+p[1]*q[1]+p[2]*q[2])/(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+1e-3f);t=t<.2f?.2f:t>1?1:t;float e=0;for(int c=0;c<3;c++){float r=p[c]-t*q[c];e+=r*r;}d2[i]=e;d[i]=sqrtf(e);}
    local(d2,bg,v,w,h,1,22*u640);
    for(int i=0;i<n;i++){float u=(d[i]-14-1.6f*sqrtf(v[i]))/6;v[i]=u>5?5:u<-5?-5:u;Q[i]=tanhf(v[i]/2);}
    for(int k=0;k<5;k++){box(Q,T,w,h,1,(int)(3*u640+.5f));for(int i=0;i<n;i++)Q[i]=tanhf((v[i]+5*T[i])/2);}
    for(int i=0;i<n;i++)fg[i]=Q[i]>0;
    fill(fg,w,h,L,st);int k=label(fg,L,w,h,st);int*ar=calloc(k+1,4);for(int i=0;i<n;i++)if(L[i])ar[L[i]]++;for(int i=0;i<n;i++)if(L[i]&&ar[L[i]]<n/1500)fg[i]=0;free(ar);
    morph(fg,w,h,3,1);morph(fg,w,h,3,0);}
  free(x);free(b);free(bg);free(d);free(d2);free(v);free(Q);free(T);free(L);free(st);}
// rgba(w×h) → lab: 0=背景, 1..n=ピース番号。戻り値 n
API int segment(const unsigned char*rgba,int w,int h,int*lab){
  int n=w*h;float*x=malloc(12*n),*sx=malloc(12*n),*U=malloc(4*n),*Q=malloc(4*n),*T=malloc(4*n);unsigned char*sel=calloc(n,1);
  for(int i=0;i<n;i++){float r=rgba[i*4],g=rgba[i*4+1],b=rgba[i*4+2];x[i*3]=(r+2*g+b)*.25f*.6f;x[i*3+1]=(r-g)*.8f;x[i*3+2]=((r+g)*.5f-b)*.8f;}
  int r=(w>h?w:h)/300;if(r<1)r=1;box(x,sx,w,h,3,r);
  int bw=(w<h?w:h)/16;for(int y=0;y<h;y++)for(int X=0;X<w;X++)sel[y*w+X]=(X<bw||y<bw||X>=w-bw||y>=h-bw)?1:0;
  Gs B[K],F[K];if(!fit(B,sx,sel,n,1,.04f))return 0;
  // 影や光の当たり方の違いを許すため、最初は背景分布から大きく外れた色だけをピースとする
  for(int i=0;i<n;i++)sel[i]=lpdf(B,K,sx+i*3)<-20?2:1;
  for(int it=0;it<5;it++){
    if(!fit(F,sx,sel,n,2,.03f)||!fit(B,sx,sel,n,1,.01f))break;
    for(int i=0;i<n;i++){float u=lpdf(F,K,sx+i*3)-lpdf(B,K,sx+i*3);U[i]=u>6?6:u<-6?-6:u;Q[i]=tanhf(U[i]/2);}
    for(int k=0;k<4;k++){box(Q,T,w,h,1,r+1);for(int i=0;i<n;i++)Q[i]=tanhf((U[i]+5*T[i])/2);}
    for(int i=0;i<n;i++)sel[i]=Q[i]>0?2:1;}
  unsigned char*m=malloc(n);int*st=malloc(4*n),*L=malloc(4*n);
  for(int i=0;i<n;i++)m[i]=sel[i]!=1;refine_bg(rgba,m,w,h);int o=r,k;int*ar;
  unsigned char*full=malloc(n);memcpy(full,m,n);
  // 輪郭からの距離で芯を取り出し、接触したピースを分ける（くびれより細いつながりだけ切れる）
  float*dt=T;for(int i=0;i<n;i++)dt[i]=full[i]?1e6f:0;
  for(int y=0;y<h;y++)for(int X=0;X<w;X++){float*p=dt+y*w+X;if(!*p)continue;if(!X||!y){*p=1;continue;}float v=*p;if(p[-1]+1<v)v=p[-1]+1;if(p[-w]+1<v)v=p[-w]+1;if(p[-w-1]+1.414f<v)v=p[-w-1]+1.414f;if(X<w-1&&p[-w+1]+1.414f<v)v=p[-w+1]+1.414f;*p=v;}
  for(int y=h-1;y>=0;y--)for(int X=w-1;X>=0;X--){float*p=dt+y*w+X;if(!*p)continue;if(X==w-1||y==h-1){*p=1;continue;}float v=*p;if(p[1]+1<v)v=p[1]+1;if(p[w]+1<v)v=p[w]+1;if(p[w+1]+1.414f<v)v=p[w+1]+1.414f;if(X&&p[w-1]+1.414f<v)v=p[w-1]+1.414f;*p=v;}
  k=label(full,L,w,h,st);ar=calloc(k+1,4);for(int i=0;i<n;i++)if(L[i])ar[L[i]]++;
  float ref=1e9;for(int i=1;i<=k;i++)if(ar[i]>n/1500&&ar[i]<ref)ref=ar[i];     // 最小のかたまりをピース1個とみなす
  float rt=ref<1e8?sqrtf(ref):30,t0=.065f*rt;if(t0<o+1)t0=o+1;
  float*th=malloc(4*(k+1));int*L2=malloc(4*n);for(int i=0;i<=k;i++)th[i]=t0;
  // ピース1個より明らかに大きいかたまりは、2つ以上に割れるまで芯を細くしていく
  for(float t=t0;t<.15f*rt;t+=.01f*rt+.3f){for(int i=0;i<n;i++)m[i]=L[i]&&ar[L[i]]>1.45f*ref&&th[L[i]]==t0&&dt[i]>t;
    int q=label(m,L2,w,h,st);if(!q)break;int*sz=calloc(q+1,4),*pa=calloc(q+1,4),*ct=calloc(k+1,4);for(int i=0;i<n;i++)if(L2[i]){sz[L2[i]]++;pa[L2[i]]=L[i];}
    for(int i=1;i<=q;i++)if(sz[i]>.1f*ref)ct[pa[i]]++;for(int i=1;i<=k;i++)if(ct[i]>1&&t>t0)th[i]=t;free(sz);free(pa);free(ct);}
  for(int i=0;i<n;i++)m[i]=L[i]&&dt[i]>th[L[i]];
  free(ar);free(th);free(L2);
  k=label(m,L,w,h,st);ar=calloc(k+1,4);int*id=calloc(k+1,4);for(int i=0;i<n;i++)if(L[i])ar[L[i]]++;int c=0;for(int i=1;i<=k;i++)if(ar[i]>.1f*ref)id[i]=++c;
  int hd=0,tl=0;for(int i=0;i<n;i++){lab[i]=id[L[i]]*(L[i]>0);if(lab[i])st[tl++]=i;}
  while(hd<tl){int p=st[hd++],X=p%w,y=p/w;int q[4]={X?p-1:-1,X<w-1?p+1:-1,y?p-w:-1,y<h-1?p+w:-1};for(int t=0;t<4;t++)if(q[t]>=0&&full[q[t]]&&!lab[q[t]]){lab[q[t]]=lab[p];st[tl++]=q[t];}}
  free(x);free(sx);free(U);free(Q);free(T);free(sel);free(m);free(st);free(L);free(full);free(ar);free(id);return c;}
