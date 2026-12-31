// Water runs on for a while after a stroke. With something painted over it, every step of that painted all that lies in the box of the whole stroke again. The app says which cells of a pool
// changed, so only those are. As in win/part.h.
#pragma once
/// What of a pool changed, the last times: in cells of its picture. gen: how often it had changed by then.
struct Ripple{uint32_t gen;int x0,y0,x1,y1;};static std::vector<std::vector<Ripple>>ripples;static std::vector<uint32_t>poolG;
static void rippled(uint32_t sl,uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1){if(poolG.size()<=sl){poolG.resize(sl+1,0);ripples.resize(sl+1);}auto&v=ripples[sl];if(v.size()>=64)v.erase(v.begin(),v.begin()+32);v.push_back({++poolG[sl],(int)x0,(int)y0,(int)x1,(int)y1});}
/// What tells a stroke of wet paint from another, with its pool and without: seed only says that the water moved.
static bool wetItem(const DsDraw&x,Item&o){const uint32_t row=x.row&0x3fffffff;const DsShape*s=rows()+row;static const bool off=getenv("DS_NORUB");if(off||s->mat<15.5f||s->mat>16.5f)return false;uint32_t k[sizeof(DsShape)*6/4];memcpy(k,s,sizeof k);k[offsetof(DsShape,seed)/4]=0;const uint32_t w[6]={x.kind,x.start,x.count,x.row,x.ver,x.more};
 o.b[0]=x.x0;o.b[1]=x.y0;o.b[2]=x.x1;o.b[3]=x.y1;o.pool=(int)(s->follow+.5f);o.gen=(size_t)o.pool<poolG.size()?poolG[o.pool]:0;o.dry=hash(k,sizeof k,hash(w,sizeof w,hash(&x.x0,16)));o.at[0]=s->c0[0];o.at[1]=s->c0[1];o.at[2]=s->c0[2];o.id=(o.dry^o.gen)*1099511628211ull^(uint64_t)o.pool;return true;}
/// Where a pool changed between two times, in the drawing. False when that is not known any more.
static bool waterBox(const Item&i,uint32_t from,uint32_t to,float*o){if(i.pool<0||(size_t)i.pool>=ripples.size())return false;if(from>to)std::swap(from,to);int b[4]={1<<30,1<<30,0,0};uint32_t n=0;for(auto&r:ripples[i.pool])if(r.gen>from&&r.gen<=to){n++;if(r.x1<=r.x0||r.y1<=r.y0)continue;b[0]=std::min(b[0],r.x0);b[1]=std::min(b[1],r.y0);b[2]=std::max(b[2],r.x1);b[3]=std::max(b[3],r.y1);}
 if(n!=to-from)return false;if(b[2]<=b[0]){for(int k=0;k<4;k++)o[k]=0;return true;}/* the colour of a dot goes by the cells around it as well */for(int k=0;k<4;k++)o[k]=(i.at[k&1]+(float)b[k]+(k<2?-3.f:3.f))*i.at[2];return true;}
