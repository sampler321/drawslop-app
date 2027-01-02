// A printed stroke under the pen that crosses one on its layer, see printed.h: where they cross the two are painted together while it is drawn, or the crossing would change its look when the pen lifts.
// Not where the samples of a dot never leave the chip (most tablets): a second pass over the whole window for every picture costs more there than it is worth. Included by host_win.cpp.
#pragma once
static struct{int t=-1;uint32_t at=0;bool no=false,was=false;}fitWas; // no: too much for one picture, the old way until this stroke is done; was: so it was in the last picture
/// Whether that is so for the live draws [c,b) of layer t, and where.
static bool fitsIn(const DsFrame*f,const DsDraw*d,UINT a,UINT c,UINT b,int t,D3D11_RECT&r){const LState&z=ls[t];if(fitWas.t!=t||nowms()-fitWas.at>200)fitWas={t,0,false,false};fitWas.at=nowms();if(fitWas.no||SOFT||!z.ok||z.n!=c-a||memcmp(z.m,f->m,24))return false;for(UINT q=c;q<b;q++)if(d[q].src!=1)return false;
 float in[4];if(!crossed(d,a,c,b,in)||!screenBox(f->m,in[0],in[1],in[2],in[3],r))return false;grow(r,4);r={std::max(r.left,(LONG)0),std::max(r.top,(LONG)0),std::min(r.right,(LONG)tw),std::min(r.bottom,(LONG)th)};if(r.right<=r.left||r.bottom<=r.top)return false;
 float est=0;bool odd=false;part=r;partly=true;for(UINT q=a;q<c&&!odd;q++){odd=d[q].kind==7||d[q].kind==9||d[q].kind==GROUND;est+=partCost(d[q],f->m);}partly=false;if(odd||est>MEND*.3f){fitWas.no=true;return false;}return true;}
/// Paints all of the layer with them there, as far as that changed, and puts it in the live picture.
static void fitLive(const DsFrame*f,const DsDraw*d,UINT a,UINT b,D3D11_RECT r,bool few){if(few&&fitWas.was){const D3D11_RECT&q=liveNew.r;r={std::max(r.left,q.left),std::max(r.top,q.top),std::min(r.right,q.right),std::min(r.bottom,q.bottom)};}fitWas.was=true;if(r.right<=r.left||r.bottom<=r.top)return;
 begin(0,0,0);C->fence.on=msT;C->fence.r=C->fence.from=r;grow(C->fence.from,4);partly=true;part=r;drawRun(f,d,a,b);C->fence.on=0;partly=false;
 C->OMSetRenderTargets(0,0,0);CALM const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};
 C->CopySubresourceRegion(ex.liveT,0,x.left,x.top,0,msT,0,&x);if(liveLast.t>=0&&liveLast.at==ex.liveT)liveLast.live=liveNo();}
