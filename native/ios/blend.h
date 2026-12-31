// What a finished mixing or smudging stroke carries is worked out once, step by step along it. A long one takes the chip of an older iPad half a
// second, so it is done a bit every frame: the canvas and the brush stay as they are in between, the steps and their order are the same.
#pragma once
/// A stroke whose steps are under way: up to `at` they are done.
struct Mixing{uint64_t key=0,used=0;Carried c;Sim sim;std::vector<Step>st;size_t at=0;uint32_t row=0;float sg=0;std::shared_ptr<Base>b;id<MTLTexture>on;};static Mixing mixNow;
/// Sets out the steps of a stroke. False when there is nothing to carry, or (baseWait) when what lies under it is not painted yet.
static bool carryPlan(const DsDraw*d,size_t q,uint64_t key,Mixing&w){
 const DsDraw&x=d[q];if(x.start+(size_t)x.count>nS)return false;const DsVtx*v=pointsAt(x.start,x.count);std::vector<Step>st;steps(v,x.count,0,st,parts(x.row&0x3fffffff));if(st.empty())return false;
 uint32_t row=x.row&0x3fffffff;const DsShape&X=rows()[row+4];auto c=std::make_shared<Carry>();float sg=X.c1[3];int N=(int)X.c1[2],o[4];c->f=1;for(;;){cellBox(x,sg,N,o);int W=4096/N;if((size_t)(o[2]-o[0])*(o[3]-o[1])<=CELLS&&o[2]-o[0]<=8192&&o[3]-o[1]<=8192&&(st.back().state/W+1)*N<=8192)break;if(N<=16)break;N/=2;sg/=2;c->f/=2;}
 if(o[2]-o[0]>8192)o[2]=o[0]+8192;if(o[3]-o[1]>8192)o[3]=o[1]+8192;
 auto b=baseOf(d,q,sg,o,layerEnd);if(!b)return false;c->rough=b->rough;c->way.assign(v,v+x.count);int S=st.back().state+1;c->N=N;c->cols=std::min(S,4096/N);c->t=squares(c->cols*N,std::min(8192,((S-1)/c->cols+1)*N));if(!c->t||!prepSim(w.sim,o[0],o[1],o[2]-o[0],o[3]-o[1]))return false;
 w.key=key;w.used=stamp;w.c=c;w.st=std::move(st);w.at=0;w.row=row;w.sg=sg;w.b=b;w.on=met(*b,d,q);return true;}
#if !TARGET_OS_IPHONE
/// DS_TWICE=1 keeps what every stroke carried the first time, and tells when it comes out another way later: it has to be the same, whenever it is worked out.
static std::vector<uint8_t>readT(id<MTLTexture>t){size_t w=t.width,h=t.height,z=t.pixelFormat==PF?4:4;id<MTLBuffer>b=[D newBufferWithLength:w*h*z options:MTLResourceStorageModeShared];id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*z destinationBytesPerImage:w*h*z];[e endEncoding];finish();const uint8_t*p=(const uint8_t*)b.contents;return{p,p+w*h*z};}
struct Once{std::vector<uint8_t>c,b;int x=0,y=0,w=0,h=0,N=0,cols=0,last=0,no=0;bool rough=false;float sg=0;};static std::map<uint64_t,Once>once_;
static void carryTwice(const Mixing&w){static const bool on=getenv("DS_TWICE");if(!on)return;Once n;n.N=w.c->N;n.cols=w.c->cols;n.last=w.c->last;n.rough=w.c->rough;n.sg=w.sg;n.x=w.b->x;n.y=w.b->y;n.w=w.b->w;n.h=w.b->h;n.c=readT(w.c->t);n.b=readT(w.on);auto h=once_.find(w.key);if(h==once_.end()){n.no=(int)once_.size();once_[w.key]=std::move(n);return;}
 const Once&o=h->second;size_t d=0,under=0;int most=0,mostU=0;for(int s=0;s<=n.last;s++)for(int j=0;j<n.N;j++)for(int i=0;i<n.N*4;i++){size_t a=((size_t)(s/n.cols*n.N+j)*n.cols*n.N+s%n.cols*n.N)*4+i;if(a<n.c.size()&&a<o.c.size()&&n.c[a]!=o.c[a]){d++;most=std::max(most,abs(n.c[a]-o.c[a]));}}
 int x0=std::max({o.x,n.x,w.sim.x}),y0=std::max({o.y,n.y,w.sim.y}),x1=std::min({o.x+o.w,n.x+n.w,w.sim.x+w.sim.w}),y1=std::min({o.y+o.h,n.y+n.h,w.sim.y+w.sim.h});for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)for(int c=0;c<4;c++){int a=n.b[((size_t)(y-n.y)*n.w+x-n.x)*4+c],b=o.b[((size_t)(y-o.y)*o.w+x-o.x)*4+c];if(a!=b){under++;mostU=std::max(mostU,abs(a-b));}}
 printf("TWICE smudge %d row %u: carries %zu other values, most %d; what lay under it %zu other, most %d; the ground then %d,%d %dx%d rough %d, now %d,%d %dx%d rough %d, scale %.3f\n",o.no,w.row,d,most,under,mostU,o.x,o.y,o.w,o.h,o.rough,n.x,n.y,n.w,n.h,n.rough,w.sg);}
#else
static void carryTwice(const Mixing&){}
#endif
/// The next `n` steps; true when those were the last, and what is carried is kept.
static bool carrySteps(Mixing&w,size_t n){size_t e=std::min(w.st.size(),w.at+n);if(e>w.at)simulate(w.sim,*w.c,std::vector<Step>(w.st.begin()+w.at,w.st.begin()+e),w.row,w.sg,w.on,w.b->x,w.b->y,!w.at);work+=(e-w.at)*std::max(500.f,(float)w.c->N*w.c->N);w.at=e;if(e<w.st.size())return false;w.c->used=stamp;carryTwice(w);carries[w.key]=w.c;lighten(~(size_t)0,w.c.get());return true;}
static uint64_t nothingK,nothingAt; // a stroke that has nothing to carry, and when that was found
static Carried carryOf(const DsDraw*d,size_t q){uint64_t key=keyOf(d,q);if(Carried h=carriedBy(key)){h->used=stamp;rough|=h->rough;return h;}
 float*was=baseLeft;baseLeft=nullptr;Carried c;if(mixNow.key==key){Mixing w=std::move(mixNow);mixNow={};carrySteps(w,~(size_t)0>>1);c=w.c;}
 else{Mixing w;w.sim=std::move(scratch);scratch=Sim{};if(carryPlan(d,q,key,w)){carrySteps(w,~(size_t)0>>1);c=w.c;}scratch=std::move(w.sim);}
 baseLeft=was;if(c)rough|=c->rough;return c;}
/// Goes on with what draw `q` carries for about `left` pixels, taken off it. True once it is known, or can't be.
static bool carryAhead(const DsDraw*d,size_t q,float&left){if(!d[q].count||!vbS)return true;uint64_t key=keyOf(d,q);if(carriedBy(key))return true;if(left<=0)return false;
 if(mixNow.key!=key){Mixing w;float*was=baseLeft;baseLeft=&left;baseWait=false;bool ok=carryPlan(d,q,key,w);baseLeft=was;if(!ok){bool wait=baseWait;if(!wait){nothingK=key;nothingAt=stamp;}return !wait;}mixNow=std::move(w);}
 mixNow.used=stamp;float per=std::max(500.f,(float)mixNow.c->N*mixNow.c->N);size_t n=std::max<size_t>(1,(size_t)(std::max(left,0.f)/per)); /* never less than one, but no more than its share: a step of a wide brush is a lot */ n=std::min(n,mixNow.st.size()-mixNow.at);left-=n*per;if(work>slice())breathe();if(!carrySteps(mixNow,n))return false;mixNow={};return true;}
