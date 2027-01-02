// While fingers move the page nothing of it is painted: the last finished picture of all layers together is laid where it belongs now, straight onto the screen's picture. One pass,
// however many layers there are. Around it lies the widest one there was, under that the whole page in small, so that no paint is missing after zooming out. Once the
// fingers rest the layers are painted one after the other behind it, and it goes when all of them are sharp; what takes longer is shown layer by layer, as before.
#pragma once
/// A finished picture of the page in view m. key: what is on it; due: the smaller copies are out of date.
struct Still{ID3D11Texture2D*t=0;ID3D11RenderTargetView*r=0;ID3D11ShaderResourceView*v=0;UINT w=0,h=0;float m[6]={};uint64_t key=0;bool ok=false,due=false;void drop(){SAFE(r);SAFE(v);SAFE(t);ok=false;}
 bool room(){if(t&&(w!=tw||h!=th))drop();ok=false;if(!t){const bool s=scant;resolved(t,v,true);scant=s;if(t)D->CreateRenderTargetView(t,0,&r);w=tw;h=th;}if(!t||!r||!v){drop();return false;}return true;}};static Still near_,far_;
static struct{bool on=false,good=false;uint64_t key=0,ui=0;uint32_t at=0,from=0;}glide; // on: the page shows a still; key, good: what the last picture of scene() has on it, and whether all of it was sharp; at: when the view last moved; ui: the interface that is on the screen
static void glideGone(){ahead_.gone();near_.drop();far_.drop();glide.on=false;glide.key=0;}
static const uint32_t REST_MS=60,WAIT_MS=300; // how long the view has to lie still before anything is painted, and how long the page may wait to be sharp all at once
/// Lays the still pictures on `to` as they lie in view f.
static void glideShow(const DsFrame*f,ID3D11RenderTargetView*to){ID3D11ShaderResourceView*nul[4]={};C->OMSetRenderTargets(0,0,0);C->PSSetShaderResources(0,4,nul);viewport(tw,th);cbuf(cbF,f,false);ID3D11Buffer*cb[2]={cbF,cbC};C->VSSetConstantBuffers(0,2,cb);C->PSSetConstantBuffers(0,2,cb);ID3D11SamplerState*ss[2]={sW,sC};C->PSSetSamplers(0,2,ss);C->RSSetState(rs);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);
 const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};auto on=[&](const Still&s){return s.ok&&s.key==glide.key;};
 // What the newest one covers for certain, paper and desk need not be painted for.
 D3D11_RECT in={0,0,0,0};const bool up=f->m[1]==0&&f->m[3]==0&&f->m[0]>0&&f->m[4]>0;auto at=[](float v,UINT most){return(LONG)std::clamp(v,0.f,(float)most);};const D3D11_RECT page=up?D3D11_RECT{at(ceilf(f->art[0]*f->m[0]+f->m[2])+2,tw),at(ceilf(f->art[1]*f->m[4]+f->m[5])+2,th),at(floorf((f->art[0]+f->art[2])*f->m[0]+f->m[2])-2,tw),at(floorf((f->art[1]+f->art[3])*f->m[4]+f->m[5])-2,th)}:D3D11_RECT{0,0,0,0};
 auto around=[&](const D3D11_RECT&q,auto draw){if(q.right<=q.left||q.bottom<=q.top){draw();return;}const D3D11_RECT v[4]={{0,0,all.right,q.top},{0,q.bottom,all.right,all.bottom},{0,q.top,q.left,q.bottom},{q.right,q.top,all.right,q.bottom}};for(auto&x:v)if(x.right>x.left&&x.bottom>x.top){C->RSSetScissorRects(1,&x);draw();}C->RSSetScissorRects(1,&all);};
 if(up&&on(near_)){in=lies(near_.m,f->m);in={std::max(in.left,page.left),std::max(in.top,page.top),std::min(in.right,page.right),std::min(in.bottom,page.bottom)};}
 for(Still*s:{&far_,&near_})if(on(*s)&&s->due&&zoomOf(f->m)<zoomOf(s->m)*.95f){C->GenerateMips(s->v);s->due=false;}
 C->OMSetRenderTargets(1,&to,WITH_DS(to));C->VSSetShader(vsq,0,0);C->OMSetBlendState(bNone,0,~0u);C->PSSetShader(psa,0,0);around(in,[&]{C->Draw(3,0);});
 const bool big=ahead_.useful(f->m),whole_=big&&ahead_.covers(f->m),only=whole_&&(!on(near_)||zoomOf(near_.m)<ahead_.m[0]*1.1f),over_=big&&on(near_)&&zoomOf(near_.m)<std::min(ahead_.m[0],zoomOf(f->m))*.95f; // the page in large, see sharp_page.h: nothing else is needed, or it lies over the last picture, or under it
 C->OMSetBlendState(bOver,0,~0u);C->PSSetShader(psst,0,0);auto lay=[&](ID3D11ShaderResourceView*v,const float*m){float k[12]={};warp(m,f->m,k+4);comC(k,12);C->PSSetShaderResources(0,1,&v);C->Draw(3,0);};
 auto large=[&]{const D3D11_RECT q=ahead_.part(f->m);for(LONG y=q.top;y<q.bottom;y++)for(LONG x=q.left;x<q.right;){if(!ahead_.ok[(size_t)y*ahead_.cols+x]){x++;continue;}LONG e=x;while(e<q.right&&ahead_.ok[(size_t)y*ahead_.cols+e])e++;const D3D11_RECT r=ahead_.lies_(f->m,x,y,e,y+1);if(r.right>r.left&&r.bottom>r.top){C->RSSetScissorRects(1,&r);lay(ahead_.v,ahead_.m);}x=e;}C->RSSetScissorRects(1,&all);};
 if(only)large();else{
 if(!whole_&&(!on(near_)||!insideOf(near_.m,f->m)))around(in,[&]{if(wholeHas())lay(wv.acV[wholeI],whole.m);if(on(far_))lay(far_.v,far_.m);});
 if(big&&!over_)large();if(on(near_))lay(near_.v,near_.m);if(over_)large();}
 if(psr){C->PSSetShader(psr,0,0);around(page,[&]{C->Draw(3,0);});}
 C->PSSetShaderResources(0,4,nul);if(to!=msR)C->OMSetRenderTargets(0,0,0);}
/// Someone wants to look at the page as it is shown now: a colour is picked from it.
static bool glideLook(){if(!glide.on||!acR[accI])return false;glideShow(&lf,acR[accI]);ex.stackK=0;pageGone();return true;}
/// Before the view moves away from the picture of the last frame.
static bool glideTake(const DsLayer*l,size_t nl){if(near_.ok&&near_.key==glide.key&&(!far_.ok||far_.key!=glide.key||zoomOf(near_.m)<=zoomOf(far_.m)||zoomOf(far_.m)>=zoomOf(lf.m)))std::swap(near_,far_);
 if(!near_.room())return false;Still&s=near_;
 if(glide.good){std::swap(s.t,acT[accI]);std::swap(s.r,acR[accI]);std::swap(s.v,acV[accI]);}
 else{viewport(tw,th);C->PSSetShaderResources(0,1,&acV[accI]);C->OMSetDepthStencilState(dOff,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);quad(psld,s.r);wholeUnder(&lf,l,nl,s.r);C->OMSetRenderTargets(0,0,0);} // with what lay where a layer had no paint yet
 ex.stackK=0;memcpy(s.m,lf.m,24);s.key=glide.key;s.ok=s.due=true;return true;}
/// Once a frame, before scene(). 0: that paints this one, as always. 1: only the stills are shown. 2: they are, and it paints behind them.
static int glideStep(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*ld_,size_t nd_,bool can){can=can&&psst&&roomStep<2&&whole.still&&!opening&&heldV.empty()&&canPaint()&&f->art[2]>0&&f->art[3]>0&&f->bg[3]<=1.5f;/* without paper: its squares keep their size */for(size_t i=0;i<nl&&can;i++)can=!l[i].part;
 const uint64_t key=can?hash(f->bg,32,whole.now)|1:0;if(!can||key!=glide.key){glide.on=false;glide.key=key;glide.good=false;near_.ok=far_.ok=false;return 0;}
 if(glide.on&&(lf.w!=f->w||lf.h!=f->h))glide.on=false; // turned while fingers move the page: the stills have the size it had
 if(ahead_.t&&whole.still)ahead_.compare(f,l,nl,ld_,nd_);const bool moved=memcmp(lf.m,f->m,24)!=0;if(moved)glide.at=nowms();
 if(!glide.on){if(!moved||lf.w!=f->w||lf.h!=f->h||!glideTake(l,nl))return 0;glide.on=true;glide.ui=0;}
 const uint32_t t=nowms()-glide.at;if(t<REST_MS)return 1;if(t>=REST_MS+(ahead_.covers(f->m)?3000:WAIT_MS)/* it is sharp enough to wait for the rest */){glide.on=false;return 0;}return 2;}
/// Does the screen show just this already, page and interface?
static bool glideSame(const DsFrame*f,const DsVtx*u,size_t nu,const DsUi*uc,size_t nuc){uint64_t h=hash(f->m,24,1469598103934665603ull);auto add=[&](const void*p,size_t n){const uint8_t*q=(const uint8_t*)p;for(;n>=8;n-=8,q+=8){uint64_t x;memcpy(&x,q,8);h=(h^x)*0x9E3779B97F4A7C15ull;h^=h>>29;}h=hash(q,n,h);};add(u,nu*sizeof*u);add(uc,nuc*sizeof*uc);h|=1;const bool same=h==glide.ui;glide.ui=h;return same;}
