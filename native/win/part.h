// What was cut, rubbed out or undone is mostly a small part of a layer. That part alone is painted again, and a layer where nothing changed not at all: as on the
// iPad (differs() and `only` in host_ios.mm). Without it every cut made a heavy layer start over, and nothing of it was seen until the pen was lifted.
// Only for layers that are too much for one frame: the others are painted whole, as ever.
#pragma once
/// What is on the picture of a layer, told apart by everything that says how it looks and where it lies.
struct Item{uint64_t id;float b[4];bool all=false;/* a smudge: it takes paint along, so it changes as a whole */bool mix=false;int pool=-1;uint32_t gen=0;uint64_t dry=0;float at[3]={};/* wet paint: its pool, how often that had changed, what it is besides, and where its cells lie. dry of a smudge: what it is itself, whatever lies under it */};static std::vector<Item>items[MAXL];
static void itemsGone(){for(auto&v:items)v.clear();}
/// While something is rubbed out the app says where: all that changed lies in that box of the drawing. A line that is cut is another line then, and its whole box was painted
/// again for every picture, with all that lies in it: in a full layer that was the page, and the eraser lagged. now: said for this frame; any, b: since the layer was last up to
/// date; bad: something else changed as well. rough, r: what was only painted in part so far. It is painted as a whole once the hand is up, so nothing depends on this in the end.
struct Spot{bool any=false,bad=false,rough=false,wet=false,waits=false;double waitAt=0;/* waits: it still shows what it was, for a smudge that changed is being worked out first *//* wet: what running water changed was painted in part, last at wetAt, and has to be painted as a whole once it is still: where a box ends the rim of a line can be a trace harder. wr: where */double wetAt=0;D3D11_RECT wr={};float b[4]={};D3D11_RECT r={};float m[6]={};};static Spot spots[MAXL];static struct{bool on=false,up=false;float b[4]={};}spotNext,spotNow;
static void joinBox(bool had,float*o,const float*b){for(int k=0;k<2;k++){o[k]=had?std::min(o[k],b[k]):b[k];o[k+2]=had?std::max(o[k+2],b[k+2]):b[k+2];}}
/// Nothing: the hand is up. Said, for the last move may come with the same frame.
API void ds_spot(const float*b,size_t n){if(n<4){spotNext.up=true;return;}joinBox(spotNext.on,spotNext.b,b);spotNext.on=true;}
static void spotFrame(){spotNow=spotNext;spotNow.on&=!spotNow.up;spotNext.on=spotNext.up=false;}
/// Whether the picture of layer t (-1: of any) is only right where the eraser was, or shows smudges with the paint they carried before: it is not to be kept for later.
static bool roughAt(int t){if(t>=0)return spots[t].rough||spots[t].wet||spots[t].waits;for(auto&s:spots)if(s.rough||s.wet||s.waits)return true;return false;}
/// Whether the water of layer t has come to rest, and what it changed is to be painted as a whole. Until then the app is kept awake for it.
static bool stillNow(int t){Spot&s=spots[t];if(!s.wet)return false;if(nowms()-s.wetAt>250)return true;pending=true;return false;}
static void spotDone(int t){spots[t].any=spots[t].bad=spots[t].waits=false;}static void spotGone(int t){spots[t]=Spot{};}
static uint64_t rubOf(const DsDraw*d,size_t q){return hash(&d[q],sizeof d[q],idAt(d,q));}
static Item itemOf(const DsDraw*d,size_t q){const DsDraw&x=d[q];Item o={hash(&x,sizeof x,x.kind==7?keyOf(d,q):idAt(d,q)),{x.x0,x.y0,x.x1,x.y1},x.kind==7||x.kind==9||x.kind==GROUND,x.kind==7};
 if(o.mix)o.dry=rubOf(d,q);
 if(x.kind==2||x.kind==6){const DsShape&s=shp[x.row&RM];if(s.mat>15.5f&&s.mat<16.5f){uint32_t k[sizeof(DsShape)*6/4];memcpy(k,&s,sizeof k);k[offsetof(DsShape,seed)/4]=0;/* only says that the water moved */const uint32_t w[4]={x.kind,x.ver,x.count,x.ver?0:x.start};o.pool=(int)(s.follow+.5f);o.gen=poolGen(s);o.dry=hash(k,sizeof k,hash(w,16,hash(&x.x0,16,x.more|(uint64_t)(x.row&~RM)<<8)));o.at[0]=s.c0[0];o.at[1]=s.c0[1];o.at[2]=s.c0[2];}}
 return o;}
/// Where a pool changed between two times, in the drawing. Water runs on for a while after a stroke: with something painted over it all of the layer was painted again each time.
/// False when that is not known any more.
static bool waterBox(const Item&i,uint32_t from,uint32_t to,float*o){if(i.pool<0||(size_t)i.pool>=ripples.size())return false;if(from>to)std::swap(from,to);int b[4]={1<<30,1<<30,0,0};uint32_t n=0;for(auto&r:ripples[i.pool])if(r.gen>from&&r.gen<=to){n++;if(r.x1<=r.x0||r.y1<=r.y0)continue;b[0]=std::min(b[0],r.x0);b[1]=std::min(b[1],r.y0);b[2]=std::max(b[2],r.x1);b[3]=std::max(b[3],r.y1);}
 if(n!=to-from)return false;if(b[2]<=b[0]){for(int k=0;k<4;k++)o[k]=0;return true;}/* the colour of a dot goes by the cells around it as well */for(int k=0;k<4;k++)o[k]=(i.at[k&1]+(float)b[k]+(k<2?-3.f:3.f))*i.at[2];return true;}
static void grow(D3D11_RECT&r,LONG p){r.left=std::max<LONG>(0,r.left-p);r.top=std::max<LONG>(0,r.top-p);r.right=std::min((LONG)tw,r.right+p);r.bottom=std::min((LONG)th,r.bottom+p);}
#include "lend.h"
/// Where the picture with `was` on it differs from one with `now`: empty when nowhere. False when that can't be told, for what stayed has another order.
static bool differs(const std::vector<Item>&was,const std::vector<Item>&now,const float*m,D3D11_RECT&o,const float*spot=0,D3D11_RECT*whole=0,bool lent=false/* smudges carry what they did */,bool*wet=0,D3D11_RECT*wetAll=0/* only the water moved in some: all of those */){D3D11_RECT in={};bool seen=true;if(spot){seen=screenBox(m,spot[0],spot[1],spot[2],spot[3],in);if(seen)grow(in,6);*whole={(LONG)tw,(LONG)th,0,0};}std::vector<uint64_t>p,q,u,v;for(auto&i:was)p.push_back(i.id);for(auto&i:now)q.push_back(i.id);std::sort(p.begin(),p.end());std::sort(q.begin(),q.end());o={(LONG)tw,(LONG)th,0,0};
 std::map<uint64_t,uint32_t>wetWas,wetNow;for(auto&i:was)if(i.pool>=0)wetWas[i.dry]=i.gen;for(auto&i:now)if(i.pool>=0)wetNow[i.dry]=i.gen;
 auto add=[&](const Item&i){D3D11_RECT r;if(!screenBox(m,i.b[0],i.b[1],i.b[2],i.b[3],r))return;grow(r,8);
  if(i.pool>=0){auto a=wetWas.find(i.dry),b=wetNow.find(i.dry);float w[4];if(a!=wetWas.end()&&b!=wetNow.end()&&waterBox(i,a->second,b->second,w)){if(wet){*wetAll=*wet?D3D11_RECT{std::min(wetAll->left,r.left),std::min(wetAll->top,r.top),std::max(wetAll->right,r.right),std::max(wetAll->bottom,r.bottom)}:r;*wet=true;}D3D11_RECT v;if(!screenBox(m,w[0],w[1],w[2],w[3],v))return;grow(v,3);r={std::max(r.left,v.left),std::max(r.top,v.top),std::min(r.right,v.right),std::min(r.bottom,v.bottom)};if(r.right<=r.left||r.bottom<=r.top)return;}}
  if(spot){*whole={std::min(whole->left,r.left),std::min(whole->top,r.top),std::max(whole->right,r.right),std::max(whole->bottom,r.bottom)};if(!i.all||(i.mix&&lent)){if(!seen)return;r={std::max(r.left,in.left),std::max(r.top,in.top),std::min(r.right,in.right),std::min(r.bottom,in.bottom)};if(r.right<=r.left||r.bottom<=r.top)return;}}o.left=std::min(o.left,r.left);o.top=std::min(o.top,r.top);o.right=std::max(o.right,r.right);o.bottom=std::max(o.bottom,r.bottom);};
 for(auto&i:was)if(std::binary_search(q.begin(),q.end(),i.id))u.push_back(i.id);else add(i);for(auto&i:now)if(std::binary_search(p.begin(),p.end(),i.id))v.push_back(i.id);else add(i);return u==v;}
/// Rough work for draw `x` when only that part is painted.
static float partCost(const DsDraw&x,const float*m){D3D11_RECT r;if(!x.count||x.kind==8||!screenBox(m,x.x0,x.y0,x.x1,x.y1,r)||!inPart(r))return 0;if(x.kind!=4&&x.kind!=5)return drawCost(x,m);const float z=fabsf(m[0]*m[4]-m[1]*m[3]),all=std::max(1.f,(x.x1-x.x0)*(x.y1-x.y0)*z);
 if(x.kind==4)partOf(x.row,m,r);const float in=(float)std::max<LONG>(0,r.right-r.left)*std::max<LONG>(0,r.bottom-r.top);return x.cost*256.f*z*std::min(1.f,in/all)+x.count*40.f+in*2+60000;}
/// Brings the picture of layer `t` up to date, draws a to c of `d`, when only a part of it changed and that is no more than `left`. False: paint it whole.
static const float MEND=3e7f;
/// Works out the smudges among these that are not known yet, a bit every frame for about `left`. True once all of them are. In a group with a ground of its own that is done along with the group.
static int unknownMixes(const DsDraw*d,UINT a,UINT c){int n=0;for(UINT q=a;q<c;q++)n+=d[q].kind==7&&d[q].count&&!d[q].src&&!carries.count(keyOf(d,q));return n;}
static bool knowMixes(const DsFrame*f,const DsDraw*d,UINT a,UINT c,float&left){bool all=true;baseRoomy=true;for(UINT q=a;q<c&&all;q++){if(d[q].kind==10)q=(UINT)pastGround(d,q,c)-1;else if(d[q].kind==7&&d[q].count&&!d[q].src)all=carryAhead(d,q,left);}baseRoomy=false;again(f);return all;}
/// A box `r` of layer `t` that is painted anew in a picture of its own, hardly larger, some of it every frame; the layer shows what it was until that is done. Every stroke that is
/// kept within an outline goes over all of its picture several times: over the whole screen a small cut through a hundred of them took 0.8 s. Moved by whole dots, so it comes out
/// the same. `was`: what lies on the layer until then.
static struct Mini{TS set={};int t=-1;UINT at=0,n=0;LONG X=0,Y=0;D3D11_RECT r={};float m[6];ID3D11Texture2D*on=0;std::vector<Item>was;bool owed=false;/* a strip that came into sight, see win/shift.h */}mini;static void oweDone(int t);
/// Goes on with it for about `left` pixels.
static void miniStep(const DsFrame*f,const DsDraw*d,UINT a,UINT c,float&left,Changed&changed){Mini&w=mini;const auto oj=job;swapset(w.set);
 DsFrame g=*f;g.m[2]-=(float)w.X;g.m[5]-=(float)w.Y;g.w=(float)tw;g.h=(float)th;part={w.r.left-w.X,w.r.top-w.Y,w.r.right-w.X,w.r.bottom-w.Y};partly=true;again(&g);if(w.at)onward();else begin(0,0,0);bool on=false;
 while(a+w.at<c&&(left>0||(on&&holdOn(d,a+w.at,c)))){const UINT q=a+w.at,e=(UINT)portion(d,q,c,g.m,left);drawRun(&g,d,q,e);w.at=e-a;on=true;}
 const bool done=a+w.at>=c;if(done){finish(ex.backT);D3D11_BOX b={(UINT)part.left,(UINT)part.top,0,(UINT)part.right,(UINT)part.bottom,1};C->CopySubresourceRegion(w.on,0,w.r.left,w.r.top,0,ex.backT,0,&b);}
 partly=false;swapset(w.set);job=oj;again(f);if(done){ls[w.t].due=true;changed.spot(w.t,w.r);const int t=w.t;if(!w.owed)spotDone(t);w.t=-1;w.was.clear();if(w.owed)oweDone(t);}else pending=true;}
static void wholeLayer(int t,bool keep); // a part of it is only painted in a picture that has all of it, see win/fit.h
/// Begins with it. False: not possible, or it would not be less than all of the layer.
static bool miniFits(const DsFrame*f,const DsDraw*d,UINT a,UINT c,const D3D11_RECT&r,LONG&p,LONG*X=0,LONG*Y=0,UINT*w=0,UINT*h=0);
static bool miniBegin(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,const D3D11_RECT&r){if(mini.t>=0&&mini.t!=t)return false;LONG p,X,Y;UINT w,h;if(!miniFits(f,d,a,c,r,p,&X,&Y,&w,&h))return false;
 const auto oj=job;swapset(mini.set);if(tw!=w||th!=h||!msR||!dsV){tw=w;th=h;drop();texs(false);}resolved(ex.backT,ex.backV);const bool ok=msR&&dsV&&ex.backT&&ex.backV;swapset(mini.set);job=oj;if(!ok)return false;
 wholeLayer(t,true);if(!lyT[t])return false;mini.t=t;mini.at=0;mini.n=c-a;mini.X=X;mini.Y=Y;mini.r=r;memcpy(mini.m,f->m,24);mini.on=lyT[t];mini.was=items[t];mini.owed=false;return true;}
/// Whether it can be done, and in what box: `p` more than what is wanted on all sides.
static bool miniFits(const DsFrame*f,const DsDraw*d,UINT a,UINT c,const D3D11_RECT&r,LONG&p,LONG*oX,LONG*oY,UINT*ow,UINT*oh){
 p=16;for(UINT q=a;q<c;q++){const DsDraw&x=d[q];D3D11_RECT v;if(!x.count||x.kind==8||!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v)||!inPart(v))continue;if(x.kind==9||x.kind==GROUND)return false;if(x.kind==7){if(unknownMix(d,q,q+1))return false;continue;}/* a smudge that is worked out carries its paint along on a grid of the drawing: laid down it is like any other stroke. One in sight made every push of the page paint all of its layer */
  if(x.kind==4){if(x.row>>31)return false;p=std::max(p,16+(LONG)ceilf(std::max(0.f,shp[(x.row&RM)+2].c1[3])*sqrtf(fabsf(f->m[0]*f->m[4]-f->m[1]*f->m[3]))*.2f));}}
 p+=2;const LONG X=std::max<LONG>(0,r.left-p),Y=std::max<LONG>(0,r.top-p);const UINT w=std::min<UINT>(tw,(UINT)(std::min<LONG>(tw,r.right+p)-X+255)&~255u),h=std::min<UINT>(th,(UINT)(std::min<LONG>(th,r.bottom+p)-Y+255)&~255u);if((float)w*h>tw*(float)th*.5f)return false;if(oX){*oX=X;*oY=Y;*ow=w;*oh=h;}return true;}
/// The water on top of a layer is painted apart from it again: until it is taken off the layer's picture it is not laid on that as well, or it would be seen twice. n: how many draws that
/// picture `no` has on it, those of the water included.
static struct{ID3D11Texture2D*at=0;uint64_t no=0;UINT n=0;}allIn[MAXL];static uint64_t layerNo(int t);
static bool isWet(const DsDraw&x){if(x.kind!=2&&x.kind!=6)return false;const float m=shp[x.row&RM].mat;return m>15.5f&&m<16.5f;}
/// Draws [a,c) are its own now, and [c,b) lie apart.
static bool tailIn(const DsFrame*f,const DsDraw*d,UINT a,UINT c,UINT b,int t){auto&w=allIn[t];if(c>=b||!lyT[t]||memcmp(ls[t].m,f->m,24)){w.at=0;return false;}const LState&z=ls[t];
 if(z.ok&&z.n==b-a&&items[t].size()==z.n){for(UINT q=c;q<b;q++)if(!isWet(d[q])||d[q].src!=2||itemOf(d,q).dry!=items[t][q-a].dry){w.at=0;return false;}w={lyT[t],layerNo(t),b-a};return true;}
 return w.at==lyT[t]&&w.no==layerNo(t)&&w.n==b-a;}
/// What was on the layer that is painted bit by bit (`job`) when that was begun, when there is wet paint on it. Running water changes the layer with every step: it was begun anew each time then, and on
/// a slow chip never done before the water stood still; a coarse picture of what had just got another colour stayed that long. late: such a layer has water in it from before its last step.
static std::vector<Item>jobWas;static bool late[MAXL];
static void jobNotes(const DsDraw*d,UINT a,UINT c){jobWas.clear();bool wet=false;for(UINT q=a;q<c&&!wet;q++)wet=isWet(d[q]);if(wet)for(UINT q=a;q<c;q++)jobWas.push_back(itemOf(d,q));}
/// Whether nothing but water moved since it was begun: then it goes on, and where that water is will be painted again afterwards. A smudge over that water has other paint under it then, and
/// is the same smudge: counted as another one the layer was begun anew for as long as the water ran.
static bool jobGoes(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t){if(job.t!=t||jobWas.empty()||jobWas.size()!=c-a||memcmp(job.m,f->m,24)||(ls[t].ok&&!memcmp(ls[t].m,f->m,24)))return false;for(UINT q=a;q<c;q++){const Item i=itemOf(d,q);const Item&w=jobWas[q-a];if(i.id!=w.id&&(!((i.pool>=0&&w.pool>=0)||(i.mix&&w.mix))||i.dry!=w.dry))return false;}return true;}
/// Every frame, before anything else is done to layer `t`. True: its picture has to be looked at again, as when the app says that it changed.
static bool miniGoes(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,bool dirty,bool all,float&left,Changed&changed){Mini&w=mini;if(w.t!=t)return false;LState&z=ls[t];
 if(w.owed&&(all||dirty||!z.ok||w.on!=lyT[t]||c-a!=w.n||memcmp(w.m,f->m,24))){w.t=-1;return dirty;} // the strip is begun anew, where it lies then
 if(all||!z.ok||w.on!=lyT[t]||items[t].size()!=w.n){w.t=-1;items[t].clear();z.ok=false;return false;}
 if(memcmp(w.m,f->m,24)){w.t=-1;items[t].clear();z.n=0;z.m[2]+=1e-3f;return dirty;}/* the view moved on: what is there goes along until all is painted, and is not kept for later */
 if(dirty||c-a!=w.n){w.t=-1;z.n=(UINT)w.was.size();items[t]=std::move(w.was);/* what it was to paint is still to be painted, also what no draw tells any more: see mendPart() */Spot&s=spots[t];const D3D11_RECT&o=s.r;if(s.rough)s.r={std::min(o.left,w.r.left),std::min(o.top,w.r.top),std::max(o.right,w.r.right),std::max(o.bottom,w.r.bottom)};else s.r=w.r;s.rough=true;memcpy(s.m,f->m,24);return true;}
 if(left>0)miniStep(f,d,a,c,left,changed);else pending=true;return false;}
#define CUT ((float)(r.right-r.left)*(r.bottom-r.top)*2+2e5f)
/// Where layer t is another one than before, as far as that was found out in this frame, also when it is painted as a whole.
static struct{int t=-1;D3D11_RECT r={};}newIn;
static bool mendPart(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,float&left,Changed&changed){LState&z=ls[t];if(!z.ok||memcmp(z.m,f->m,24)||items[t].size()!=z.n)return false;
 float est=0;for(UINT q=a;q<c;q++){est+=drawCost(d[q],f->m);if(d[q].kind==9)return false;}const bool cheap=est+settleAll(d,a,c)<=left;
 const float laid=settleAll(d,a,c);est+=laid;float all=est;for(UINT q=a;q<c;q++)if(d[q].kind==8)all+=cutCost();
 std::vector<Item>now;now.reserve(c-a);for(UINT q=a;q<c;q++)now.push_back(itemOf(d,q));D3D11_RECT r,whole,wetAll={};bool wet=false;Spot&s=spots[t];
 if((s.rough||s.wet)&&memcmp(s.m,f->m,24))return false;if(spotNow.on){joinBox(s.any,s.b,spotNow.b);s.any=true;}else s.bad=true;const bool part_=s.any&&!s.bad,lent=part_&&lend(d,a,c);
 if(!differs(items[t],now,f->m,r,part_?s.b:0,&whole,lent,&wet,&wetAll))return false;auto both=[](D3D11_RECT a,D3D11_RECT b){return D3D11_RECT{std::min(a.left,b.left),std::min(a.top,b.top),std::max(a.right,b.right),std::max(a.bottom,b.bottom)};};
 if(part_){if(whole.right>whole.left&&whole.bottom>whole.top){s.r=s.rough?both(s.r,whole):whole;s.rough=true;memcpy(s.m,f->m,24);}}else if(s.rough){r=both(r,s.r);s.rough=false;}
 if(s.wet&&!wet&&stillNow(t)){r=both(r,s.wr);s.wet=false;}else if(wet&&r.right>r.left&&r.bottom>r.top){s.wr=s.wet?both(s.wr,wetAll):wetAll;s.wet=true;s.wetAt=nowms();memcpy(s.m,f->m,24);pending=true;}
 newIn.t=t;newIn.r=r;if(r.right<=r.left||r.bottom<=r.top)newIn.r={};
 const bool spotty=(part_||wet)&&(float)(r.right-r.left)*(r.bottom-r.top)*4<(float)tw*th; // a spot is less work than the lightest of layers
 if(cheap&&!spotty&&!unknownMix(d,a,c)&&r.right>r.left&&r.bottom>r.top)return false;/* nothing of it changed: that is less still */
 if(r.right>r.left&&r.bottom>r.top){
  // One smudge got another width, strength or place: that is worked out first, and the layer shows what it was until then. All of a full layer was painted again for every step of a slider.
  if(unknownMix(d,a,c)){if(c-a!=z.n||job.t==t||part_||unknownMixes(d,a,c)>3)return false;if(!s.waits)s.waitAt=nowms();else if(nowms()-s.waitAt>3000)return false;/* what they carry may not all find room at once */if(!knowMixes(f,d,a,c,left)){/* all that is to be painted is noted again: what was still owed from rubbing out was crossed out above, and strokes that were gone stayed on the page */s.r=r;s.rough=true;memcpy(s.m,f->m,24);s.waits=late[t]=pending=true;return true;}if(unknownMix(d,a,c))return false;}
  part=r;partly=true;struct Off{~Off(){partly=false;}}off;est=0;for(UINT q=a;q<c;q++){est+=partCost(d[q],f->m);D3D11_RECT v;if(d[q].kind==8&&screenBox(f->m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,v)&&inPart(v))est+=CUT;}est+=laid;
  // On a tablet one picture that takes a little longer is far better than all of the layer once more, which takes seconds.
  // In its small picture a part costs far less than this says: measured 0.3 s for what takes 1.8 s when all is painted.
  if(est<all*1.2f&&miniBegin(f,d,a,c,t,r)){partly=false;s.waits=false;z.n=c-a;items[t]=std::move(now);if(job.t==t)job.t=-1;if(left>0)miniStep(f,d,a,c,left,changed);else pending=true;return true;}
  {if(est>std::max(left,MEND))return false;
  resolved(ex.backT,ex.backV);if(!ex.backT)return false;left-=est;again(f);begin(0,0,0);drawRun(f,d,a,c);finish(ex.backT);wholeLayer(t,true);if(!lyT[t])return false;D3D11_BOX b={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(lyT[t],0,r.left,r.top,0,ex.backT,0,&b);z.due=true;changed.spot(t,r);}}
 z.n=c-a;items[t]=std::move(now);spotDone(t);if(job.t==t)job.t=-1;return true;}
/// Keeps what is on a layer that is up to date. Draws that were there already stay as they are until the app says that it changed.
static void noteItems(const DsDraw*d,UINT a,UINT c,int t){auto&v=items[t];v.resize(std::min<size_t>(v.size(),c-a));for(UINT q=a+(UINT)v.size();q<c;q++)v.push_back(itemOf(d,q));}
