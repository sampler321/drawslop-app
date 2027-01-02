// The ground of a smudge that is worked out beside another one, see beside() in ahead.h.
#pragma once
/// What lies under smudge `z`, on the picture of what lies under smudge `q` before it: only where z reaches, and none of the smudges in between that are not known yet comes there.
/// What a smudge picks up is to be the same to the dot as when they are worked out one after the other. So a stroke that reaches the box is painted as it always is, all of it, and not only the part in
/// the box: a chip rounds corners by where they lie in a picture. And the picture is put away before each smudge, as there: edges that share a dot come out a trace different for it.
static ID3D11ShaderResourceView*groundFor(const DsDraw*d,size_t q,size_t z,const std::shared_ptr<Base>&b,const int*o,float&left){ID3D11ShaderResourceView*out=0;const auto oj=job;const UINT oms=ms;const bool wasPart=partly,wasIn=inSheet;const D3D11_RECT wasBox=part;
 b->busy=true;b->half=false;swapset(b->set);ms=std::min(ms,4u);tw=b->w;th=b->h;if(!msT)texs(false);job=oj;resolved(ex.backT,ex.backV);
 const D3D11_RECT r={std::max<LONG>(0,o[0]-b->x-2),std::max<LONG>(0,o[1]-b->y-2),std::min((LONG)tw,(LONG)(o[2]-b->x+2)),std::min((LONG)th,(LONG)(o[3]-b->y+2))},all={0,0,(LONG)tw,(LONG)th};
 if(msT&&msR&&dsV&&lyV[0]&&ex.backT&&ex.backV){DsFrame f={};f.m[0]=f.m[4]=b->sg;f.m[2]=(float)-b->x;f.m[5]=(float)-b->y;f.w=(float)tw;f.h=(float)th;part=r;
  auto comes=[&](const DsDraw&x){partly=true;const bool is=partCost(x,f.m)>0;partly=false;return is;};
  auto on=[&](ID3D11ShaderResourceView*under){again(&f);C->RSSetScissorRects(1,&r);begin(under,f.m,f.m);C->RSSetScissorRects(1,&all);};
  auto off=[&]{loose=false;C->OMSetRenderTargets(0,0,0);const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(ex.backT,0,x.left,x.top,0,msT,0,&x);};
  // 0: asks nothing of this picture; 1: it stands on it; -1: it does not fit on it, and had another made, which those after it stand on.
  auto stands=[&](const DsDraw&x){const DsShape&X=shp[(x.row&RM)+4];if(x.kind!=7||!x.count||x.src||X.c1[3]!=b->sg)return 0;int e[4];cellBox(x,b->sg,(int)X.c1[2],e);return e[0]>=b->x&&e[1]>=b->y&&e[2]<=b->x+b->w&&e[3]<=b->y+b->h?1:-1;};
  // One that is not known yet can not be painted there; to work it out now would take it from whoever has it in hand. And what would stand on another picture waits for that.
  bool can=true;for(size_t i=q;i<z&&can;){if(d[i].kind==8){i++;continue;}const size_t e=std::max(i+1,std::min(z,pastGround(d,i,z)));bool is=false;for(size_t k=i;k<e;k++)is=is||comes(d[k]);can=(!is||!unknownMix(d,i,e))&&stands(d[i])>=0;i=e;}
  if(can){partly=false;on(lyV[0]);bool paint=false;size_t from=q,to=q; // from, to: what comes there and is not painted yet
  auto lay=[&]{if(to>from){run(&f,d,from,to);paint=true;}};
  for(size_t i=q;i<z;){size_t y=i;while(y<z&&d[y].kind==8)y++;if(y>=z)break;size_t e=std::max(y+1,std::min(z,pastGround(d,y,z)));
   // Strokes up to the next smudge are laid in bunches (bunch.h), and where one lies in its bunch counts too: all of them or none.
   auto alone=[](const DsDraw&x){return x.kind==7||x.kind==9||x.kind==10;};if(!alone(d[y]))for(size_t g=e;g<z;){while(g<z&&d[g].kind==8)g++;if(g>=z||alone(d[g]))break;e=++g;}
   bool is=false;for(size_t k=y;k<e&&!is;k++)is=comes(d[k]);if(is)for(size_t k=y;k<e;k++)left-=drawCost(d[k],f.m);
   if(i>q&&stands(d[y])>0){lay();from=to=i;if(paint){off();on(ex.backV);paint=false;}}
   if(is){if(to!=i){lay();from=i;}to=e;}i=e;}
  lay();off();out=ex.backV;}}
 partly=wasPart;part=wasBox;inSheet=wasIn;swapset(b->set);ms=oms;job=oj;b->busy=false;return out;}
