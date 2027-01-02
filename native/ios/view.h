// Views seen before. When the view moves on, the finished picture of each layer is put aside, cut down to where it has paint. Coming back to
// exactly that view shows it again as it was; in any other view these pictures stand in, the sharpest on top, until the layer is painted.
struct OldView{id<MTLTexture>t;Box at;int ly,w,h;uint64_t key,made;float m[6];std::vector<Item>it;size_t n;uint64_t used;bool mip;size_t bytes()const{return t.allocatedSize;}bool early=false;/* painted ahead: nobody has seen it yet */bool moved=false;};static int memStep; // how short of memory the app is, see spare.h
static std::vector<OldView>olds;static uint64_t oldNo;
static uint64_t itemsKey(const std::vector<Item>&v){uint64_t h=1469598103934665603ull;for(auto&i:v)h=(h^i.id)*1099511628211ull;return h|1;}
static size_t leftMem();
static size_t oldMost(){static const char*pad=getenv("DS_OLDS");if(pad)return(size_t)atoi(pad)<<20;if(lean||memStep>1)return 0;
 size_t a=leftMem();return !TARGET_OS_IPHONE&&!a?320u<<20:tight||!a?48u<<20:std::clamp<size_t>(a/5,48u<<20,320u<<20);}
static void oldTrim(size_t most){size_t sum=0;for(auto&o:olds)sum+=o.bytes();while(sum>most&&!olds.empty()){auto i=std::min_element(olds.begin(),olds.end(),[](const OldView&a,const OldView&b){return a.used<b.used;});sum-=i->bytes();olds.erase(i);}}
/// Where paint shows: some room around it, for what a brush leaves past its own outline.
static Box paintBox(const Set&s,const float*m,const std::vector<Item>&v){Box o={0,0,0,0},r,all={0,0,s.w,s.h};for(auto&i:v)if(worldBox(m,i.b[0],i.b[1],i.b[2],i.b[3],204,s,r)){o=join(o,meet(grown(r,204),all));if(o.x0<=0&&o.y0<=0&&o.x1>=s.w&&o.y1>=s.h)break;}return o;}
/// Puts the picture of a layer aside before another view takes its place. `est`: what it costs to paint in the view that comes.
static void stow(const Set&s,int t,const float*m,float est,bool small=true){ /* small: with smaller sizes, for when it is shown much smaller */ const LState&z=s.ls[t];if((&s!=&M&&&s!=&A)||pace()<=0||!z.ok||z.soft||!z.over.empty()||!z.over2.empty()||z.made!=lostN+1||z.it.size()!=z.n||!z.n||!s.ly[t])return;float q=zoom(z.m)/zoom(m);if(est*std::max(1.f,q*q)<pace()*4)return;
 uint64_t k=itemsKey(z.it);for(auto i=olds.begin();i!=olds.end();){if(i->ly==t&&i->key==k&&!memcmp(i->m,z.m,24)&&i->w==s.w&&i->h==s.h){i->used=++oldNo;return;}
  // A layer that changed never looks like that again, short of undo; and of two pictures of nearly the same place the newer one will do.
  if(i->ly==t&&(i->key!=k||i->made!=lostN+1||i->w!=s.w||i->h!=s.h||(!memcmp(i->m,z.m,8)&&!memcmp(i->m+3,z.m+3,8)&&fabsf(i->m[2]-z.m[2])<s.w*.08f&&fabsf(i->m[5]-z.m[5])<s.h*.08f)))i=olds.erase(i);else++i;}
 Box b=paintBox(s,z.m,z.it);if(b.empty())return;size_t most=oldMost(),need=(size_t)(b.x1-b.x0)*(b.y1-b.y0)*(small?16:12)/3;if(need>most)return;oldTrim(most-need);id<MTLTexture>x=tex(b.x1-b.x0,b.y1-b.y0,PF,1,small);if(!x)return;
 id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.ly[t] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(b.x0,b.y0,0)sourceSize:MTLSizeMake(b.x1-b.x0,b.y1-b.y0,1)toTexture:x destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];
 OldView v={x,b,t,s.w,s.h,k,z.made,{},z.it,z.n,++oldNo,small};memcpy(v.m,z.m,24);v.early=&s==&A;v.moved=z.moved;olds.push_back(std::move(v));}
static std::vector<Item>itemsOf(const DsDraw*d,size_t a,size_t k){std::vector<Item>v;v.reserve(k-a);for(size_t q=a;q<k;q++)v.push_back(item(d,q));return v;}
static bool haveOld(int t){for(auto&o:olds)if(o.ly==t)return true;return false;}
/// Shows a layer as it was in exactly this view. True when there was such a picture.
static bool seenAgain(Set&s,int t,const float*m,const std::vector<Item>&now,uint64_t key){if(&s!=&M)return false;for(auto&o:olds)if(o.ly==t&&o.key==key&&o.made==lostN+1&&o.w==s.w&&o.h==s.h&&!memcmp(o.m,m,24)){o.used=++oldNo;o.early=false;id<MTLRenderCommandEncoder>e=onto(s.ly[t],false);[e endEncoding];
  id<MTLBlitCommandEncoder>c=[cmd() blitCommandEncoder];[c copyFromTexture:o.t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(o.at.x1-o.at.x0,o.at.y1-o.at.y0,1)toTexture:s.ly[t] destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(o.at.x0,o.at.y0,0)];[c endEncoding];
  LState&z=s.ls[t];z.it=now;z.n=now.size();z.made=lostN+1;memcpy(z.m,m,24);z.ok=true;z.soft=0;z.moved=o.moved;z.half=false;z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t]=true;if(s.job==t)s.job=-1;return true;}return false;}
/// Whether all of the screen in view `now` was on it in view `was`.
static bool inside(const float*was,const float*now,const Set&s){float w[8];warp(was,now,w);for(int i=0;i<4;i++){float x=i&1?s.w:0,y=i&2?s.h:0,u=w[0]*x+w[1]*y+w[2],v=w[4]*x+w[5]*y+w[6];if(u<-.5f||v<-.5f||u>s.w+.5f||v>s.h+.5f)return false;}return true;}
/// Lays what older views show of a layer over the stand-in in s.ly[t], the sharpest last. `base`: zoom of what is there. Tells how sharp all of the view is now, 1 being as sharp as painted.
static float standIns(Set&s,int t,const float*m,uint64_t key,float base,Box in={0,0,1<<20,1<<20}){float v=zoom(m),full=base;std::vector<OldView*>u;for(auto&o:olds)if(o.ly==t&&o.key==key&&o.made==lostN+1&&zoom(o.m)>base*1.1f&&zoom(o.m)<v*12)u.push_back(&o);std::sort(u.begin(),u.end(),[](const OldView*a,const OldView*b){return zoom(a->m)<zoom(b->m);});
 for(auto*o:u){float inv[8];warp(m,o->m,inv);float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;for(int i=0;i<4;i++){float x=i&1?o->at.x1:o->at.x0,y=i&2?o->at.y1:o->at.y0,a=inv[0]*x+inv[1]*y+inv[2],b=inv[4]*x+inv[5]*y+inv[6];x0=std::min(x0,a);x1=std::max(x1,a);y0=std::min(y0,b);y1=std::max(y1,b);}
  Box r=meet({(int)floorf(std::max(x0,-1.f)),(int)floorf(std::max(y0,-1.f)),(int)ceilf(std::min(x1,s.w+1.f)),(int)ceilf(std::min(y1,s.h+1.f))},meet({0,0,s.w,s.h},in));bool all=inside(o->m,m,s);if(all)full=std::max(full,zoom(o->m));if(r.empty())continue;o->used=++oldNo;
  if(o->mip&&zoom(o->m)>v*1.4f){mips(o->t);o->mip=false;}float w[16]={1};w[3]=1;warp(o->m,m,w+4);w[6]-=o->at.x0;w[10]-=o->at.y0;id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);[e setFragmentBytes:w length:64 atIndex:2];[e setFragmentTexture:o->t atIndex:0];[e setScissorRect:rect(r)];quad(e,pFin2);[e endEncoding];}
 return std::min(1.f,full/v);}
/// Whether views seen before have all of the screen as it is now, however blurred.
static bool covered(const Set&s,int t,const float*m,uint64_t key,Box b,float least);
static bool seenWhole(const Set&s,int t,const float*m,uint64_t key){static const bool off=getenv("DS_NOOWN");return !off&&covered(s,t,m,key,{0,0,s.w,s.h},0);}
/// Whether an older view shows all of `b` at least `least` times as sharp as this one asks for.
static bool covered(const Set&s,int t,const float*m,uint64_t key,Box b,float least){float v=zoom(m)*least;for(auto&o:olds)if(o.ly==t&&o.key==key&&o.made==lostN+1&&zoom(o.m)>=v){float w[8];warp(o.m,m,w);bool in=true;for(int i=0;i<4&&in;i++){float x=i&1?b.x1:b.x0,y=i&2?b.y1:b.y0,p=w[0]*x+w[1]*y+w[2],q=w[4]*x+w[5]*y+w[6];in=p>=-.5f&&q>=-.5f&&p<=s.w+.5f&&q<=s.h+.5f;}if(in)return true;}return false;}
