// A finished smudging or mixing stroke is worked out step by step along it, and then its dabs are laid down one after the other. For a wide one that is
// hundreds of steps, half a second in one go: here it is done a bit every frame, as on the iPad (native/ios/blend.h and blend_lay.h). The canvas and
// the brush stay as they are in between, the steps and their order are the same, so the picture is the same.
#pragma once
/// What one step costs besides its pixels: the driver takes some 15 microseconds for each, as long as the chip has for so many pixels.
static const float STEP_LEAST=45000;
static Sim aheadSim;
/// A stroke whose steps are under way: up to `at` they are done.
struct Mixing{uint64_t key=0;Carried c;std::vector<Step>st;size_t at=0;uint32_t row=0;float sg=0;std::shared_ptr<Base>b;ID3D11ShaderResourceView*on=0;void drop(){SAFE(on);key=0;c.reset();st.clear();at=0;b.reset();}};static Mixing mixNow;
/// Sets out the steps of a stroke. False when there is nothing to carry, or (baseWait) when what lies under it is not painted yet.
static bool carryPlan(const DsDraw*d,size_t q,uint64_t key,Mixing&w,Sim&sim){
 const DsDraw&x=d[q];auto it=mixV.upper_bound(x.start);if(it==mixV.begin())return false;--it;if(it->first+it->second.size()<x.start+(size_t)x.count)return false;const DsVtx*v=it->second.data()+(x.start-it->first);std::vector<Step>st;steps(v,x.count,0,st,parts(x.row&RM));if(st.empty())return false;
 uint32_t row=x.row&RM;const DsShape&X=shp[row+4];auto c=std::make_shared<Carry>();float sg=X.c1[3];int N=(int)X.c1[2],o[4];for(;;){cellBox(x,sg,N,o);int W=4096/N;if((size_t)(o[2]-o[0])*(o[3]-o[1])<=CELLS&&o[2]-o[0]<=8192&&o[3]-o[1]<=8192&&(st.back().state/W+1)*N<=8192)break;if(N<=16)break;N/=2;sg/=2;c->f/=2;}
 if(o[2]-o[0]>8192)o[2]=o[0]+8192;if(o[3]-o[1]>8192)o[3]=o[1]+8192;
 auto b=baseOf(d,q,sg,o,layerEnd);if(!b)return false;int n=st.back().state+1;c->N=N;c->cols=std::min(n,4096/N);if(!c->make(c->cols*N,std::min(8192,((n-1)/c->cols+1)*N))||!sim.prep(o[0],o[1],o[2]-o[0],o[3]-o[1])){scant=true;return false;}
 w.drop();w.key=key;w.c=c;w.st=std::move(st);w.row=row;w.sg=sg;w.b=b;c->way.assign(v,v+x.count);w.on=met(*b,d,q);if(!w.on){w.drop();return false;}/* no memory: not worked out from nothing, that would be kept */w.on->AddRef();return true;}
/// The next `n` steps; true when those were the last, and what is carried is kept.
static bool carrySteps(Mixing&w,Sim&sim,size_t n){size_t e=std::min(w.st.size(),w.at+std::min(n,w.st.size()));if(e>w.at)simulate(sim,*w.c,std::vector<Step>(w.st.begin()+w.at,w.st.begin()+e),w.row,w.sg,w.on,w.b->x,w.b->y,!w.at);w.at=e;if(e<w.st.size())return false;
 size_t sum=w.c->bytes();for(auto&p:carries)sum+=p.second->bytes();while(sum>CARRY_MAX&&!carries.empty()){auto k=carries.begin();for(auto i=carries.begin();i!=carries.end();++i)if(i->second->used<k->second->used)k=i;if(k->second->used==stamp&&sum<CARRY_MAX*2)break;sum-=k->second->bytes();carries.erase(k);}
 w.c->used=stamp;carries[w.key]=w.c;return true;}
/// What draw `q` carries, now: what is left of it when it was begun, else all of it.
static Carried carryOf(const DsDraw*d,size_t q){uint64_t key=keyOf(d,q);auto h=carries.find(key);if(h!=carries.end()){h->second->used=stamp;return h->second;}
 float*was=baseLeft;baseLeft=nullptr;Carried c;if(mixNow.key==key){carrySteps(mixNow,aheadSim,~(size_t)0>>1);c=mixNow.c;mixNow.drop();}else{Mixing w;if(carryPlan(d,q,key,w,scratch)){carrySteps(w,scratch,~(size_t)0>>1);c=w.c;}w.drop();}baseLeft=was;return c;}
/// Goes on with what draw `q` carries for about `left` pixels, taken off it. True once it is known, or can't be.
static bool carryAhead(const DsDraw*d,size_t q,float&left){if(!d[q].count||!vbS)return true;uint64_t key=keyOf(d,q);auto h=carries.find(key);if(h!=carries.end()){h->second->used=stamp;return true;}if(left<=0)return false;
 if(mixNow.key!=key){float*was=baseLeft;baseLeft=&left;baseWait=false;bool ok=carryPlan(d,q,key,mixNow,aheadSim);baseLeft=was;if(!ok)return !baseWait;}
 float per=std::max(STEP_LEAST,(float)mixNow.c->N*mixNow.c->N);size_t n=std::max<size_t>(1,(size_t)(std::max(left,0.f)/per));n=std::min(n,mixNow.st.size()-mixNow.at);left-=n*per;if(!carrySteps(mixNow,aheadSim,n))return false;mixNow.drop();return true;}
/// Whether a stroke among these has to be worked out first.
static bool unknownMix(const DsDraw*d,size_t a,size_t k){for(size_t q=a;q<k;q++)if(d[q].kind==10){size_t z=pastGround(d,q,k),at=layerAt;layerAt=q+1;bool u=unknownMix(d,q+1,z);layerAt=at;if(u)return true;q=z-1;}else if(d[q].kind==7&&d[q].count&&!d[q].src&&!carries.count(keyOf(d,q)))return true;return false;}
/// A stroke being laid down on the picture in msT, in a fine copy of it.
struct Laying{uint64_t key=0;Fine f={};UINT at=0,w=0,h=0;};static Laying laying;
/// Goes on with it for about `left` pixels. True once it lies there. msT holds what is under it, every time anew.
static bool mixAhead(const DsFrame*f,const DsDraw*d,size_t q,float&left){const DsDraw&x=d[q];D3D11_RECT r;if(!x.count||!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,r))return true;auto k=carries.find(keyOf(d,q));if(k==carries.end())return true;k->second->used=stamp;
 float size[2]={(float)tw,(float)th};uint64_t key=hash(size,8,hash(f->m,24,keyOf(d,q)))|1;if(laying.w!=tw||laying.h!=th){laying.f.drop();laying.w=tw;laying.h=th;laying.key=0;}
 if(laying.key!=key){laying.key=0;Boxes in;reachOf(f->m,x,r,in);if(!under(in.data(),in.size())||!fineTex(laying.f)){left=0;return true;}for(auto&b:in)over(udV,laying.f.r,b);laying.key=key;laying.at=0;}
 float per=std::max(2000.f,(drawCost(x,f->m)-60000-x.count*4000.f)/x.count);UINT n=std::min<UINT>(x.count-laying.at,std::max<UINT>(1,(UINT)(std::max(left,0.f)/per)));left-=n*per;mixDabs(laying.f.r,r,vbS,x.start+laying.at,n,x.row&RM,*k->second);laying.at+=n;if(laying.at<x.count)return false;
 Boxes in;reachOf(f->m,x,r,in);for(auto&b:in)over(laying.f.v,msR,b);laying.key=0;return true;}
static void layingGone(){laying.f.drop();laying.key=0;laying.w=laying.h=0;}
static bool lines(const DsDraw&x){return x.kind<4||x.kind==6;}
/// Where the shape ends that begins at `q`: outlines (6, 1) and the paint that fills them (2) are only right together, or that paint finds no outline and nothing is
/// there. Watercolours in one pool come as all their outlines and then as many fills, see wet_draws() in src/main.blood: the last of those ends it.
static size_t shapeEnd(const DsDraw*d,size_t q,size_t end){size_t e=q;while(e<end&&(d[e].kind==6||d[e].kind==1))e++;if(e==q)return std::min(end,e+1);while(e<end&&d[e].kind==2)e++;return e;}
/// Where a portion ends that begins at `q`: as many strokes as fit in `left`, one at least; lines next to each other stay together while they fit in twice that, as
/// they are painted with four samples a dot and laid down as one; so do strokes with one mask. What smudges comes first in a portion of its own.
/// Which of the lines that follow each other are painted without being settled in between, as in plain(). 0: not a line.
static int howOf(const DsDraw*d,size_t q,size_t b){const DsDraw&x=d[q];const uint32_t top=x.kind==6&&q+1<b&&d[q+1].kind==2?d[q+1].row:x.row;return lines(x)?1+(x.more&3)+(int)(top>>30&1)*4:0;}
#ifndef _WIN32
/// The picture that is painted in only keeps finished dots when a frame ends (see `soft` in android/d3d.h). Lines that belong together are not torn apart by that: their rims would
/// be laid twice, and get harder.
static bool holdOn(const DsDraw*d,size_t q,size_t end){while(q<end&&(!d[q].count||d[q].kind==5))q++;return msT&&msT->soft&&loose&&q<end&&d[q].kind!=8&&lines(d[q])&&howOf(d,q,end)==looseHow;}
#else
static bool holdOn(const DsDraw*,size_t,size_t){return false;}
#endif
#ifndef _WIN32
static float cutCost(){return tw*(float)th*.15f;} // measured: a stroke in an outline takes some milliseconds for the cut alone
#else
static float cutCost(){return 0;}
#endif
static float costHere(const DsDraw*d,size_t i,const float*m); // see win/within.h
/// Lines are settled before anything else goes over them. Where the samples stay in the chip that is a pass of its own over the whole picture. Measured on a Tab S9 FE: 2 to 6 ms each, and with
/// 25 of them after an undo the app stood still for 140 to 250 ms, for none of it was counted. Counted, they are spread over some frames.
#ifndef _WIN32
static float settleCost(){return msT&&msT->soft?(float)msT->d.Width*msT->d.Height*.7f:0;}
#else
// Left out until 1 Jan: of a full drawing at 2880 x 1800 they took 60 ms a picture on a laptop (48 of them, 1.2 ms each), and it was taken for 4: so every picture of a page that is zoomed was painted whole.
static float settleCost(){return ms>1?tw*(float)th*.2f:0;}
#endif
/// How often that happens between a and b. how: what kind of lines are loose before them, and after.
static UINT settles(const DsDraw*d,size_t a,size_t b,size_t end,int&how){UINT n=0;for(size_t i=a;i<b;i++){const DsDraw&x=d[i];if(!x.count||x.kind==8||x.kind==5)continue;const int h=howOf(d,i,end);n+=how&&h!=how;how=h;}return n;}
static float settleAll(const DsDraw*d,size_t a,size_t b){const float one=settleCost();int how=0;return one>0?one*settles(d,a,b,b,how):0;}
static size_t portion(const DsDraw*d,size_t q,size_t end,const float*m,float&left){size_t e=q;const float most=std::max(left*2,1.f)/* at least one line: whoever has to go on with nothing left (holdOn) asked for ever, and the app stood still */;float sum=0;const float one=settleCost();int how=loose?looseHow:0;while(e<end){size_t x=e;bool line=lines(d[e]);while(x<end&&d[x].kind==8)x++;if(x<end&&x>e&&(d[x].more&2)){while(x<end&&d[x].kind!=8&&d[x].kind!=10&&(d[x].more&2))x++;}else if(x<end&&d[x].kind==10){if(e>q)break;x=pastGround(d,x,end); /* a group on its own ground is laid down in one go, and by itself: see groupAhead() */}else if(x<end&&(x>e||!line)){x=shapeEnd(d,x,end);if(x<end&&d[x].kind==5)x++;}
   else while(x<end&&lines(d[x])&&sum<most)for(const size_t z=shapeEnd(d,x,end);x<z;x++)sum+=drawCost(d[x],m);
  if(e>q){size_t y=e;while(y<end&&d[y].kind==8)y++;if(y<end&&d[y].kind==7)break;}
  // A heavy one does not come along at the end of others: it comes first in a portion of its own, where it is painted a few dabs a frame.
  float c=0;for(size_t i=e;i<x;i++)c+=costHere(d,i,m);if(e>q&&c>left*.3f)break;if(one>0)c+=one*settles(d,e,x,end,how);left-=c;e=x;if(left<=0)break;}
 return e;}
/// A heavy stroke of dabs that is painted a few dabs a frame, in paint buffers of its own: the stroke under the pen needs the others meanwhile.
struct Filling{Paint p={};UINT w=0,h=0,at=0,at2=0;uint64_t key=0;void drop(){for(int i=0;i<4;i++){SAFE(p.v[i]);SAFE(p.r[i]);SAFE(p.t[i]);}key=0;w=h=0;}};static Filling filling;
/// Goes on with it for about `left` pixels. True once all its dabs are there: then fillDone lays the stroke down.
static bool fillAhead(const DsFrame*f,const DsDraw&x,const DsDraw*y,float&left){D3D11_RECT q;if(!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,q))return true;if(filling.w!=tw||filling.h!=th){filling.drop();filling.w=tw;filling.h=th;}
 uint64_t key=hash(f->m,24,idOf(x)*31+(y?idOf(*y):0))|1;if(filling.key!=key){filling.key=key;filling.at=filling.at2=0;}
 again(f);std::swap(pt,filling.p);bool ok=paintTex(0)&&(!y||paintTex(2));
 auto lay=[&](const DsDraw&z,int to,UINT&at,uint32_t row){if(at>=z.count||left<=0)return;float per=std::max(200.f,(drawCost(z,f->m)-60000)/z.count);UINT n=std::min<UINT>(z.count-at,std::max<UINT>(1,(UINT)(left/per)));did.dab+=n;paint(z.src?vbL:vbS,z.start+at,n,to,q,row,!at);at+=n;left-=n*per;};
 if(ok){lay(x,0,filling.at,x.row&RM);if(y&&filling.at>=x.count)lay(*y,2,filling.at2,(x.row&RM)+2);}std::swap(pt,filling.p);again(f);/* dabs are drawn as strips; whoever comes next draws triangles */return !ok||(filling.at>=x.count&&(!y||filling.at2>=y->count));}
/// Lays it on the picture in msT.
static void fillDone(const DsFrame*f,const DsDraw&x,const DsDraw*y){D3D11_RECT q,all={0,0,(LONG)tw,(LONG)th};if(!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,q))return;Boxes in;reachOf(f->m,x,q,in);std::swap(pt,filling.p);dabStroke(vbS,x.start,x.count,x.row,vbS,y?y->start:0,y?y->count:0,q,all,msR,x.row>>30&1,true,&in);std::swap(pt,filling.p);filling.key=0;}
