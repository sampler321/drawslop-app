// Windows: a layer takes as much memory as it has paint, as native/android/fit.h does for the others. Direct3D ties whoever looks at a picture to that very picture, so here layer t gets another one in
// lyT and lyV, and where its corner lies on the page is written down with it (Pic in spot.h). The shaders that lay a layer down know of that (parts() there). Whoever paints in a layer has it made
// whole first: wholeLayer().
#pragma once
static bool isPart(int t){if(!lyT[t])return false;const Pic*p=known(lyT[t]);return p&&p->fullW;}
/// Layer t becomes as large as the window again, `keep`: with what is on it.
static void wholeLayer(int t,bool keep=true){if(!isPart(t))return;const Pic&p=marks(lyT[t]);ID3D11Texture2D*n=0;ID3D11ShaderResourceView*v=0;resolved(n,v);ID3D11RenderTargetView*r=0;if(n&&v)D->CreateRenderTargetView(n,0,&r);ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(0,0,0);
 if(!r){SAFE(v);SAFE(n);SAFE(lyV[t]);SAFE(lyT[t]);ls[t].ok=false;ls[t].n=0;return;}/* no memory: painted again when there is */const float z[4]={};C->ClearRenderTargetView(r,z);SAFE(r);if(keep){const D3D11_BOX x={0,0,0,p.d.Width,p.d.Height,1};C->CopySubresourceRegion(n,0,(UINT)p.X,(UINT)p.Y,0,lyT[t],0,&x);}
 SAFE(lyV[t]);SAFE(lyT[t]);lyT[t]=n;lyV[t]=v;ls[t].due=true;}
static void allWhole(){for(int t=0;t<MAXL;t++)wholeLayer(t);}
/// For one that is painted anew: whatever it was, it is let go of.
static void partGoes(int t){if(isPart(t)){SAFE(lyV[t]);SAFE(lyT[t]);}}
struct Fit{D3D11_RECT r={};bool on=false;static float share_(const float*,const DsDraw*,size_t,size_t){return 1;}
 Fit(bool may,const float*m,const DsDraw*d,size_t a,size_t c){static const bool off=getenv("DS_NOFIT")!=0;on=may&&!off&&!inNav&&!toFile&&C->parted&&fitBox(m,d,a,c,r)&&(int64_t)(r.right-r.left)*(r.bottom-r.top)*10<(int64_t)tw*th*6;}
 /// What was painted in the large one becomes the picture of the layer that had `was`.
 bool done(ID3D11Texture2D*was){int t=0;while(t<MAXL&&lyT[t]!=was)t++;if(!on||t>=MAXL||!was)return false;resolved(ex.backT,ex.backV);if(!ex.backT)return false;C->OMSetRenderTargets(0,0,0);const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};const UINT w=x.right-x.left,h=x.bottom-x.top;
  ID3D11Texture2D*n=0;ID3D11ShaderResourceView*v=0;if(isPart(t)&&marks(was).d.Width==w&&marks(was).d.Height==h)n=was,v=lyV[t];else{D3D11_TEXTURE2D_DESC d={w,h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};if(FAILED(D->CreateTexture2D(&d,0,&n)))return false;D->CreateShaderResourceView(n,0,&v);if(!v){SAFE(n);return false;}}
  C->CopySubresourceRegion(ex.backT,0,x.left,x.top,0,msT,0,&x);C->CopySubresourceRegion(n,0,0,0,0,ex.backT,0,&x);marks(n).part(r.left,r.top,tw,th);if(n!=was){SAFE(lyV[t]);SAFE(lyT[t]);lyT[t]=n;lyV[t]=v;}return true;}};
/// The same for a layer that was painted in portions: all of it is in msT now. False: it takes as much room as the window.
static bool fitLate(const DsFrame*f,const DsDraw*d,size_t a,size_t c,int t){if(!lyT[t])return false;Fit k(true,f->m,d,a,c);if(!k.on)return false;putAside(d,a,c,t,f->m);return lyT[t]&&k.done(lyT[t]);}
