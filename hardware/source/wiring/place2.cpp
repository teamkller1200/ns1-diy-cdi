#include <bits/stdc++.h>
using namespace std;
typedef double D; mt19937_64 R; D U(){return uniform_real_distribution<D>(0,1)(R);} int I(int n){return R()%n;}
const int W=36,H=27; struct P{int x,y,n;}; struct B{D a,b,c,d;}; struct V{vector<P>p;B b;}; struct C{string s;vector<V>v;int low,term;int x,y,k,a;};
int NN;vector<D>wt;int ban[40][40];vector<P>fp,fw;vector<array<D,5>>fr;vector<C>c;vector<vector<int>>nc;
D PEN=1;struct PP{int i,a,b,j,c,d;D w;};vector<PP> pp;vector<vector<int>> cp;vector<array<int,2>> hvp;
inline void rot(int k,int&x,int&y){while(k--){int t=x;x=-y;y=t;}} inline void rotd(int k,D&x,D&y){while(k--){D t=x;x=-y;y=t;}}
B body(const C&q){B b=q.v[q.a].b;D x=b.a,y=b.b,u=b.c,v=b.d;rotd(q.k,x,y);rotd(q.k,u,v);return{q.x+min(x,u),q.y+min(y,v),q.x+max(x,u),q.y+max(y,v)};}
inline D ov(const B&p,D a,D b,D cc,D d){D w=min(p.c,cc)-max(p.a,a),h=min(p.d,d)-max(p.b,b);return(w>0&&h>0)?min(w,h)*1.0+w*h*.7+.3:0;}
vector<B>bs;
D own(int i){C&q=c[i];D s=0;B b=bs[i];
 for(auto&p:q.v[q.a].p){int x=p.x,y=p.y;rot(q.k,x,y);x+=q.x;y+=q.y;if(x<1||y<1||x>W||y>H)s+=4+abs(x-18)*.1+abs(y-13)*.1;else if(ban[y][x])s+=3;}
 if(q.s=="VR1"){if(q.k==0)b.c-=1.7;else if(q.k==1)b.d-=1.7;else if(q.k==2)b.a+=1.7;else b.b+=1.7;}
 if(b.a<.0)s+=3*-b.a;if(b.b<-.1)s+=3*-b.b;if(b.c>37)s+=3*(b.c-37);if(b.d>28.1)s+=3*(b.d-28.1);
 for(auto&f:fr){if(f[4]==3){if(!q.low||(q.v.size()>1&&q.a==1))s+=ov(b,f[0],f[1],f[2],f[3]);}else s+=ov(b,f[0],f[1],f[2],f[3]);}
 if(q.s=="SW1"||q.s=="SW2"){D m=99,X=(b.a+b.c)/2,Yy=(b.b+b.d)/2;for(auto&h:hvp)m=min(m,hypot(X-h[0],Yy-h[1]));if(m<8.5)s+=1.5*(8.5-m);}
 // screw corners
 for(D X:{1.,36.})for(D Y:{1.,27.}){s+=ov(b,X-1.3,Y-1.3,X+1.3,Y+1.3);}
 if(q.term){ // must be at bottom or right edge, opening outward
   if(q.s=="J1"){s+=2*fabs(b.b-0.3);if(q.k%2)s+=8;} else {D e1=fabs(b.b-.3)+(q.k%2?8:0),e2=fabs(b.c-36.7)+(q.k%2?0:8);s+=2*min(e1,e2);}}
 return s;}
D pairs(int i,int j){const B&q=bs[j];return ov(bs[i],q.a,q.b,q.c,q.d);}
D soft(int i){D s=0;C&q=c[i];if(q.v.size()>1&&q.a==1)s+=1.2;B b=bs[i];if(q.s=="VR1"){D e=q.k==0?36.9-b.c:q.k==1?28-b.d:q.k==2?b.a:b.b;s+=1.5*max(0.,e-1);}
 if(q.s=="J4"||q.s=="J5"||q.s=="J6"){s+=.25*min(b.b-0,36.5-b.c);} if(q.s=="SW1"||q.s=="SW2"||q.s=="VR1")s+=.05*max(0.,b.b); return s;}
inline void ppos(int i,int a,int b,int&x,int&y){if(i<0){x=a;y=b;return;}C&q=c[i];x=q.v[q.a].p[a].x;y=q.v[q.a].p[a].y;rot(q.k,x,y);x+=q.x;y+=q.y;}
D pc(int i){D s=0;for(int t:cp[i]){auto&p=pp[t];int x,y,u,v;ppos(p.i,p.a,p.b,x,y);ppos(p.j,p.c,p.d,u,v);D d=abs(x-u)+abs(y-v);s+=p.w*max(0.,d-2);}return s;}
D net(int n){if(wt[n]==0)return 0;int a=99,b=-99,u=99,v=-99;int k=0;static vector<array<int,2>>pt;pt.clear();
 for(int i:nc[n]){if(i<0){auto&p=fp[-i-1];pt.push_back({p.x,p.y});}else{C&q=c[i];for(auto&p:q.v[q.a].p)if(p.n==n){int x=p.x,y=p.y;rot(q.k,x,y);pt.push_back({x+q.x,y+q.y});}}}
 // MST length (manhattan) for up to 30 pins
 k=pt.size();if(k<2)return 0;static int d[64];static bool in[64];for(int i=0;i<k;i++)d[i]=1e9,in[i]=0;d[0]=0;D s=0;
 for(int t=0;t<k;t++){int m=-1;for(int i=0;i<k;i++)if(!in[i]&&(m<0||d[i]<d[m]))m=i;in[m]=1;s+=d[m];for(int i=0;i<k;i++)if(!in[i]){int e=abs(pt[i][0]-pt[m][0])+abs(pt[i][1]-pt[m][1]);if(e<d[i])d[i]=e;}}
 return s*wt[n];}
int main(int ac,char**av){int seed=atoi(av[1]);D iters=atof(av[2]);R.seed(seed);ifstream f("prob.txt");f>>NN;wt.resize(NN);for(auto&x:wt)f>>x;for(int r=1;r<=H;r++)for(int x=1;x<=W;x++)f>>ban[r][x];
 int n;f>>n;fp.resize(n);for(auto&p:fp)f>>p.x>>p.y>>p.n;f>>n;fw.resize(n);for(auto&p:fw)f>>p.x>>p.y>>p.n;for(auto&p:fw)ban[p.y][p.x]=1;for(auto&p:fp)ban[p.y][p.x]=1;f>>n;fr.resize(n);for(auto&p:fr)for(auto&x:p)f>>x;
 f>>n;c.resize(n);for(auto&q:c){int nv;f>>q.s>>nv>>q.low>>q.term;q.v.resize(nv);for(auto&v:q.v){int m;f>>m>>v.b.a>>v.b.b>>v.b.c>>v.b.d;v.p.resize(m);for(auto&p:v.p)f>>p.x>>p.y>>p.n;}q.x=1+I(W);q.y=1+I(20);q.k=I(4);q.a=q.v.size()>1;}
 nc.resize(NN);for(int i=0;i<(int)fp.size();i++)nc[fp[i].n].push_back(-i-1);vector<vector<int>>cn(n);
 for(int i=0;i<n;i++){set<int>s;for(auto&p:c[i].v[0].p)s.insert(p.n);for(int t:s){nc[t].push_back(i);if(wt[t]>0)cn[i].push_back(t);}}
 int m;f>>m;pp.resize(m);cp.resize(n);for(int t=0;t<m;t++){auto&p=pp[t];f>>p.i>>p.a>>p.b>>p.j>>p.c>>p.d>>p.w;if(p.i>=0)cp[p.i].push_back(t);if(p.j>=0)cp[p.j].push_back(t);}
 string INI=ac>3?av[3]:"";if(INI.size()){ifstream z(INI);D a,b;z>>a>>b;for(auto&q:c){string s;z>>s>>q.x>>q.y>>q.k>>q.a;}}
 {int hh;f>>hh;hvp.resize(hh);for(auto&q:hvp)f>>q[0]>>q[1];}
 bs.resize(n);for(int i=0;i<n;i++)bs[i]=body(c[i]);vector<D>nv(NN);D wl=0;for(int t=0;t<NN;t++)wl+=nv[t]=net(t);
 auto hard=[&](int i){D s=own(i);for(int j=0;j<n;j++)if(j!=i)s+=pairs(i,j);return s;};
 D T0=25,T1=.12;bool pol=INI.size()>0;if(pol)T0=ac>4?atof(av[4]):3;
 for(D it=0;it<iters;it++){D fz=it/iters;D T=T0*pow(T1/T0,fz);D pen=pol?25+25*fz:1.5+25*fz;int i=I(n);C o=c[i];B ob=bs[i];int j=-1;C o2;B ob2;
  D h0=hard(i)*pen+soft(i)+pc(i);
  D mv=U();if(mv<.12){j=I(n);if(j==i)continue;o2=c[j];ob2=bs[j];h0+=(hard(j)-pairs(i,j))*pen+soft(j)+pc(j);swap(c[i].x,c[j].x);swap(c[i].y,c[j].y);bs[j]=body(c[j]);}
  else if(mv<.3){c[i].k=I(4);int e=2;c[i].x+=I(2*e+1)-e;c[i].y+=I(2*e+1)-e;}
  else if(mv<.4&&c[i].v.size()>1){c[i].a^=1;if(I(2))c[i].k=I(4);}
  else{int e=max(1,(int)((pol?6:14)*pow(1-fz,1.5)));c[i].x+=I(2*e+1)-e;c[i].y+=I(2*e+1)-e;}
  c[i].x=max(1,min(W,c[i].x));c[i].y=max(1,min(H,c[i].y));bs[i]=body(c[i]);
  D h1=hard(i)*pen+soft(i)+pc(i);if(j>=0)h1+=(hard(j)-pairs(i,j))*pen+soft(j)+pc(j);
  D dn=0;static vector<pair<int,D>>ch;ch.clear();for(int t:cn[i]){D v=net(t);dn+=v-nv[t];ch.push_back({t,v});}
  if(j>=0)for(int t:cn[j]){bool dup=0;for(auto&q:ch)dup|=q.first==t;if(!dup){D v=net(t);dn+=v-nv[t];ch.push_back({t,v});}}
  D d=h1-h0+dn;if(d<=0||U()<exp(-d/T)){for(auto&q:ch)nv[q.first]=q.second;wl+=dn;}else{c[i]=o;bs[i]=ob;if(j>=0){c[j]=o2;bs[j]=ob2;}}}
 D hs=0;string bad;for(int i=0;i<n;i++){D h=own(i);for(int j=0;j<i;j++){h+=pairs(i,j);}if(h>0)bad+=c[i].s+":"+to_string(h).substr(0,4)+" ";hs+=h;}
 D pt=0;for(int i=0;i<n;i++)pt+=pc(i);wl+=pt/2;fprintf(stderr,"pair %.0f seed %d hard %.2f wl %.1f bad %s\n",pt,seed,hs,wl,bad.c_str());
 ofstream g("pl_"+to_string(seed)+".txt");g<<hs<<" "<<wl<<"\n";for(auto&q:c)g<<q.s<<" "<<q.x<<" "<<q.y<<" "<<q.k<<" "<<q.a<<"\n";}
