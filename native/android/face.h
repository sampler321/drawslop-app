// The interface as a finished picture, see-through where there is nothing. It is only painted again in the squares where its draws changed, and the page and it are only laid
// together where one of them did: while the pen draws that is the box around the line, and it used to be all of the screen with four samples a dot. Included by host_win.cpp.
#pragma once
#include <cstdarg>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif
/// Squares of the screen.
struct Squares{static const int S=64;int w=0,h=0;std::vector<uint8_t>on;
 void fit(UINT W,UINT H){w=(int)(W+S-1)/S;h=(int)(H+S-1)/S;on.assign((size_t)w*h,0);}
 void all(){std::fill(on.begin(),on.end(),1);}bool any()const{return std::find(on.begin(),on.end(),1)!=on.end();}
 void add(float l,float t,float r,float b,const D3D11_RECT&c){l=std::max(l-1,(float)c.left);t=std::max(t-1,(float)c.top);r=std::min(r+1,(float)c.right);b=std::min(b+1,(float)c.bottom);if(!(r>l&&b>t))return;const int x0=std::max(0,(int)l/S),y0=std::max(0,(int)t/S),x1=std::min(w-1,(int)r/S),y1=std::min(h-1,(int)b/S);for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)on[(size_t)y*w+x]=1;}
 /// As boxes that do not overlap. When there are more than `most` one box around them all, and then those squares count too.
 std::vector<D3D11_RECT>boxes(size_t most=~(size_t)0){std::vector<D3D11_RECT>v;const LONG W=(LONG)tw,H=(LONG)th;int l=w,t=h,r=0,b=0;
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){if(!on[(size_t)y*w+x])continue;int e=x;while(e<w&&on[(size_t)y*w+e])e++;l=std::min(l,x);r=std::max(r,e);t=std::min(t,y);b=y+1;const D3D11_RECT q={x*S,y*S,std::min<LONG>(W,e*S),std::min<LONG>(H,(y+1)*S)};bool more=false;for(auto&p:v)if(p.left==q.left&&p.right==q.right&&p.bottom==q.top){p.bottom=q.bottom;more=true;break;}if(!more)v.push_back(q);x=e;}
  // Too many: the two that lie best together become one, until they are few enough. One box around all of them was the whole window, with a button that changed at the top and a slider at the side.
  if(v.size()>most&&v.size()<=80&&most>0){auto sum=[](const D3D11_RECT&a,const D3D11_RECT&b){return D3D11_RECT{std::min(a.left,b.left),std::min(a.top,b.top),std::max(a.right,b.right),std::max(a.bottom,b.bottom)};};
   while(v.size()>most){size_t a=0,c=1;int64_t best=INT64_MAX;for(size_t i=0;i<v.size();i++)for(size_t j=i+1;j<v.size();j++){const int64_t k=Since::size(sum(v[i],v[j]))-Since::size(v[i])-Since::size(v[j]);if(k<best){best=k;a=i;c=j;}}
    D3D11_RECT q=sum(v[a],v[c]);v.erase(v.begin()+(long)c);v.erase(v.begin()+(long)a);/* none may lie over another */for(size_t i=0;i<v.size();)if(Since::size(Since::both(v[i],q))){q=sum(q,v[i]);v.erase(v.begin()+(long)i);i=0;}else i++;v.push_back(q);}
   for(auto&q:v)for(LONG y=q.top/S;y*S<q.bottom;y++)for(LONG x=q.left/S;x*S<q.right;x++)on[(size_t)y*w+x]=1;return v;}
  if(v.size()>most){for(int y=t;y<b;y++)for(int x=l;x<r;x++)on[(size_t)y*w+x]=1;v.assign(1,{l*S,t*S,std::min<LONG>(W,r*S),std::min<LONG>(H,b*S)});}return v;}};
struct Drawn{DsUi x;D3D11_RECT c;uint64_t k;}; // what is drawn, within which box, and all that it reads besides its points
static struct{ID3D11Texture2D*t=0;ID3D11RenderTargetView*r=0;ID3D11ShaderResourceView*v=0;UINT w=0,h=0;std::vector<DsVtx>u;std::vector<Drawn>d;Squares has;bool ok=false,under=false;uint64_t page=0,turn=0;Squares past[8];/* what changed in the last frames */}face;
static void faceGone(){SAFE(face.v);SAFE(face.r);SAFE(face.t);face.ok=false;face.w=face.h=0;}
static uint64_t facePic(ID3D11ShaderResourceView*v){return v&&v->t?v->t->no:0;}
static void faceMark(Squares&s,const Drawn&d,const DsVtx*u,size_t a,size_t b){if(d.x.kind==6){s.add(d.x.x,d.x.y,d.x.x+d.x.w,d.x.y+d.x.h,d.c);return;}
 for(size_t i=a;i+2<b;i+=3){const DsVtx*p=u+d.x.start+i;s.add(std::min({p[0].x,p[1].x,p[2].x}),std::min({p[0].y,p[1].y,p[2].y}),std::max({p[0].x,p[1].x,p[2].x}),std::max({p[0].y,p[1].y,p[2].y}),d.c);}}
/// The looks and pictures that strokes in the interface are painted with: samples of brushes.
static uint64_t faceLooks(const DsVtx*v,size_t n,uint64_t k){uint32_t last=~0u;for(size_t i=0;i<n;i++)if(v[i].s!=last){last=v[i].s;const size_t r=last&RM;if(r+8<=shp.size())k=hash(&shp[r],8*sizeof(DsShape),k);}k=hash(&uploads,8,k);return k;}
/// The window's picture, or what stands in for it where a test has no window.
static ID3D11Texture2D*faceOn(){return S?S->t:shotT;}
/// Whether this frame can be made that way; if so its picture is there. Where a picture can not take four samples a dot by itself (most of Linux) it is painted in msT, and the
/// boxes that changed are settled into it.
static bool faceCan(){const ID3D11Texture2D*o=faceOn();if(!o||!msT||!dsV||!psld||!pscp||o->d.Width!=tw||o->d.Height!=th)return false;static UINT no;if(face.w==tw&&face.h==th)return face.v&&(face.t->soft?face.t->d.SampleDesc.Count==msT->d.SampleDesc.Count:!msT->soft);if(no==tw*th)return false;faceGone();
 const bool l=lacking;D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{msT->soft?msT->d.SampleDesc.Count:1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE};if(SUCCEEDED(D->CreateTexture2D(&d,0,&face.t))&&(face.t->soft||!msT->soft)){D->CreateRenderTargetView(face.t,0,&face.r);D->CreateShaderResourceView(face.t,0,&face.v);face.w=tw;face.h=th;}else{SAFE(face.t);no=tw*th;}lacking=l;return face.v!=0;}
/// Paints what changed. `paint(target, box)`: all of the interface within the box; `bare(layer)`: it shows no thumbnail; `lay(target)`: the small page where layers do not reach, over the page. glides: the page is a finished picture that fingers move, see glide.h.
static void faceNote(const char*f,...);
template<class P,class B,class L>static void faceShow(const DsFrame*f,ID3D11Texture2D*page,ID3D11ShaderResourceView*pageV,const DsVtx*u,size_t nu,const DsUi*uc,size_t nuc,bool under,bool glides,P paint,B bare,L lay){auto&w=face;const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};
 static std::vector<Drawn>now;now.clear();D3D11_RECT c=all;uint64_t edge=0;
 for(size_t i=0;i<nuc;i++){const DsUi&x=uc[i];if(x.kind==3){c={(LONG)x.x,(LONG)x.y,(LONG)(x.x+x.w),(LONG)(x.y+x.h)};if(x.w<=0)c=all;continue;}if(!x.count||x.kind==7||(size_t)x.start+x.count>nu)continue;const DsVtx*v=u+x.start;if(x.kind==8){edge=hash(v,x.count*sizeof*v,edge|1);continue;}
  uint64_t k=hash(&edge,8);edge=0;const uint32_t t=x.tex;if(x.kind==6){k=hash(&x.tex,20,k);k=faceLooks(v,x.count,k);const size_t r=t&RM;if(r+8<=shp.size())k=hash(&shp[r],8*sizeof(DsShape),k);if(i+1<nuc&&uc[i+1].kind==7){const DsUi&y=uc[i+1];k=hash(&y.tex,20,k);if((size_t)y.start+y.count<=nu){k=hash(u+y.start,y.count*sizeof*u,k);k=faceLooks(u+y.start,y.count,k);}}}
  else if(x.kind==1||x.kind==4||x.kind==9)k=faceLooks(v,x.count,k);
  else{const uint64_t q[2]={x.kind==2?bare((int)(t%MAXL))?0:facePic(lyV[t%MAXL]):x.kind==5?facePic(nv.acV[navI]):x.kind==10?facePic(phV):x.kind==20&&t<picV.size()?facePic(picV[t]):0,facePic(atlasV)};k=hash(q,16,k);}
  now.push_back({x,c,k});}
 // The draws before and after what changed are the same ones: only what lies between them is looked at.
 Squares s;s.fit(tw,th);auto like=[&](const Drawn&a,const Drawn&b){return a.k==b.k&&a.x.kind==b.x.kind&&!memcmp(&a.c,&b.c,sizeof a.c);};auto same=[&](const Drawn&a,const Drawn&b){return like(a,b)&&a.x.count==b.x.count&&!memcmp(&w.u[a.x.start],u+b.x.start,a.x.count*sizeof*u);};
 if(!w.ok)s.all();else{const size_t A=w.d.size(),B_=now.size(),m=std::min(A,B_);size_t p=0,e=0;while(p<m&&same(w.d[p],now[p]))p++;while(e<m-p&&same(w.d[A-1-e],now[B_-1-e]))e++;const bool pairs=A==B_;
  for(size_t i=p;i<std::max(A,B_)-e;i++){const Drawn*a=i<A-e?&w.d[i]:0,*b=i<B_-e?&now[i]:0;
   if(pairs&&like(*a,*b)&&a->x.kind!=6){const DsVtx*x=&w.u[a->x.start],*y=u+b->x.start;const size_t T=3*sizeof*u,n=a->x.count/3,k=b->x.count/3,z=std::min(n,k);if(n==k){for(size_t j=0;j<n;j++)if(memcmp(x+j*3,y+j*3,T)){faceMark(s,*a,w.u.data(),j*3,j*3+3);faceMark(s,*b,u,j*3,j*3+3);}continue;}
    size_t q=0,r=0;while(q<z&&!memcmp(x+q*3,y+q*3,T))q++;while(r<z-q&&!memcmp(x+(n-1-r)*3,y+(k-1-r)*3,T))r++;faceMark(s,*a,w.u.data(),q*3,(n-r)*3);faceMark(s,*b,u,q*3,(k-r)*3);continue;}
   if(a)faceMark(s,*a,w.u.data(),0,a->x.count);if(b)faceMark(s,*b,u,0,b->x.count);}}
 const bool new_=!w.ok||s.any();w.ok=false;
 if(new_){const float zero[4]={};const auto v=s.boxes(6);if(!v.empty())faceNote("new %zu boxes, first %d,%d %d,%d last %d,%d %d,%d draws %zu of %zu glides %d under %d %ux%u",v.size(),(int)v[0].left,(int)v[0].top,(int)v[0].right,(int)v[0].bottom,(int)v.back().left,(int)v.back().top,(int)v.back().right,(int)v.back().bottom,now.size(),w.d.size(),glides,under,tw,th);C->PSSetShaderResources(0,1,&atlasV);ID3D11RenderTargetView*to=w.t->soft?w.r:msR;C->OMSetRenderTargets(1,&to,dsV);if(v.size()==1&&v[0].left<=0&&v[0].top<=0&&v[0].right>=(LONG)tw&&v[0].bottom>=(LONG)th)C->ClearRenderTargetView(to,zero);else for(auto&q:v)C->ClearView(to,zero,&q,1);for(auto&q:v)paint(to,&q);C->calm(to->t,dsT);
  if(to!=w.r){C->OMSetRenderTargets(0,0,0);for(auto&q:v){const D3D11_BOX b={(UINT)q.left,(UINT)q.top,0,(UINT)q.right,(UINT)q.bottom,1};C->CopySubresourceRegion(w.t,0,b.left,b.top,0,msT,0,&b);}}
  w.has.fit(tw,th);for(auto&d:now)faceMark(w.has,d,u,0,d.x.count);w.u.assign(u,u+nu);w.d=now;}
 // The window's picture: what it was, but where the page or the interface is another.
 ID3D11Texture2D*o=faceOn();const Same a=page->since,b=o->since;if(glides||!w.page||a.id!=w.page||under||w.under)s.all();else if(!a.empty())s.add((float)a.l,(float)a.t,(float)a.r,(float)a.b,all);
 // The picture painted in may be one of several that take turns: all that changed since its own last turn.
 const uint64_t turn=++w.turn,last=b.id&&b.empty()&&laidAt.count(o->t)?laidAt[o->t]:0;w.past[turn%8]=s;if(!last||turn-last>7)s.all();else for(uint64_t k=last+1;k<turn;k++){const auto&q=w.past[k%8];if(q.on.size()!=s.on.size()){s.all();break;}for(size_t i=0;i<s.on.size();i++)s.on[i]|=q.on[i];}
 {int64_t k=0;for(auto&q:s.boxes())k+=Since::size(q);if(k>300000)faceNote("window %lldK dots: page id %d since %d,%d %d,%d; last %llu turn %llu",(long long)k/1000,(int)(a.id==w.page),(int)a.l,(int)a.t,(int)a.r,(int)a.b,(unsigned long long)last,(unsigned long long)turn);}
 if(s.any()){ID3D11RenderTargetView*r=0;D->CreateRenderTargetView(o,0,&r);if(!r)return;ID3D11ShaderResourceView*nul[4]={};C->OMSetRenderTargets(0,0,0);C->PSSetShaderResources(0,4,nul);if(glides){C->RSSetScissorRects(1,&all);glideShow(f,r);}else{C->PSSetShaderResources(0,1,&pageV);C->OMSetDepthStencilState(dOff,0);for(auto&q:s.boxes(12)){C->RSSetScissorRects(1,&q);quad(pscp,r);}}C->PSSetShaderResources(0,1,nul);C->RSSetScissorRects(1,&all);if(under)lay(r);
  for(size_t i=0;i<s.on.size();i++)s.on[i]&=w.has.on[i];C->OMSetRenderTargets(1,&r,0);C->OMSetDepthStencilState(dOff,0);C->OMSetBlendState(bOver,0,~0u);C->PSSetShaderResources(0,1,&w.v);C->VSSetShader(vsq,0,0);C->PSSetShader(psld,0,0);for(auto&q:s.boxes()){C->RSSetScissorRects(1,&q);C->Draw(3,0);}C->PSSetShaderResources(0,1,nul);C->OMSetRenderTargets(0,0,0);SAFE(r);}
 C->RSSetScissorRects(1,&all);static uint64_t n;if(glides)w.page=0;else{page->since=Same{};page->since.id=w.page=++n;}o->since=Same{};o->since.id=++n;laidAt[o->t]=turn;w.under=under;w.ok=true;}
/// For tests (DS_CHECK=1; on Android "setprop debug.drawslop.check 1"; 10: every tenth): after a picture made of what changed, all of it is made anew, and where the two are not the same the log says so.
static int faceTold(){static const int on=[]{const char*e=getenv("DS_CHECK");if(e)return atoi(e);
#ifdef __ANDROID__
 char v[92]={};__system_property_get("debug.drawslop.check",v);return atoi(v);
#else
 return 0;
#endif
 }();return on;}
static std::string faceDid[8];static int faceAt;static void faceNote(const char*f,...){char b[200];va_list a;va_start(a,f);vsnprintf(b,200,f,a);va_end(a);static int told;if(told++<900)logf("DBG %s",b);faceDid[faceAt++%8]=b;}
template<class F>static void faceCheck(F again){static int turn;if(++turn%std::max(1,faceTold()))return;static std::vector<uint8_t>a,b;static int told;static uint64_t n,wrong;auto get=[&](std::vector<uint8_t>&v){ID3D11Texture2D*o=faceOn();v.resize((size_t)tw*th*4);C->Flush();glBindFramebuffer(GL_FRAMEBUFFER,fbo(o,0,0));glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,(GLsizei)tw,(GLsizei)th,GL_RGBA,GL_UNSIGNED_BYTE,v.data());};
 get(a);face.ok=false;face.page=0;again();get(b);n++;int l=(int)tw,t=(int)th,r=0,q=0;size_t k=0;for(int y=0;y<(int)th;y++)for(int x=0;x<(int)tw;x++){const uint8_t*c=&a[((size_t)y*tw+x)*4],*d=&b[((size_t)y*tw+x)*4];if(abs(c[0]-d[0])+abs(c[1]-d[1])+abs(c[2]-d[2])<=24)continue;k++;l=std::min(l,x);r=std::max(r,x+1);t=std::min(t,y);q=std::max(q,y+1);}
 if(k>20){wrong++;if(told++<40)logf("CHECK picture %llu: %zu dots are not what they should be, within %d,%d to %d,%d",(unsigned long long)n,k,l,t,r,q);if(told<=40)for(int i=std::max(0,faceAt-9);i<faceAt-1;i++)logf("CHECK   %s",faceDid[i%8].c_str());}else if(n%200==0)logf("CHECK %llu pictures, %llu wrong",(unsigned long long)n,(unsigned long long)wrong);}
