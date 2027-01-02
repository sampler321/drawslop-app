// The ground of a smudge that is worked out beside another one, see beside() in ahead.h.
#pragma once
/// What lies under smudge `z`, on the picture of what lies under smudge `q` before it: only where z reaches, and none of the smudges in between that are not known yet comes there.
static ID3D11ShaderResourceView*groundFor(const DsDraw*d,size_t q,size_t z,const std::shared_ptr<Base>&b,const int*o,float&left){ID3D11ShaderResourceView*out=0;D3D11_RECT r={o[0]-b->x-2,o[1]-b->y-2,o[2]-b->x+2,o[3]-b->y+2};const auto oj=job;const UINT oms=ms;const bool wasPart=partly,wasIn=inSheet;const D3D11_RECT wasBox=part;b->busy=true;b->half=false;swapset(b->set);ms=std::min(ms,4u);tw=b->w;th=b->h;if(!msT)texs(false);job=oj;
 r={std::max<LONG>(0,r.left),std::max<LONG>(0,r.top),std::min((LONG)tw,r.right),std::min((LONG)th,r.bottom)};resolved(ex.backT,ex.backV);if(msT&&msR&&dsV&&lyV[0]&&ex.backT&&ex.backV){DsFrame f={};f.m[0]=f.m[4]=b->sg;f.m[2]=(float)-b->x;f.m[5]=(float)-b->y;f.w=(float)tw;f.h=(float)th;partly=true;part=r;for(size_t i=q;i<z;i++)left-=partCost(d[i],f.m);
  // Not in a small picture of its own (close.h): a chip rounds corners by where they lie in a picture, and what a smudge picks up is to be the same to the dot.
  again(&f);const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&r);begin(lyV[0],f.m,f.m);C->RSSetScissorRects(1,&all);C->fence.on=msT;C->fence.r=C->fence.from=r;grow(C->fence.from,4);run(&f,d,q,z);C->fence.on=0;loose=false;
  C->OMSetRenderTargets(0,0,0);const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(ex.backT,0,x.left,x.top,0,msT,0,&x);out=ex.backV;}
 partly=wasPart;part=wasBox;inSheet=wasIn;swapset(b->set);ms=oms;job=oj;b->busy=false;return out;}
