// A group that keeps its own ground (kind 10): the next `count` draws are painted on a sheet of their own and laid down in one go. What stays inside paint,
// rubs out or smudges in it knows nothing of what lies under it. As run() in native/ios/host_ios.mm. Here there is one picture to paint in, msT: what was
// in it is put aside, the group is painted, and both go back one over the other.
#pragma once
static const uint32_t GROUND=10;
/// Where a group that begins at `q` ends; for any other draw the next one.
static size_t pastGround(const DsDraw*d,size_t q,size_t end){return std::min(end,d[q].kind==GROUND?q+1+(size_t)d[q].count:q+1);}
/// A picture for a file that comes in bits may be cut within such a group: the rest of it, painted by itself, would know the paint under the group. So the
/// group waits for the bit that has all of it.
static size_t beforeGround(const DsDraw*d,size_t a,size_t c,size_t nd){for(size_t q=a;q<c;q=pastGround(d,q,c))if(d[q].kind==GROUND){size_t z=pastGround(d,q,nd);if(z>c&&z==q+1+(size_t)d[q].count)return q;}return c;}
struct Sheet{UINT w=0,h=0;bool busy=false;ID3D11Texture2D*t[2]={};ID3D11ShaderResourceView*v[2]={};void drop(){for(int i=0;i<2;i++){SAFE(v[i]);SAFE(t[i]);}w=h=0;}};static Sheet sheets[3];static int sheetI;
/// Two pictures as large as the one that is being painted: what lies under the group, and the group.
static Sheet*sheetFor(){Sheet*o=0;for(auto&s:sheets)if(s.t[0]&&!s.busy&&s.w==tw&&s.h==th)o=&s;if(o)return o;for(int i=0;i<3&&!o;i++){Sheet&s=sheets[sheetI++%3];if(!s.busy)o=&s;}if(!o)return 0;o->drop();
 for(int i=0;i<2;i++){D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};if(FAILED(D->CreateTexture2D(&d,0,&o->t[i]))||FAILED(D->CreateShaderResourceView(o->t[i],0,&o->v[i]))){o->drop();return 0;}}o->w=tw;o->h=th;return o;}
static void sheetsGone(){for(auto&s:sheets)s.drop();}
/// Draws picture `v` over what is in msT.
static void lay(ID3D11ShaderResourceView*v){ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);C->PSSetShaderResources(0,1,&v);C->OMSetBlendState(bOver,0,~0u);C->OMSetDepthStencilState(dOff,0);C->VSSetShader(vsq,0,0);C->PSSetShader(psld,0,0);C->Draw(3,0);C->PSSetShaderResources(0,1,nul);}
/// A group of one stroke that mixes with what is under it: ver says how (mixed() in shaders.hlsl.h). In one of those nothing begins another: see run().
static bool inSheet;
/// Where a row of such strokes ends that can be painted on one sheet: the same way, next to each other in the list, and none over another. A hatching then takes one sheet instead of fifty.
static size_t sheetRow(const float*m,const DsDraw*d,size_t q,size_t end){size_t z=pastGround(d,q,end);if(!d[q].ver||d[q].src)return z;std::vector<D3D11_RECT>v;D3D11_RECT r;if(!screenBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,r))return z;v.push_back(r);
 while(z<end&&v.size()<64&&d[z].kind==GROUND&&d[z].ver==d[q].ver&&!d[z].src&&z+1+(size_t)d[z].count<=end){if(!screenBox(m,d[z].x0,d[z].y0,d[z].x1,d[z].y1,r)){z=pastGround(d,z,end);continue;}for(auto&o:v)if(r.left-3<o.right&&r.right+3>o.left&&r.top-3<o.bottom&&r.bottom+3>o.top)return z;v.push_back(r);z=pastGround(d,z,end);}return z;}
#ifdef _WIN32
#define ONCHIP false
#else
#define ONCHIP msT->soft
#endif
/// While a small stroke is painted by itself only its box is put aside, wiped and brought back: all of a large screen three times for every line was most of the work.
/// Wiped is a little more than is painted, brought back a little more than that, and put aside more still: at the edge of a box a chip may do some samples of the next dot along, a faint line.
struct Small{D3D11_RECT in={};bool on=false;D3D11_RECT by(LONG p)const{return{std::max<LONG>(0,in.left-p),std::max<LONG>(0,in.top-p),std::min<LONG>(tw,in.right+p),std::min<LONG>(th,in.bottom+p)};}
 Small(D3D11_RECT b,bool may){if(!may||!C1||C->fence.on||partly||ONCHIP)return;if((int64_t)(b.right-b.left+18)*(b.bottom-b.top+18)*2>(int64_t)tw*th)return;in=b;on=true;if(loose)settle();/* outside of the box nothing is laid again */hold();}
 void hold(){if(on){C->fence.on=msT;C->fence.r=by(6);C->fence.from=by(9);}}
 void wipe(){const float z[4]={};ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);const D3D11_RECT r=by(3);C1->ClearView(msR,z,&r,1);loose=false;}
 ~Small(){if(on)C->fence.on=0;}Small(const Small&)=delete;};
/// Lays sheet `v` on `under` in way `how`; msT has that picture already.
static void layMixed(ID3D11ShaderResourceView*v,ID3D11ShaderResourceView*under,uint32_t how){ID3D11ShaderResourceView*nul[8]={},*sv[2]={v,under};const float k[4]={1,(float)how,0,0};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);comC(k,4);C->PSSetShaderResources(0,2,sv);C->OMSetBlendState(bNone,0,~0u);C->OMSetDepthStencilState(dOff,0);C->VSSetShader(vsq,0,0);C->PSSetShader(pslm,0,0);C->Draw(3,0);C->PSSetShaderResources(0,2,nul);}
static void ground(const DsFrame*f,const DsDraw*d,size_t q,size_t z){D3D11_RECT r,all={0,0,(LONG)tw,(LONG)th};if(q+1>=z||!screenBox(f->m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,r))return;const uint32_t how=pslm?d[q].ver:0;const bool was=inSheet;
 if(how)for(size_t i=pastGround(d,q,z);i<z;i=pastGround(d,i,z)){D3D11_RECT v;if(screenBox(f->m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,v))r={std::min(r.left,v.left),std::min(r.top,v.top),std::max(r.right,v.right),std::max(r.bottom,v.bottom)};}if(!inPart(r)){if(loose)settle();return;}
 const size_t at=layerAt,end=layerEnd;Sheet*s=sheetFor();layerAt=q+1;layerEnd=z;
 if(!s){scant=true;logf("no memory for a group with its own ground");run(f,d,q+1,z);layerAt=at;layerEnd=end;return;} // better seen a little wrong than not at all; a file is not made like this
 s->busy=true;ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);{Small box(r,how!=0);finish(s->t[0],box.on);if(box.on)box.wipe();else begin(0,0,0);again(f);inSheet=how!=0;run(f,d,q+1,z);inSheet=was;layerAt=at;layerEnd=end;
 C->PSSetShaderResources(0,8,nul);box.hold();finish(s->t[1],box.on);again(f);C->RSSetScissorRects(1,&all);begin(s->v[0],f->m,f->m);
 if(how){/* only where it has paint: everywhere else it is what it was */C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->RSSetScissorRects(1,&r);layMixed(s->v[1],s->v[0],how);C->RSSetScissorRects(1,&all);C->OMSetRenderTargets(0,0,0);}else lay(s->v[1]);}
 s->busy=false;if((size_t)tw*th>9000000)s->drop();} // those are for files and for what smudges stand on: not worth keeping
