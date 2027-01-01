// The dabs of the stroke under the pen. A stroke is painted by itself first, and then laid down. Only what changed is laid down anew (tip.h), but for that all dabs that reach there were painted
// again, one over the other: under a large soft brush that is twenty to a hundred of them for every dot, in every picture, and it was the slower the larger the brush. Dabs the pen has left
// behind never change any more (Row::sure). Those are painted once, into a picture that is kept, and only the last ones come on top of a copy of that. In the same order, with the same
// numbers: what comes out is the same to the dot.
#pragma once
static ID3D11PixelShader*pstw; // copies both pictures of the paint at once
static struct Kept{Paint p={};UINT w=0,h=0;bool two=false,on=false;uint64_t look=0;size_t m[2]={};std::vector<DsVtx>a[2];int rest=0;
 void drop(){for(int i=0;i<4;i++){SAFE(p.v[i]);SAFE(p.r[i]);SAFE(p.t[i]);}w=h=0;on=two=false;look=0;for(int j=0;j<2;j++){m[j]=0;std::vector<DsVtx>().swap(a[j]);}}
 bool room(bool dual){if(w!=tw||h!=th)drop();for(int i=0;i<(dual?4:2);i++)if(!p.t[i]){const bool c=!(i&1);D3D11_TEXTURE2D_DESC d={tw,th,1,1,c?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,0};look=0;
   if(FAILED(D->CreateTexture2D(&d,0,&p.t[i]))){drop();w=tw;h=th;on=false;no=true;return false;}D3D11_RENDER_TARGET_VIEW_DESC r={};r.Format=d.Format;r.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;D->CreateRenderTargetView(p.t[i],&r,&p.r[i]);D->CreateShaderResourceView(p.t[i],0,&p.v[i]);}w=tw;h=th;two|=dual;return true;}
 bool no=false; // there was no memory for it: not asked for again
 /// A picture was made. Once the pen is up for a while its room is given back.
 void turn(bool drawn){if(drawn)rest=0;else if((p.t[0]||no)&&++rest>240){drop();no=false;rest=0;}else if(rest>2)look=0;}}keptDabs;
/// How many of the dabs of draw `x` never change any more. -1: that is not known.
static int64_t sureOf(const DsDraw&x){if(x.src!=1)return -1;for(auto&u:sureAt)if(u.first==x.start)return(int64_t)std::min<size_t>(u.second,x.count);return -1;}
/// What painting the dabs that reach box `r` comes to, in dots.
static double dabDots(const float*m,const DsVtx*v,size_t n,const D3D11_RECT&r){const float z=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));double o=0;for(size_t i=0;i<n;i++){const float X=m[0]*v[i].x+m[1]*v[i].y+m[2],Y=m[3]*v[i].x+m[4]*v[i].y+m[5],p=fabsf(v[i].w)*z+1,q=p*std::max(.02f,fabsf(v[i].v)),k=std::max(p,q);
  const float w=std::min(X+k,(float)r.right)-std::max(X-k,(float)r.left),h=std::min(Y+k,(float)r.bottom)-std::max(Y-k,(float)r.top);if(w>0&&h>0)o+=std::min((double)w*h,(double)p*q*4);}return o;}
/// Paints stroke `x`, and its second tip `y`, into the paint buffers, right within `q` and as far around that as its finish looks. False: not this way.
static bool keptPaint(const float*m,const DsDraw&x,const DsDraw*y,const D3D11_RECT&q){auto&K=keptDabs;static const bool off=getenv("DS_NOKEPT")!=0;if(off||oldWay&2||K.no||!pstw||inNav||toFile||old_||x.src!=1||(y&&y->src!=1)||q.right<=q.left||q.bottom<=q.top)return false;
 const DsDraw*d[2]={&x,y};const uint32_t row=x.row&RM;size_t to[2]={};double sum=0;for(int j=0;j<(y?2:1);j++){const int64_t s=sureOf(*d[j]);if(s<0||(size_t)d[j]->start+d[j]->count>liveV.size())return false;to[j]=(size_t)s;}
 const float size[2]={(float)tw,(float)th};const uint64_t look=hash(size,8,hash(m,24,hash(&shp[row],sizeof(DsShape)*6,gens(row)*31+(y?3:1))))|1;
 bool again=K.look!=look||K.w!=tw||K.h!=th||!K.p.t[0]||(y&&!K.p.t[2]);for(int j=0;j<(y?2:1)&&!again;j++)again=K.m[j]>to[j]||memcmp(K.a[j].data(),liveV.data()+d[j]->start,K.m[j]*sizeof(DsVtx));
 // Few small dabs are painted sooner than that they are copied.
 if(again){if(!to[0])return false;for(int j=0;j<(y?2:1);j++)sum+=dabDots(m,liveV.data()+d[j]->start,d[j]->count,q);if(sum<3.*Since::size(q)+2e5)return false;
#ifndef _WIN32
  // A tablet may fetch and write all of a picture however little is painted in it: it has to be worth that.
  if(msT&&msT->soft&&sum<3.*Since::size(q)+1.5*tw*th)return false;
#endif
 if(!K.room(y!=0))return false;
  const float z[4]={};ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);for(int i=0;i<(y?4:2);i+=2){C->OMSetRenderTargets(2,&K.p.r[i],0);C->ClearRenderTargetView(K.p.r[i],z);C->ClearRenderTargetView(K.p.r[i+1],z);}K.m[0]=K.m[1]=0;K.a[0].clear();K.a[1].clear();K.look=look;}
 const Runs*was[2]={fewOf,fewOf2};fewOf=fewOf2=0;const LONG pad=padOf(row);const D3D11_RECT all={0,0,(LONG)tw,(LONG)th},r=Since::both({q.left-pad,q.top-pad,q.right+pad,q.bottom+pad},all);inkGen++;
 for(int j=0;j<(y?2:1);j++){const int at=j*2;const DsVtx*v=liveV.data()+d[j]->start;
  // Those that settled since: once, all of each.
  if(to[j]>K.m[j]){D3D11_RECT b={(LONG)tw,(LONG)th,0,0};dabsReach(m,v,K.m[j],to[j],b);if(Since::size(b)){std::swap(pt,K.p);paint(vbL,d[j]->start+(UINT)K.m[j],(UINT)(to[j]-K.m[j]),at,b,row+(UINT)at,false);std::swap(pt,K.p);}K.a[j].insert(K.a[j].end(),v+K.m[j],v+to[j]);K.m[j]=to[j];}
  {DotsFor k_(DOT_COPY);ID3D11ShaderResourceView*nul[8]={};C->OMSetRenderTargets(2,&pt.r[at],0);C->PSSetShaderResources(0,8,nul);C->PSSetShaderResources(0,2,&K.p.v[at]);
#ifndef _WIN32
  if(pad<1)C->stale(pt.t[at],pt.t[at+1]); // else its finish may look at smaller copies, as in paint()
#endif
  C->RSSetScissorRects(1,&r);C->OMSetBlendState(bNone,0,~0u);C->OMSetDepthStencilState(dOff,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->IASetInputLayout(0);C->VSSetShader(vsq,0,0);C->PSSetShader(pstw,0,0);C->Draw(3,0);C->PSSetShaderResources(0,8,nul);}
  if(d[j]->count>to[j])paint(vbL,d[j]->start+(UINT)to[j],(UINT)(d[j]->count-to[j]),at,r,row+(UINT)at,false);}
 fewOf=was[0];fewOf2=was[1];C->RSSetScissorRects(1,&all);return true;}
