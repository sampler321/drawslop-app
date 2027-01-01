// Where a stroke of dabs really lies. The box around a long one that goes across the page is the whole page, and nearly all of that is empty: laid down, blended and smudged it was
// gone over several times, with a copy of it all before that. Here it is a row of boxes along the stroke. Where no dab comes the stroke leaves the picture as it is (the first thing
// covv() asks is whether there is paint, and a smudge puts back what it took), so it is the same picture, to the dot.
#pragma once
typedef std::vector<D3D11_RECT>Boxes;
/// The boxes in which the dabs of `x` lie, all inside `r` and apart from each other. Just `r` where more of them would be no less work.
static void reachOf(const float*m,const DsDraw&x,const D3D11_RECT&r,Boxes&o){o.assign(1,r);const LONG W=r.right-r.left,H=r.bottom-r.top;if(copyAll()||W<=0||H<=0||(int64_t)W*H<60000||x.count<2)return;
 const UINT end=x.start+x.count;const bool live=x.src==1;if(old_<0||(live?end>liveV.size():(size_t)(end+31)/32>nears.size()))return;
 const LONG z=std::max<LONG>(32,(std::max(W,H)+31)/32);const int w=(int)((W+z-1)/z),h=(int)((H+z-1)/z);static std::vector<uint8_t>at;at.assign((size_t)w*h,0);
 auto put=[&](float l,float t,float q,float b){if(!(q>r.left&&b>r.top&&l<r.right&&t<r.bottom))return;const int a=std::max(0,(int)((std::max(l,(float)r.left)-r.left)/z)),c=std::max(0,(int)((std::max(t,(float)r.top)-r.top)/z)),e=std::min(w-1,(int)((std::min(q,(float)r.right)-r.left)/z)),g=std::min(h-1,(int)((std::min(b,(float)r.bottom)-r.top)/z));for(int y=c;y<=g;y++)memset(&at[(size_t)y*w+a],1,(size_t)(e-a+1));};
 if(live){const float s=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));for(UINT i=x.start;i<end;i++){const DsVtx&c=liveV[i];const float u=m[0]*c.x+m[1]*c.y+m[2],v=m[3]*c.x+m[4]*c.y+m[5],p=1.4143f*fabsf(c.w)*std::max(1.f,fabsf(c.v))*s+4;if(!(p<1e6f))return;put(u-p,v-p,u+p,v+p);}}
 else for(UINT k=x.start/32;k*32<end;k++){const Near&n=nears[k];if(!(n.x1>=n.x0))return;const float cx=(n.x0+n.x1)/2,cy=(n.y0+n.y1)/2,hx=(n.x1-n.x0)/2,hy=(n.y1-n.y0)/2,u=m[0]*cx+m[1]*cy+m[2],v=m[3]*cx+m[4]*cy+m[5],p=fabsf(m[0])*hx+fabsf(m[1])*hy+4,q=fabsf(m[3])*hx+fabsf(m[4])*hy+4;put(u-p,v-q,u+p,v+q);}
 Boxes b;size_t open=0;/* those from here on end at the row above, and may go on */double sum=0;for(int y=0;y<h;y++){const size_t last=b.size();for(int i=0;i<w;){if(!at[(size_t)y*w+i]){i++;continue;}int e=i;while(e<w&&at[(size_t)y*w+e])e++;const LONG l=r.left+i*z,q=std::min(r.right,r.left+e*z),t=r.top+y*z,g=std::min(r.bottom,t+z);bool on=false;
   for(size_t k=open;k<last&&!on;k++)if(b[k].left==l&&b[k].right==q&&b[k].bottom==t){b[k].bottom=g;on=true;}if(!on)b.push_back({l,t,q,g});sum+=(double)(q-l)*(g-t);i=e;}
  while(open<b.size()&&b[open].bottom<r.top+(y+1)*z&&b[open].bottom<r.bottom)open++;}
 if(b.empty()||(double)W*H-sum<10000.*b.size())return;/* a call costs as much as so many dots */o=std::move(b);}
/// All of `r`, for who has no stroke.
static double dotsOf(const Boxes&v){double n=0;for(auto&r:v)n+=(double)Since::size(r);return n;}
