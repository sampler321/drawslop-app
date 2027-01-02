// A stroke that is kept inside an area is only painted where that area is. All of it used to be painted, and what lies outside taken away again:
// in drawings with many of them that was a third of the work up close. Every dot inside gets the same dabs in the same order as before.
#pragma once
/// Where an area lies on the screen: its box, and for every row of `h` dots the pieces of it that the area has something in.
struct Area{Box box={0,0,0,0};std::vector<std::vector<Box>>rows;int h=32;};
static const Area*here;static int areaPad;/* the one lay() keeps to, and how far around it paint is still looked at */
static bool cutToo; /* whether it also keeps to `only`: not for relief, which is worked out over the whole stroke */
struct Keep{const Area*was=here;int p=areaPad;bool c=cutToo;Keep(const Area*a,int pad,bool cut){here=a;areaPad=pad;cutToo=cut;}~Keep(){here=was;areaPad=p;cutToo=c;dense=false;}};
static std::map<uint64_t,Area>areas;
/// The outline before a stroke that is kept inside one.
static const DsDraw&edgeOf(const DsDraw&x){const DsDraw*p=&x;while(p->kind!=8)p--;return*p;}
static const Area*areaOf(const DsDraw&x,const float*m,const Set&s){static const bool off=getenv("DS_NOAREA");if(off||!(x.more&2)||x.src==1||x.kind!=4)return nullptr;const DsDraw&o=edgeOf(x);if(o.src==1||!o.count||o.start+(size_t)o.count>nS)return nullptr;
 uint32_t k[6]={o.start,o.count,o.ver,(uint32_t)s.w,(uint32_t)s.h,(uint32_t)lostN};uint64_t key=hash(m,24,hash(k,24))|1;auto f=areas.find(key);if(f!=areas.end())return&f->second;if(areas.size()>400)areas.clear();
 // Squares an edge of the outline comes near are taken; any other is inside or outside as a whole, as its middle is.
 Area&a=areas[key];const int H=a.h,n=(s.h+H-1)/H,W=(s.w+H-1)/H;struct Cut{float x;int way;};std::vector<uint8_t>g((size_t)n*W,0);std::vector<std::vector<Cut>>cuts(n);const DsVtx*v=pointsAt(o.start,o.count);
 auto at=[&](size_t i,float&u,float&w){const DsVtx&q=v[i%o.count];u=m[0]*q.x+m[1]*q.y+m[2];w=m[3]*q.x+m[4]*q.y+m[5];};
 float x0,y0,x1,y1;at(0,x0,y0);for(size_t i=0;i<o.count;i++,x0=x1,y0=y1){at(i+1,x1,y1);if(i+1==o.count||v[i].w<.5f)continue;/* from ring to ring there is no edge, see vfan in msl.h: counted as some, they made a part of the area none of it */float t=std::min(y0,y1),b=std::max(y0,y1);if(b<-3||t>s.h+3)continue;float d=b-t>1e-3f?(x1-x0)/(y1-y0):0;int r0=std::max(0,(int)floorf((std::max(t,-3.f)-3)/H)),r1=std::min(n-1,(int)floorf((std::min(b,s.h+3.f)+3)/H));
  for(int r=r0;r<=r1;r++){float mid=(r+.5f)*H;if((y0<=mid)!=(y1<=mid))cuts[r].push_back({x0+(mid-y0)*d,y0<=mid?1:-1});float u=x0,w=x1;if(d!=0||b-t>1e-3f){float e0=std::clamp(r*(float)H-3,t,b),e1=std::clamp((r+1)*(float)H+3,t,b);u=x0+(e0-y0)*d;w=x0+(e1-y0)*d;}float l=std::min(u,w)-3,q=std::max(u,w)+3;if(q<0||l>s.w)continue;int c0=std::clamp((int)floorf(l/H),0,W-1),c1=std::clamp((int)floorf(q/H),0,W-1);for(int c=c0;c<=c1;c++)g[(size_t)r*W+c]=1;}}
 for(int r=0;r<n;r++){auto&c=cuts[r];std::sort(c.begin(),c.end(),[](const Cut&a,const Cut&b){return a.x<b.x;});size_t i=0;int in=0;std::vector<Box>row;for(int q=0;q<W;q++){float mid=(q+.5f)*H;while(i<c.size()&&c[i].x<=mid)in+=c[i++].way;if(!in&&!g[(size_t)r*W+q])continue;Box b={q*H,r*H,std::min(s.w,(q+1)*H),std::min(s.h,(r+1)*H)};if(!row.empty()&&row.back().x1==b.x0)row.back().x1=b.x1;else row.push_back(b);a.box=join(a.box,b);}a.rows.push_back(std::move(row));}
 return&a;}
/// The parts of the screen dabs are laid in, none over another: all that lies within `pad` of the area, for what is looked at beside a dot. first[r]: where those of row r begin.
static std::vector<Strip>stripsOf(const Area&a,int pad,std::vector<int>&first){std::vector<Strip>v;int n=(int)a.rows.size(),near=(pad+a.h-1)/a.h;first.clear();for(int i=0;i<n;i++){first.push_back((int)v.size());std::vector<Box>u;for(int j=std::max(0,i-near);j<=std::min(n-1,i+near);j++)for(Box b:a.rows[j])u.push_back({b.x0-pad,0,b.x1+pad,0});std::sort(u.begin(),u.end(),[](const Box&a,const Box&b){return a.x0<b.x0;});
  int y0=std::max(i?i*a.h:-(1<<20),a.box.y0-pad),y1=std::min(i+1<n?(i+1)*a.h:1<<20,a.box.y1+pad);if(y1<=y0)continue;size_t from=v.size();for(const Box&b:u){if(v.size()>from&&b.x0<=v.back().b.x1)v.back().b.x1=std::max(v.back().b.x1,b.x1);else v.push_back({{b.x0,y0,b.x1,y1},{}});}}first.push_back((int)v.size());return v;}
/// How much of `b` lies in its pieces.
static double insideOf(const Area&a,Box b){double n=0;for(int r=std::max(0,b.y0/a.h),e=std::min((int)a.rows.size()-1,(b.y1-1)/a.h);r<=e;r++)for(const Box&q:a.rows[r]){Box c=meet(q,b);if(!c.empty())n+=(double)(c.x1-c.x0)*(c.y1-c.y0);}return n;}
