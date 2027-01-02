// A view seen before. When the view moves on, the finished picture of a heavy layer is put aside, one per layer, the widest there is. Zooming out again shows
// it around the smaller, sharper one until the layer is painted: without it there was no paint there at all. Coming back to exactly that view shows it as it
// was, and nothing is painted. As native/ios/view.h does with several of them.
#pragma once
/// n: how many draws are in it; key: which ones; full: all there are now, as far as the last frame looked; show: it is to lie under the picture of the layer now; laid: it does.
struct Wide{ID3D11Texture2D*t=0;ID3D11ShaderResourceView*v=0;UINT w=0,h=0,n=0;float m[6]={};uint64_t key=0,used=0;bool ok=false,due=false,full=false,show=false,laid=false;void drop(){SAFE(v);SAFE(t);ok=full=show=laid=false;}};static Wide wide_[MAXL];
static void widesGone(){for(auto&w:wide_)w.drop();
#ifndef _WIN32
 glideGone();
#endif
}
static void wideGone(int t){wide_[t].drop();}
static bool isPart(int t); // see win/fit.h
static bool owing(int t); // see win/shift.h
static float zoomOf(const float*m){return sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));}
static uint64_t wideKey(const DsDraw*d,size_t a,size_t n){uint64_t h=1469598103934665603ull;for(size_t q=a;q<a+n;q++){float b[6]={d[q].x0,d[q].y0,d[q].x1,d[q].y1,(float)d[q].more,(float)(d[q].row>>30)};h=hash(b,24,(h^idAt(d,q))*1099511628211ull);}return h;}
/// How many layers may have one.
static size_t widesMost(){
#ifdef __ANDROID__
 const size_t most=96u<<20;
#else
 const size_t most=320u<<20;
#endif
#ifndef _WIN32
 if(roomStep>1)return 0;
#endif
 return most/((size_t)tw*th*16/3+1);}
/// The view moves all the time: what takes longer than a frame would be begun anew in every one, and thrown away.
static bool movingOn(const float*m){static float was[6];static uint32_t at;static bool any=false,on=false;if(!any||memcmp(was,m,24)){on=any;any=true;memcpy(was,m,24);at=nowms();}else if(on&&nowms()-at>=80)on=false;return on;}
/// Before the picture of layer t, whose draws are [a,c), gives way to one in view `m`.
static void putAside(const DsDraw*d,size_t a,size_t c,int t,const float*m){const LState&z=ls[t];Wide&w=wide_[t];if(inNav||isPart(t)||handHas[t]||owing(t)||roughAt(t)||!z.ok||!z.n||z.n>c-a||!lyT[t]||!memcmp(z.m,m,24))return;if(w.t&&(w.w!=tw||w.h!=th))w.drop();
 if(w.ok&&zoomOf(z.m)>zoomOf(w.m)*1.001f&&zoomOf(w.m)<zoomOf(m)*.999f)return; // that one shows more
 float cost=0;const float least=share*.5f;for(size_t q=a;q<a+z.n&&cost<least;q++)cost+=drawCost(d[q],z.m);if(cost<least)return; // painted again in no time
 if(!w.t){size_t n=0;Wide*o=0;for(auto&x:wide_)if(x.t){n++;if(!o||x.used<o->used)o=&x;}const size_t most=widesMost();if(!most)return;if(n>=most)o->drop();}
 std::swap(w.t,lyT[t]);std::swap(w.v,lyV[t]);w.w=tw;w.h=th;w.n=z.n;w.due=z.due;memcpy(w.m,z.m,24);w.key=wideKey(d,a,z.n);w.used=stamp;w.ok=true;w.full=w.show=false;layerTex(t);if(!lyT[t]||!lyV[t]){std::swap(w.t,lyT[t]);std::swap(w.v,lyV[t]);w.drop();}}
/// Is all of the screen in view `now` in the picture of view `was`?
static bool insideOf(const float*was,const float*now){float w[8];warp(was,now,w);for(int i=0;i<4;i++){float x=i&1?(float)tw:0,y=i&2?(float)th:0,u=w[0]*x+w[1]*y+w[2],v=w[4]*x+w[5]*y+w[6];if(u<-.5f||v<-.5f||u>tw+.5f||v>th+.5f)return false;}return true;}
/// Looks whether the picture put aside of layer t is of use now; its draws are [a,c). True when it became the picture of the layer, with all there is on it now: when it is of just this view, or the sharper one.
static bool seenBefore(const DsFrame*f,const DsDraw*d,size_t a,size_t c,int t,bool dirty,float&left,Changed&changed){Wide&w=wide_[t];if(!w.t)return false;LState&z=ls[t];const size_t n=c-a;const bool was=w.show;w.show=w.full=false;if(w.w!=tw||w.h!=th){w.drop();return false;}
 if(w.ok&&(n<w.n||((dirty||!z.ok)&&wideKey(d,a,w.n)!=w.key)))w.ok=false;
 const bool other=memcmp(z.m,f->m,24)!=0,exact=other&&!memcmp(w.m,f->m,24);
 if(!w.ok||!other){changed|=was;return false;}
 if(!exact&&insideOf(z.m,f->m)&&zoomOf(w.m)<=zoomOf(z.m)*1.1f){changed|=was;return false;}
 // Strokes that were added since.
 if(w.n<n&&left>0&&lentTo.empty()&&!unknownMix(d,a+w.n,c)){DsFrame g=*f;memcpy(g.m,w.m,24);const size_t e=portion(d,a+w.n,c,g.m,left);again(&g);begin(w.v,g.m,g.m);run(&g,d,a+w.n,e);finish(w.t);again(f);w.n=(UINT)(e-a);w.key=wideKey(d,a,w.n);w.due=true;}
 if(w.n<n){changed|=was;return false;}
 w.used=stamp;
 // The sharper of the two is the picture of the layer, the other lies under it.
 if(exact||zoomOf(w.m)>zoomOf(z.m)*1.1f){const bool good=z.ok&&!dirty&&!roughAt(t)&&z.n<=n;LState y=z;z.n=w.n;z.due=w.due;z.ok=true;memcpy(z.m,w.m,24);std::swap(w.t,lyT[t]);std::swap(w.v,lyV[t]);w.n=y.n;w.due=y.due;memcpy(w.m,y.m,24);w.ok=good;if(good)w.key=wideKey(d,a,w.n);items[t].clear();changed=true;if(job.t==t&&(exact||dirty))job.t=-1;w.full=w.ok&&w.n==n&&!exact;w.show=w.full&&!insideOf(z.m,f->m);return true;}
 w.full=true;w.show=!insideOf(z.m,f->m);changed|=w.show!=was;return false;}
/// Where on the screen the picture of view `was` lies, a dot inside its edges. Of one that lies turned: the largest upright part.
static D3D11_RECT lies(const float*was,const float*now){float o[8];warp(now,was,o);const float W=(float)tw,H=(float)th,cx=o[0]*W/2+o[1]*H/2+o[2],cy=o[4]*W/2+o[5]*H/2+o[6];float hw,hh;const float p=fabsf(o[0]),q=fabsf(o[4]),k=std::max(sqrtf(p*p+q*q),1e-9f),si=q/k,co=p/k,ww=W*k,wh=H*k;
 if(si<1e-5f){hw=ww/2;hh=wh/2;}else if(co<1e-5f){hw=wh/2;hh=ww/2;}else{const float lo=std::max(ww,wh),sh=std::min(ww,wh);if(sh<=2*si*co*lo||fabsf(si-co)<1e-4f){const float x=sh/4;hw=ww>=wh?x/si:x/co;hh=ww>=wh?x/co:x/si;}else{const float c2=co*co-si*si;hw=(ww*co-wh*si)/c2/2;hh=(wh*co-ww*si)/c2/2;}}
 auto at=[](float v,UINT most){return(LONG)std::clamp(v,0.f,(float)most);};D3D11_RECT r={at(ceilf(cx-hw+1),tw),at(ceilf(cy-hh+1),th),at(floorf(cx+hw-1),tw),at(floorf(cy+hh-1),th)};r.right=std::max(r.right,r.left);r.bottom=std::max(r.bottom,r.top);return r;}
/// Lays what was put aside of layer t, and keeps what follows, its own picture, to where that lies. k: the constants of that, put back. base: the layer it is
/// clipped to, or -1; now: the picture of that when it is of this view already.
static bool layWide(const DsFrame*f,int t,int base,ID3D11ShaderResourceView*now,const float*k,ID3D11ShaderResourceView*under,ID3D11RenderTargetView*to){Wide&w=wide_[t];if(!w.ok||!w.show)return false;Wide*b=base<0||now?0:&wide_[base];if(b&&(!b->ok||!b->full||memcmp(b->m,w.m,24)))return false;
 for(Wide*x:{&w,b})if(x&&x->due){C->GenerateMips(x->v);x->due=false;}
 float o[16];memcpy(o,k,64);o[3]=now?2:1;warp(w.m,f->m,o+4);o[7]=k[7];o[11]=k[11];comC(o,16);ID3D11ShaderResourceView*sv[3]={w.v,under,now?now:b?b->v:0};C->PSSetShaderResources(0,3,sv);quad(psc,to);comC(k,16);const D3D11_RECT r=lies(ls[t].m,f->m);C->RSSetScissorRects(1,&r);return true;}
/// The view of which all is there on the screen for layer t: its own picture, or what lies under that.
static const float*reaches(int t){const LState&z=ls[t];const Wide&w=wide_[t];return w.laid&&insideOf(w.m,z.m)?w.m:z.m;}
