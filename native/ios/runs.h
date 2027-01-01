// The dabs of the stroke under the pen, one run for each mirror image and tip. The app hands over only what is new in them (ds_run); a draw with
// src 1 and ver n + 1 means run n. What the chip needs of them for one frame is lent a place in vbR.
#pragma once
/// A box on the canvas.
struct Spot{float a=1e30f,b=1e30f,c=-1e30f,d=-1e30f;void add(const DsVtx*v,size_t n){for(size_t i=0;i<n;i++){a=std::min(a,v[i].x);b=std::min(b,v[i].y);c=std::max(c,v[i].x);d=std::max(d,v[i].y);}}};
struct Run{std::vector<DsVtx>v;size_t same=0,sure=0;std::vector<Spot>part;Spot tail;uint64_t look=0;id<MTLBuffer>kept;size_t up=0;}; // kept: the first `up` of them where the chip can read them, for outlines that are drawn whole every frame // same: so many are what they were when they were last looked at; sure: so many never change any more
// part: where each PART corners of a line lie; tail: where those lay that could still change when they were last drawn; look: of the brush then
static const size_t PART=192;static std::vector<Run>runs;
API void ds_run(uint32_t slot,uint32_t from,const DsVtx*v,size_t n){if(slot>=4096)return;if(runs.size()<=slot)runs.resize(slot+1);Run&r=runs[slot];size_t k=std::min<size_t>(from,r.v.size());if(k<r.up){r.up=0;r.kept=nil;}r.v.resize(k);r.part.resize(std::min(r.part.size(),k/PART));r.v.insert(r.v.end(),v,v+n);r.same=std::min(r.same,k);r.sure=k;}
static Run*runOf(const DsDraw&x){return x.src==1&&x.kind!=10/* a group: there ver says how it mixes */&&x.ver&&x.ver<=runs.size()&&runs[x.ver-1].v.size()>=x.count?&runs[x.ver-1]:nullptr;}
static const DsVtx*dabsOf(const DsDraw&x){Run*r=runOf(x);return r?r->v.data():(const DsVtx*)vbL[ring].contents+x.start;}
static id<MTLBuffer>vbR[RING];static size_t lentN,liveN; // liveN: corners in vbL this frame
/// Puts `n` dabs where the chip can read them this frame; `at` tells where they are.
static id<MTLBuffer>lend(const DsVtx*v,size_t n,size_t&at){id<MTLBuffer>__strong&b=vbR[ring];if(!b||(lentN+n)*sizeof(DsVtx)>b.length){b=[D newBufferWithLength:std::max<size_t>((lentN+n)*2*sizeof(DsVtx),1u<<18)options:MTLResourceStorageModeShared];lentN=0;}at=lentN;memcpy((DsVtx*)b.contents+at,v,n*sizeof(DsVtx));lentN+=n;return b;}
/// Which squares of the screen the dabs touch, kept for those that stay.
struct Cells{std::vector<uint8_t>g;int k=0,w=0,h=0;size_t n=0;
 void mark(std::vector<uint8_t>&o,const DsVtx*v,size_t a,size_t b,const Con&c,float z)const{const float*m=c.k;for(size_t i=a;i<b;i++){float u=m[0]*v[i].x+m[1]*v[i].y+m[2],t=m[4]*v[i].x+m[5]*v[i].y+m[6],r=reachOf(v[i].w,z,c)*std::max(1.415f,sqrtf(1+v[i].v*v[i].v))+2;int x0=std::max(0,(int)floorf((u-r)/k)),x1=std::min(w-1,(int)floorf((u+r)/k)),y0=std::max(0,(int)floorf((t-r)/k)),y1=std::min(h-1,(int)floorf((t+r)/k));for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)o[(size_t)y*w+x]=1;}}
 void strips(const DsVtx*v,size_t sure,size_t all,const Con&c,float z,int W,int H,Box in,std::vector<Box>&out){float big=0;for(size_t i=n<=sure?n:0;i<all;i++)big=std::max(big,fabsf(v[i].w));int q=std::max(32,(int)(big*z));
  if(!k||n>sure||q>k*2||w!=(W+k-1)/k||h!=(H+k-1)/k){if(n)for(size_t i=0;i<all;i++)big=std::max(big,fabsf(v[i].w));k=std::max(32,(int)(big*z));w=(W+k-1)/k;h=(H+k-1)/k;g.assign((size_t)w*h,0);n=0;}
  mark(g,v,n,sure,c,z);n=sure;static std::vector<uint8_t>now;now=g;mark(now,v,sure,all,c,z);
  for(int y=0;y<h;y++)for(int x=0;x<w;){if(!now[(size_t)y*w+x]){x++;continue;}int s=x;while(x<w&&now[(size_t)y*w+x])x++;Box b=meet({s*k,y*k,x*k,(y+1)*k},in);if(!b.empty())out.push_back(b);}}};
/// The edges of an outline that stay, brought up to date in a buffer of their own: only the new ones are copied. What the chip is still reading is never written over.
static id<MTLBuffer>keptOf(Run&r){size_t z=sizeof(DsVtx);if(r.sure>r.up){if(!r.kept||r.kept.length<r.sure*z){id<MTLBuffer>b=[D newBufferWithLength:std::max<size_t>(r.sure*2*z,1u<<18)options:MTLResourceStorageModeShared];if(!b)return nil;r.kept=b;r.up=0;}memcpy((DsVtx*)r.kept.contents+r.up,r.v.data()+r.up,(r.sure-r.up)*z);r.up=r.sure;}return r.kept;}
