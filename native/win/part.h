// What was cut, rubbed out or undone is mostly a small part of a layer. That part alone is painted again, and a layer where nothing changed not at all: as on the
// iPad (differs() and `only` in host_ios.mm). Without it every cut made a heavy layer start over, and nothing of it was seen until the pen was lifted.
// Only for layers that are too much for one frame: the others are painted whole, as ever.
#pragma once
/// What is on the picture of a layer, told apart by everything that says how it looks and where it lies.
struct Item{uint64_t id;float b[4];};static std::vector<Item>items[MAXL];
static void itemsGone(){for(auto&v:items)v.clear();}
static Item itemOf(const DsDraw*d,size_t q){const DsDraw&x=d[q];Item o={hash(&x,sizeof x,x.kind==7?keyOf(d,q):idAt(d,q)),{x.x0,x.y0,x.x1,x.y1}};return o;}
static void grow(D3D11_RECT&r,LONG p){r.left=std::max<LONG>(0,r.left-p);r.top=std::max<LONG>(0,r.top-p);r.right=std::min((LONG)tw,r.right+p);r.bottom=std::min((LONG)th,r.bottom+p);}
/// Where the picture with `was` on it differs from one with `now`: empty when nowhere. False when that can't be told, for what stayed has another order.
static bool differs(const std::vector<Item>&was,const std::vector<Item>&now,const float*m,D3D11_RECT&o){std::vector<uint64_t>p,q,u,v;for(auto&i:was)p.push_back(i.id);for(auto&i:now)q.push_back(i.id);std::sort(p.begin(),p.end());std::sort(q.begin(),q.end());o={(LONG)tw,(LONG)th,0,0};
 auto add=[&](const Item&i){D3D11_RECT r;if(!screenBox(m,i.b[0],i.b[1],i.b[2],i.b[3],r))return;grow(r,8);o.left=std::min(o.left,r.left);o.top=std::min(o.top,r.top);o.right=std::max(o.right,r.right);o.bottom=std::max(o.bottom,r.bottom);};
 for(auto&i:was)if(std::binary_search(q.begin(),q.end(),i.id))u.push_back(i.id);else add(i);for(auto&i:now)if(std::binary_search(p.begin(),p.end(),i.id))v.push_back(i.id);else add(i);return u==v;}
/// Rough work for draw `x` when only that part is painted.
static float partCost(const DsDraw&x,const float*m){D3D11_RECT r;if(!x.count||x.kind==8||!screenBox(m,x.x0,x.y0,x.x1,x.y1,r)||!inPart(r))return 0;if(x.kind!=4&&x.kind!=5)return drawCost(x,m);const float z=fabsf(m[0]*m[4]-m[1]*m[3]),all=std::max(1.f,(x.x1-x.x0)*(x.y1-x.y0)*z);
 if(x.kind==4)partOf(x.row,m,r);const float in=(float)std::max<LONG>(0,r.right-r.left)*std::max<LONG>(0,r.bottom-r.top);return x.cost*256.f*z*std::min(1.f,in/all)+x.count*40.f+in*2+60000;}
/// Brings the picture of layer `t` up to date, draws a to c of `d`, when only a part of it changed and that is no more than `left`. False: paint it whole.
#ifndef _WIN32
static const float MEND=3e7f;
/// A box `r` of layer `t` that is painted anew in a picture of its own, hardly larger, some of it every frame; the layer shows what it was until that is done. Every stroke that is
/// kept within an outline goes over all of its picture several times: over the whole screen a small cut through a hundred of them took 0.8 s. Moved by whole dots, so it comes out
/// the same. `was`: what lies on the layer until then.
static struct Mini{TS set={};int t=-1;UINT at=0,n=0;LONG X=0,Y=0;D3D11_RECT r={};float m[6];ID3D11Texture2D*on=0;std::vector<Item>was;bool owed=false;/* a strip that came into sight, see win/shift.h */}mini;static void oweDone(int t);
/// Goes on with it for about `left` pixels.
static void miniStep(const DsFrame*f,const DsDraw*d,UINT a,UINT c,float&left,bool&changed){Mini&w=mini;const auto oj=job;swapset(w.set);
 DsFrame g=*f;g.m[2]-=(float)w.X;g.m[5]-=(float)w.Y;g.w=(float)tw;g.h=(float)th;part={w.r.left-w.X,w.r.top-w.Y,w.r.right-w.X,w.r.bottom-w.Y};partly=true;again(&g);if(w.at)onward();else begin(0,0,0);bool on=false;
 while(a+w.at<c&&(left>0||(on&&holdOn(d,a+w.at,c)))){const UINT q=a+w.at,e=(UINT)portion(d,q,c,g.m,left);drawRun(&g,d,q,e);w.at=e-a;on=true;}
 const bool done=a+w.at>=c;if(done){finish(ex.backT);D3D11_BOX b={(UINT)part.left,(UINT)part.top,0,(UINT)part.right,(UINT)part.bottom,1};C->CopySubresourceRegion(w.on,0,w.r.left,w.r.top,0,ex.backT,0,&b);}
 partly=false;swapset(w.set);job=oj;again(f);if(done){ls[w.t].due=changed=true;const int t=w.t;w.t=-1;w.was.clear();if(w.owed)oweDone(t);}else pending=true;}
/// Begins with it. False: not possible, or it would not be less than all of the layer.
static bool miniFits(const DsFrame*f,const DsDraw*d,UINT a,UINT c,const D3D11_RECT&r,LONG&p,LONG*X=0,LONG*Y=0,UINT*w=0,UINT*h=0);
static bool miniBegin(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,const D3D11_RECT&r){if(mini.t>=0&&mini.t!=t)return false;LONG p,X,Y;UINT w,h;if(!miniFits(f,d,a,c,r,p,&X,&Y,&w,&h))return false;
 const auto oj=job;swapset(mini.set);if(tw!=w||th!=h||!msR||!dsV){tw=w;th=h;drop();texs(false);}resolved(ex.backT,ex.backV);const bool ok=msR&&dsV&&ex.backT&&ex.backV;swapset(mini.set);job=oj;if(!ok)return false;
 mini.t=t;mini.at=0;mini.n=c-a;mini.X=X;mini.Y=Y;mini.r=r;memcpy(mini.m,f->m,24);mini.on=lyT[t];mini.was=items[t];mini.owed=false;return true;}
/// Whether it can be done, and in what box: `p` more than what is wanted on all sides.
static bool miniFits(const DsFrame*f,const DsDraw*d,UINT a,UINT c,const D3D11_RECT&r,LONG&p,LONG*oX,LONG*oY,UINT*ow,UINT*oh){
 p=16;for(UINT q=a;q<c;q++){const DsDraw&x=d[q];D3D11_RECT v;if(!x.count||x.kind==8||!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v)||!inPart(v))continue;if(x.kind==7||x.kind==9||x.kind==GROUND)return false;
  if(x.kind==4){if(x.row>>31)return false;p=std::max(p,16+(LONG)ceilf(std::max(0.f,shp[(x.row&RM)+2].c1[3])*sqrtf(fabsf(f->m[0]*f->m[4]-f->m[1]*f->m[3]))*.2f));}}
 p+=2;const LONG X=std::max<LONG>(0,r.left-p),Y=std::max<LONG>(0,r.top-p);const UINT w=std::min<UINT>(tw,(UINT)(std::min<LONG>(tw,r.right+p)-X+255)&~255u),h=std::min<UINT>(th,(UINT)(std::min<LONG>(th,r.bottom+p)-Y+255)&~255u);if((float)w*h>tw*(float)th*.5f)return false;if(oX){*oX=X;*oY=Y;*ow=w;*oh=h;}return true;}
/// Every frame, before anything else is done to layer `t`. True: its picture has to be looked at again, as when the app says that it changed.
static bool miniGoes(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,bool dirty,bool all,float&left,bool&changed){Mini&w=mini;if(w.t!=t)return false;LState&z=ls[t];
 if(w.owed&&(all||dirty||!z.ok||w.on!=lyT[t]||c-a!=w.n||memcmp(w.m,f->m,24))){w.t=-1;return dirty;} // the strip is begun anew, where it lies then
 if(all||!z.ok||w.on!=lyT[t]||items[t].size()!=w.n){w.t=-1;items[t].clear();z.ok=false;return false;}
 if(memcmp(w.m,f->m,24)){w.t=-1;items[t].clear();z.n=0;z.m[2]+=1e-3f;return dirty;}/* the view moved on: what is there goes along until all is painted, and is not kept for later */
 if(dirty||c-a!=w.n){w.t=-1;z.n=(UINT)w.was.size();items[t]=std::move(w.was);return true;}
 if(left>0)miniStep(f,d,a,c,left,changed);else pending=true;return false;}
#define CUT ((float)(r.right-r.left)*(r.bottom-r.top)*2+2e5f)
#else
static const float MEND=0;
static bool miniGoes(const DsFrame*,const DsDraw*,UINT,UINT,int,bool,bool,float&,bool&){return false;}
#define CUT (tw*(float)th)
#endif
static bool mendPart(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,float&left,bool&changed){LState&z=ls[t];if(!z.ok||memcmp(z.m,f->m,24)||items[t].size()!=z.n)return false;
 float est=0;for(UINT q=a;q<c;q++){est+=drawCost(d[q],f->m);if(d[q].kind==9)return false;}const bool light=est<=left&&!unknownMix(d,a,c);
#ifdef _WIN32
 if(light)return false;
#endif
 float all=est;for(UINT q=a;q<c;q++)if(d[q].kind==8)all+=cutCost();
 std::vector<Item>now;now.reserve(c-a);for(UINT q=a;q<c;q++)now.push_back(itemOf(d,q));D3D11_RECT r;if(!differs(items[t],now,f->m,r))return false;if(light&&r.right>r.left&&r.bottom>r.top)return false;/* nothing of it changed: that is less still */
 if(r.right>r.left&&r.bottom>r.top){if(unknownMix(d,a,c))return false;part=r;partly=true;struct Off{~Off(){partly=false;}}off;est=0;for(UINT q=a;q<c;q++){est+=partCost(d[q],f->m);D3D11_RECT v;if(d[q].kind==8&&screenBox(f->m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,v)&&inPart(v))est+=CUT;}
  // On a tablet one picture that takes a little longer is far better than all of the layer once more, which takes seconds.
#ifndef _WIN32
  // In its small picture a part costs far less than this says: measured 0.3 s for what takes 1.8 s when all is painted.
  if(est<all*1.2f&&miniBegin(f,d,a,c,t,r)){partly=false;z.n=c-a;items[t]=std::move(now);if(job.t==t)job.t=-1;if(left>0)miniStep(f,d,a,c,left,changed);else pending=true;return true;}
#endif
  {if(est>std::max(left,MEND))return false;
  resolved(ex.backT,ex.backV);if(!ex.backT)return false;left-=est;again(f);begin(0,0,0);drawRun(f,d,a,c);finish(ex.backT);D3D11_BOX b={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(lyT[t],0,r.left,r.top,0,ex.backT,0,&b);z.due=changed=true;}}
 z.n=c-a;items[t]=std::move(now);if(job.t==t)job.t=-1;return true;}
/// Keeps what is on a layer that is up to date. Draws that were there already stay as they are until the app says that it changed.
static void noteItems(const DsDraw*d,UINT a,UINT c,int t){auto&v=items[t];v.resize(std::min<size_t>(v.size(),c-a));for(UINT q=a+(UINT)v.size();q<c;q++)v.push_back(itemOf(d,q));}
