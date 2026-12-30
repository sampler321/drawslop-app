// What of a stroke matters when only a part of the picture is painted: see win/near.h and win/part.h.
#pragma once
#ifndef _WIN32
/// The dabs of `x` that can reach `r`, and the box around those. Few that lie between them come along: a call costs more. False: it can't be told, all of them.
static bool fewDabs(const float*m,const DsDraw&x,const D3D11_RECT&r,Runs&o,D3D11_RECT&box){o.clear();box={(LONG)tw,(LONG)th,0,0};const UINT end=x.start+x.count;
 if(x.src==1){if(!x.count||end>liveV.size())return false;const float z=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));for(UINT i=x.start;i<end;i++){const DsVtx&c=liveV[i];const float u=m[0]*c.x+m[1]*c.y+m[2],v=m[3]*c.x+m[4]*c.y+m[5],p=1.4143f*fabsf(c.w)*std::max(1.f,fabsf(c.v))*z+4;if(!(u+p>r.left&&u-p<r.right&&v+p>r.top&&v-p<r.bottom))continue;
   if(o.size()&&i-(o.back().first+o.back().second)<=96)o.back().second=i+1-o.back().first;else o.push_back({i,1});box.left=std::min(box.left,(LONG)std::max(0.f,u-p));box.top=std::min(box.top,(LONG)std::max(0.f,v-p));box.right=std::max(box.right,(LONG)std::min((float)tw,u+p));box.bottom=std::max(box.bottom,(LONG)std::min((float)th,v+p));}return true;} // the line under the pen
 if(!x.count||(size_t)(x.start+x.count+31)/32>nears.size())return false;
 for(UINT k=x.start/32;k*32<end;k++){const Near&n=nears[k];if(n.x1<n.x0)return false;const float cx=(n.x0+n.x1)/2,cy=(n.y0+n.y1)/2,hx=(n.x1-n.x0)/2,hy=(n.y1-n.y0)/2,u=m[0]*cx+m[1]*cy+m[2],v=m[3]*cx+m[4]*cy+m[5],p=fabsf(m[0])*hx+fabsf(m[1])*hy+4,q=fabsf(m[3])*hx+fabsf(m[4])*hy+4;
  if(!(u+p>r.left&&u-p<r.right&&v+q>r.top&&v-q<r.bottom))continue;const UINT a=std::max(k*32,x.start),b=std::min(k*32+32,end);if(o.size()&&a-(o.back().first+o.back().second)<=96)o.back().second=b-o.back().first;else o.push_back({a,b-a});
  box.left=std::min(box.left,(LONG)std::max(0.f,u-p));box.top=std::min(box.top,(LONG)std::max(0.f,v-q));box.right=std::max(box.right,(LONG)std::min((float)tw,u+p));box.bottom=std::max(box.bottom,(LONG)std::min((float)th,v+q));}
 return true;}
/// As long as this is there, only those of `x` and its second tip `y` are painted that reach `r`, which becomes smaller where it can.
struct Few{Runs a,b;bool none=false;Few(const float*m,const DsDraw&x,const DsDraw*y,D3D11_RECT&r){fewOf=fewOf2=0;if(!partly||x.row>>31)return;D3D11_RECT v,w;if(!fewDabs(m,x,r,a,v))return;if(a.empty()){none=true;return;}fewOf=&a;if(y&&fewDabs(m,*y,r,b,w)&&b.size())fewOf2=&b;
  const LONG p=16+(LONG)ceilf(std::max(0.f,shp[(x.row&RM)+2].c1[3])*sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]))*.2f);r={std::max(r.left,v.left-p),std::max(r.top,v.top-p),std::min(r.right,v.right+p),std::min(r.bottom,v.bottom+p)};none=r.right<=r.left||r.bottom<=r.top;}
 ~Few(){fewOf=fewOf2=0;}Few(const Few&)=delete;};
/// How the outline of draw `k` lies to the box: 1 all of it is inside, 2 all of it outside, 0 it goes through it or that can't be told.
static int ringAt(const float*m,const DsDraw&k,const D3D11_RECT&r){auto i=rings.find(k.start);if(k.kind!=8||k.src==1||i==rings.end()||i->second.size()!=k.count||k.count<2)return 0;const auto&e=i->second;const float l=(float)r.left-2,t=(float)r.top-2,q=(float)r.right+2,b=(float)r.bottom+2,cx=(l+q)/2,cy=(t+b)/2;
 int turns=0;float x=m[0]*e[0].x+m[1]*e[0].y+m[2],y=m[3]*e[0].x+m[4]*e[0].y+m[5];for(size_t j=1;j<e.size();j++){const float u=m[0]*e[j].x+m[1]*e[j].y+m[2],v=m[3]*e[j].x+m[4]*e[j].y+m[5];
  if(e[j-1].on){if(std::max(x,u)>=l&&std::min(x,u)<=q&&std::max(y,v)>=t&&std::min(y,v)<=b){const float a=(u-x),c=(v-y);auto side=[&](float g,float h){return a*(h-y)-c*(g-x);};const float s[4]={side(l,t),side(q,t),side(l,b),side(q,b)};if(!((s[0]>0&&s[1]>0&&s[2]>0&&s[3]>0)||(s[0]<0&&s[1]<0&&s[2]<0&&s[3]<0)))return 0;}
   if((y<=cy)!=(v<=cy)&&x+(cy-y)*(u-x)/(v-y)>cx)turns+=v>y?1:-1;}
  x=u;y=v;}
 return turns?1:2;}
static size_t maskAt(const DsDraw*d,size_t q);
/// Where the outline of draw `k` lies on the screen: 1, -1 out of sight, 0 that can't be told.
static int ringBox(const float*m,const DsDraw&k,D3D11_RECT&r){auto i=rings.find(k.start);if(k.kind!=8||k.src==1||i==rings.end()||i->second.size()!=k.count||k.count<2)return 0;float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;for(auto&p:i->second){x0=std::min(x0,p.x);y0=std::min(y0,p.y);x1=std::max(x1,p.x);y1=std::max(y1,p.y);}return screenBox(m,x0,y0,x1,y1,r)?1:-1;}
/// The same for the strokes q to e that are kept in one, where they reach the part that is painted. Then `r`, the box they take, is made as small.
static int within(const float*m,const DsDraw*d,size_t q,size_t e,D3D11_RECT&r){D3D11_RECT o={(LONG)tw,(LONG)th,0,0},v,w;Runs a;for(size_t i=q;i<e;i++){const DsDraw&x=d[i];if(!x.count||x.kind==5||!screenBox(m,x.x0,x.y0,x.x1,x.y1,v)||!inPart(v))continue;if(x.kind==4&&!(x.row>>31)){const D3D11_RECT p={part.left-32,part.top-32,part.right+32,part.bottom+32};if(fewDabs(m,x,p,a,w)){if(a.empty())continue;v={std::max(v.left,w.left-32),std::max(v.top,w.top-32),std::min(v.right,w.right+32),std::min(v.bottom,w.bottom+32)};}}
  o={std::min(o.left,v.left),std::min(o.top,v.top),std::max(o.right,v.right),std::max(o.bottom,v.bottom)};}
 r=o;w={std::max(o.left,part.left),std::max(o.top,part.top),std::min(o.right,part.right),std::min(o.bottom,part.bottom)};if(w.right<=w.left||w.bottom<=w.top)return 2;return ringAt(m,d[maskAt(d,q)],w);}
/// drawCost() for the part: what draw `i` takes there. Measured: the least a stroke of dabs takes is that of so many pixels, and as much again when it is cut to its outline.
static const float EACH=1e5f;
static float costHere(const DsDraw*d,size_t i,const float*m){const DsDraw&x=d[i];D3D11_RECT r,v;if(!partly){if(x.kind!=8)return drawCost(x,m);const int is=ringBox(m,x,r);return is?is<0?0:std::min(cutCost(),1.5e4f+(float)(r.right-r.left)*(r.bottom-r.top)*.3f):cutCost();}
 if(x.kind==8){size_t e=i+1;while(e<layerEnd&&d[e].kind!=8&&d[e].kind!=10&&(d[e].more&2)&&e<i+64)e++;return e>i+1&&!within(m,d,i+1,e,r)?EACH:0;}
 if(x.kind!=4&&x.kind!=5)return drawCost(x,m);if(!x.count||!screenBox(m,x.x0,x.y0,x.x1,x.y1,r)||!inPart(r))return 0;Runs a;if((x.row>>31&&x.kind==4)||!fewDabs(m,x,part,a,v))return drawCost(x,m);if(a.empty())return 500;float n=0;for(auto&k:a)n+=k.second;
 const float in=(float)std::max<LONG>(0,std::min(v.right,part.right)-std::max(v.left,part.left))*std::max<LONG>(0,std::min(v.bottom,part.bottom)-std::max(v.top,part.top)),all=std::max(1.f,(float)(v.right-v.left)*(v.bottom-v.top));
 return x.cost*256.f*fabsf(m[0]*m[4]-m[1]*m[3])*n/x.count*std::min(1.f,in/all)+n*40+in*2+(x.kind==4?EACH:EACH/2);}
#else
static float costHere(const DsDraw*d,size_t i,const float*m){return drawCost(d[i],m)+(d[i].kind==8?cutCost():0);}
struct Few{bool none=false;Few(const float*,const DsDraw&,const DsDraw*,D3D11_RECT&){}};
static int within(const float*,const DsDraw*,size_t,size_t,D3D11_RECT&){return 0;}
#endif
