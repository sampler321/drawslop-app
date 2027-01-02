// What lies between the renderer and Direct3D: it remembers of every picture where something was painted since when, so that only that is copied and settled, and it
// can bring together the samples of just a part of a picture, which Direct3D itself only does for all of it. native/android/d3d.h does the same for OpenGL. Without it
// every stroke that is kept in an area, and every line between strokes of dabs, went over the whole window several times: in a heavy drawing on a large screen that was nearly all the work.
#pragma once
#include <unordered_map>
#include <mutex>
/// What a picture has in common with others, see `Same` in android/d3d.h.
struct Same{uint64_t id=0;LONG l=0,t=0,r=0,b=0;void none(){l=t=r=b=0;}bool empty()const{return r<=l||b<=t;}void grow(LONG L,LONG T,LONG R,LONG B){if(R<=L||B<=T)return;if(empty()){l=L;t=T;r=R;b=B;}else{l=std::min(l,L);t=std::min(t,T);r=std::max(r,R);b=std::max(b,B);}}};
#include "since.h"
static uint64_t contents; // numbers for what is in a picture
struct Pic;static std::unordered_map<ID3D11Resource*,Pic*>&pics=*new std::unordered_map<ID3D11Resource*,Pic*>;static std::mutex&picsLock=*new std::mutex; // a file is written, and its picture let go of, by a thread of its own
/// What is known of one picture. It hangs on that and goes with it.
struct Pic:IUnknown{Same same[2],rough;Since lacks;uint64_t copyOf=0;/* see since.h */uint64_t no=++contents;D3D11_TEXTURE2D_DESC d={};LONG X=0,Y=0;UINT fullW=0,fullH=0;/* it is only a part of a page that large, and its corner lies there, see fit.h */static int&partsN(){static int n;return n;}void part(LONG x,LONG y,UINT W,UINT H){if(!fullW)partsN()++;X=x;Y=y;fullW=W;fullH=H;}ID3D11Resource*of;ULONG refs=1;static const bool soft=false;Pic(ID3D11Resource*o):of(o){std::lock_guard<std::mutex>g(picsLock);pics[o]=this;}virtual ~Pic(){if(fullW)partsN()--;std::lock_guard<std::mutex>g(picsLock);pics.erase(of);}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**o)override{*o=this;AddRef();return S_OK;}ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}ULONG STDMETHODCALLTYPE Release()override{const ULONG k=--refs;if(!k)delete this;return k;}
 void changed(){no=++contents;copyOf=0;lacks.n=0;lacks.add({0,0,(LONG)d.Width,(LONG)d.Height});same[0].id=same[1].id=rough.id=0;}void changed(LONG L,LONG T,LONG R,LONG B){no=++contents;copyOf=0;if(lacks.id)lacks.add({std::max<LONG>(L,0),std::max<LONG>(T,0),std::min<LONG>(R,(LONG)d.Width),std::min<LONG>(B,(LONG)d.Height)});for(auto&q:same)if(q.id)q.grow(L,T,R,B);if(rough.id)rough.grow(L,T,R,B);}void settled(){rough=Same{};rough.id=1;}};
static const GUID PIC_ID={0x5d1b6a0e,0x3c52,0x4f0e,{0x9a,0x11,0x7e,0x20,0x44,0x8b,0xd1,0x03}};
static Pic*known(ID3D11Resource*r){std::lock_guard<std::mutex>g(picsLock);auto i=pics.find(r);return i==pics.end()?0:i->second;}
static Pic&marks(ID3D11Resource*r){if(Pic*p=known(r))return*p;Pic*p=new Pic(r);ID3D11Texture2D*t=0;if(SUCCEEDED(r->QueryInterface(IID_PPV_ARGS(&t)))&&t){t->GetDesc(&p->d);t->Release();}r->SetPrivateDataInterface(PIC_ID,p);p->Release();return*p;}
template<class V>static ID3D11Resource*behindOf(V*v){if(!v)return 0;ID3D11Resource*r=0;v->GetResource(&r);if(r)r->Release();return r;}
struct Chip{
 ID3D11DeviceContext*c;ID3D11DeviceContext1*c1=0;ID3D11Device*d;Pic*rt[2]={};ID3D11DepthStencilView*ds=0;D3D11_RECT sc={},put_={};ID3D11PixelShader*psOne=0;ID3D11VertexShader*vsAll=0;ID3D11DepthStencilState*dWipe=0;ID3D11BlendState*bPlain=0,*bBlind=0;
 Chip(ID3D11Device*D_,ID3D11DeviceContext*o):c(o),d(D_){c->QueryInterface(IID_PPV_ARGS(&c1));D3D11_BLEND_DESC b={};b.RenderTarget[0]={FALSE,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,15};d->CreateBlendState(&b,&bPlain);b.RenderTarget[0].RenderTargetWriteMask=0;d->CreateBlendState(&b,&bBlind);
  D3D11_DEPTH_STENCIL_DESC z={};z.StencilEnable=TRUE;z.StencilReadMask=z.StencilWriteMask=0xff;z.DepthFunc=D3D11_COMPARISON_ALWAYS;z.FrontFace={D3D11_STENCIL_OP_REPLACE,D3D11_STENCIL_OP_REPLACE,D3D11_STENCIL_OP_REPLACE,D3D11_COMPARISON_ALWAYS};z.BackFace=z.FrontFace;d->CreateDepthStencilState(&z,&dWipe);}
 /// As long as `on` is given, nothing of that picture is painted or cleared but the box `r`, or copied from it but `from`, see android/d3d.h.
 struct Fence{ID3D11Texture2D*on=0;D3D11_RECT r={},from={};}fence;
 static D3D11_RECT both(D3D11_RECT a,const D3D11_RECT&b){a={std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};a.right=std::max(a.right,a.left);a.bottom=std::max(a.bottom,a.top);return a;}
 bool fenced(const Pic*p)const{return fence.on&&p&&p->of==fence.on;}
 void clip(const D3D11_RECT&r){if(memcmp(&r,&put_,sizeof r)){put_=r;c->RSSetScissorRects(1,&r);}}
 const D3D11_RECT*told=0; // all that is painted now lies in there, whatever `sc` is
 void ready(){const D3D11_RECT to=fenced(rt[0])?both(sc,fence.r):sc,in=told?Since::both(to,*told):to;clip(to);if(rt[0]&&(!told||Since::size(in)))rt[0]->changed(in.left,in.top,in.right,in.bottom);if(rt[1])rt[1]->changed(to.left,to.top,to.right,to.bottom);}
 /// All that a shape of our own in between changes, put back at the end.
 struct Aside{ID3D11DeviceContext*c;ID3D11RenderTargetView*r[2]={};ID3D11DepthStencilView*z=0;ID3D11BlendState*b=0;float f[4];UINT m=0,ref=0,n=1;ID3D11DepthStencilState*s=0;ID3D11VertexShader*v=0;ID3D11PixelShader*p=0;ID3D11InputLayout*l=0;D3D11_PRIMITIVE_TOPOLOGY t;D3D11_VIEWPORT w={};ID3D11ShaderResourceView*sv=0;
  Aside(ID3D11DeviceContext*o):c(o){c->OMGetRenderTargets(2,r,&z);c->OMGetBlendState(&b,f,&m);c->OMGetDepthStencilState(&s,&ref);c->VSGetShader(&v,0,0);c->PSGetShader(&p,0,0);c->IAGetInputLayout(&l);c->IAGetPrimitiveTopology(&t);c->RSGetViewports(&n,&w);c->PSGetShaderResources(0,1,&sv);}
  ~Aside(){ID3D11ShaderResourceView*no=0;c->PSSetShaderResources(0,1,&no);c->OMSetRenderTargets(r[1]?2:1,r,z);c->PSSetShaderResources(0,1,&sv);c->OMSetBlendState(b,f,m);c->OMSetDepthStencilState(s,ref);c->VSSetShader(v,0,0);c->PSSetShader(p,0,0);c->IASetInputLayout(l);c->IASetPrimitiveTopology(t);if(n)c->RSSetViewports(1,&w);SAFE(r[0]);SAFE(r[1]);SAFE(z);SAFE(b);SAFE(s);SAFE(v);SAFE(p);SAFE(l);SAFE(sv);}Aside(const Aside&)=delete;};
 void shape(const D3D11_RECT&r){c->VSSetShader(vsAll,0,0);c->IASetInputLayout(0);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);clip(r);c->Draw(3,0);}
 /// The ways to look at and to paint in the last few pictures: to ask for them anew every time took longer than to use them. They hold on to their picture, so whoever lets go of one says so.
 struct Way{ID3D11Resource*of;ID3D11RenderTargetView*r;ID3D11ShaderResourceView*v;uint64_t used;};std::vector<Way>ways;uint64_t asked=0;void forget(){for(auto&w:ways){SAFE(w.r);SAFE(w.v);}ways.clear();}
 Way*way(ID3D11Texture2D*t,bool paints){for(auto&w:ways)if(w.of==t&&(paints?w.r!=0:w.v!=0)){w.used=++asked;return&w;}if(ways.size()>7){auto o=std::min_element(ways.begin(),ways.end(),[](const Way&a,const Way&b){return a.used<b.used;});SAFE(o->r);SAFE(o->v);ways.erase(o);}
  Way w={t,0,0,++asked};if(paints){D3D11_RENDER_TARGET_VIEW_DESC q={};q.Format=marks(t).d.Format;q.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;d->CreateRenderTargetView(t,&q,&w.r);}else d->CreateShaderResourceView(t,0,&w.v);if(!w.r&&!w.v)return 0;ways.push_back(w);return&ways.back();}
 /// The box `x` of t gets the mean of the four samples of every dot of f. False: it can't, and nothing happened.
 bool some(ID3D11Texture2D*t,ID3D11Texture2D*f,const D3D11_RECT&x){return some(t,f,&x,1);}
 bool some(ID3D11Texture2D*t,ID3D11Texture2D*f,const D3D11_RECT*x,size_t n){const Pic&a=marks(t),&b=marks(f);if(!psOne||!vsAll||b.d.SampleDesc.Count!=4||!(b.d.BindFlags&D3D11_BIND_SHADER_RESOURCE)||!(a.d.BindFlags&D3D11_BIND_RENDER_TARGET)||a.d.Width!=b.d.Width||a.d.Height!=b.d.Height)return false;Way*w=way(t,true);if(!w)return false;ID3D11RenderTargetView*r=w->r;w=way(f,false);if(!w)return false;ID3D11ShaderResourceView*v=w->v;
  {Aside back(c);ID3D11ShaderResourceView*no=0;c->PSSetShaderResources(0,1,&no);c->OMSetRenderTargets(1,&r,0);c->PSSetShaderResources(0,1,&v);c->OMSetBlendState(bPlain,0,~0u);c->OMSetDepthStencilState(0,0);const D3D11_VIEWPORT z={0,0,(float)a.d.Width,(float)a.d.Height,0,1};c->RSSetViewports(1,&z);c->PSSetShader(psOne,0,0);for(size_t i=0;i<n;i++)shape(x[i]);}
  return true;}
 /// The shaders that lay a layer down, and the same for pictures of a part: those are told where that lies. parted: all of them are there.
 std::vector<std::pair<ID3D11PixelShader**,ID3D11PixelShader*>>withParts;bool parted=false;ID3D11ShaderResourceView*seen[3]={};ID3D11PixelShader*psNow=0;ID3D11Buffer*cbP=0;
 bool parts(){if(!Pic::partsN())return false;ID3D11PixelShader*s=0;for(auto&q:withParts)if(*q.first==psNow)s=q.second;if(!s)return false;Pic*p[2];for(int i=0;i<2;i++){auto*r=behindOf(seen[i*2]);p[i]=r?known(r):0;}if(!(p[0]&&p[0]->fullW)&&!(p[1]&&p[1]->fullW))return false;
  if(!cbP){D3D11_BUFFER_DESC b={32,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER,D3D11_CPU_ACCESS_WRITE,0,0};d->CreateBuffer(&b,0,&cbP);if(!cbP)return false;}D3D11_MAPPED_SUBRESOURCE m;if(FAILED(c->Map(cbP,0,D3D11_MAP_WRITE_DISCARD,0,&m)))return false;float*o=(float*)m.pData;for(int i=0;i<2;i++){const Pic*q=p[i];o[i*4]=q?(float)q->X:0;o[i*4+1]=q?(float)q->Y:0;o[i*4+2]=q?(float)(q->fullW?q->fullW:q->d.Width):1;o[i*4+3]=q?(float)(q->fullW?q->fullH:q->d.Height):1;}c->Unmap(cbP,0);c->PSSetConstantBuffers(3,1,&cbP);c->PSSetShader(s,0,0);return true;}
 void PSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*v){for(UINT i=a;i<a+n&&i<3;i++){auto*q=v[i-a];if(q==seen[i])continue;if(q)q->AddRef();SAFE(seen[i]);seen[i]=q;}c->PSSetShaderResources(a,n,v);}void VSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*v){c->VSSetShaderResources(a,n,v);}void CSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*v){c->CSSetShaderResources(a,n,v);}
 void OMSetRenderTargets(UINT n,ID3D11RenderTargetView*const*r,ID3D11DepthStencilView*z){for(UINT i=0;i<2;i++){auto*q=i<n&&r?behindOf(r[i]):0;rt[i]=q?&marks(q):0;}ds=z;c->OMSetRenderTargets(n,r,z);}
 void RSSetScissorRects(UINT,const D3D11_RECT*r){sc=*r;}void RSSetViewports(UINT n,const D3D11_VIEWPORT*v){c->RSSetViewports(n,v);}void RSSetState(ID3D11RasterizerState*s){c->RSSetState(s);}
 void OMSetDepthStencilState(ID3D11DepthStencilState*s,UINT r){c->OMSetDepthStencilState(s,r);}void OMSetBlendState(ID3D11BlendState*b,const float*f,UINT m){c->OMSetBlendState(b,f,m);}
 void PSSetShader(ID3D11PixelShader*s,const void*,UINT){psNow=s;c->PSSetShader(s,0,0);}void VSSetShader(ID3D11VertexShader*s,const void*,UINT){c->VSSetShader(s,0,0);}void CSSetShader(ID3D11ComputeShader*s,const void*,UINT){c->CSSetShader(s,0,0);}
 void IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY t){c->IASetPrimitiveTopology(t);}void IASetInputLayout(ID3D11InputLayout*l){c->IASetInputLayout(l);}void IASetVertexBuffers(UINT a,UINT n,ID3D11Buffer*const*b,const UINT*s,const UINT*o){c->IASetVertexBuffers(a,n,b,s,o);}
 void PSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*b){c->PSSetConstantBuffers(a,n,b);}void VSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*b){c->VSSetConstantBuffers(a,n,b);}void CSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*b){c->CSSetConstantBuffers(a,n,b);}
 void PSSetSamplers(UINT a,UINT n,ID3D11SamplerState*const*s){c->PSSetSamplers(a,n,s);}void CSSetSamplers(UINT a,UINT n,ID3D11SamplerState*const*s){c->CSSetSamplers(a,n,s);}void CSSetUnorderedAccessViews(UINT a,UINT n,ID3D11UnorderedAccessView*const*v,const UINT*k){c->CSSetUnorderedAccessViews(a,n,v,k);}
 void Draw(UINT n,UINT at){ready();const bool p=parts();c->Draw(n,at);if(p)c->PSSetShader(psNow,0,0);}void DrawInstanced(UINT n,UINT m,UINT at,UINT from){ready();c->DrawInstanced(n,m,at,from);}void Dispatch(UINT x,UINT y,UINT z){c->Dispatch(x,y,z);}
 /// `x`: a part of a picture. One with four samples a dot becomes one with one.
 void CopySubresourceRegion(ID3D11Resource*t,UINT i,UINT X,UINT Y,UINT Z,ID3D11Resource*f,UINT j,const D3D11_BOX*x){D3D11_RESOURCE_DIMENSION k;f->GetType(&k);if(k!=D3D11_RESOURCE_DIMENSION_TEXTURE2D){c->CopySubresourceRegion(t,i,X,Y,Z,f,j,x);return;}Pic&a=marks(t),&b=marks(f);const D3D11_RECT r={(LONG)X,(LONG)Y,(LONG)(X+(x?x->right-x->left:b.d.Width)),(LONG)(Y+(x?x->bottom-x->top:b.d.Height))};
  if(b.d.SampleDesc.Count>1&&a.d.SampleDesc.Count<2){if(!some((ID3D11Texture2D*)t,(ID3D11Texture2D*)f,r)){c->ResolveSubresource(t,0,f,0,DXGI_FORMAT_R8G8B8A8_UNORM);a.changed();return;}}else c->CopySubresourceRegion(t,i,X,Y,Z,f,j,x);a.changed(r.left,r.top,r.right,r.bottom);}
 void CopyResource(ID3D11Resource*t,ID3D11Resource*f){c->CopyResource(t,f);marks(t).changed();}
 void UpdateSubresource(ID3D11Resource*r,UINT i,const D3D11_BOX*x,const void*p,UINT a,UINT b){c->UpdateSubresource(r,i,x,p,a,b);if(Pic*q=known(r))q->changed();}
 void GenerateMips(ID3D11ShaderResourceView*v){c->GenerateMips(v);}void Flush(){c->Flush();}void ClearState(){rt[0]=rt[1]=0;ds=0;put_={};forget();for(auto*&q:seen)SAFE(q);psNow=0;c->ClearState();}
 bool together=false;void between(){} // Direct3D sees by itself what has to wait for what
 void Begin(ID3D11Asynchronous*a){c->Begin(a);}void End(ID3D11Asynchronous*a){c->End(a);}HRESULT GetData(ID3D11Asynchronous*a,void*p,UINT n,UINT f){return c->GetData(a,p,n,f);}
 HRESULT Map(ID3D11Resource*r,UINT i,D3D11_MAP m,UINT f,D3D11_MAPPED_SUBRESOURCE*o){return c->Map(r,i,m,f,o);}void Unmap(ID3D11Resource*r,UINT i){c->Unmap(r,i);}
 static uint64_t colour(const float*z){uint32_t k[4];memcpy(k,z,16);return 1+(((uint64_t)(k[0]*31u^k[1])*2654435761u^(uint64_t)(k[2]*17u+k[3]))&0xffffffffffull)%((1ull<<40)-1);}
 void ClearRenderTargetView(ID3D11RenderTargetView*v,const float*z){c->ClearRenderTargetView(v,z);if(auto*r=behindOf(v)){Pic&p=marks(r);p.changed();p.same[0]=Same{};p.same[0].id=colour(z);p.settled();}}
 void ClearView(ID3D11RenderTargetView*v,const float*z,const D3D11_RECT*r,UINT n){c1->ClearView(v,z,r,n);if(auto*q=behindOf(v))for(UINT i=0;i<n;i++)marks(q).changed(r[i].left,r[i].top,r[i].right,r[i].bottom);}
 void wipe(ID3D11Texture2D*t,const float*z,const D3D11_RECT*){if(Way*w=way(t,true))ClearRenderTargetView(w->r,z);}
 void ClearDepthStencilView(ID3D11DepthStencilView*v,UINT f,float a,UINT8 s){const D3D11_RECT&r=fence.r;if(v==ds&&vsAll&&fenced(rt[0])&&(int64_t)(r.right-r.left)*(r.bottom-r.top)*2<(int64_t)rt[0]->d.Width*rt[0]->d.Height){if(r.right<=r.left||r.bottom<=r.top)return;Aside back(c);c->OMSetBlendState(bBlind,0,~0u);c->OMSetDepthStencilState(dWipe,s);c->PSSetShader(0,0,0);shape(r);}else c->ClearDepthStencilView(v,f,a,s);}
 /// Where two pictures may differ, as far as their numbers tell.
 static Same apart(const Pic&T,const Pic&F){const LONG w=(LONG)F.d.Width,h=(LONG)F.d.Height;Same x;x.grow(0,0,w,h);if(T.d.Width==F.d.Width&&T.d.Height==F.d.Height)for(auto&a:T.same)for(auto&b:F.same)if(a.id&&a.id==b.id){Same u=a;u.grow(b.l,b.t,b.r,b.b);if(u.empty()){x=u;continue;}
   u.l=std::max(u.l,(LONG)0);u.t=std::max(u.t,(LONG)0);u.r=std::min(u.r,w);u.b=std::min(u.b,h);if((int64_t)(u.r-u.l)*(u.b-u.t)<(int64_t)(x.r-x.l)*(x.b-x.t))x=u;}return x;}
 /// Brings t, a copy of f, up to date in these boxes only, see since.h. What it lacks elsewhere is remembered.
 void refresh(ID3D11Texture2D*t,ID3D11Texture2D*f,const D3D11_RECT*v,size_t n){if(!t||!f)return;Pic&T=marks(t),&F=marks(f);const Same x=apart(T,F);const D3D11_RECT in={x.l,x.t,x.r,x.b},all={0,0,(LONG)F.d.Width,(LONG)F.d.Height};Since&s=F.lacks;static uint64_t next;if(!s.id||T.copyOf!=s.id)s.begin(++next,in);else s.only(in);
  std::vector<D3D11_RECT>o;for(size_t i=0;i<n;i++){D3D11_RECT k=Since::both(v[i],all),r;if(fenced(&F))k=Since::both(k,fence.from);if(Since::size(k)&&s.lacks(k,r)){o.push_back(r);s.got(r);}}
  if(!o.empty()){int64_t sum=0;for(auto&r:o)sum+=Since::size(r);if(sum*3>Since::size(all)*2||!some(t,f,o.data(),o.size())){c->ResolveSubresource(t,0,f,0,DXGI_FORMAT_R8G8B8A8_UNORM);o.assign(1,all);sum=Since::size(all);}for(auto&r:o){T.changed(r.left,r.top,r.right,r.bottom);s.got(r);}underDid.dots+=(double)sum;underDid.times++;}else underDid.spared++;T.copyOf=s.id;}
 void ResolveSubresource(ID3D11Texture2D*t,UINT,ID3D11Texture2D*f,UINT,DXGI_FORMAT q){if(!t||!f)return;static uint64_t next=(uint64_t)1<<40;Pic&T=marks(t),&F=marks(f);const LONG w=(LONG)F.d.Width,h=(LONG)F.d.Height;Same x=apart(T,F);
  const bool cut=fenced(&F);if(cut){const D3D11_RECT k=both({x.l,x.t,x.r,x.b},fence.from);x.l=k.left;x.t=k.top;x.r=k.right;x.b=k.bottom;}
  if(!x.empty()){const bool most=(int64_t)(x.r-x.l)*(x.b-x.t)*3>(int64_t)w*h*2;if(most||!some(t,f,{x.l,x.t,x.r,x.b})){c->ResolveSubresource(t,0,f,0,q);x.l=x.t=0;x.r=w;x.b=h;}T.no=++contents;}
  if(cut){T.changed(x.l,x.t,x.r,x.b);return;} // the rest may differ as before
  T.same[0]=F.same[0];F.same[1]=Same{};F.same[1].id=++next;T.same[1]=F.same[1];T.rough.id=0;}
 void stale(ID3D11Texture2D*,ID3D11Texture2D*){}
 HRESULT QueryInterface(Chip**o){*o=c1?this:0;return S_OK;}
};
