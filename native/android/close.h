// A small picture to paint in that stands for the part of the page around the tip of the pen. Where the samples of a dot stay in the chip, a pass over the picture of the whole window fetches
// and writes all of it, however little is painted: on a tablet that took more than the line itself, and so a line was not painted in part there at all, but anew and whole for every picture. All
// places stay those on the page, see X and Y in d3d.h.
#pragma once
struct Close{struct Pic{ID3D11Texture2D*t=0,*z=0;ID3D11RenderTargetView*r=0;ID3D11DepthStencilView*v=0;UINT w=0,h=0,ms=0;uint64_t used=0;void drop(){SAFE(r);SAFE(v);SAFE(t);SAFE(z);w=h=0;}};
 static Pic*pics(){static Pic p[3];return p;}
 static void gone(){for(int i=0;i<3;i++)pics()[i].drop();}
 /// Sizes go in steps, so that a box that grows a little does not ask for a new one every time.
 static UINT step(LONG k){UINT n=256;while(n<(UINT)k)n+=n<1024?256:512;return n;}
 Pic*p=0;void turn(){std::swap(p->t,msT);std::swap(p->r,msR);std::swap(p->z,dsT);std::swap(p->v,dsV);}
 /// msT is such a picture for box `r` as long as this is there. Where that saves too little it stays the one it is.
 Close(const D3D11_RECT&r){if(!msT||!msT->soft||!Since::size(r))return;/* a chip works on two by two dots at once, and tells from those how fast something changes: they have to be the same four as on the page, or the rim of a line comes out another way */const LONG X=r.left&~15,Y=r.top&~15;const UINT w=step(r.right-X),h=step(r.bottom-Y);if((uint64_t)w*h*10>(uint64_t)tw*th*7)return;static uint64_t no;const UINT four=msT->d.SampleDesc.Count;Pic*a=pics(),*b=0;
  for(int i=0;i<3;i++)if(a[i].t&&a[i].ms==four&&a[i].w>=w&&a[i].h>=h&&(uint64_t)a[i].w*a[i].h<=(uint64_t)w*h*3/2&&(!b||(uint64_t)a[i].w*a[i].h<(uint64_t)b->w*b->h))b=&a[i];
  if(!b){b=a;for(int i=0;i<3;i++)if(!a[i].t){b=&a[i];break;}else if(a[i].used<b->used)b=&a[i];b->drop();const bool l=lacking;D3D11_TEXTURE2D_DESC d={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{four,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};if(SUCCEEDED(D->CreateTexture2D(&d,0,&b->t)))D->CreateRenderTargetView(b->t,0,&b->r);
   d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&d,0,&b->z)))D->CreateDepthStencilView(b->z,0,&b->v);lacking=l;b->w=w;b->h=h;b->ms=four;if(!b->r||!b->v||!b->t->soft){b->drop();return;}}
  b->used=++no;b->t->X=X;b->t->Y=Y;b->t->changed();p=b;turn();C->toss(msT,dsT);}
 ~Close(){if(!p)return;C->OMSetRenderTargets(0,0,0);C->toss(msT,dsT);turn();}
 Close(const Close&)=delete;};
