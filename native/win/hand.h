// What is picked moves as a picture of its own, for Windows and Android: the small sister of native/ios/hand.h. The app sends a layer something is picked
// on once more in two parts (see ds_hands in host.h). Both go through scene() as layers of their own, in places of lyT no layer uses, so what is heavy is
// painted a bit every frame there. Then the two are laid over each other and stand for the layer, until that is right by itself. As long as what stays is
// not painted the picture the layer has stands in for it, with what was picked taken out. So it follows from the first pull on and stays where it is put
// down. When it changes under the hand (squeezed one way, a corner or a point that is pulled, a slider) only what is picked is painted again, as sharp as one frame allows, and
// the layer waits with its own picture until the hand lets go: painted along with every step a heavy layer was never done, and showed nothing until then.
#pragma once
struct Hand{int of=-1,took=-1,rest=-1,over=-1;uint64_t overK=0;/* over: the paint that lies over what is in the hand, when it has a picture of its own; overK: what is in that */UINT state=0,how=0;float mv[6]={1,0,0,0,1,0},gone[6]={1,0,0,0,1,0};bool show=false,coarse=false;const DsLayer*t=0,*r=0,*o=0;/* the parts of this frame */
 ID3D11Texture2D*sumT=0;ID3D11ShaderResourceView*sumV=0;ID3D11RenderTargetView*sumR=0;float sumM[6],whereM[6]={};bool swapped=false;LState kept;float seen[6]={};bool live=false,due=false,owes=false,odd=false,where=false;/* live: it changes under the hand; due: its picture is older than the strokes; owes: the layer has yet to hear that it changed; odd: the picture of the layer can't stand in for what stays, for the strokes are other ones now; where: painted where it lies in the hand, not where it was picked up */uint64_t laidK=0;D3D11_RECT laidR={};/* how it was laid last, and where the part in the hand lay then: 0 when that no longer counts */uint64_t dry=0;bool old=false;/* what is in it but for how its water lies; old: that water has moved since */uint64_t restDry=0,goodDry=0;ID3D11Texture2D*goodT=0;float goodM[6]={};/* what stays, but for its water; and the last whole picture of it: the next one is painted behind that */void drop(){SAFE(sumR);SAFE(sumV);SAFE(sumT);show=false;}};
static std::vector<Hand>heldV;static bool handShown=false;static D3D11_RECT handNew;static bool handOnly=false;/* in this frame nothing on the page is new but what is in there *//* handSheet, in host_win.cpp: the part with erasers is painted on a full sheet, and what is left of that is what they leave */
static struct{ID3D11Texture2D*t=0;float m[6];}handGood[MAXL]; // the last whole picture of a layer: it stays that while the next one is painted behind it
static ID3D11BlendState*bKeep;static ID3D11Texture2D*handT;static ID3D11ShaderResourceView*handV;static ID3D11RenderTargetView*handR; // keeps as much as the source is there; room for a smudge
static void handMul(const float*a,const float*b,float*o){float r[6]={a[0]*b[0]+a[1]*b[3],a[0]*b[1]+a[1]*b[4],a[0]*b[2]+a[1]*b[5]+a[2],a[3]*b[0]+a[4]*b[3],a[3]*b[1]+a[4]*b[4],a[3]*b[2]+a[4]*b[5]+a[5]};memcpy(o,r,24);} // a after b
static void handBack(const float*m,float*o){float d=m[0]*m[4]-m[1]*m[3];if(fabsf(d)<1e-12f)d=1e-12f;float v[6]={m[4]/d,-m[1]/d,0,-m[3]/d,m[0]/d,0};v[2]=-(v[0]*m[2]+v[1]*m[5]);v[5]=-(v[3]*m[2]+v[4]*m[5]);memcpy(o,v,24);}
static void handOne(float*m){for(int i=0;i<6;i++)m[i]=i==0||i==4;}
static bool handRoom(ID3D11Texture2D*&t,ID3D11ShaderResourceView*&v,ID3D11RenderTargetView*&r){if(!t)resolved(t,v);if(t&&!r){D3D11_RENDER_TARGET_VIEW_DESC q={};q.Format=DXGI_FORMAT_R8G8B8A8_UNORM;q.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;D->CreateRenderTargetView(t,&q,&r);}return t&&v&&r;}
static UINT handCount(const DsLayer&l,size_t nd){return(UINT)(std::min<size_t>(l.first+l.count,nd)-std::min<size_t>(l.first,nd));}
/// Lays a picture that shows view `was` on `to` as it lies in view `now`.
static void handLay(ID3D11ShaderResourceView*v,const float*was,const float*now,ID3D11RenderTargetView*to,ID3D11BlendState*b,const D3D11_RECT&r){if(r.right<=r.left||r.bottom<=r.top)return;ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);const bool same=!memcmp(was,now,24);if(!same){float k[12]={};warp(was,now,k+4);comC(k,12);}
 C->OMSetRenderTargets(1,&to,0);C->PSSetShaderResources(0,1,&v);C->OMSetDepthStencilState(dOff,0);C->RSSetScissorRects(1,&r);C->OMSetBlendState(b,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(same?psld:pswp,0,0);C->Draw(3,0);C->PSSetShaderResources(0,1,nul);C->OMSetRenderTargets(0,0,0);C->OMSetBlendState(bNone,0,~0u);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&all);}
/// Place t is another one's from now on: nothing that is remembered of its picture counts any more.
static void handClean(int t){ls[t].ok=false;items[t].clear();wideGone(t);if(job.t==t)job.t=-1;}
static void handFree(int t){handClean(t);handHas[t]=false;SAFE(lyV[t]);SAFE(lyT[t]);}
/// Whether what layer `t` shows is still being mended behind it, see win/part.h: then it is not what its strokes are now.
static bool mending(int t){return mini.t==t||owing(t)||spots[t].waits;}
/// What these draws are, whatever water is in them.
static uint64_t dryOf(const DsDraw*d,UINT a,UINT b){uint64_t k=1469598103934665603ull;for(UINT q=a;q<b;q++){const DsDraw&x=d[q];if(isWet(x)){const uint32_t w[4]={x.kind,x.ver,x.count,x.start};k=hash(w,16,hash(&x.x0,16,k));}else{const uint64_t i=x.kind==7?rubOf(d,q):itemOf(d,q).id;k=hash(&i,8,k);}}return k|1;}
static double handAt=-1e9; // when what is in the hand moved last
struct HandIn{const DsLayer*&l;size_t&nl;const DsLayer*l0;size_t n0;std::vector<DsLayer>real,v;bool on=false;
 /// The part there is nothing of yet is painted at once, as sharp as goes in about a frame. What is sharp follows behind it.
 /// In a picture of its own that is as small as that: over the whole screen, however little of it was used, 95 strokes in outlines took 3.9 s.
 void coarse(Hand&h,const DsFrame*f,const DsLayer&x,const DsDraw*d,size_t nd){const UINT a=x.first,b=a+handCount(x,nd);float u=1;const float most=mayDo(d,nd)*1.5f,page=tw*(float)th*3;auto cost=[&](float u){float m[6],c=0;for(int i=0;i<6;i++)m[i]=f->m[i]*u;for(UINT q=a;q<b;q++){D3D11_RECT r;c+=d[q].kind!=8?drawCost(d[q],m):screenBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,r)?page*u*u+1e5f:0;}return c;};while(u>.12f&&cost(u)>most)u*=.8f;if(cost(u)>most*12||unknownMix(d,a,b))return;
  if(job.t==h.took)job.t=-1;layerTex(h.took);if(!lyT[h.took])return;static TS less={};const bool small_=u<1;const UINT w=std::min(tw,((UINT)(tw*u)+64)&~31u),hh=std::min(th,((UINT)(th*u)+64)&~31u);DsFrame g=*f;for(int i=0;i<6;i++)g.m[i]*=u;ID3D11Texture2D*to=lyT[h.took];const auto oj=job;
  if(small_){swapset(less);if(tw!=w||th!=hh||!msR||!dsV){tw=w;th=hh;drop();texs(false);}resolved(ex.backT,ex.backV);if(!msR||!dsV||!ex.backT){swapset(less);job=oj;return;}g.w=(float)tw;g.h=(float)th;}
  viewport(tw,th);cbuf(cbF,&g,false);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);layerAt=a;layerEnd=b;handSheet=h.how==3;if(!h.live)h.laidK=0;begin(0,0,0);drawRun(&g,d,a,b);finish(small_?ex.backT:to);
  if(small_){ID3D11Texture2D*from=ex.backT;swapset(less);job=oj;begin(0,0,0);finish(to);D3D11_BOX q={0,0,0,w,hh,1};C->CopySubresourceRegion(to,0,0,0,0,from,0,&q);}
  handSheet=0;again(f);LState&z=ls[h.took];z.n=b-a;memcpy(z.m,g.m,24);z.ok=true;z.due=true;h.coarse=small_;h.old=false;}
 /// Takes the parts out of the list and puts them back as layers: what is in the hand before all others, what stays after them.
 HandIn(const DsFrame*f,const DsLayer*&l_,size_t&nl_,const DsDraw*d,size_t nd,bool plain_):l(l_),nl(nl_),l0(l_),n0(nl_){bool any=false;for(size_t i=0;i<nl;i++)any|=l[i].part!=0;if(!any&&(plain_||heldV.empty()))return;for(size_t i=0;i<nl;i++)if(!l[i].part)real.push_back(l[i]);l=real.data();nl=real.size();if(plain_)return;
  auto tell=[&](int t){for(auto&q:real)if((int)(q.tex%MAXL)==t)q.dirty=1;};static UINT w,hh;if(w!=tw||hh!=th){w=tw;hh=th;for(auto&h:heldV){if(h.owes)tell(h.of);for(int t:{h.took,h.rest,h.over})if(t>=0)handFree(t);h.drop();}heldV.clear();for(auto&g:handGood)g.t=0;SAFE(handR);SAFE(handV);SAFE(handT);}
  std::vector<Hand>was;was.swap(heldV);std::vector<const DsLayer*>parts;for(size_t i=0;i<n0;i++)if(l0[i].part)parts.push_back(&l0[i]);
  for(auto*p:parts){const int t=(int)(p->tex%MAXL);if(p->state>5&&p->part==2)continue;Hand*h=0;for(auto&q:heldV)if(q.of==t)h=&q;if(!h){if(p->part!=2)continue;heldV.push_back({});h=&heldV.back();for(auto&q:was)if(q.of==t){*h=q;q.of=-1;}h->of=t;h->t=h->r=h->o=0;}
   if(p->part==2){h->t=p;h->live=p->state>3;h->state=h->live?1:p->state;h->how=p->how&255;if(h->live)handOne(h->mv);else memcpy(h->mv,p->mv,24);if(p->state==4){h->due=h->odd=true;handAt=nowms();}}else if(p->part==3)h->o=p;else h->r=p;}
  // Another thing is picked, or nothing, while the last one is only right in the picture of the two: the layer gets that, or it would be seen at its old place again.
  auto pass=[&](Hand&h){if(!h.show||!h.sumT||!lyT[h.of]||(ls[h.of].ok&&!h.owes&&!h.odd))return;C->OMSetRenderTargets(0,0,0);C->CopyResource(lyT[h.of],h.sumT);memcpy(ls[h.of].m,h.sumM,24);ls[h.of].due=true;if(h.owes||h.odd)ls[h.of].ok=false;items[h.of].clear();handGood[h.of].t=lyT[h.of];memcpy(handGood[h.of].m,h.sumM,24);handOne(h.gone);h.show=false;};
  for(auto&q:was)if(q.of>=0){pass(q);if(q.owes)tell(q.of);for(int t:{q.took,q.rest,q.over})if(t>=0)handFree(t);q.drop();}
  if(heldV.empty()){SAFE(handR);SAFE(handV);SAFE(handT);return;}on=true;
  bool used[MAXL]={};for(auto&x:real)used[x.tex%MAXL]=true;for(auto&h:heldV)for(int*t:{&h.took,&h.rest,&h.over})if(*t>=0){if(used[*t]){handClean(*t);handHas[*t]=false;*t=-1;h.goodT=0;}else used[*t]=true;}
  // No place free (a drawing full of layers): that layer is painted as before, without the hand.
  for(size_t i=0;i<heldV.size();){Hand&h=heldV[i];bool room=true;for(int*t:{&h.took,&h.rest})if(*t<0){int k=MAXL-1;while(k>=0&&used[k])k--;if(k<0){room=false;break;}used[k]=true;*t=k;handClean(k);handHas[k]=true;}if(room){i++;continue;}
   for(int t:{h.took,h.rest,h.over})if(t>=0){handFree(t);used[t]=false;}if(h.owes)tell(h.of);h.drop();heldV.erase(heldV.begin()+(long)i);}
  // What lies over it gets a picture of its own too, if there is a place for one: laid down last, or what is dragged covered it until the hand let go.
  for(auto&h:heldV)if(h.o&&h.over<0){int k=MAXL-1;while(k>=0&&used[k])k--;if(k>=0){used[k]=true;h.over=k;h.overK=0;handClean(k);handHas[k]=true;}}
  // The layer hears of what changes in the hand when that lets go.
  for(auto&h:heldV)for(auto&q:real)if((int)(q.tex%MAXL)==h.of){if(h.live){if(q.dirty)h.owes=true;q.dirty=0;}else if(h.owes){h.owes=false;q.dirty=1;}}
  // All of a layer is in the hand: then the picture it has is the one that is needed. To paint that once more took seconds, at the very moment it was picked up.
  auto own=[&](Hand&h){if(h.r||h.live||h.odd||h.where||mending(h.of)||!lyT[h.of]||!lyV[h.of])return;const DsLayer*x=0;for(auto&q:real)if((int)(q.tex%MAXL)==h.of)x=&q;const LState&y=ls[h.of];LState&z=ls[h.took];if(!x||x->dirty||!x->visible||!y.ok||(z.ok&&!h.coarse&&!h.old&&!memcmp(z.m,y.m,24)))return;UINT n=handCount(*x,nd);while(n&&d[x->first+n-1].src)n--;if(y.n!=n)return;
   layerTex(h.took);if(!lyT[h.took]||!lyV[h.took])return;C->OMSetRenderTargets(0,0,0);C->CopyResource(lyT[h.took],lyT[h.of]);z.n=handCount(*h.t,nd);memcpy(z.m,y.m,24);z.ok=z.due=true;h.coarse=h.old=false;h.laidK=0;items[h.took].clear();if(job.t==h.took)job.t=-1;};
  // What stays is what the layer shows, but for where the strokes in the hand lay: only that is painted, see win/part.h. All of it took seconds, and until then there was a hole.
  auto stays=[&](Hand&h,DsLayer&p){LState&w=ls[h.rest];const LState&y=ls[h.of];if(!p.dirty||w.ok||mending(h.of)||!lyT[h.of]||!lyV[h.of]||!y.ok||memcmp(y.m,f->m,24)||items[h.of].size()!=y.n)return;const DsLayer*x=0;for(auto&q:real)if((int)(q.tex%MAXL)==h.of)x=&q;if(!x||x->dirty||!x->visible)return;UINT n=handCount(*x,nd);while(n&&d[x->first+n-1].src)n--;if(y.n!=n)return;
   layerTex(h.rest);if(!lyT[h.rest]||!lyV[h.rest])return;C->OMSetRenderTargets(0,0,0);C->CopyResource(lyT[h.rest],lyT[h.of]);h.goodT=0;w=y;w.due=true;items[h.rest]=items[h.of];if(job.t==h.rest)job.t=-1;};
  dragged=false;std::vector<DsLayer>last;for(auto&h:heldV){if(h.state==1)dragged=true;auto part=[&](const DsLayer&p,int t){DsLayer x=p;x.tex=(uint32_t)t;x.visible=1;x.clip=0;x.part=0;x.grain=0;return x;};DsLayer x=part(*h.t,h.took);LState&z=ls[h.took];
   // Only its water moved: its picture still stands in until the layer is right. Painted again for every step of that it was coarse, or the stroke was seen at its old place, as long as water ran.
   if(x.dirty||h.live||h.state==2){const uint64_t k=dryOf(d,x.first,x.first+handCount(x,nd));if(x.dirty&&h.t->state!=4&&h.state!=2&&z.ok&&k==h.dry){x.dirty=0;h.old=true;}h.dry=k;}
   if(h.state==2){ // put down: the same picture, seen as the strokes lie now
    float b[6];handBack(h.mv,b);handMul(h.gone,b,h.gone);handMul(z.m,b,z.m);items[h.took].clear();x.dirty=0;handOne(h.mv);}
   else if(h.live){h.where=false;if(x.dirty)h.due=true;x.dirty=0;
    // One that is too much for a frame keeps the picture it has until the hand is still.
    if(h.due){const LState old=z;const bool had=z.ok&&lyT[h.took]&&lyV[h.took];z.ok=false;coarse(h,f,x,d,nd);if(z.ok){h.due=false;items[h.took].clear();}else if(had){z=old;if(nowms()-handAt>120){h.due=false;items[h.took].clear();z.n=~0u;if(job.t==h.took)job.t=-1;/* begun with what they looked like before */}}}}
   // Let go of before it was painted as it is now: what there is shows how it was, and would be taken for right from here on.
   else if(h.due){h.due=false;z.ok=false;items[h.took].clear();if(job.t==h.took)job.t=-1;}
   else if(x.dirty){pass(h);z.ok=h.old=false;items[h.took].clear();}
   if(h.state==1&&memcmp(h.mv,h.seen,24)){memcpy(h.seen,h.mv,24);handAt=nowms();}
   own(h);
   if(!z.ok&&h.state==1&&!h.live){h.where=false;coarse(h,f,x,d,nd);x.dirty=0;}
   // It brings paint from beyond the edge of the screen along, or rests after it was turned or made larger: painted where it is. What came in stayed cut off at the old edge.
   if(h.state==1&&!h.live&&z.ok&&h.how<3){float v[6];handMul(f->m,h.mv,v);const bool still=nowms()-handAt>120,flat=!memcmp(v,z.m,8)&&!memcmp(v+3,z.m+3,8);bool off=false;if(memcmp(v,h.whereM,24)&&(memcmp(v,z.m,24)||h.coarse)){float a=1e9f,b=1e9f,c=-1e9f,e=-1e9f;for(UINT q=x.first;q<x.first+x.count&&q<nd;q++){a=std::min(a,d[q].x0);b=std::min(b,d[q].y0);c=std::max(c,d[q].x1);e=std::max(e,d[q].y1);}
     if(c>a)for(int i=0;i<4;i++){const float X=i&1?c:a,Y=i&2?e:b,u=z.m[0]*X+z.m[1]*Y+z.m[2],w=z.m[3]*X+z.m[4]*Y+z.m[5];off|=u<0||w<0||u>tw||w>th;}
     bool go=still&&(off||!flat);if(!go&&off&&flat&&fabsf(v[2]-z.m[2])+fabsf(v[5]-z.m[5])>48){float est=0;for(UINT q=x.first;q<x.first+x.count&&q<nd;q++)est+=drawCost(d[q],f->m);go=est<mayDo(d,nd)*.5f;}
     if(go){DsFrame g=*f;memcpy(g.m,v,24);memcpy(h.whereM,v,24);const bool was=h.coarse;const LState old=z;coarse(h,&g,x,d,nd);again(f);if(memcmp(&old,&z,sizeof old)){h.where=true;items[h.took].clear();}else h.coarse=was;}}}
   if(h.state!=1)h.where=false;
   if(h.r){DsLayer y=part(*h.r,h.rest);if(h.state==1){stays(h,y);v.push_back(y);}else last.push_back(y);}
   // It does not change when something under it is moved, so it is painted once.
   if(h.o&&h.over>=0){DsLayer y=part(*h.o,h.over);if(y.dirty||!h.overK){const uint64_t k=dryOf(d,y.first,y.first+handCount(y,nd));y.dirty=k!=h.overK;h.overK=k;}if(h.state==1)v.push_back(y);else last.push_back(y);}
   // Once it is put down the layer itself comes first, or it took twice as long until all was sharp. A whole layer needs no other picture than its own.
   if(h.where||(!h.r&&!h.live&&((z.ok&&!h.coarse)||h.state!=1)))continue;if(h.state==1)v.push_back(x);else last.insert(last.begin(),x);}
  v.insert(v.end(),real.begin(),real.end());v.insert(v.end(),last.begin(),last.end());l=v.data();nl=v.size();}
 /// Before layer `t` is painted: whether it is erasers by themselves.
 static void at(int t){handSheet=0;for(auto&h:heldV)if(h.took==t&&h.how==3)handSheet=1;}
 /// All that this frame could paint is painted: puts the parts together, and in place of their layers for the rest of the frame.
 void lay(const DsFrame*f,const DsDraw*d,size_t nd,Changed&changed){handSheet=0;for(size_t i=0;i<real.size();i++){int t=(int)(real[i].tex%MAXL);if(ls[t].ok){handGood[t].t=lyT[t];memcpy(handGood[t].m,ls[t].m,24);}}l=real.empty()?l0:real.data();nl=real.empty()?n0:real.size();bool any=false,part_=!changed;handNew={(LONG)tw,(LONG)th,0,0};if(on&&changed)for(auto&h:heldV)h.laidK=0;
  if(on){if(!bKeep){D3D11_BLEND_DESC b={};b.RenderTarget[0]={TRUE,D3D11_BLEND_ZERO,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ZERO,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&b,&bKeep);}
   for(auto&h:heldV){const DsLayer*x=0;for(auto&q:real)if((int)(q.tex%MAXL)==h.of)x=&q;const LState&z=ls[h.took],&y=ls[h.of];UINT n=0;if(x){n=handCount(*x,nd);while(n&&d[x->first+n-1].src)n--;}const bool right=x&&!h.owes&&!h.live&&y.ok&&!mending(h.of)&&y.n==n&&!memcmp(y.m,f->m,24);if(right){handOne(h.gone);h.odd=false;}if(z.ok&&!memcmp(z.m,f->m,24))h.coarse=false;
    bool rest=h.r&&ls[h.rest].ok&&!mending(h.rest)&&lyV[h.rest]&&!memcmp(ls[h.rest].m,f->m,24)&&ls[h.rest].n==handCount(*h.r,nd);
    // While water runs what stays is never done for longer than a moment. Its last whole picture is off by a step of that water; without it there was a hole where the strokes had lain.
    if(h.r&&(h.r->dirty||!h.restDry))h.restDry=dryOf(d,h.r->first,h.r->first+handCount(*h.r,nd));
    if(rest){h.goodT=lyT[h.rest];h.goodDry=h.restDry;memcpy(h.goodM,f->m,24);}else rest=h.r&&h.goodT&&h.goodT==lyT[h.rest]&&lyV[h.rest]&&h.goodDry==h.restDry&&!memcmp(h.goodM,f->m,24);
    const bool part=z.ok&&lyV[h.took],whole=!h.r,face=lyV[h.of]&&handGood[h.of].t==lyT[h.of]&&!memcmp(handGood[h.of].m,y.m,24);
    h.show=x&&x->visible&&part&&(rest||whole||(face&&!h.odd))&&(h.state==1||!right)&&(h.how<4||face)&&handRoom(h.sumT,h.sumV,h.sumR);if(right&&h.state!=1&&(h.old||h.coarse)){ls[h.took].ok=h.old=false;items[h.took].clear();}/* it has done its work, and is not to come back for the layer */if(!h.show){h.laidK=0;part_=false;continue;}any=true;
    float now[6];if(h.state==1)handMul(f->m,h.mv,now);else memcpy(now,f->m,24);auto box=[&](const float*m){float a=1e9f,b=1e9f,c=-1e9f,e=-1e9f;for(UINT q=h.t->first;q<h.t->first+h.t->count&&q<nd;q++){a=std::min(a,d[q].x0);b=std::min(b,d[q].y0);c=std::max(c,d[q].x1);e=std::max(e,d[q].y1);}D3D11_RECT r={0,0,0,0};if(c>a&&screenBox(m,a,b,c,e,r)){const LONG k=h.coarse?24:8;r={std::max<LONG>(r.left-k,0),std::max<LONG>(r.top-k,0),std::min<LONG>(r.right+k,(LONG)tw),std::min<LONG>(r.bottom+k,(LONG)th)};}return r;};
    const D3D11_RECT to=box(now);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};float none[4]={};ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);
    const bool over=h.how==0&&h.o&&h.over>=0&&ls[h.over].ok&&lyV[h.over]&&handRoom(handT,handV,handR);
    // Dragged on: only where it was and where it is now has to be laid again.
    {const void*pic[4]={lyT[h.took],lyT[h.of],rest?lyT[h.rest]:0,h.sumT};const int32_t how[8]={h.of,h.took,h.rest,(int32_t)h.state,(int32_t)h.how,h.coarse|(over?2:0),rest,whole};uint64_t k=hash(pic,sizeof pic,hash(how,sizeof how,hash(f->m,24,hash(h.gone,24,hash(z.m,24,hash(y.m,24))))))|1;const bool go=h.laidK==k;
     if(go){all={std::min(to.left,h.laidR.left),std::min(to.top,h.laidR.top),std::max(to.right,h.laidR.right),std::max(to.bottom,h.laidR.bottom)};if(to.right<=to.left||to.bottom<=to.top)all=h.laidR;else if(h.laidR.right<=h.laidR.left||h.laidR.bottom<=h.laidR.top)all=to;handNew={std::min(handNew.left,all.left),std::min(handNew.top,all.top),std::max(handNew.right,all.right),std::max(handNew.bottom,all.bottom)};}else part_=false;h.laidK=k;h.laidR=to;
     if(go){if(whole&&all.right>all.left&&all.bottom>all.top)C->ClearView(h.sumR,none,&all,1);}else C->ClearRenderTargetView(h.sumR,none);}
    auto in=[&](D3D11_RECT q){return D3D11_RECT{std::max(q.left,all.left),std::max(q.top,all.top),std::min(q.right,all.right),std::min(q.bottom,all.bottom)};};
    sharp(h.took);
    if(rest)handLay(lyV[h.rest],f->m,f->m,h.sumR,bNone,all);else if(!whole){sharp(h.of);handLay(lyV[h.of],y.m,f->m,h.sumR,bNone,all);if(h.how==0){float old[6];handMul(f->m,h.gone,old);const D3D11_RECT q=in(box(old));for(int i=h.coarse?4:1;i--;)handLay(lyV[h.took],z.m,old,h.sumR,bZap,q);if(over){/* what lies over it was taken out there with it */sharp(h.over);C->ClearRenderTargetView(handR,none);handLay(lyV[h.over],ls[h.over].m,f->m,handR,bNone,q);handLay(lyV[h.took],z.m,old,handR,bKeep,q);handLay(handV,f->m,f->m,h.sumR,bOver,q);}}} // a coarse picture is paler than the strokes are
    if(h.how==4){ // a smudge: the paint of the layer from where it was, as far as its brush went
     if(handRoom(handT,handV,handR)){float at[6];handMul(y.m,h.gone,at);C->ClearRenderTargetView(handR,none);handLay(lyV[h.of],at,now,handR,bNone,to);handLay(lyV[h.took],z.m,now,handR,bKeep,to);handLay(handV,f->m,f->m,h.sumR,bOver,to);}}
    // Paint lies over it: that goes on what is in the hand, as far as that reaches, and both on the layer. What the layer shows there has that paint already, so this is just what it will look like.
    else if(over){sharp(h.over);C->ClearRenderTargetView(handR,none);handLay(lyV[h.took],z.m,now,handR,bNone,to);handLay(lyV[h.over],ls[h.over].m,f->m,handR,bAtop,to);handLay(handV,f->m,f->m,h.sumR,bOver,to);}
    else handLay(lyV[h.took],z.m,now,h.sumR,h.how==1?bAtop:h.how==2?bZap:h.how==3?bKeep:bOver,to);
    memcpy(h.sumM,f->m,24);std::swap(lyV[h.of],h.sumV);h.kept=ls[h.of];h.swapped=true;memcpy(ls[h.of].m,f->m,24);ls[h.of].due=false;}}
  if(inNav)return;handOnly=any&&part_&&handNew.right>handNew.left&&handNew.bottom>handNew.top;if(any||handShown)changed=true;handShown=any;}
 /// How much of its usual time a frame has for painting: while something is dragged that can be seen, next to nothing until the hand is still for a moment. A stroke in an outline alone takes longer than a frame may.
 bool dragged=false,goes=false;float most(float all){if(!on||!dragged)return all;for(auto&h:heldV)if(h.state==1&&(!ls[h.took].ok||(h.o&&h.over>=0&&!ls[h.over].ok)||(h.live&&h.r&&(!ls[h.rest].ok||mending(h.rest)))))return all;all=std::min(all,share);goes=nowms()-handAt<120;return !goes?all:job.t>=0?0:all*.3f;}
 ~HandIn(){handSheet=0;for(auto&h:heldV)if(h.swapped){std::swap(lyV[h.of],h.sumV);ls[h.of]=h.kept;h.swapped=false;}}};
