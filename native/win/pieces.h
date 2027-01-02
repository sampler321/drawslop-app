// Pieces for the exports: many are asked for before the first is fetched. The chip paints them in that order while the app goes on; only who fetches one waits.
// A layer that is not dirty goes on where the last piece ended: the same place, and more strokes.
#pragma once
#include <chrono>
#include <thread>
struct Going{UINT w,h;ID3D11Texture2D*t;};static std::map<int32_t,Going>going;static int32_t goingN;static std::vector<Going>idle_;
/// A picture the processor can read, one used before when there is one of this size.
static ID3D11Texture2D*readable(UINT w,UINT h){for(size_t i=0;i<idle_.size();i++)if(idle_[i].w==w&&idle_[i].h==h){ID3D11Texture2D*t=idle_[i].t;idle_.erase(idle_.begin()+i);return t;}D3D11_TEXTURE2D_DESC d={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};ID3D11Texture2D*t=0;D->CreateTexture2D(&d,0,&t);return t;}
static void readDone(UINT w,UINT h,ID3D11Texture2D*t){if(idle_.size()>=6){SAFE(idle_[0].t);idle_.erase(idle_.begin());}idle_.push_back({w,h,t});}
static TS rg=[]{TS t={};t.old=-1;return t;}();
static void piecesGone(){for(auto&g:going)SAFE(g.second.t);going.clear();for(auto&g:idle_)SAFE(g.t);idle_.clear();spareGone();}
/// Paints it and has it copied to where the processor can read it. Nobody has waited yet.
static ID3D11Texture2D*piece(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){UINT w=(UINT)f->w,h=(UINT)f->h;if(!w||!h||w>4096||h>4096||!vbS)return 0;ready(true);stamp++;auto oj=job;swapset(rg);inNav=true;struct Back{decltype(oj)&j;~Back(){swapset(rg);inNav=false;job=j;}}back{oj};if(tw!=w||th!=h){tw=w;th=h;texs();}
 if(!canPaint()){tw=th=0;return 0;}/* no memory for it: made anew the next time */const bool few=scant,was=torn;scant=torn=false;int a=scene(f,l,nl,d,nd,true);bool bad=scant||torn;scant=few;torn=was;for(size_t i=0;i<nl;i++)bad|=l[i].visible&&!lyV[l[i].tex%MAXL];
 // Paint is missing from it: no piece at all, so that it is painted once more or the export says it failed. What may be incomplete goes, and makes room.
 if(bad){carries.clear();basesGone(0);tw=th=0;return 0;}ID3D11Texture2D*t=readable(w,h);if(t)C->CopyResource(t,acT[a]);return t;}
API int32_t ds_region(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,uint8_t*o,size_t n){if(!n){swapset(rg);drop();for(auto&q:ls)q.ok=false;tw=th=0;swapset(rg);piecesGone();basesGone(0);return 0;}lendBack(true);UINT w=(UINT)f->w,h=(UINT)f->h;if(n<(size_t)w*h*4)return 0;
 ID3D11Texture2D*t=piece(f,l,nl,d,nd);if(!t)return 0;D3D11_MAPPED_SUBRESOURCE m;int ok=0;if(SUCCEEDED(C->Map(t,0,D3D11_MAP_READ,0,&m))){for(UINT y=0;y<h;y++)memcpy(o+(size_t)y*w*4,(uint8_t*)m.pData+(size_t)y*m.RowPitch,(size_t)w*4);C->Unmap(t,0);ok=1;}readDone(w,h,t);return ok;}
API int32_t ds_region_go(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){lendBack(true);toCome=goOn=nl==1;ID3D11Texture2D*t=piece(f,l,nl,d,nd);toCome=goOn=false;if(!t)return 0;C->Flush();going[++goingN]={(UINT)f->w,(UINT)f->h,t};return goingN;}
API int32_t ds_region_get(int32_t id,uint32_t x,uint32_t y,uint32_t w,uint32_t h,uint64_t at,uint64_t row,uint8_t*o,size_t n){auto i=going.find(id);if(i==going.end())return 0;Going g=i->second;going.erase(i);D3D11_MAPPED_SUBRESOURCE m;
 bool ok=x+w<=g.w&&y+h<=g.h&&!(h&&at+(h-1)*row+w*4>n);if(ok&&w&&h){ok=SUCCEEDED(C->Map(g.t,0,D3D11_MAP_READ,0,&m));if(ok){for(uint32_t v=0;v<h;v++)memcpy(o+at+v*row,(uint8_t*)m.pData+(size_t)(y+v)*m.RowPitch+x*4,w*4);C->Unmap(g.t,0);}}readDone(g.w,g.h,g.t);return ok;}
/// Works ahead for a piece whose draws from `from` on are new: what its smudges carry and the paint under them, about `left` brush pixels of it, and waits for that, so the app can look
/// up in between. Says what to go on with, -1: that was the last of it, -2: nothing had to be done. With nothing `left` it only says whether a smudge still has to be worked out.
/// As in native/ios/going_api.h, but a heavy stroke is painted with its piece.
API int32_t ds_region_ahead(const DsFrame*,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,int32_t from,float left){if(nl!=1||from<0||!vbS)return -2;lendBack(true);ready(true);const bool few=scant,was=torn;scant=torn=false;const size_t k=std::min<size_t>(l->count,nd);layerAt=0;layerEnd=nd;stamp++;bool worked=false,more=false;int32_t to=from;static uint64_t half;
 // A smudge in a group with its own ground stands on that group alone, as it does when ground() paints it. The group may end after this bit.
 size_t past=0;for(size_t i=0;i<k&&!more;i++){if(i>=past){layerAt=0;layerEnd=nd;}if(d[i].kind==GROUND){past=pastGround(d,i,nd);layerAt=i+1;layerEnd=past;continue;}
  if(i<(size_t)from||d[i].kind!=7||!d[i].count||d[i].src||carries.count(keyOf(d,i)))continue;to=(int32_t)i;if(left<=0){if(!worked){scant=few;torn=was;return to;}more=true;break;}
  if(!worked){C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->RSSetState(rs);ID3D11SamplerState*ss[2]={sW,sC};C->PSSetSamplers(0,2,ss);ID3D11Buffer*cb[2]={cbF,cbC};C->VSSetConstantBuffers(0,2,cb);C->PSSetConstantBuffers(0,2,cb);C->OMSetDepthStencilState(dOff,0);}
  // The screen, painted in between, may have begun another smudge where this one was half done: then this one is finished at once, or the two would begin anew for ever.
  worked=true;const uint64_t key=keyOf(d,i);if(half==key&&mixNow.key!=key){float all=1e12f;more=!carryAhead(d,i,all);left=0;}else more=!carryAhead(d,i,left);half=more&&mixNow.key==key?key:0;}
 // No memory for what lies under one of them: what it carries now is wrong and would be kept. The piece works it out itself, and says so when it can not.
 const bool bad=scant||torn;scant=few;torn=was;if(bad){carries.clear();mixNow.drop();basesGone(0);return -1;}
 if(!worked)return -2;static ID3D11Query*q;if(!q){D3D11_QUERY_DESC e={D3D11_QUERY_EVENT,0};D->CreateQuery(&e,&q);}if(q){C->End(q);while(C->GetData(q,0,0,0)==S_FALSE)std::this_thread::sleep_for(std::chrono::milliseconds(1));}return more?to:-1;}
/// A line of the app itself in the log.
API void ds_note(const uint8_t*p,size_t n){logf("%.*s",(int)std::min<size_t>(n,400),(const char*)p);}
