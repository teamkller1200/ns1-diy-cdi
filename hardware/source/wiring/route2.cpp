#include <bits/stdc++.h>
using namespace std; typedef double D; mt19937_64 R;
const int W=36,H=27; int NN; vector<string> nm; int ban[40][40]; struct P{int x,y,n;};
int id(int x,int y){return y*40+x;} 
struct Comp{string s;vector<vector<P>>v;}; 
int main(int ac,char**av){ string pl=av[1]; int RS=ac>2?atoi(av[2]):1; R.seed(RS);
 ifstream f("prob.txt"),g(pl),h("nets.txt"); f>>NN; vector<D> wt(NN); for(auto&x:wt)f>>x; nm.resize(NN); for(auto&s:nm)getline(h,s);
 for(int r=1;r<=H;r++)for(int x=1;x<=W;x++)f>>ban[r][x]; for(auto p:{pair<int,int>{2,2},{35,2},{2,26},{35,26}})ban[p.second][p.first]=1;
 int n; f>>n; vector<P> fp(n); for(auto&p:fp)f>>p.x>>p.y>>p.n; f>>n; vector<P> fw(n); for(auto&p:fw)f>>p.x>>p.y>>p.n;
 f>>n; for(int i=0;i<n*5;i++){D t;f>>t;} f>>n; vector<Comp> c(n); for(auto&q:c){int nv,a,b;f>>q.s>>nv>>a>>b;q.v.resize(nv);for(auto&v:q.v){int m;D t;f>>m>>t>>t>>t>>t;v.resize(m);for(auto&p:v)f>>p.x>>p.y>>p.n;}}
 D hs,wl; g>>hs>>wl; vector<P> pins=fp; for(auto&q:c){string s;int x,y,k,a;g>>s>>x>>y>>k>>a;for(auto p:q.v[a]){for(int i=0;i<k;i++){int t=p.x;p.x=-p.y;p.y=t;}pins.push_back({p.x+x,p.y+y,p.n});}}
 vector<int> own(1200,-1); // pin owner
 int conflict=0; for(auto&p:pins){if(p.x<1||p.y<1||p.x>W||p.y>H){conflict++;continue;}int&o=own[id(p.x,p.y)];if(o>=0)conflict++;o=p.n;} for(auto&p:fw){int&o=own[id(p.x,p.y)];if(o>=0&&o!=p.n)conflict++;o=p.n;}
 set<string> HV={"DRN","X","HV","M34","M1112","M37","MLED","COIL"};
 auto blocked=[&](int x,int y,int net){if(x<1||y<1||x>W||y>H)return true;int o=own[id(x,y)];if(o==net)return false;if(o>=0)return true;return ban[y][x]!=0;};
 map<string,D> pr={{"SW",50},{"G",50},{"FB",50},{"GNDP",90},{"VP",8},{"BATT",30},{"CT",30},{"SG",30},{"ES",20},{"FBV",20},{"GNDU",10},{"GNDS",20},{"P5",2},{"GNDL",1},{"VCC",1},{"ZZ",3}};
 map<string,D> soft={{"FB",.12},{"FBV",.2},{"CT",.15},{"SW",.2},{"G",.2},{"ES",.3},{"SG",.3},{"GNDP",.3},{"GNDU",.4},{"BATT",.5}};struct G{int n;vector<int>pin;set<int>cell;map<int,set<int>>adj;}; vector<G> gs;
 for(int t=0;t<NN;t++){if(nm[t].rfind("nc_",0)==0||HV.count(nm[t]))continue;set<int>s;for(auto&p:pins)if(p.n==t&&p.x>=1&&p.y>=1&&p.x<=W&&p.y<=H)s.insert(id(p.x,p.y));for(auto&p:fw)if(p.n==t)s.insert(id(p.x,p.y));if(s.size()<2)continue;G q;q.n=t;q.pin.assign(s.begin(),s.end());gs.push_back(q);}
 vector<D> hist(1200,0); vector<int> occ(1200,0); int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
 auto rip=[&](G&q){for(int c:q.cell)occ[c]--;q.cell.clear();q.adj.clear();};
 // route group; hard=true: 他の線は通らない
 auto route=[&](G&q,D pres,bool hard){rip(q);set<int> left(q.pin.begin(),q.pin.end());int st=q.pin[R()%q.pin.size()];q.cell.insert(st);left.erase(st);bool ok=true;
  while(!left.empty()){D ps=pres*(soft.count(nm[q.n])?soft[nm[q.n]]:1.);D hm=soft.count(nm[q.n])?.3:1.;vector<D> d(1200,1e18);vector<int> pv(1200,-1);typedef pair<D,int> Q;priority_queue<Q,vector<Q>,greater<Q>> pq;for(int c:q.cell){d[c]=0;pq.push({0,c});}int hit=-1;
   while(!pq.empty()){auto [dd,c]=pq.top();pq.pop();if(dd>d[c])continue;if(left.count(c)){hit=c;break;}int x=c%40,y=c/40;for(int k=0;k<4;k++){int X=x+dx[k],Y=y+dy[k];if(blocked(X,Y,q.n))continue;int e=id(X,Y);if(hard&&occ[e]>0)continue;D w=(1+hm*hist[e])*(1+ps*occ[e]);
     // 曲がりを少し嫌う
     if(pv[c]>=0){int px=pv[c]%40,py=pv[c]/40;if(px+2*dx[k]!=X||py+2*dy[k]!=Y)w+=.15;}
     if(d[c]+w<d[e]){d[e]=d[c]+w;pv[e]=c;pq.push({d[e],e});}}}
   if(hit<0){ok=false;break;}int c=hit;while(1){q.cell.insert(c);left.erase(c);int p=pv[c];if(p<0)break;q.adj[c].insert(p);q.adj[p].insert(c);c=p;}}
  for(int c:q.cell)occ[c]++;return ok;};
 auto comps=[&](G&q,int kill){vector<vector<int>> out;set<int> seen;for(int p:q.pin){if(seen.count(p))continue;vector<int> pp;deque<int> dq{p};seen.insert(p);while(!dq.empty()){int c=dq.front();dq.pop_front();if(find(q.pin.begin(),q.pin.end(),c)!=q.pin.end())pp.push_back(c);for(int e:q.adj[c])if(e!=kill&&!seen.count(e)){seen.insert(e);dq.push_back(e);}}out.push_back(pp);}return out;};
 // 物理的に届かない所を先に分ける
 for(size_t i=0;i<gs.size();i++){ while(!route(gs[i],0,false)){auto cs=comps(gs[i],-1);int t=gs[i].n;vector<int> all=gs[i].pin;rip(gs[i]);
    // 到達できる塊ごとに分ける
    vector<int> a,b;set<int> seen;deque<int> dq{all[0]};seen.insert(all[0]);while(!dq.empty()){int c=dq.front();dq.pop_front();for(int k=0;k<4;k++){int X=c%40+dx[k],Y=c/40+dy[k];if(blocked(X,Y,t))continue;int e=id(X,Y);if(seen.insert(e).second)dq.push_back(e);}}
    for(int p:all)(seen.count(p)?a:b).push_back(p);gs[i].pin=a;G q;q.n=t;q.pin=b;gs.push_back(q);} }
 int rounds=0;D pres=.3;
 for(int it=0;it<6000;it++){pres=min(pres*1.05,6.);vector<int> ord(gs.size());iota(ord.begin(),ord.end(),0);shuffle(ord.begin(),ord.end(),R);
  for(int i:ord)if(gs[i].pin.size()>1)route(gs[i],pres,false);
  int ov=0;for(int c=0;c<1200;c++)if(occ[c]>1){ov++;hist[c]+=.4*(occ[c]-1);}
  if(!ov)break;
  if(++rounds>45){rounds=0; // 一番混んだ穴を通る、重要度の低い線を切ってジャンパーに
   D bs=1e18;int bg=-1,bc=-1;for(size_t i=0;i<gs.size();i++){int t=0;map<int,int> cc;for(int c:gs[i].cell)if(occ[c]>1)t++;if(!t)continue;D p=pr.count(nm[gs[i].n])?pr[nm[gs[i].n]]:1.5;for(int c:gs[i].cell)if(occ[c]>1){auto q=comps(gs[i],c);D sc=p*(q.size()-1)/(t+.5)-hist[c]*.02;if(sc<bs){bs=sc;bg=i;bc=c;}}}
   auto q=comps(gs[bg],bc);int t=gs[bg].n;rip(gs[bg]);gs[bg].pin=q[0];gs[bg].cell.insert(q[0][0]);occ[q[0][0]]++;for(size_t k=1;k<q.size();k++){G z;z.n=t;z.pin=q[k];z.cell.insert(q[k][0]);occ[q[k][0]]++;gs.push_back(z);}
   for(auto&x:hist)x*=.3;pres=.6;}
 }
 // 単独ピンもcellに入れる
 for(auto&q:gs)if(q.cell.empty()){q.cell.insert(q.pin[0]);occ[q.pin[0]]++;}
 // つなぎ直しを試す
 bool ch=true;int guard=0;while(ch&&guard++<20){ch=false;for(size_t i=0;i<gs.size()&&!ch;i++)for(size_t j=i+1;j<gs.size()&&!ch;j++)if(gs[i].n==gs[j].n){G a=gs[i],b=gs[j];G z;z.n=a.n;z.pin=a.pin;z.pin.insert(z.pin.end(),b.pin.begin(),b.pin.end());rip(gs[i]);rip(gs[j]);if(route(z,0,true)){gs[i]=z;gs.erase(gs.begin()+j);ch=true;}else{for(int c:z.cell)occ[c]--;gs[i]=a;gs[j]=b;for(int c:a.cell)occ[c]++;for(int c:b.cell)occ[c]++;}}}
 int ov=0;for(int c=0;c<1200;c++)if(occ[c]>1)ov++; map<int,int> cnt;for(auto&q:gs)cnt[q.n]++;int jp=0,len=0;D jw=0;string js;for(auto&k:cnt)if(k.second>1){jp+=k.second-1;D p=pr.count(nm[k.first])?pr[nm[k.first]]:1.5;jw+=p*(k.second-1);js+=nm[k.first]+"x"+to_string(k.second-1)+" ";}for(auto&q:gs)len+=q.cell.size();
 printf("%s hard %.2f wl %.0f pinconf %d overlap %d jumpers %d weight %.1f len %d : %s\n",pl.c_str(),hs,wl,conflict,ov,jp,jw,len,js.c_str());
 ofstream o(pl.substr(0,pl.size()-4)+"_"+to_string(RS)+".rs");for(auto&q:gs){o<<"G "<<nm[q.n]<<" "<<q.pin.size();for(int c:q.pin)o<<" "<<c%40<<" "<<c/40;o<<" E";for(auto&a:q.adj)for(int b:a.second)if(a.first<b)o<<" "<<a.first%40<<" "<<a.first/40<<" "<<b%40<<" "<<b/40;o<<" ;\n";}
}
