// The page moved by whole dots and nothing else changed: the picture of a heavy layer moves along, and only the strips that came into sight are painted, in the small picture of
// win/part.h, some of it every frame. All of the layer was painted again after every push of the page. As on the iPad.
#pragma once
#ifndef _WIN32
/// The strips of layer t that are still to be painted: in its picture `on`, which shows view `m`.
struct Owe{ID3D11Texture2D*on=0;float m[6]={};std::vector<D3D11_RECT>r;};static Owe owes[MAXL];
static bool owing(int t){const Owe&o=owes[t];return !o.r.empty()&&ls[t].ok&&o.on==lyT[t]&&!memcmp(o.m,ls[t].m,24);}
/// Moves the picture of layer t, whose draws are [a,c), to view f. False: it has to be painted.
static bool shifted(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t){static const bool off=getenv("DS_PAINTALL");LState&z=ls[t];if(off||!z.ok||z.n!=c-a||items[t].size()!=z.n||!lyT[t]||handHas[t]||(mini.t==t&&!mini.owed)||memcmp(z.m,f->m,8)||memcmp(z.m+3,f->m+3,8))return false;
 const float dx=f->m[2]-z.m[2],dy=f->m[5]-z.m[5];const LONG X=lroundf(dx),Y=lroundf(dy),W=(LONG)tw,H=(LONG)th;if(fabsf(dx-X)>.004f||fabsf(dy-Y)>.004f||labs(X)>W/2||labs(Y)>H/2)return false;
 float est=0;for(UINT q=a;q<c&&est<tw*(float)th*3;q++)est+=drawCost(d[q],f->m);if(est<tw*(float)th*3)return false; // painted in no time
 std::vector<D3D11_RECT>v;if(owing(t))for(auto r:owes[t].r){r={std::max<LONG>(0,r.left+X),std::max<LONG>(0,r.top+Y),std::min(W,r.right+X),std::min(H,r.bottom+Y)};if(r.right>r.left&&r.bottom>r.top)v.push_back(r);}
 const LONG x0=std::max<LONG>(0,X),x1=std::min(W,W+X);if(X)v.push_back(X>0?D3D11_RECT{0,0,X,H}:D3D11_RECT{x1,0,W,H});if(Y)v.push_back(Y>0?D3D11_RECT{x0,0,x1,Y}:D3D11_RECT{x0,H+Y,x1,H});if(v.size()>4)return false;
 // At the edge of the screen a finish that looks around itself had nothing to look at: that rim is painted again as well.
 for(auto&r:v){LONG p=16;grow(r,p);partly=true;part=r;const bool ok=miniFits(f,d,a,c,r,p);partly=false;if(!ok)return false;if(p>18)grow(r,p-18);}
 resolved(ex.backT,ex.backV);if(!ex.backT||!ex.backV)return false;const float none[4]={};C->OMSetRenderTargets(0,0,0);C->wipe(ex.backT,none,0);
 const D3D11_BOX b={(UINT)std::max<LONG>(0,-X),(UINT)std::max<LONG>(0,-Y),0,(UINT)(W-x0),(UINT)(H-std::max<LONG>(0,Y)),1};C->CopySubresourceRegion(ex.backT,0,(UINT)x0,(UINT)std::max<LONG>(0,Y),0,lyT[t],0,&b);
 std::swap(ex.backT,lyT[t]);std::swap(ex.backV,lyV[t]);memcpy(z.m,f->m,24);z.due=true;if(mini.t==t)mini.t=-1;if(job.t==t)job.t=-1;owes[t].on=lyT[t];memcpy(owes[t].m,z.m,24);owes[t].r=std::move(v);return true;}
/// Every frame: goes on with the strips of layer t.
static void oweStep(const DsFrame*f,const DsDraw*d,UINT a,UINT c,int t,float&left,bool&changed){Owe&o=owes[t];if(o.r.empty())return;if(!owing(t)){o.r.clear();return;}if(memcmp(o.m,f->m,24))return;pending=true;if(mini.t>=0||left<=0||ls[t].n!=c-a)return;
 const D3D11_RECT r=o.r[0];partly=true;part=r;const bool ok=miniBegin(f,d,a,c,t,r);partly=false;if(!ok){o.r.clear();ls[t].ok=false;return;}/* something came that can't be painted like this: all of it, with the next frame */
 mini.owed=true;miniStep(f,d,a,c,left,changed);}
/// The whole page in small under what is not there yet, see wholeUnder().
template<class T>static void oweUnder(const DsFrame*f,const DsLayer*l,size_t nl,T lay){for(size_t i=0;i<nl;i++){const int t=l[i].tex%MAXL;if(l[i].visible&&owing(t)&&!memcmp(owes[t].m,f->m,24))for(auto&r:owes[t].r)lay(r.left,r.top,r.right,r.bottom);}}
static bool oweAny(const DsFrame*f,const DsLayer*l,size_t nl){bool any=false;oweUnder(f,l,nl,[&](LONG,LONG,LONG,LONG){any=true;});return any;}
static void oweDone(int t){if(!owes[t].r.empty())owes[t].r.erase(owes[t].r.begin());if(!owes[t].r.empty())pending=true;}
#else
static bool owing(int){return false;}
static bool shifted(const DsFrame*,const DsDraw*,UINT,UINT,int){return false;}
static void oweStep(const DsFrame*,const DsDraw*,UINT,UINT,int,float&,bool&){}
#endif
