// The whole page in small, to lie where the picture on the screen has no paint yet: after zooming out or moving, a full drawing takes a moment to be painted
// anew, and all around the old view the page was empty until then. As small() in native/ios/host_ios.mm. It has targets of its own, apart from the navigator's.
#pragma once
static TS wv;static int wholeI;static struct{uint64_t key=0,tried=0,now=0,gen=0;float m[6]={};bool still=false;uint32_t at=0;}whole; // key: what it shows; now: what is asked for, since when: at; still: nothing is under the pen
/// All that the picture depends on besides the view. Called once a frame; a layer that is painted anew makes it another picture.
static void wholeAsk(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){for(size_t i=0;i<nl;i++)if(l[i].dirty){whole.gen++;break;}uint64_t h=hash(&f->photo,20,hash(f->sheet,16,hash(&f->paper,4,hash(&f->grid,4,hash(f->art,48,whole.gen*31+photoG*7ull+sheetG+1469598103934665603ull)))));
 for(size_t i=0;i<nl;i++){DsLayer q=l[i];q.first=q.dirty=0;h=hash(&q,sizeof q,h);}h|=1;if(h!=whole.now){whole.now=h;whole.at=nowms();}whole.still=nl>0;for(size_t i=0;i<nd&&whole.still;i++)whole.still=d[i].src==0;}
static bool wholeDue(){return whole.still&&!pending&&whole.key!=whole.now&&whole.tried!=whole.now&&nowms()-touched>500&&nowms()-whole.at>500;} // a drawing that changes by itself every frame is not painted in small every frame
/// Its size and view: twice as wide as the navigator, as on the iPad.
static DsFrame wholeView(const DsFrame*f,float*m){float w=272*dpi,h=w*f->art[3]/f->art[2],most=230*dpi;if(h>most)w*=most/h;
 UINT nw=(UINT)std::clamp(w*2,64.f,2048.f),nh=std::max(1u,std::min(2048u,(UINT)(nw*f->art[3]/f->art[2]+.5f)));DsFrame g=*f;float k[6]={nw/f->art[2],0,-f->art[0]*nw/f->art[2],0,nh/f->art[3],-f->art[1]*nh/f->art[3]};memcpy(g.m,k,24);memcpy(m,k,24);g.w=(float)nw;g.h=(float)nh;g.grid=0;return g;}
/// Its targets, with `paint` also those to paint in. New ones are empty: what it showed is gone then.
static bool wholeRoom(const DsFrame&g,bool paint){swapset(wv);if(tw!=(UINT)g.w||th!=(UINT)g.h||!acR[0]||!acR[1]||(paint&&(!msR||!dsV))){whole.key=0;tw=(UINT)g.w;th=(UINT)g.h;texs();}const bool ok=acR[0]&&acR[1]&&acV[0]&&acV[1]&&(!paint||(msR&&dsV));swapset(wv);return ok;}
/// Only what came out is kept: the rest takes many times as much.
static void wholeLean(){swapset(wv);for(int i=0;i<4;i++){SAFE(pt.v[i]);SAFE(pt.r[i]);SAFE(pt.t[i]);}SAFE(udV);SAFE(udT);mx.drop();SAFE(ex.liveV);SAFE(ex.liveT);SAFE(ex.backV);SAFE(ex.backT);SAFE(ex.artT);ex.stackK=0;SAFE(msR);SAFE(dsV);SAFE(msT);SAFE(dsT);for(int i=0;i<MAXL;i++){SAFE(lyV[i]);SAFE(lyT[i]);ls[i].ok=false;}swapset(wv);}
/// Paints it, when nothing has been done for a moment and it costs no more than a few frames; it is painted in one go. Says what that cost, see tune().
static float wholePaint(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){if(!wholeDue())return 0;whole.tried=whole.now;if(f->art[2]<=0||f->art[3]<=0)return 0;float m[6];DsFrame g=wholeView(f,m);float est=0;bool can=true;const float most=share*4.5f;
 const UINT ow=tw,oh=th;tw=(UINT)g.w;th=(UINT)g.h;for(size_t i=0;i<nl&&can;i++){if(!l[i].visible)continue;size_t a=l[i].first,b=std::min<size_t>(a+l[i].count,nd);layerAt=a;layerEnd=b;for(size_t q=a;q<b&&est<=most;q++)est+=drawCost(d[q],g.m);can=est<=most&&!unknownMix(d,a,b);}tw=ow;th=oh;
 if(!can||!wholeRoom(g,true))return 0;swapset(wv);inNav=true;wholeI=scene(&g,l,nl,d,nd,true);smaller(acV[wholeI]);bool all=canPaint();for(size_t i=0;i<nl;i++)if(l[i].visible&&!lyV[l[i].tex%MAXL])all=false;swapset(wv);inNav=false;memcpy(whole.m,m,24);whole.key=all?whole.now:0;/* without memory for a layer it would show the page without that */C->OMSetRenderTargets(0,0,0);wholeLean();return est;}
/// After the picture `a` of this frame: takes it over in small when all of the page is in it and done; that costs nothing, however full the drawing is.
static void wholeTake(const DsFrame*f,const DsLayer*l,size_t nl,int a){if(!whole.still||pending||whole.key==whole.now||f->art[2]<=0||f->art[3]<=0||!acV[a]||fabsf(f->m[1])+fabsf(f->m[3])>1e-5f)return;for(size_t i=0;i<nl;i++)if(l[i].visible&&memcmp(ls[l[i].tex%MAXL].m,f->m,24))return;
 float x0=f->m[0]*f->art[0]+f->m[2],y0=f->m[4]*f->art[1]+f->m[5],x1=x0+f->m[0]*f->art[2],y1=y0+f->m[4]*f->art[3];if(std::min(x0,x1)<-.5f||std::min(y0,y1)<-.5f||std::max(x0,x1)>tw+.5f||std::max(y0,y1)>th+.5f)return;
 float m[6];DsFrame g=wholeView(f,m);if(!wholeRoom(g,false))return;smaller(acV[a]);memcpy(whole.m,m,24);float k[12]={};warp(f->m,g.m,k+4);comC(k,12);C->PSSetConstantBuffers(1,1,&cbC);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);C->OMSetRenderTargets(0,0,0);viewport(wv.tw,wv.th);C->PSSetShaderResources(0,1,&acV[a]);quad(pswp,wv.acR[0]);
 ID3D11ShaderResourceView*nul[1]={};C->PSSetShaderResources(0,1,nul);C->OMSetRenderTargets(0,0,0);viewport(tw,th);wholeI=0;smaller(wv.acV[0]);whole.key=whole.now;if(wv.msT)wholeLean();}
/// Lays it on msT wherever a layer still shows an older view that did not reach that far. In bands, so a turned view needs no more than an upright one.
static void wholeUnder(const DsFrame*f,const DsLayer*l,size_t nl,ID3D11RenderTargetView*to=0/* or on this */){if(!to)to=msR;if(!whole.still||whole.key!=whole.now||!wv.acV[wholeI]||!pswp)return;struct Q{float x[4],y[4];};std::vector<Q>old;const float X[4]={0,(float)tw,(float)tw,0},Y[4]={0,0,(float)th,(float)th};
 for(size_t i=0;i<nl;i++){const float*z=ls[l[i].tex%MAXL].m;if(!l[i].visible||!l[i].count||!lyV[l[i].tex%MAXL]||!memcmp(z,f->m,24)||fabsf(z[0]*z[4]-z[1]*z[3])<1e-12f)continue;z=reaches(l[i].tex%MAXL);float o[8];warp(f->m,z,o);Q q;for(int j=0;j<4;j++){q.x[j]=o[0]*X[j]+o[1]*Y[j]+o[2];q.y[j]=o[4]*X[j]+o[5]*Y[j]+o[6];}bool there=false;for(auto&p:old)there|=!memcmp(&p,&q,sizeof q);if(!there)old.push_back(q);}
 bool owed=false;
#ifndef _WIN32
 owed=oweAny(f,l,nl);
#endif
 if(old.empty()&&!owed)return;ID3D11ShaderResourceView*v=wv.acV[wholeI];float k[12]={};warp(whole.m,f->m,k+4);comC(k,12);C->PSSetConstantBuffers(1,1,&cbC);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);C->OMSetRenderTargets(1,&to,0);C->OMSetBlendState(bOver,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(pswp,0,0);C->PSSetShaderResources(0,1,&v);
 // What every one of them reaches in this band of lines: from L to R.
 auto reach=[&](int y0,int y1,int&L,int&R){float a=0,b=(float)tw;for(auto&q:old)for(int e=0;e<2;e++){float y=e?y1-.01f:y0+.01f,u=1e9f,w=-1e9f;for(int i=0;i<4;i++){int j=(i+1)&3;if((q.y[i]<=y)!=(q.y[j]<=y)){float x=q.x[i]+(y-q.y[i])/(q.y[j]-q.y[i])*(q.x[j]-q.x[i]);u=std::min(u,x);w=std::max(w,x);}}a=std::max(a,u);b=std::min(b,w);}L=(int)ceilf(std::min(a,(float)tw));R=(int)floorf(std::max(b,0.f));if(R<=L)L=R=(int)tw;};
 auto lay=[&](int x0,int y0,int x1,int y1){if(x1<=x0||y1<=y0)return;D3D11_RECT r={x0,y0,x1,y1};C->RSSetScissorRects(1,&r);C->Draw(3,0);};
#ifndef _WIN32
 if(owed)oweUnder(f,l,nl,lay);
#endif
 int from=0,L=0,R=0;if(!old.empty())for(int y=0;y<=(int)th;y+=8){int a=-1,b=-1;if(y<(int)th)reach(y,std::min(y+8,(int)th),a,b);if(y&&(a!=L||b!=R)){int to=std::min(y,(int)th);lay(0,from,L,to);lay(R,from,(int)tw,to);from=y;}L=a;R=b;}
 if(!old.empty()&&from<(int)th&&L>=0){lay(0,from,L,(int)th);lay(R,from,(int)tw,(int)th);}
 ID3D11ShaderResourceView*nul[1]={};C->PSSetShaderResources(0,1,nul);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&all);C->OMSetBlendState(bNone,0,~0u);}
