// What a mixing brush meets while the pen is down. To paint the layer anew for it took a second in a full drawing, at the very moment the pen comes
// down. The picture of the layer is on the screen already, so the brush takes it from there; the finished stroke is worked out from the paint itself.
// THE PEN NEVER WAITS: when the layer is still being painted for this view, the brush meets what the screen shows of it meanwhile, blurred or not. What lies under
// it is only worked out from the paint when that is done in no time and no smudge in it has to be worked out first: each of those stands on a picture of its own,
// and in a drawing of 250 strokes that kept the app still for more than a minute (27 Dec).
#pragma once
static void warp(const float*was,const float*now,float*o);
/// Is there a picture of the first `n` draws of the layer at this scale that holds the box, or all but what paints in no time?
static bool baseNear(const DsDraw*d,size_t q,float sg,const int*o){float least=1e30f;Set z;z.w=z.h=8192;float m[6]={sg,0,(float)-o[0],0,sg,(float)-o[1]};size_t have=0;
 for(auto&x:bases){if(x->sg!=sg||o[0]<x->x||o[1]<x->y||o[2]>x->x+x->w||o[3]>x->y+x->h||x->ids.size()>q-layerAt||x->ids.size()<have)continue;bool ok=true;for(size_t i=0;i<x->ids.size()&&ok;i++)ok=x->ids[i]==idAt(d,layerAt+i);if(ok)have=x->ids.size();}
 z.w=std::max(1,o[2]-o[0]);z.h=std::max(1,o[3]-o[1]);for(size_t i=layerAt+have;i<q;i++)if(d[i].kind==7&&d[i].count&&!carries.count(keyOf(d,i)))return false; /* what it carries is not known */
 Box was=only;only={0,0,1<<20,1<<20};least=0;for(size_t i=layerAt+have;i<q&&least<1e8f;i++)least+=costOf(d[i],m,z);only=was;return pace()<=0||least<pace()*3;}
static void wakeN(int t);static bool hasK(int t);static bool showK(id<MTLRenderCommandEncoder>e,int t,float*w); // see crop.h
static std::shared_ptr<Base>underPen(Set&s,const DsDraw*d,size_t q,float sg,const int*u,const float*m,id<MTLTexture>ly){int t=0;while(t<MAXL&&s.ly[t]!=ly)t++;
 if(baseNear(d,q,sg,u)){size_t le=layerEnd;layerEnd=0;penBase=true;auto b=baseOf(d,q,sg,u,q);penBase=false;layerEnd=le;return b;}
 auto b=std::make_shared<Base>();b->sg=sg;b->x=u[0];b->y=u[1];b->w=std::min(8192,u[2]-u[0]);b->h=std::min(8192,u[3]-u[1]);b->t=tex(b->w,b->h,PF,1,false);b->set=std::make_shared<Set>();if(!b->t)return nullptr;b->set->w=b->w;b->set->h=b->h;b->set->ms=tex(b->w,b->h,PF,4,false);b->set->st=tex(b->w,b->h,MTLPixelFormatStencil8,4,false);
 float g[6]={sg,0,(float)-b->x,0,sg,(float)-b->y};if(t==MAXL){id<MTLRenderCommandEncoder>e=onto(b->t,false);[e endEncoding];return b;}
 // s.ly[t] is what the screen shows of the layer, in the view z.m, also while the layer itself is not ready for the view of now.
 const LState&z=s.ls[t];if(s.mip[t]){mips(s.ly[t]);s.mip[t]=false;}const bool flat=z.m[1]==0&&z.m[3]==0&&z.m[0]>0&&z.m[4]>0;
 // Past the edge of that the large picture knows, when there is one, or the small one of the whole page.
 if(&s==&M&&N.w&&!N.ly[t])wakeN(t);const bool far=K.w&&hasK(t)&&K.ls[t].ok&&bigM[0]>0,tiny=!far&&&s==&M&&N.w&&N.ly[t]&&N.ls[t].ok&&smallM[0]>0&&(!flat||!z.ok||z.bare);if(far&&K.mip[t]){mips(K.ly[t]);K.mip[t]=false;}if(tiny&&N.mip[t]){mips(N.ly[t]);N.mip[t]=false;}
 id<MTLRenderCommandEncoder>e=onto(b->t,false);float w[16]={1};w[3]=1;Box in={0,0,b->w,b->h};
 if(far){warp(bigM,g,w+4);if(showK(e,t,w))quad(e,pWarp[0]);}else if(tiny){warp(smallM,g,w+4);[e setFragmentBytes:w length:64 atIndex:2];[e setFragmentTexture:N.ly[t] atIndex:0];quad(e,pWarp[0]);}
 // Strips that came into sight and are not painted yet are empty: there what lies below stays.
 Box has={0,0,s.w,s.h};if(z.bare)for(Box o:{z.over,z.over2})if(!o.empty()){if(o.y0<=0&&o.y1>=s.h){if(o.x0<=0)has.x0=std::max(has.x0,o.x1);else has.x1=std::min(has.x1,o.x0);}else if(o.y0<=0)has.y0=std::max(has.y0,o.y1);else has.y1=std::min(has.y1,o.y0);}
 if(has.empty()){[e endEncoding];return b;}
 if((far||tiny)&&flat){float kx=sg/z.m[0],ky=sg/z.m[4];in=meet({(int)ceilf((has.x0-z.m[2])*kx-b->x),(int)ceilf((has.y0-z.m[5])*ky-b->y),(int)floorf((has.x1-z.m[2])*kx-b->x),(int)floorf((has.y1-z.m[5])*ky-b->y)},in);if(in.empty()){[e endEncoding];return b;}[e setScissorRect:rect(in)];}
 warp(z.m,g,w+4);[e setFragmentBytes:w length:64 atIndex:2];[e setFragmentTexture:s.ly[t] atIndex:0];quad(e,(far||tiny)&&!flat?pFin2:pWarp[0]); /* seen turned: past its slanted edges what lies below stays */ [e endEncoding];return b;}
