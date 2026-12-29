#include <bits/stdc++.h>
using namespace std; typedef float D; static uint64_t S0=88172645463325252ull; inline uint32_t rnd(){S0^=S0<<13;S0^=S0>>7;S0^=S0<<17;return S0>>16;} inline D U(){return (rnd()&0xffffff)/16777216.f;} inline int I(int n){return rnd()%n;}
const int W=36,H=27,X_=40; inline int id(int x,int y){return y*X_+x;} const int NC=X_*30;
struct Pn{int x,y,n;}; struct Bx{D a,b,c,d;}; struct Va{vector<Pn>p;vector<Bx>b;}; struct Part{string s,k;int low;vector<Va>v;int x,y,r,a;};
struct Net{string s;D w,jc;int hv,star;vector<pair<int,int>>pins;};
int NN;vector<Net>N;vector<Part>P;static bool okp[128][128],cf[128][128];
struct PR_{int i,a,j,b;D w;};vector<PR_>pr;vector<vector<int>>cpr;struct RP{int i,j,b;D d;};vector<RP>rp;vector<vector<int>>crp;vector<vector<int>>gr;vector<vector<int>>cgr;
inline void rot(int k,int&x,int&y){while(k--){int t=x;x=-y;y=t;}} inline void rotd(int k,D&x,D&y){while(k--){D t=x;x=-y;y=t;}}
vector<vector<Bx>>bs;vector<Bx>bb;vector<char>isw;vector<vector<Pn>>ps;int iC1=0,iPM=-1,iQ1=-1,iDIV=-1;D ZW=0;
void upd(int i){Part&q=P[i];auto&v=q.v[q.a];bs[i].clear();ps[i].clear();for(auto b:v.b){D x=b.a,y=b.b,u=b.c,w=b.d;rotd(q.r,x,y);rotd(q.r,u,w);bs[i].push_back({q.x+min(x,u),q.y+min(y,w),q.x+max(x,u),q.y+max(y,w)});}for(auto p:v.p){int x=p.x,y=p.y;rot(q.r,x,y);ps[i].push_back({q.x+x,q.y+y,p.n});}Bx m{99,99,-99,-99};for(auto&b:bs[i]){m.a=min(m.a,b.a);m.b=min(m.b,b.b);m.c=max(m.c,b.c);m.d=max(m.d,b.d);}for(auto&p:ps[i]){m.a=min(m.a,(D)p.x);m.b=min(m.b,(D)p.y);m.c=max(m.c,(D)p.x);m.d=max(m.d,(D)p.y);}bb[i]=m;}
inline D ov1(const Bx&p,const Bx&q){D w=min(p.c,q.c)-max(p.a,q.a),h=min(p.d,q.d)-max(p.b,q.b);return(w>.02f&&h>.02f)?min(w,h)+w*h*.5f+.4f:0;}
inline bool miss(int x,int y){return (x<=2&&y==1)||(x==1&&y==2)||(x>=35&&y==1)||(x==36&&y==2)||(x<=2&&y==27)||(x==1&&y==26)||(x>=35&&y==27)||(x==36&&y==26);}
inline bool noroute(int x,int y){return x<1||y<1||x>W||y>H||miss(x,y)||((x==2||x==35)&&(y==2||y==26));}
static vector<char>isR0,akd,isE,isT,okT;Bx tabx(int i){Bx b=bs[i][0];int r=P[i].r;const D g=.88f;if(r==0)b.b=b.d-.45f;else if(r==1)b.c=b.a+.45f;else if(r==2)b.d=b.b+.45f;else b.a=b.c-.45f;b.a-=g;b.b-=g;b.c+=g;b.d+=g;return b;}
D hardpair(int i,int j){D s=0;if(isT[i]&&!okT[j]&&!(P[j].s=="PM"))for(auto&b:bs[j])s+=ov1(tabx(i),b);if(isT[j]&&!okT[i]&&!(P[i].s=="PM"))for(auto&b:bs[i])s+=ov1(tabx(j),b);const auto&A=bs[i],&B=bs[j];for(auto&a:A)for(auto&b:B)s+=ov1(a,b);
 if(i==iQ1&&isE[j]){Bx h=bs[i][1];h.a-=1.1f;h.b-=1.1f;h.c+=1.1f;h.d+=1.1f;s+=ov1(h,bs[j][0]);}else if(j==iQ1&&isE[i]){Bx h=bs[j][1];h.a-=1.1f;h.b-=1.1f;h.c+=1.1f;h.d+=1.1f;s+=ov1(h,bs[i][0]);}
 if(i==iPM||j==iPM){int o=i==iPM?j:i;Bx m{99,99,-99,-99};for(auto&b:bs[iPM]){m.a=min(m.a,b.a);m.b=min(m.b,b.b);m.c=max(m.c,b.c);m.d=max(m.d,b.d);}if(!P[o].low||o==iDIV||(isR0[o]&&P[o].a==1))for(auto&b:bs[o])s+=ov1(b,m);}
 for(auto&p:ps[i])for(auto&q:ps[j]){int dx=p.x-q.x,dy=p.y-q.y;if(dx>1||dx<-1||dy>1||dy<-1)continue;if(!dx&&!dy)s+=3;else if(p.n!=q.n&&cf[p.n][q.n])s+=2;}
 return s;}
static vector<Bx>reg;D own(int i){Part&q=P[i];D s=0;{const Bx&m=bb[i],&g=reg[i];s+=2*(max(0.f,g.a-m.a)+max(0.f,g.b-m.b)+max(0.f,m.c-g.c)+max(0.f,m.d-g.d));}for(auto&p:ps[i]){if(p.x<1||p.y<1||p.x>W||p.y>H)s+=4;else if(miss(p.x,p.y))s+=3;}
 for(auto b:bs[i]){if(b.a<0)s+=3*-b.a;if(b.b<-.1)s+=3*(-.1f-b.b);if(b.c>37)s+=3*(b.c-37);if(b.d>28.1)s+=3*(b.d-28.1f);
  for(D X:{1.f,36.f})for(D Y:{1.f,27.f})s+=ov1(b,{X-1.05f,Y-1.05f,X+1.05f,Y+1.05f});}
 return s;}
inline D cx(int i){D a=99,c=-99;for(auto&b:bs[i]){a=min(a,b.a);c=max(c,b.c);}return(a+c)/2;} inline D cy(int i){D a=99,c=-99;for(auto&b:bs[i]){a=min(a,b.b);c=max(c,b.d);}return(a+c)/2;}
static D STDW=getenv("STD")?atof(getenv("STD")):2.2;static vector<char>zL,zR;static vector<int>cd;static vector<char>isR;D soft(int i){Part&q=P[i];D s=0;const Bx&b=bs[i][0];int n=cd[i];if(isR[i]&&q.a==1)s+=STDW;
 D L=b.a-.2f,Rr=36.8f-b.c,Bt=b.b-.2f,T=27.9f-b.d;L=max(L,0.f);Rr=max(Rr,0.f);Bt=max(Bt,0.f);T=max(T,0.f);
 if(n==100){D e=q.r%2?min(L,Rr):min(Bt,T);s+=3*e+(e>.9f?60+15*e:0);}
 else if(n==1){D m0=q.y+.9f;(void)m0;D e=q.r==0?27.9f-(q.y+.9f):q.r==1?(q.x-.9f)-.1f:q.r==2?(q.y-.9f)-.1f:36.9f-(q.x+.9f);s+=6*max(e,0.f);}
 else if(n==2||n==3||n==4||n==5)s+=.5f*(q.r%2?min(L,Rr):min(Bt,T));
 else if(n==6||n==7||n==8)s+=.25f*min(min(L,Rr),min(Bt,T));
 else if(n==9){D e=q.r==0?Rr:q.r==1?T:q.r==2?L:Bt;s+=.4f*max(0.f,e-1);}
 else if(n==10){D X=9,Y=9;auto&h=bs[i][1];s+=.7f*min(min(max(h.a-.2f,0.f),max(36.8f-h.c,0.f)),min(max(h.b-.2f,0.f),max(27.9f-h.d,0.f)));}
 if(n==11){}
 // 流れ: 電源と昇圧は左、マイコンは右
 if(ZW>0){D x=cx(i);if(zL[i])s+=ZW*max(0.f,x-15);if(zR[i])s+=ZW*max(0.f,24-x);}
 return s;}
inline void pp(int i,int a,int&x,int&y){x=ps[i][a].x;y=ps[i][a].y;}
D touchp(int i,int j){ // 指で触る物は高圧の足から8穴以上
 D s=0;for(int t=0;t<2;t++){int a=t?j:i,b=t?i:j;if(!isw[a])continue;D X=cx(a),Y=cy(a),m=99;for(auto&p:ps[b])if(N[p.n].hv)m=min(m,hypotf(X-p.x,Y-p.y));if(m<8.2f)s+=1.5f*(8.2f-m)+1;}return s;}
D align(int i,int j){Part&a=P[i],&b=P[j];if(a.a||b.a||akd[i]!=akd[j]||!akd[i])return 0;if((a.r^b.r)&1)return 0;const Bx&p=bs[i][0],&q=bs[j][0];bool hz=(p.c-p.a)>(p.d-p.b);if(akd[i]==3)hz=!(a.r&1);
 D al=hz?fabsf((p.a+p.c)-(q.a+q.c)):fabsf((p.b+p.d)-(q.b+q.d)),pe=hz?fabsf(p.b+p.d-q.b-q.d)/2:fabsf(p.a+p.c-q.a-q.c)/2;if(al<.1f&&pe<2.3f&&pe>.5f)return -.9f;return 0;}
D PEN=1;
D place(int i){D s=own(i)*PEN+soft(i);const Bx&A=bb[i];for(int j=0;j<(int)P.size();j++)if(j!=i){if(isw[i]||isw[j])s+=touchp(i,j)*PEN;const Bx&B=bb[j];if(A.a>B.c+2.4f||B.a>A.c+2.4f||A.b>B.d+2.4f||B.b>A.d+2.4f)continue;s+=hardpair(i,j)*PEN+align(i,j);}
 for(int t:cpr[i]){auto&p=pr[t];int x,y,u,v;pp(p.i,p.a,x,y);pp(p.j,p.b,u,v);s+=p.w*max(0,abs(x-u)+abs(y-v)-2);}
 for(int t:crp[i]){auto&p=rp[t];int u,v;pp(p.j,p.b,u,v);D d=hypotf(cx(p.i)-u,cy(p.i)-v);if(d<p.d)s+=.8f*(p.d-d);}
 for(int g:cgr[i]){D X=0,Y=0;auto&G=gr[g];for(int j:G){X+=cx(j);Y+=cy(j);}X/=G.size();Y/=G.size();for(int j:G)s+=.12f*(fabsf(cx(j)-X)+fabsf(cy(j)-Y));}
 return s;}
D hardall(string*bad=0){D s=0;for(int i=0;i<(int)P.size();i++){D h=own(i);for(int j=0;j<i;j++)h+=hardpair(i,j)+touchp(i,j);if(h>.01f&&bad)*bad+=P[i].s+" ";s+=h;}return s;}
// ---------- MST見積もり
D mst(int n){Net&q=N[n];if(q.w==0)return 0;static int X[64],Y[64];static D d[64];static bool in[64];int k=0;for(auto&t:q.pins){auto&p=ps[t.first][t.second];X[k]=p.x;Y[k]=p.y;k++;}if(q.star){auto&p=ps[iC1][1];X[k]=p.x;Y[k]=p.y;k++;}if(k<2)return 0;for(int i=0;i<k;i++)d[i]=1e9,in[i]=0;d[0]=0;D s=0;for(int t=0;t<k;t++){int m=-1;for(int i=0;i<k;i++)if(!in[i]&&(m<0||d[i]<d[m]))m=i;in[m]=1;s+=d[m];for(int i=0;i<k;i++)if(!in[i]){int dx=abs(X[i]-X[m]),dy=abs(Y[i]-Y[m]);D e=dx+dy+(dx&&dy?.8f:0);if(e<d[i])d[i]=e;}}return s*q.w;}
// ---------- 配線
short pinn[NC],trk[NC];int nhv[NC];int NB[8]={1,-1,X_,-X_,X_+1,X_-1,-X_+1,-X_-1};
struct Rt{vector<array<short,2>>e;vector<array<short,2>>j;vector<short>c;D cost=0;};vector<Rt>rt;
inline void hvadd(int c,int n,int s){if(N[n].hv)for(int k=0;k<8;k++)nhv[c+NB[k]]+=s;}
void setpins(int i){for(auto&p:ps[i])if(p.x>=1&&p.y>=1&&p.x<=W&&p.y<=H){int c=id(p.x,p.y);pinn[c]=p.n;hvadd(c,p.n,1);}}
void clrpins(int i){for(auto&p:ps[i])if(p.x>=1&&p.y>=1&&p.x<=W&&p.y<=H){int c=id(p.x,p.y);pinn[c]=-1;hvadd(c,p.n,-1);}}
void rip(int n){for(short c:rt[n].c){trk[c]=-1;hvadd(c,n,-1);}rt[n].c.clear();rt[n].e.clear();rt[n].j.clear();}
void lay(int n,const Rt&r){rt[n]=r;for(short c:r.c){trk[c]=n;hvadd(c,n,1);}}
static bool nor[NC];
inline bool freec(int c,int n){if(nor[c]&&pinn[c]!=n)return false;if(pinn[c]>=0&&pinn[c]!=n)return false;if(trk[c]>=0&&trk[c]!=n)return false;
 if(N[n].hv||nhv[c])for(int k=0;k<8;k++){int q=c+NB[k];int m=pinn[q];if(m>=0&&m!=n&&cf[n][m])return false;m=trk[q];if(m>=0&&m!=n&&cf[n][m])return false;}return true;}
D nearhv(int a,int b){int x=a%X_,y=a/X_,u=b%X_,v=b/X_;int k=max(abs(x-u),abs(y-v));D s=0;for(int i=1;i<k;i++){int c=id(lroundf(x+(u-x)*(D)i/k),lroundf(y+(v-y)*(D)i/k));if(nhv[c])s+=4;}return s;}
static D BEND=getenv("BEND")?atof(getenv("BEND")):.7f;
D route(int n){Net&q=N[n];Rt&r=rt[n];if(q.w==0)return r.cost=0;static int stamp[NC];static D d[NC];static short pv[NC];static char left[NC],intr[NC];static int st=0;
 static vector<short>T;T.clear();for(auto&t:q.pins){auto&p=ps[t.first][t.second];if(p.x<1||p.y<1||p.x>W||p.y>H)continue;int c=id(p.x,p.y);if(!left[c]){left[c]=1;T.push_back(c);}}
 int star=-1;if(q.star){auto&p=ps[iC1][1];star=id(p.x,p.y);if(!left[star]){left[star]=1;T.push_back(star);}}
 int nl=T.size();D cost=0;if(nl<2){for(short c:T)left[c]=0;return r.cost=0;}
 static vector<short>tree;tree.clear();int s0=T[I(nl)];left[s0]=0;intr[s0]=1;tree.push_back(s0);nl--;
 static vector<pair<D,short>>hp;auto cmp=[](const pair<D,short>&a,const pair<D,short>&b){return a.first>b.first;};
 while(nl){ // 一番安いジャンパー
  D bj=1e9;int ja=-1,jb=-1;for(short t:T)if(left[t])for(short c:tree){D dd=hypotf(c%X_-t%X_,c/X_-t/X_);if(q.jc+.45f*dd<bj){bj=q.jc+.45f*dd;ja=c;jb=t;}}
  st++;hp.clear();for(short c:tree){if(c==star)continue;d[c]=0;stamp[c]=st;pv[c]=-1;hp.push_back({0,c});}
  if(tree.size()==1&&tree[0]==star){d[star]=0;stamp[star]=st;pv[star]=-1;hp.push_back({0,(short)star});}
  int hit=-1;D cap=bj/q.w;D hc=0;
  while(!hp.empty()){auto [dd,c]=hp.front();pop_heap(hp.begin(),hp.end(),cmp);hp.pop_back();if(dd>d[c])continue;if(dd>=cap)break;if(left[c]){hit=c;hc=dd;break;}
   int dr=pv[c]>=0?c-pv[c]:0;for(int k=0;k<4;k++){int e=c+NB[k];if(e!=star){if(!freec(e,n))continue;}else if(!left[star])continue;D w=dd+1+(dr&&NB[k]!=dr?BEND:0);if(stamp[e]!=st||w<d[e]-1e-4f){stamp[e]=st;d[e]=w;pv[e]=c;hp.push_back({w,(short)e});push_heap(hp.begin(),hp.end(),cmp);}}}
  if(hit>=0){cost+=hc*q.w;int c=hit;while(1){if(!intr[c]){intr[c]=1;tree.push_back(c);}if(left[c]){left[c]=0;nl--;}int p=pv[c];if(p<0)break;r.e.push_back({(short)p,(short)c});c=p;}}
  else{ // ジャンパー: 高圧をまたがない組をもう一度探す
   D b2=1e9;for(short t:T)if(left[t])for(short c:tree){D dd=hypotf(c%X_-t%X_,c/X_-t/X_);D v=q.jc+.45f*dd;if(v<b2&&(v+=nearhv(c,t))<b2){b2=v;ja=c;jb=t;}}
   cost+=b2;r.j.push_back({(short)ja,(short)jb});left[jb]=0;intr[jb]=1;tree.push_back(jb);nl--;}}
 for(short c:tree){intr[c]=0;if(c!=star&&pinn[c]!=n){trk[c]=n;r.c.push_back(c);hvadd(c,n,1);}}
 for(short c:T)left[c]=0;return r.cost=cost;}
static D XC=getenv("XC")?atof(getenv("XC")):0;static D STD=getenv("STD")?atof(getenv("STD")):2.2;
struct Sg{int a,b,c,d;};inline int ori(int ax,int ay,int bx,int by,int cx_,int cy_){int v=(bx-ax)*(cy_-ay)-(by-ay)*(cx_-ax);return v>0?1:v<0?-1:0;}
inline bool xs(const Sg&p,const Sg&q){if(max(p.a,p.c)<min(q.a,q.c)||max(q.a,q.c)<min(p.a,p.c)||max(p.b,p.d)<min(q.b,q.d)||max(q.b,q.d)<min(p.b,p.d))return false;if((p.a==q.a&&p.b==q.b)||(p.a==q.c&&p.b==q.d)||(p.c==q.a&&p.d==q.b)||(p.c==q.c&&p.d==q.d))return false;return ori(p.a,p.b,p.c,p.d,q.a,q.b)*ori(p.a,p.b,p.c,p.d,q.c,q.d)<=0&&ori(q.a,q.b,q.c,q.d,p.a,p.b)*ori(q.a,q.b,q.c,q.d,p.c,p.d)<=0;}
int ncross(){static vector<Sg>v;v.clear();for(auto&r:rt)for(auto&e:r.j)v.push_back({e[0]%X_,e[0]/X_,e[1]%X_,e[1]/X_});int k=0;for(size_t i=0;i<v.size();i++)for(size_t j=0;j<i;j++)k+=xs(v[i],v[j]);return k;}
int main(int ac,char**av){int seed=atoi(av[1]);double it1=atof(av[2]),sec=atof(av[3]);string ini=ac>4?av[4]:"";D Tst=ac>5?atof(av[5]):7;D pinz=ac>6?atof(av[6]):0;S0^=(uint64_t)seed*0x9E3779B97F4A7C15ull;for(int i=0;i<20;i++)rnd();
 ifstream f(getenv("PROB")?getenv("PROB"):"prob.txt");f>>NN;N.resize(NN);for(auto&n:N)f>>n.s>>n.w>>n.jc>>n.hv>>n.star;int m;f>>m;while(m--){int a,b;f>>a>>b;okp[a][b]=1;}
 for(int a=0;a<NN;a++)for(int b=0;b<NN;b++)cf[a][b]=a!=b&&(N[a].hv||N[b].hv)&&!okp[a][b];
 f>>m;P.resize(m);for(int i=0;i<m;i++){auto&q=P[i];int nv;f>>q.s>>q.k>>q.low>>nv;q.v.resize(nv);for(auto&v:q.v){int a,b;f>>a>>b;v.p.resize(a);v.b.resize(b);for(auto&p:v.p)f>>p.x>>p.y>>p.n;for(auto&p:v.b)f>>p.a>>p.b>>p.c>>p.d;}if(q.s=="C1")iC1=i;if(q.s=="PM")iPM=i;if(q.s=="Q1")iQ1=i;if(q.s=="DIV")iDIV=i;}
 int n=P.size();cpr.resize(n);crp.resize(n);cgr.resize(n);f>>m;pr.resize(m);for(int t=0;t<m;t++){auto&p=pr[t];f>>p.i>>p.a>>p.j>>p.b>>p.w;cpr[p.i].push_back(t);if(p.j!=p.i)cpr[p.j].push_back(t);}
 f>>m;rp.resize(m);for(int t=0;t<m;t++){auto&p=rp[t];f>>p.i>>p.j>>p.b>>p.d;crp[p.i].push_back(t);crp[p.j].push_back(t);}
 f>>m;gr.resize(m);for(int g=0;g<m;g++){int k;f>>k;gr[g].resize(k);for(auto&x:gr[g]){f>>x;cgr[x].push_back(g);}}
 bs.resize(n);bb.resize(n);isw.resize(n);for(int i=0;i<n;i++)isw[i]=P[i].s=="SW1"||P[i].s=="SW2";ps.resize(n);rt.resize(NN);reg.assign(n,Bx{0,0,37,28.2f});if(getenv("REG")){ifstream z(getenv("REG"));string q;Bx b;while(z>>q>>b.a>>b.b>>b.c>>b.d)for(int i=0;i<n;i++)if(P[i].s==q)reg[i]=b;}vector<int>MV;{set<string>fx;if(getenv("FIX")){ifstream z(getenv("FIX"));string q;while(z>>q)fx.insert(q);}for(int i=0;i<n;i++)if(!fx.count(P[i].s))MV.push_back(i);}const int nm=MV.size();static const set<string> Lf{"J1","D8","C1","Q1","L1","D1","D2","C7a","C7b","C9","Z1","Z2"},Rg{"PM","J3","J4","J5","J6","J7","J8","SW2","SW1"};zL.resize(n);cd.resize(n);isR0.resize(n);akd.resize(n);isE.assign(n,0);isT.assign(n,0);okT.assign(n,0);for(int i=0;i<n;i++){isT[i]=P[i].s=="SCR1"||P[i].s=="D2";static const set<string>K{"SCR1","D2","C7a","C7b","C9","DIV","TP_HV","D1","L1"};okT[i]=K.count(P[i].s);}for(int i=0;i<n;i++){if(P[i].s=="Q1")iQ1=i;isE[i]=P[i].s=="C1"||P[i].s=="C2"||P[i].s=="C3"||P[i].s=="C9";}for(int i=0;i<n;i++){isR0[i]=P[i].k=="R";akd[i]=P[i].k=="R"?1:P[i].k=="D"?2:P[i].k=="C"?3:P[i].k=="T92"?4:0;}isR.resize(n);{map<string,int>cm{{"PM",1},{"J4",2},{"J5",3},{"J7",4},{"J8",5},{"SW1",6},{"SW2",7},{"LED1",8},{"VR1",9},{"Q1",10},{"DIV",11}};for(int i=0;i<n;i++){cd[i]=P[i].k=="TERM"?100:cm.count(P[i].s)?cm[P[i].s]:0;isR[i]=P[i].k=="R";}}zR.resize(n);for(int i=0;i<n;i++){zL[i]=Lf.count(P[i].s);zR[i]=Rg.count(P[i].s);}
 for(int y=0;y<30;y++)for(int x=0;x<X_;x++)nor[id(x,y)]=noroute(x,y);
 vector<vector<int>>pn(n);
 for(int i=0;i<n;i++){auto&q=P[i];q.x=1+I(W);q.y=1+I(H);q.r=I(4);q.a=0;set<int>s;for(auto&p:q.v[0].p)s.insert(p.n);for(int t:s)if(N[t].w>0)pn[i].push_back(t);for(int k=0;k<(int)q.v[0].p.size();k++)N[q.v[0].p[k].n].pins.push_back({i,k});}
 for(int t=0;t<NN;t++)if(N[t].star)pn[iC1].push_back(t);
 if(ini.size()){ifstream z(ini);string s;int x,y,r,a;string l;while(getline(z,l)){stringstream q(l);string t;q>>t;if(t!="P")continue;q>>s>>x>>y>>r>>a;for(auto&p:P)if(p.s==s){p.x=x;p.y=y;p.r=r;p.a=a;}}}
 // DIVはaが並べ方、足のネットも変わるので、pinsは場所番号で見る(ネットは固定なので作り直す)
 auto fixdiv=[&](){if(iDIV<0)return;for(auto&q:N){vector<pair<int,int>>z;for(auto&t:q.pins)if(t.first!=iDIV)z.push_back(t);q.pins=z;}auto&v=P[iDIV].v[P[iDIV].a];for(int k=0;k<(int)v.p.size();k++)N[v.p[k].n].pins.push_back({iDIV,k});};fixdiv();
 for(int i=0;i<n;i++)upd(i);
 auto perturb=[&](int i,D e){Part&q=P[i];D m=U();if(m<.18f){q.r=I(4);if(I(2)){q.x+=I(5)-2;q.y+=I(5)-2;}}else if(m<.28f&&q.v.size()>1){if(i==iDIV){q.a=I(24);fixdiv();}else{q.a^=1;if(I(2))q.r=I(4);}}else{int k=max(1,(int)e);q.x+=I(2*k+1)-k;q.y+=I(2*k+1)-k;}q.x=max(1,min(W,q.x));q.y=max(1,min(H,q.y));};
 if(it1>0){vector<D>nv(NN);for(int t=0;t<NN;t++)nv[t]=mst(t);D T0=40,T1=.25;
  for(double it=0;it<it1;it++){D z=it/it1,T=T0*powf(T1/T0,z);PEN=2.5f+60*z*sqrtf(z);ZW=1.2f;int i=MV[I(nm)];Part o=P[i];int j=-1;Part o2;D h0=place(i);D mv=U();
   if(mv<.12f){j=MV[I(nm)];if(i==j)continue;h0+=place(j);o2=P[j];swap(P[i].x,P[j].x);swap(P[i].y,P[j].y);if(P[i].k==P[j].k)swap(P[i].r,P[j].r);upd(j);}
   else perturb(i,14*powf(1-z,1.5f)+1);
   if(P[i].x==o.x&&P[i].y==o.y&&P[i].r==o.r&&P[i].a==o.a)continue;upd(i);D h1=place(i);if(j>=0)h1+=place(j);D dn=0;static vector<pair<int,D>>ch;ch.clear();auto go=[&](int i){for(int t:pn[i]){bool du=0;for(auto&q:ch)du|=q.first==t;if(du)continue;D v=mst(t);dn+=v-nv[t];ch.push_back({t,v});}};go(i);if(j>=0)go(j);
   D d=h1-h0+dn;if(d<=0||U()<expf(-d/T)){for(auto&q:ch)nv[q.first]=q.second;}else{P[i]=o;if(i==iDIV)fixdiv();upd(i);if(j>=0){P[j]=o2;if(j==iDIV)fixdiv();upd(j);}}}
 }
 string bad;D hd=hardall(&bad);D ml=0;for(int t=0;t<NN;t++)ml+=mst(t);fprintf(stderr,"seed %d phase1 hard %.2f mst %.0f bad %s\n",seed,hd,ml,bad.c_str());
 if(sec<=0){D pl=0;PEN=0;for(int i=0;i<n;i++)pl+=place(i);ofstream g("p1_"+to_string(seed)+".txt");for(auto&q:P)g<<"P "<<q.s<<" "<<q.x<<" "<<q.y<<" "<<q.r<<" "<<q.a<<"\n";printf("seed %d hard %.2f mst %.0f place %.0f sum %.0f bad %s\n",seed,hd,ml,pl,ml+pl*.6f+hd*60,bad.c_str());return 0;}
 // ---------- phase2
 memset(pinn,-1,sizeof pinn);memset(trk,-1,sizeof trk);memset(nhv,0,sizeof nhv);PEN=25;ZW=.6f;for(int i=0;i<n;i++)setpins(i);
 {vector<int>o(NN);iota(o.begin(),o.end(),0);sort(o.begin(),o.end(),[&](int a,int b){return N[a].jc!=N[b].jc?N[a].jc>N[b].jc:N[a].pins.size()<N[b].pins.size();});for(int t:o)route(t);}
 auto t0=chrono::steady_clock::now();D T=Tst;long mvs=0,acc=0;D best=1e9;vector<Part>bp;vector<Rt>br;D cur=0;for(int t=0;t<NN;t++)cur+=rt[t].cost;
 auto total=[&](){D s=XC*ncross();for(int t=0;t<NN;t++)s+=rt[t].cost;for(int i=0;i<n;i++){s+=own(i)*PEN+soft(i);for(int j=0;j<i;j++)s+=(hardpair(i,j)+touchp(i,j))*PEN+align(i,j);}for(auto&p:pr){int x,y,u,v;pp(p.i,p.a,x,y);pp(p.j,p.b,u,v);s+=p.w*max(0,abs(x-u)+abs(y-v)-2);}for(auto&p:rp){int u,v;pp(p.j,p.b,u,v);D d=hypotf(cx(p.i)-u,cy(p.i)-v);if(d<p.d)s+=.8f*(p.d-d);}for(auto&G:gr){D X=0,Y=0;for(int j:G){X+=cx(j);Y+=cy(j);}X/=G.size();Y/=G.size();for(int j:G)s+=.12f*(fabsf(cx(j)-X)+fabsf(cy(j)-Y));}return s;};
 cur=total();int cX=ncross();D z=0;static vector<int>R;vector<Rt>sv;D T1=.18f;
 while(1){if((mvs&63)==0){z=chrono::duration<double>(chrono::steady_clock::now()-t0).count()/sec;if(z>=1)break;T=Tst*powf(T1/Tst,z);{static const float PN0=getenv("PN0")?atof(getenv("PN0")):8;static const float PN1=getenv("PN1")?atof(getenv("PN1")):78;D pn=PN0+(PN1-PN0)*min(1.f,z/.75f);if(pn!=PEN&&(mvs&1023)==0){PEN=pn;cur=total();}}if((mvs&0x3ffff)==0)cur=total();}
  mvs++;R.clear();auto addR=[&](int t){if(t<0||N[t].w==0)return;for(int q:R)if(q==t)return;R.push_back(t);};D m=U();static vector<int>Ls;static vector<Part>Os;Ls.clear();Os.clear();D h0=0,h1=0;
  auto undo=[&](){for(size_t k=0;k<Ls.size();k++){int i=Ls[k];P[i]=Os[k];if(i==iDIV)fixdiv();}for(int i:Ls)upd(i);};
  auto PL=[&](){D s=0;for(int i:Ls)s+=place(i);return s;};
  if(m<.2f){int t;int tr=0;do t=I(NN);while((N[t].w==0||(rt[t].j.empty()&&tr<30))&&++tr<200);if(N[t].w==0)continue;addR(t);
   int c;if(rt[t].j.size()){auto&q=rt[t].j[I(rt[t].j.size())];int a=q[0],b=q[1];D u=U();c=id(a%X_+(int)((b%X_-a%X_)*u),a/X_+(int)((b/X_-a/X_)*u));}else{auto&q=N[t].pins[I(N[t].pins.size())];c=id(ps[q.first][q.second].x,ps[q.first][q.second].y);}
   int k=1+I(4);for(int g=0;g<k*3&&(int)R.size()<k+1;g++){int x=c%X_+I(7)-3,y=c/X_+I(7)-3;if(x>=1&&y>=1&&x<=W&&y<=H)addR(trk[id(x,y)]);}}
  else{
   if(m<.24f){ // まとめてずらす
    int i=MV[I(nm)];Ls.push_back(i);int dx=0,dy=0;int k=I(4);(k<2?dx:dy)=(k&1)?1:-1;int far=1+I(12);
    // 押される部品を順に足す
    for(size_t q=0;q<Ls.size()&&Ls.size()<20;q++){const Bx&A=bb[Ls[q]];Bx B=A;if(dx>0)B.c+=1.05f;if(dx<0)B.a-=1.05f;if(dy>0)B.d+=1.05f;if(dy<0)B.b-=1.05f;
     for(int t:MV){bool in=false;for(int z:Ls)in|=z==t;if(in)continue;const Bx&C=bb[t];if(C.a<B.c&&C.c>B.a&&C.b<B.d&&C.d>B.b&&(int)Ls.size()<far)Ls.push_back(t);}}
    for(int i:Ls)Os.push_back(P[i]);h0=PL();for(int i:Ls){P[i].x+=dx;P[i].y+=dy;if(i==iDIV)fixdiv();}for(int i:Ls)upd(i);h1=PL();}
   else{int i=MV[I(nm)];Ls.push_back(i);Os.push_back(P[i]);
    if(m<.33f){int j,g=0;do j=MV[I(nm)];while((j==i||P[j].k!=P[i].k)&&++g<40);if(j==i||P[j].k!=P[i].k)continue;Ls.push_back(j);Os.push_back(P[j]);h0=PL();swap(P[i].x,P[j].x);swap(P[i].y,P[j].y);if(I(2))swap(P[i].r,P[j].r);if(P[i].v.size()==P[j].v.size())swap(P[i].a,P[j].a);}
    else{h0=PL();perturb(i,z<.35f?4:z<.7f?2:1);if(P[i].x==Os[0].x&&P[i].y==Os[0].y&&P[i].r==Os[0].r&&P[i].a==Os[0].a)continue;}
    for(int q:Ls)upd(q);h1=PL();}
   if(h1-h0>T*9+25){undo();continue;}
   {static vector<Part>Nw;Nw.clear();for(int i:Ls)Nw.push_back(P[i]);undo();for(int i:Ls)clrpins(i);for(size_t k=0;k<Ls.size();k++)P[Ls[k]]=Nw[k];if(iDIV>=0)fixdiv();for(int i:Ls)upd(i);
    bool okk=true;static vector<int>mk;mk.clear();for(int i:Ls){for(auto&p:ps[i]){if(p.x<1||p.y<1||p.x>W||p.y>H||pinn[id(p.x,p.y)]>=0){okk=false;break;}pinn[id(p.x,p.y)]=p.n;mk.push_back(id(p.x,p.y));}if(!okk)break;}
    for(int c:mk)pinn[c]=-1;
    if(!okk){undo();for(int i:Ls)setpins(i);continue;}
    for(int i:Ls)for(int t:pn[i])addR(t);
    for(int i:Ls)for(auto&p:ps[i]){int c=id(p.x,p.y);if(trk[c]!=p.n)addR(trk[c]);if(N[p.n].hv||nhv[c])for(int k=0;k<8;k++){int t=trk[c+NB[k]];if(t>=0&&cf[t][p.n])addR(t);}}}
  }
  D c0=0;sv.clear();for(int t:R){c0+=rt[t].cost;sv.push_back(rt[t]);rip(t);}
  for(int i:Ls)setpins(i);
  vector<int>od(R);if(m<.2f){if(I(2))for(int k=od.size()-1;k>0;k--)swap(od[k],od[I(k+1)]);}else{vector<D>ky(NN);for(int t:od)ky[t]=N[t].pins.size()*(.5f+U())-(N[t].jc>25?5:0);sort(od.begin(),od.end(),[&](int a,int b){return ky[a]<ky[b];});}
  D c1=0;D lim=c0+h0-h1+T*8;bool cut=false;for(int t:od){c1+=route(t);if(c1>lim){cut=true;break;}}
  int nX=cX;if(!cut&&XC>0)nX=ncross();D dl=c1-c0+h1-h0+XC*(nX-cX);if(!cut&&(dl<=0||U()<expf(-dl/T))){cur+=dl;cX=nX;acc++;
   if(z>.8f&&cur<best-.05f){best=cur;bp=P;br=rt;}}
  else{for(int t:od)rip(t);if(Ls.size()){for(int i:Ls)clrpins(i);undo();for(int i:Ls)setpins(i);}for(size_t k=0;k<R.size();k++)lay(R[k],sv[k]);}
 }
 if(bp.size()){P=bp;rt=br;fixdiv();for(int i=0;i<n;i++)upd(i);}
 int nj=0;string js;D len=0;for(int t=0;t<NN;t++){nj+=rt[t].j.size();len+=rt[t].e.size();if(rt[t].j.size())js+=N[t].s+"x"+to_string(rt[t].j.size())+" ";}
 bad="";hd=hardall(&bad);int al=0;for(auto&p:P)if(p.k=="R"&&p.a)al++;
 printf("X %d ",ncross());printf("seed %d total %.1f hard %.2f jumpers %d len %.0f stand %d moves %ld acc %ld bad %s: %s\n",seed,best,hd,nj,len,al,mvs,acc,bad.c_str(),js.c_str());
 ofstream g("out_"+to_string(seed)+".txt");g<<"T "<<best<<" "<<hd<<" "<<nj<<" "<<len<<"\n";for(auto&q:P)g<<"P "<<q.s<<" "<<q.x<<" "<<q.y<<" "<<q.r<<" "<<q.a<<"\n";for(int t=0;t<NN;t++){for(auto&e:rt[t].e)g<<"E "<<N[t].s<<" "<<e[0]%X_<<" "<<e[0]/X_<<" "<<e[1]%X_<<" "<<e[1]/X_<<"\n";for(auto&e:rt[t].j)g<<"J "<<N[t].s<<" "<<e[0]%X_<<" "<<e[0]/X_<<" "<<e[1]%X_<<" "<<e[1]/X_<<"\n";}
}
