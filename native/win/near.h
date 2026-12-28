// Where the points in the buffer lie, 32 by 32. When only a part of the picture is painted (win/part.h) the dabs that can not reach it are left out, and a stroke
// that is kept within an outline is not cut when that outline runs elsewhere. Both leave the picture as it is.
#pragma once
typedef std::vector<std::pair<UINT,UINT>>Runs;
#ifdef __ANDROID__
/// The box around 32 dabs, and the points of every outline by where it begins.
struct Near{float x0,y0,x1,y1;};static std::vector<Near>nears;struct Edge{float x,y;bool on;};static std::map<uint64_t,std::vector<Edge>>rings;
static void nearGone(uint64_t off){rings.erase(rings.lower_bound(off),rings.end());const size_t k=(size_t)((off+31)/32);if(nears.size()>k){nears.resize(k);if(nears.capacity()>k*4+4096)nears.shrink_to_fit();}}
static void nearIs(uint64_t off,const DsVtx*v,size_t n){if(!n)return;rings.erase(rings.lower_bound(off),rings.lower_bound(off+n));
 bool ring=n>1&&v[n-1].w==0;for(size_t i=0;i<n&&ring;i++)ring=(v[i].w==0||v[i].w==1)&&v[i].a==1&&v[i].t==0&&!v[i].s;if(ring){auto&e=rings[off];e.reserve(n);for(size_t i=0;i<n;i++)e.push_back({v[i].x,v[i].y,v[i].w>.5f});}
 const uint64_t end=off+n;if(nears.size()<(end+31)/32)nears.resize((size_t)((end+31)/32),{1e30f,1e30f,-1e30f,-1e30f});
 for(uint64_t k=off/32;k*32<end;k++){const uint64_t a=std::max<uint64_t>(k*32,off),b=std::min<uint64_t>(k*32+32,end);Near q=nears[(size_t)k];if(b-a==32)q={1e30f,1e30f,-1e30f,-1e30f};/* else others may lie in it too: it only grows */
  for(uint64_t i=a;i<b;i++){const DsVtx&p=v[i-off];const float r=1.4143f*fabsf(p.w)*std::max(1.f,fabsf(p.v));q.x0=std::min(q.x0,p.x-r);q.y0=std::min(q.y0,p.y-r);q.x1=std::max(q.x1,p.x+r);q.y1=std::max(q.y1,p.y+r);}nears[(size_t)k]=q;}}
#else
static void nearGone(uint64_t){}static void nearIs(uint64_t,const DsVtx*,size_t){}
#endif
