// A layer that takes many frames is painted in portions. Where one ends must not show, and neither must how fast the machine is: the picture is to be
// the one that painting in one go gives, dot for dot. Two things are only right when they are done together:
// - lines next to each other in the list are painted with four samples a dot and laid down as one. Two halves of them blend another way where they touch.
//   So a portion ends where such a group ends. A group too heavy for one frame is painted a strip of the screen at a time, every line that is in it.
// - strokes that share a mask are cut by it once, when the last of them is there. Twice would take twice from its soft edge.
//   What was there before them is kept until then.
#pragma once
static bool lines(const DsDraw&x){return x.kind<4||x.kind==6;}
/// Where the group ends that begins at q; the same that plain() takes together.
static size_t groupEnd(const DsDraw*d,size_t q,size_t k){size_t e=q;const uint32_t how=d[q].more&3;const bool zap=clears(d,q,k);while(e<k&&lines(d[e])&&(d[e].more&3)==how&&clears(d,e,k)==zap)e++;return e;}
#include "printed.h"
/// Where the strokes end that share a mask with q.
static size_t maskEnd(const DsDraw*d,size_t q,size_t k){size_t e=q;while(e<k&&d[e].kind!=8&&(d[e].more&2))e++;return e;}
static float costAll(const DsDraw*d,size_t q,size_t e,const float*m,const Set&s){float c=0;for(;q<e;q++)c+=costOf(d[q],m,s);return c;}
static float wholeFrame=0; // what the frame at hand may paint in all
static Box roomOf(const Set&s){return meet({0,0,s.w,s.h},only);}
/// The strip that is next of the group from q on. True when that was the last one.
static bool strip(Set&s,const Con&c,const float*m,const DsDraw*d,size_t q,size_t e,float&left){const Box was=only,r=roomOf(s);const int h=r.y1-r.y0,n=std::max(1,s.bands);const Box b={r.x0,r.y0+h*s.band/n,r.x1,r.y0+h*(s.band+1)/n};
 std::vector<DsDraw>v;float est=0;for(size_t i=q;i<e;i++){Box w;if(!d[i].count||!worldBox(m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,2,s,w)||meet(grown(w,2),b).empty())continue;v.push_back(d[i]);Box u=meet(w,b);est+=d[i].count*(d[i].kind==1?4.f:30.f)+(u.empty()?0:(float)(u.x1-u.x0)*(u.y1-u.y0)*.3f);}
 if(!v.empty()&&!b.empty()){only=b;plain(s,c,m,v.data(),0,v.size(),s.back,true);only=was;}left-=est;return++s.band>=n;}
/// How far a portion goes from q on: whole groups and whole strokes, as many as fit in `left`, one at least. Not past `end`.
static size_t portion(const Set&s,const float*m,const DsDraw*d,size_t q,size_t end,float&left){size_t e=q;bool first=true;while(e<end){size_t x=e;
  // A smudging or mixing stroke comes first in a portion of its own: only then is what it needs worked out a bit every frame. Taken along at the end of
  // another it looks cheap, and has all that lies under it painted at once.
  {size_t y=e;while(y<end&&d[y].kind==8)y++;if(!first&&y<end&&d[y].kind==7)break;}
  if(!first&&d[x].kind==GROUND)break; // that has a way of its own, see ownGround()
  if(d[x].kind==8){while(x<end&&d[x].kind==8)x++;if(x<end&&(d[x].more&2))x=maskEnd(d,x,end);} // with all that is kept in it
  else if(d[x].kind==GROUND)x=std::min(end,x+1+(size_t)d[x].count); // a group on its own ground is laid down in one go
  else if(lines(d[x]))x=groupEnd(d,x,end);else{x++;if(x<end&&d[x].kind==5)x++;}
  float c=costAll(d,e,x,m,s);if(!first&&(left<=0||c>(lines(d[e])||d[e].kind==8?left:left*.2f)))break; /* what a stroke costs is a guess: a large one is counted dab by dab, by fill() */ left-=c;e=x;first=false;if(left<=0)break;}
 return e;}
/// Strips, and strokes with one mask, take several frames, and in the small and the large picture a job goes on when the drawing changes meanwhile. What they
/// were when they began is remembered; it is only right to go on while they still are that.
static void hold(Set&s,const DsDraw*d,size_t q,size_t e){s.held.clear();for(;q<e;q++)s.held.push_back(item(d,q));}
static bool holds(const Set&s,const DsDraw*d,size_t q,size_t k){if(s.held.size()>k-std::min(q,k))return false;for(size_t i=0;i<s.held.size();i++){Item n=item(d,q+i);if(n.id!=s.held[i].id||memcmp(n.b,s.held[i].b,16))return false;}return true;}
/// They are not: what was painted of them is of nobody any more. Where it lies goes along as paint of strokes that are gone, so it is painted again.
static void drop(Set&s){for(Item i:s.held){i.id=~i.id;i.pool=-1;/* no water any more, or only where it ran would be painted again */s.lost.push_back(i);}s.held.clear();s.band=0;s.in=false;}
/// A group on its own ground that is too much for one frame: its sheet is painted in portions as well, and laid down when it is whole. True when that is done.
static bool ownGround(Set&s,const Con&c,const float*m,const DsDraw*d,size_t q,size_t z,float&left){uint64_t key=hash(&only,sizeof only,hash(m,24));for(size_t i=q;i<z;i++)key=(key^item(d,i).id)*1099511628211ull;key|=1;
 if(s.ownK!=key||!s.ownJob){if(!s.ownJob)s.ownJob=tex(s.w,s.h,PF,1,false);const double was=sheet_;sheet_=0;id<MTLRenderCommandEncoder>e=onto(s.ownJob,false);[e endEncoding];sheet_=was;s.ownK=key;s.ownAt=0;}
 const size_t at=layerAt,from=q+1;layerAt=from;bool whole=true;
 while(from+s.ownAt<z){if(left<=0){whole=false;break;}size_t x=from+s.ownAt;
  if(d[x].kind==4){const DsDraw*y=x+1<z&&d[x+1].kind==5&&d[x+1].count?&d[x+1]:nullptr;if(costOf(d[x],m,s)>left*.2f&&!aside(d[x],m,s)&&!fill(s,c,m,d[x],y,left)){whole=false;break;}}
  size_t e=portion(s,m,d,x,z,left);run(s,c,m,d,x,e,s.ownJob,true);s.ownAt=e-from;}
 layerAt=at;if(!whole)return false;
 Box r=roomOf(s);if(d[q].ver)layMixed(s.back,s.ownJob,d[q].ver,sheetBox(s,m,d,q,z));else if(!r.empty()){id<MTLRenderCommandEncoder>o=onto(s.back,true,r);[o setScissorRect:rect(r)];[o setFragmentTexture:s.ownJob atIndex:0];quad(o,pOver);[o endEncoding];}
 s.ownK=0;s.ownJob=nil;return true;}
/// Goes on with the job of a layer: what is on it from jobAt on, into s.back. True when it is finished.
static bool onwards(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t k,float&left){
 auto ground=[&]{if(s.jobAt>0||s.part||s.jobCell||s.band||s.in)return;id<MTLRenderCommandEncoder>e=onto(s.back,false);[e endEncoding];};
 if((s.band||s.in)&&!holds(s,d,a+s.heldAt,k))drop(s);
 while(left>0&&a+s.jobAt<k){size_t q=a+s.jobAt;
  // Came while the row it belongs to was being painted: that is done once more where they cross.
  if(!s.band&&!s.in&&s.jobAt&&crossed(d,a,q,k))for(size_t i=q,e=groupEnd(d,q,k);i<e;i++)if(printed(d[i])){Item n=item(d,i);n.id=~n.id;s.lost.push_back(n);}
  if(s.band){ground();if(strip(s,c,m,d,q,a+s.bandEnd,left)){s.band=0;painted(s,d,a,a+s.bandEnd);}else continue;}
  else if(!s.in&&d[q].kind==GROUND){size_t z=std::min(k,q+1+(size_t)d[q].count);ground();
   // Light strokes that mix with what is under them: as many as go on one sheet, in one go.
   if(d[q].ver){const size_t y=sheetRow(s,m,d,q,k);const float c_=costOf(d[q],m,s)+costAll(d,q+1,z,m,s)+(y>z?costAll(d,z,y,m,s)-costOf(d[q],m,s)*(float)std::count_if(d+z,d+y,[](const DsDraw&x){return x.kind==GROUND;}):0);if(s.ownK==0&&c_<=left){left-=c_;run(s,c,m,d,q,y,s.back,true);painted(s,d,a,y);continue;}}
   if(!ownGround(s,c,m,d,q,z,left))return false;if(d[q].ver)left-=costOf(d[q],m,s);painted(s,d,a,z);}
  else{size_t end=s.in?a+s.inEnd:k;
   if(!s.in&&d[q].kind==8){size_t f=q;while(f<k&&d[f].kind==8)f++;
    if(f<k&&(d[f].more&2)){size_t to=maskEnd(d,f,k);bool mix=false;int many=0;for(size_t i=f;i<to;i++){mix|=d[i].kind==7;many+=d[i].kind!=5;}
     // Several with one mask, and too much for now: what is there is kept, and they come one by one.
     if(!mix&&many>1&&costAll(d,q,to,m,s)>left){ground();if(!s.jobBef)s.jobBef=tex(s.w,s.h,PF,1,false);id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.back sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.jobBef destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];
      s.in=true;s.inEnd=to-a;s.heldAt=q-a;hold(s,d,q,to);end=to;painted(s,d,a,f);q=f;}
     else if(f<k&&(d[f].kind==4||d[f].kind==7))q=f; // the outline a stroke is kept in goes along with it
    }}
   if(d[q].kind==7&&!lean){if(!carryAhead(d,q,left)||left<=0)return false;if(!d[q].more){if(!mixAhead(s,c,m,d[q],d,q,s.back,laying[halfOf(s)-half],s.jobAt>0||s.part||s.jobCell,left))return false;painted(s,d,a,q+1);continue;}}
   if(d[q].kind==4){const DsDraw*y=q+1<k&&d[q+1].kind==5&&d[q+1].count?&d[q+1]:nullptr;if(costOf(d[q],m,s)>left*.2f&&!aside(d[q],m,s)&&!fill(s,c,m,d[q],y,left))return false;}
   q=a+s.jobAt;
   // Lines that are too much for one frame: strip by strip.
   if(lines(d[q])){size_t e=groupEnd(d,q,end);float all=costAll(d,q,e,m,s);if(all>left*1.5f){ground();s.bands=std::clamp((int)ceilf(all/std::max({left,wholeFrame*.5f,1.f})),2,24); /* by what a frame can do, not by the little that is left of this one: that made two dozen slivers */ s.bandEnd=e-a;s.band=0;if(!s.in){s.heldAt=q-a;hold(s,d,q,e);}if(strip(s,c,m,d,q,e,left)){s.band=0;painted(s,d,a,e);}else continue;if(!s.in||a+s.jobAt<a+s.inEnd)continue;}}
   if(a+s.jobAt<end){size_t e=portion(s,m,d,q,end,left);if(s.in){ground();plain(s,c,m,d,q,e,s.back,true);}else run(s,c,m,d,q,e,s.back,s.jobAt>0||s.part||s.jobCell);painted(s,d,a,e);}}
  // The last one with this mask is there: now it is cut.
  if(s.in&&s.jobAt>=s.inEnd){size_t to=a+s.inEnd,f=to;while(f>a&&d[f-1].kind!=8)f--;Box r={0,0,0,0},v;for(size_t i=f;i<to;i++)if(d[i].count&&worldBox(m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,0,s,v))r=join(r,meet(grown(v,d[i].kind==4?padOf(d[i].row,zoom(m)):0),roomOf(s)));
   if(!r.empty()){std::swap(s.bef,s.jobBef);outside(s,c,d[maskAt(d,f)],s.back,r);std::swap(s.bef,s.jobBef);}s.in=false;}}
 return a+s.jobAt>=k&&!s.band&&!s.in;}
