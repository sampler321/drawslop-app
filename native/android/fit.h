// A layer takes as much memory as it has paint: a picture of just that part of the window. Most layers of a full drawing hold something small, and each of them had a picture as large as the window,
// which a tablet also fetched and wrote as a whole for every layer after every zoom. All places stay those on the page, see X and Y in d3d.h. Whoever reads such a picture finds nothing outside of
// it, and whoever wants to paint in it gets one as large as the window first (whole() there): so only who makes them has to know of them.
#pragma once
struct Fit{struct Pic{ID3D11Texture2D*t=0,*z=0;ID3D11RenderTargetView*r=0;ID3D11DepthStencilView*v=0;UINT w=0,h=0,ms=0;int rest=0;void drop(){SAFE(r);SAFE(v);SAFE(t);SAFE(z);w=h=0;}};
 /// What they are painted in: one for something small, one for a quarter of the window, and for half of it lying and standing.
 static Pic*pics(){static Pic p[4];return p;}
 static void gone(){for(int i=0;i<4;i++)pics()[i].drop();}
 /// Once a frame: what was not used for two seconds goes.
 static void turn(){for(int i=0;i<4;i++)if(pics()[i].t&&++pics()[i].rest>180)pics()[i].drop();}
 static UINT up(UINT v,UINT k){return(v+k-1)/k*k;}
 static bool off(){static const bool o=getenv("DS_NOFIT")!=0;return o;}
 /// The box of the window that draws [a,c) can reach, on whole squares of 16: a chip works on two by two dots at once, and they have to be the same four as on the page. False: that is not known.
 static bool box(const float*m,const DsDraw*d,size_t a,size_t c,D3D11_RECT&o){o={(LONG)tw,(LONG)th,0,0};for(size_t q=a;q<c;q++){const DsDraw&x=d[q];if(!x.count||x.kind==8||x.kind==GROUND)continue;if(x.kind>7)return false;D3D11_RECT v;if(screenBox(m,x.x0,x.y0,x.x1,x.y1,v))o={std::min(o.left,v.left),std::min(o.top,v.top),std::max(o.right,v.right),std::max(o.bottom,v.bottom)};}
  if(o.right<=o.left||o.bottom<=o.top){o={0,0,16,16};return true;}o.left=std::max<LONG>(0,o.left-8)&~15;o.top=std::max<LONG>(0,o.top-8)&~15;o.right=std::min<LONG>((LONG)tw,o.left+(LONG)up((UINT)(o.right+8-o.left),128));o.bottom=std::min<LONG>((LONG)th,o.top+(LONG)up((UINT)(o.bottom+8-o.top),128));return true;}
 /// How much of the window a layer's picture comes to, 1 when it is as large.
 static float share_(const float*m,const DsDraw*d,size_t a,size_t c){D3D11_RECT r;if(off()||inNav||!box(m,d,a,c,r))return 1;const int k=which(r);return k<0?1:(float)((double)size(k).w*size(k).h/((double)tw*th));}
 struct Size{UINT w,h;};static Size size(int k){const UINT W=up(tw/2,64)+64,H=up(th/2,64)+64;return k==0?Size{512,512}:k==1?Size{W,H}:k==2?Size{tw,H}:Size{W,th};}
 /// The smallest of them that holds box `r`, -1: none.
 static int which(const D3D11_RECT&r){const int most=msT&&msT->soft?4:2;/* with all four samples in memory a large one takes more room than it saves */const UINT w=(UINT)(r.right-r.left),h=(UINT)(r.bottom-r.top);for(int k=0;k<most;k++){const Size s=size(k);if(w<=s.w&&h<=s.h&&(uint64_t)s.w*s.h*10<=(uint64_t)tw*th*7)return k;}return -1;}
 Pic*p=0;D3D11_RECT r={};void swap(){std::swap(p->t,msT);std::swap(p->r,msR);std::swap(p->z,dsT);std::swap(p->v,dsV);}
 /// From here on msT is such a picture for draws [a,c), if that saves something.
 Fit(bool may,const float*m,const DsDraw*d,size_t a,size_t c){if(!may||off()||!msT||inNav||toFile||C->fence.on||!box(m,d,a,c,r))return;const int k=which(r);if(k<0)return;const Size s=size(k);Pic&b=pics()[k];const UINT four=msT->d.SampleDesc.Count;b.rest=0;
  if(!b.t||b.w!=s.w||b.h!=s.h||b.ms!=four){b.drop();const bool l=lacking;D3D11_TEXTURE2D_DESC e={s.w,s.h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{four,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};if(SUCCEEDED(D->CreateTexture2D(&e,0,&b.t)))D->CreateRenderTargetView(b.t,0,&b.r);
   e.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;e.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&e,0,&b.z)))D->CreateDepthStencilView(b.z,0,&b.v);lacking=l;b.w=s.w;b.h=s.h;b.ms=four;if(!b.r||!b.v){b.drop();return;}}
  b.t->X=b.z->X=r.left;b.t->Y=b.z->Y=r.top;b.t->changed();p=&b;swap();}
 /// What was painted becomes the picture of layer `t`. False: it was painted in the large one, as ever.
 bool done(ID3D11Texture2D*t){if(!p)return false;C->OMSetRenderTargets(0,0,0);C->calm(msT,dsT);if(t&&t->part(r.left,r.top,(UINT)(r.right-r.left),(UINT)(r.bottom-r.top),tw,th))C->CopySubresourceRegion(t,0,0,0,0,msT,0,0);C->toss(msT,dsT);return true;}
 ~Fit(){if(p){C->OMSetRenderTargets(0,0,0);swap();}}
 Fit(const Fit&)=delete;Fit&operator=(const Fit&)=delete;};
