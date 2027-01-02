// A finished smudging or mixing stroke is worked out step by step along it, and then its dabs are laid down one after the other. For a wide one that is
// hundreds of steps, half a second in one go: here it is done a bit every frame, as on the iPad (native/ios/blend.h and blend_lay.h). The canvas and
// the brush stay as they are in between, the steps and their order are the same, so the picture is the same.
#pragma once
/// What one step costs besides its pixels: the driver takes some 15 microseconds for each, as long as the chip has for so many pixels.
static const float STEP_LEAST=45000;
static Sim aheadSim;
/// A stroke whose steps are under way: up to `at` they are done.
struct Mixing{bool begun=false;/* what lies under it is in its canvas already */uint64_t key=0;Carried c;std::vector<Step>st;size_t at=0;uint32_t row=0;uint64_t look=0;/* of its brush, which lies in that row */float sg=0;std::shared_ptr<Base>b;ID3D11ShaderResourceView*on=0;void drop(){SAFE(on);begun=false;key=0;c.reset();st.clear();at=0;b.reset();}};static Mixing mixNow;
static uint64_t lookAt(uint32_t row){return row+8>shp.size()?0:hash(&shp[row],sizeof(DsShape)*6,gens(row))|1;}
/// What smudges under draw `q` only borrowed (lend.h) is not what it is to pick up: that goes back first, or its paint would be wrong for good.
static void lentUnder(const DsDraw*d,size_t q){if(lentTo.empty())return;for(size_t j=layerAt;j<q;j++)if(d[j].kind==7&&d[j].count&&!d[j].src){const uint64_t k=keyOf(d,j);auto i=std::find(lentTo.begin(),lentTo.end(),k);if(i!=lentTo.end()){lentTo.erase(i);carries.erase(k);}}}
/// Sets out the steps of a stroke. False when there is nothing to carry, or (baseWait) when what lies under it is not painted yet.
static ID3D11ShaderResourceView*groundFor(const DsDraw*d,size_t q,size_t z,const std::shared_ptr<Base>&b,const int*o,float&left);
static std::shared_ptr<Base>groundNear(const DsDraw*d,size_t q,float sg,const int*o);
/// beside_: it is worked out beside another, draw `q0`: see beside().
static bool carryPlan(const DsDraw*d,size_t q,uint64_t key,Mixing&w,Sim&sim,bool beside_=false,size_t q0=0,float*left=0){
 lentUnder(d,q);const DsDraw&x=d[q];auto it=mixV.upper_bound(x.start);if(it==mixV.begin())return false;--it;if(it->first+it->second.size()<x.start+(size_t)x.count)return false;const DsVtx*v=it->second.data()+(x.start-it->first);std::vector<Step>st;steps(v,x.count,0,st,parts(x.row&RM));if(st.empty())return false;
 uint32_t row=x.row&RM;const DsShape&X=shp[row+4];auto c=std::make_shared<Carry>();float sg=X.c1[3];int N=(int)X.c1[2],o[4];for(;;){cellBox(x,sg,N,o);int W=4096/N;if((size_t)(o[2]-o[0])*(o[3]-o[1])<=CELLS&&o[2]-o[0]<=8192&&o[3]-o[1]<=8192&&(st.back().state/W+1)*N<=8192)break;if(N<=16)break;N/=2;sg/=2;c->f/=2;}
 if(o[2]-o[0]>8192)o[2]=o[0]+8192;if(o[3]-o[1]>8192)o[3]=o[1]+8192;
 std::shared_ptr<Base>b;if(beside_){b=groundNear(d,q0,sg,o);if(!b)return false;}else b=baseOf(d,q,sg,o,layerEnd);if(!b)return false;int n=st.back().state+1;c->N=N;c->cols=std::min(n,4096/N);if(!c->make(c->cols*N,std::min(8192,((n-1)/c->cols+1)*N))||!sim.prep(o[0],o[1],o[2]-o[0],o[3]-o[1])){scant=true;return false;}
 w.drop();w.key=key;w.c=c;w.st=std::move(st);w.row=row;w.look=lookAt(row);w.sg=sg;w.b=b;c->way.assign(v,v+x.count);w.on=beside_?groundFor(d,layerAt+b->ids.size(),q,b,o,*left):met(*b,d,q);if(!w.on){w.drop();return false;}/* no memory: not worked out from nothing, that would be kept */w.on->AddRef();
 if(beside_){simulate(sim,*w.c,{},w.row,w.sg,w.on,b->x,b->y,true);w.begun=true;SAFE(w.on);}return true;}
static void carryKeep(Mixing&w);
/// The next `n` steps; true when those were the last, and what is carried is kept.
static bool carrySteps(Mixing&w,Sim&sim,size_t n){size_t e=std::min(w.st.size(),w.at+std::min(n,w.st.size()));if(e>w.at)simulate(sim,*w.c,std::vector<Step>(w.st.begin()+w.at,w.st.begin()+e),w.row,w.sg,w.on,w.b->x,w.b->y,!w.at,w.begun),w.begun=true;/* one that comes beside it later is not to begin it anew: what it had done was lost, and its paint stayed as a blot */w.at=e;if(e<w.st.size())return false;carryKeep(w);return true;}
/// It is worked out: kept, and what was not asked for the longest goes when that is too much.
static void carryKeep(Mixing&w){size_t sum=w.c->bytes();for(auto&p:carries)sum+=p.second->bytes();while(sum>CARRY_MAX&&!carries.empty()){auto k=carries.begin();for(auto i=carries.begin();i!=carries.end();++i)if(i->second->used<k->second->used)k=i;if(k->second->used==stamp&&sum<CARRY_MAX*2)break;sum-=k->second->bytes();carries.erase(k);}
 w.c->used=stamp;carries[w.key]=w.c;lentTo.erase(std::remove(lentTo.begin(),lentTo.end(),w.key),lentTo.end());}
/// Smudges that do not touch each other are worked out beside each other, a step of each at a time: none has to wait for what another laid, and the chip waits once for all of them instead of once for
/// each. Each has a canvas of its own, and its steps come in the same order, so it comes out the same.
static bool aside_=false; // one is looked for that can go beside the one in hand: nothing else may take that one's place meanwhile
struct Aside_{bool was=aside_;Aside_(){aside_=true;}~Aside_(){aside_=was;}};
struct Beside{Mixing w;Sim sim;~Beside(){w.drop();}};static std::vector<std::unique_ptr<Beside>>besides;
static void mixesGone(){mixNow.drop();besides.clear();}
/// The layers of the picture that is being painted: what is on one never waits for what is on another.
static const DsLayer*mixL=0;static size_t mixLn=0,mixNd=0;
/// The first smudge of another layer that is not worked out yet. For two layers at most: each needs a ground of its own.
static bool besideLayer(const DsDraw*d,float&left){if(inNav||!mixL||basesMost()<5||besides.size()>=5)return false;const size_t at=layerAt,end=layerEnd;bool did=false;for(size_t i=0;i<mixLn&&!did&&left>0;i++){const DsLayer&l=mixL[i];if(!l.visible||l.part||l.first==at||l.first>=mixNd)continue;layerAt=l.first;layerEnd=std::min<size_t>((size_t)l.first+l.count,mixNd);
  for(size_t z=layerAt;z<layerEnd;z++){const DsDraw&x=d[z];if(x.src||x.kind==9||x.kind==10)break;if(x.kind!=7||!x.count)continue;const uint64_t key=keyOf(d,z);if(carries.count(key))continue;bool has=false;for(auto&o:besides)has|=o->w.key==key;if(has)break;
   std::unique_ptr<Beside>n(new Beside);float*was=baseLeft;const bool wait=baseWait;baseLeft=&left;did=carryPlan(d,z,key,n->w,n->sim);baseLeft=was;baseWait=wait;if(did)besides.push_back(std::move(n));break;}}
 layerAt=at;layerEnd=end;return did;}
/// A picture of this layer that goes up to draw `q` at most, and holds box `o`: one that stands for the same paint is painted on from there, see groundFor().
static std::shared_ptr<Base>groundNear(const DsDraw*d,size_t q,float sg,const int*o){std::shared_ptr<Base>b;for(auto&x:bases){const size_t n=x->ids.size();if(x->busy||!x->set.lyV[0]||x->sg!=sg||o[0]-3<x->x||o[1]-3<x->y||o[2]+3>x->x+x->w||o[3]+3>x->y+x->h||n>q-layerAt||!n||(b&&n<b->ids.size()))continue;bool ok=true;for(size_t i=0;i<n&&ok;i++)ok=x->ids[i]==idAt(d,layerAt+i);if(ok)b=x;}if(b)b->used=++stampB;return b;}
/// How far around its box a smudge looks for paint.
static float mixReach(const DsDraw&x){const DsShape&X=shp[(x.row&RM)+4];return 8+(X.c1[3]>0?X.c1[2]*.5f/X.c1[3]:0);}
/// Looks for one more that can be worked out beside draw `q`, whose ground is there. False: there is none, or no room.
static bool beside(const DsDraw*d,size_t q,float&left){static const bool off=getenv("DS_ONEMIX")!=0,late_=getenv("DS_LATEMIX")!=0;if(off||aside_||besides.size()>=7||(late_&&besides.empty()&&!mixNow.at)/* for tests: a companion comes when it is under way already */)return false;const Aside_ one_;
#ifndef _WIN32
 if(roomStep)return false;
#endif
 size_t cells=0;for(auto&o:besides)cells+=o->sim.cells;if(cells>CELLS)return false;std::vector<size_t>open(1,q);
 for(size_t z=q+1;z<layerEnd;z++){const DsDraw&x=d[z];if(!x.count)continue;if(x.kind==9||x.kind==10)break;if(x.kind!=7)continue;if(x.src){open.push_back(z);continue;}const uint64_t key=keyOf(d,z);if(carries.count(key))continue;bool apart=!(x.more&2);for(size_t y:open)apart=apart&&!touches(d[y],x,mixReach(x));/* what it stands on reaches that far around it */open.push_back(z);if(open.size()>64)break;if(!apart)continue;
  bool has=false;for(auto&o:besides)has|=o->w.key==key;if(has)continue;std::unique_ptr<Beside>n(new Beside);if(!carryPlan(d,z,key,n->w,n->sim,true,q,&left))continue;besides.push_back(std::move(n));return true;}
 return besideLayer(d,left);}
/// `n` steps of each of them, the first step of all, then the second of all. Those that are done are kept.
static void stepsOfAll(size_t n){std::vector<std::pair<Mixing*,Sim*>>v;v.push_back({&mixNow,&aheadSim});for(auto&o:besides)v.push_back({&o->w,&o->sim});
 for(auto&o:v)if(!o.first->begun){simulate(*o.second,*o.first->c,{},o.first->row,o.first->sg,o.first->on,o.first->b->x,o.first->b->y,true);o.first->begun=true;}
 ID3D11ShaderResourceView*nul[8]={};C->OMSetRenderTargets(0,0,0);C->PSSetShaderResources(0,8,nul);ID3D11SamplerState*ss[2]={sW,sC};C->CSSetSamplers(0,2,ss);ID3D11Buffer*cb[3]={cbS,cbC,cbB};C->CSSetConstantBuffers(0,3,cb);float sg=0;
 for(size_t k=0;k<n;k++){bool any=false;C->together=true;for(auto&o:v){Mixing&w=*o.first;Sim&s=*o.second;Carry&c=*w.c;if(w.at>=w.st.size())continue;any=true;if(sg!=w.sg){sg=w.sg;DsFrame f={};f.m[0]=f.m[4]=sg;const int was=old_;old_=0;cbuf(cbS,&f,false);old_=was;}
   const DsShape*r=&shp[w.row];ID3D11ShaderResourceView*sv[7]={sbv,0,0,0,0,tipOr(r[1].c0[0]),grOr(r[1].c0[1])};C->CSSetShaderResources(0,7,sv);C->CSSetShader(csM[r[1].c1[3]<-.5f],0,0);simStep(s,c,w.st[w.at],w.row,w.sg,!w.at);w.at++;}
  C->together=false;if(!any)break;C->between();}
 ID3D11UnorderedAccessView*nu[6]={};C->CSSetUnorderedAccessViews(0,6,nu,0);C->CSSetShaderResources(0,7,nul);
 for(auto&o:v)if(o.first->at>=o.first->st.size())carryKeep(*o.first);for(size_t i=0;i<besides.size();)if(besides[i]->w.at>=besides[i]->w.st.size())besides.erase(besides.begin()+(long)i);else i++;}
/// One of them is asked for itself now: it takes the first place, and goes on where it is. row: where its brush lies by now, for with each stroke that comes or goes under it the rows move.
static bool comesFirst(uint64_t key,uint32_t row){bool is=mixNow.key==key;if(!is)for(auto&o:besides)if(o->w.key==key){std::swap(mixNow,o->w);aheadSim.swap(o->sim);if(!o->w.key)o->w.st.clear();is=true;break;}if(is)mixNow.row=row;return is;}
/// What draw `q` carries, now: what is left of it when it was begun, else all of it.
static Carried carryOf(const DsDraw*d,size_t q){uint64_t key=keyOf(d,q);auto h=carries.find(key);if(h!=carries.end()){h->second->used=stamp;return h->second;}
 float*was=baseLeft;baseLeft=nullptr;Carried c;if(comesFirst(key,d[q].row&RM)){carrySteps(mixNow,aheadSim,~(size_t)0>>1);c=mixNow.c;mixNow.drop();}else{Mixing w;if(carryPlan(d,q,key,w,scratch)){carrySteps(w,scratch,~(size_t)0>>1);c=w.c;}w.drop();}baseLeft=was;return c;}
/// Goes on with what draw `q` carries for about `left` pixels, taken off it. True once it is known, or can't be.
static bool carryAhead(const DsDraw*d,size_t q,float&left){if(!d[q].count||!vbS)return true;uint64_t key=keyOf(d,q);auto h=carries.find(key);if(h!=carries.end()){h->second->used=stamp;return true;}if(aside_){baseWait=true;return false;}if(left<=0)return false;
 if(!comesFirst(key,d[q].row&RM)){float*was=baseLeft;baseLeft=&left;baseWait=false;bool ok=carryPlan(d,q,key,mixNow,aheadSim);baseLeft=was;if(!ok)return !baseWait;}
 for(auto i=besides.begin();i!=besides.end();)if(!(*i)->w.key||lookAt((*i)->w.row)!=(*i)->w.look/* its brush is not there any more: the drawing was closed, or a stroke came or went under it */)i=besides.erase(i);else ++i;while(left>0&&beside(d,q,left)){}
 // The waiting is shared, the work is not.
 float per=std::max(STEP_LEAST,(float)mixNow.c->N*mixNow.c->N);for(auto&o:besides)per+=std::max(STEP_LEAST*.5f,(float)o->w.c->N*o->w.c->N);size_t n=std::max<size_t>(1,(size_t)(std::max(left,0.f)/per));n=std::min(n,mixNow.st.size()-mixNow.at);left-=n*per;
 if(besides.empty()){if(!carrySteps(mixNow,aheadSim,n))return false;}else{stepsOfAll(n);if(mixNow.at<mixNow.st.size())return false;}mixNow.drop();return true;}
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
/// Whether the smudges of a layer that are not worked out yet take so long that the rest of it is worth a picture of its own meanwhile: a third of a second on a tablet.
static bool longMixes(const DsDraw*d,size_t a,size_t k){size_t n=0;for(size_t q=a;q<k&&n<4000;q++)if(d[q].kind==7&&!d[q].src&&d[q].count&&!carries.count(keyOf(d,q)))n+=d[q].count;return n>=4000;}
/// Whether another smudge of this layer, from `q` on, is still to be worked out.
static bool moreMixes(const DsDraw*d,size_t q,size_t end){for(size_t z=q;z<end;z++)if(d[z].kind==7&&d[z].count&&!d[z].src&&!carries.count(keyOf(d,z)))return true;return false;}
/// Nothing is being painted bit by bit: what the grounds of smudges were painted in goes.
static void basesRest(){if(mixNow.key)return;const auto oj=job;for(auto&b:bases)if(!b->busy&&!b->half&&(b->set.msT||b->set.pt.t[0])){swapset(b->set);lean();swapset(b->set);}job=oj;}
