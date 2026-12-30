// What a smudging brush meets while the pen is down. To paint the layer anew for it took half a second in a full drawing, at the very moment the pen comes
// down. The picture of the layer is on the screen already, so the brush takes it from there; the finished stroke is worked out from the paint itself. As on the iPad (blend_live.h).
#pragma once
/// Is what lies under it painted in no time, going on from a picture that is there?
static bool baseNear(const DsDraw*d,size_t q,float sg,const int*o){size_t have=0;for(auto&x:bases){if(x->busy||x->sg!=sg||o[0]<x->x||o[1]<x->y||o[2]>x->x+x->w||o[3]>x->y+x->h||x->ids.size()>q-layerAt||x->ids.size()<have)continue;bool ok=true;for(size_t i=0;i<x->ids.size()&&ok;i++)ok=x->ids[i]==idAt(d,layerAt+i);if(ok)have=x->ids.size();}
 if(unknownMix(d,layerAt+have,q))return false;UINT w=tw,h=th;tw=std::max(1,o[2]-o[0]);th=std::max(1,o[3]-o[1]);float m[6]={sg,0,(float)-o[0],0,sg,(float)-o[1]},est=0;for(size_t i=layerAt+have;i<q&&est<1e8f;i++)est+=drawCost(d[i],m);tw=w;th=h;return est<share*.4f;}
/// ly: the picture of the layer as it is on the screen, painted in view `m`. Where that does not reach, past the edge of
/// the screen and all around the old view just after zooming out, the navigator's picture of the layer stands in, as on the iPad: without it the brush met no paint there, and
/// the whole stroke carried nothing until the pen was lifted.
static std::shared_ptr<Base>underPen(const DsDraw*d,size_t q,float sg,const int*u,const float*view,ID3D11ShaderResourceView*ly){float m[6];memcpy(m,view,24);/* it lies among what swapset() swaps away: read after that it was empty, and paint went white under the brush */if(!ly||baseNear(d,q,sg,u))return baseOf(d,q,sg,u,q);
 auto b=std::make_shared<Base>();b->set.old=1;b->sg=sg;b->x=u[0];b->y=u[1];b->w=std::min(8192,u[2]-u[0]);b->h=std::min(8192,u[3]-u[1]);C->GenerateMips(ly);
 int t=0;while(t<MAXL&&lyV[t]!=ly)t++;const bool small_=t<MAXL&&nv.lyV[t]&&nv.ls[t].ok&&!dirt[t];if(small_&&nv.ls[t].due){nv.ls[t].due=false;C->GenerateMips(nv.lyV[t]);}const float sw=(float)tw,sh=(float)th;auto oj=job;swapset(b->set);tw=b->w;th=b->h;layerTex(0);ID3D11RenderTargetView*r=0;if(lyT[0])D->CreateRenderTargetView(lyT[0],0,&r);
 if(r){float g[6]={sg,0,(float)-b->x,0,sg,(float)-b->y},k[12]={};ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);viewport(tw,th);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);C->OMSetRenderTargets(1,&r,0);
  bool all=true;D3D11_RECT in={0,0,(LONG)tw,(LONG)th};const bool upright=m[1]==0&&m[3]==0&&m[0]>0&&m[4]>0;if(small_&&upright){const float kx=sg/m[0],ky=sg/m[4];auto at=[](float v,UINT most){return(LONG)std::clamp(v,0.f,(float)most);};
   warp(nv.ls[t].m,g,k+4);comC(k,12);C->PSSetShaderResources(0,1,&nv.lyV[t]);quad(pswp,r);C->PSSetShaderResources(0,1,nul);
   in={at(ceilf(-m[2]*kx-b->x),tw),at(ceilf(-m[5]*ky-b->y),th),at(floorf((sw-m[2])*kx-b->x),tw),at(floorf((sh-m[5])*ky-b->y),th)};all=in.right>in.left&&in.bottom>in.top;C->RSSetScissorRects(1,&in);}
  // Turned, the screen is a slanted box in this picture: it is laid in strips, each as wide as the box is there. Laid whole, all outside of it became empty.
  if(small_&&!upright){const float det=m[0]*m[4]-m[1]*m[3];if(fabsf(det)>1e-12f){float X[4],Y[4];for(int i=0;i<4;i++){const float a=(i==1||i==2?sw:0)-m[2],b_=(i>1?sh:0)-m[5];X[i]=(m[4]*a-m[1]*b_)/det*sg-b->x;Y[i]=(m[0]*b_-m[3]*a)/det*sg-b->y;}
    warp(nv.ls[t].m,g,k+4);comC(k,12);C->PSSetShaderResources(0,1,&nv.lyV[t]);quad(pswp,r);warp(m,g,k+4);comC(k,12);C->PSSetShaderResources(0,1,&ly);all=false;
    // Where the box begins and ends at height y.
    auto span=[&](float y,float&from,float&to){from=1e9f;to=-1e9f;for(int i=0;i<4;i++){const int j=(i+1)&3;if((Y[i]>y)==(Y[j]>y))continue;const float x=X[i]+(X[j]-X[i])*(y-Y[i])/(Y[j]-Y[i]);from=std::min(from,x);to=std::max(to,x);}};
    for(LONG y=0;y<(LONG)th;y+=4){float p,q_,v,w;span((float)y,p,q_);span((float)y+4,v,w);const D3D11_RECT c={(LONG)std::clamp(ceilf(std::max(p,v)),0.f,(float)tw),y,(LONG)std::clamp(floorf(std::min(q_,w)),0.f,(float)tw),std::min(y+4,(LONG)th)};if(c.right<=c.left)continue;C->RSSetScissorRects(1,&c);quad(pswp,r);}
    C->PSSetShaderResources(0,1,nul);const D3D11_RECT c={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&c);}}
  if(all){warp(m,g,k+4);comC(k,12);C->PSSetShaderResources(0,1,&ly);quad(pswp,r);C->PSSetShaderResources(0,1,nul);}C->OMSetRenderTargets(0,0,0);}
 bool ok=r!=0;SAFE(r);swapset(b->set);job=oj;return ok?b:nullptr;}
