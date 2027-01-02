// The picture of the stroke under the pen. It stays from frame to frame: only where dabs came or changed is it put together again, and only
// there are the layers stacked again. A long stroke costs no more than a short one, and mirror images only what is new in each.
#pragma once
static bool runsOnly(const DsDraw*d,size_t k,size_t b){
#if TARGET_OS_SIMULATOR
 return false;
#endif
 size_t mask=~(size_t)0;bool any=false;for(size_t q=k;q<b;q++){if(d[q].kind==GROUND){/* lines and stamps that mix with what is under them */if(q!=k||(d[b-1].kind!=0&&d[b-1].kind!=3))return false;continue;}if(d[q].kind==8){if(mask!=~(size_t)0&&(d[q].start!=d[mask].start||d[q].count!=d[mask].count||d[q].ver!=d[mask].ver))return false;mask=q;continue;}if((d[q].kind!=4&&d[q].kind!=5&&d[q].kind!=0&&d[q].kind!=3)||(d[q].count&&!runOf(d[q])))return false;if((d[q].kind==0||d[q].kind==3)&&(d[q].kind!=d[b-1].kind||(d[q].more&2)))return false;if(d[q].more!=d[k+(d[k].kind==8||d[k].kind==GROUND)].more)return false;any=true;}return any;}
/// Boxes that touch become one: what lies in two of them would be painted twice.
static void apart(std::vector<Box>&v){for(bool more=true;more;){more=false;for(size_t i=0;i<v.size()&&!more;i++)for(size_t j=i+1;j<v.size();j++)if(!meet(v[i],v[j]).empty()){v[i]=join(v[i],v[j]);v.erase(v.begin()+j);more=true;break;}}}
static Box farOf(const std::vector<Box>&v){Box o={0,0,0,0};for(const Box&b:v)o=join(o,b);return o;}
static struct{uint64_t at=0;int t=-1;bool over=false;size_t n=0;uint32_t gen=0;float m[6];}lvWas; // what s.live shows, and since which frame
/// Lines and stamps: they are triangles, drawn anew where something changed. Of a ribbon the newest part goes first, what is drawn first stays.
static bool lineRuns(Set&s,const Con&c,const DsFrame&f,const DsDraw*d,size_t k,size_t b,int t,bool over,bool whole,std::vector<Box>&bits){const float*m=f.m;const uint32_t how=d[k].kind==GROUND?d[k].ver:0;if(d[k].kind==GROUND)k++;Box scr={0,0,s.w,s.h};const LState&z=s.ls[t];
 auto onto_=[&](const Spot&p){Box q;return p.c>=p.a&&worldBox(m,p.a,p.b,p.c,p.d,0,s,q)?meet(grown(q,3),scr):Box{0,0,0,0};};
 for(size_t q=k;q<b;q++){if(!d[q].count)continue;Run&r=*runOf(d[q]);size_t n=d[q].count;uint64_t look=hash(&rows()[d[q].row&0x3fffffff],sizeof(DsShape)*7,tileGen);if(look!=r.look){r.look=look;whole=true;}
  Spot now=r.tail,end;size_t a=std::min(r.same,n);now.add(r.v.data()+a,n-a);r.same=n;end.add(r.v.data()+r.sure,n-r.sure);r.tail=end;Box q_=onto_(now);if(!q_.empty())bits.push_back(q_);
  while((r.part.size()+1)*PART<=r.sure){Spot p;p.add(r.v.data()+r.part.size()*PART,PART);r.part.push_back(p);}}
 if(whole)bits={scr};else apart(bits);if(bits.empty())return true;const Box far=farOf(bits);if(!s.tmp)s.tmp=tex(s.w,s.h,PF,1,false);
 id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:passMs(s,s.tmp,true)];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentTexture:grainT atIndex:1];[e setVertexBytes:&c length:sizeof c atIndex:1];uint32_t ref=0;static std::vector<DsVtx>v;
 for(size_t q=k;q<b;q++){const DsDraw&x=d[q];if(!x.count)continue;Run&r=*runOf(x);bool rib=x.kind==0,back=rib&&!x.cost;if(rib&&++ref>126){[e setScissorRect:rect(scr)];wipe(e);ref=1;}bool on=false;
  for(const Box&bit:bits){v.clear();auto put=[&](size_t a,size_t n){if(back)for(size_t i=n;i>=3;i-=3)v.insert(v.end(),r.v.begin()+a+i-3,r.v.begin()+a+i);else v.insert(v.end(),r.v.begin()+a,r.v.begin()+a+n);};size_t P=r.part.size(),rest=P*PART;
   if(back)put(rest,x.count-rest);for(size_t i=0;i<P;i++){size_t j=back?P-1-i:i;if(!meet(onto_(r.part[j]),bit).empty())put(j*PART,PART);}if(!back)put(rest,x.count-rest);if(v.empty())continue;
   if(!on){on=true;[e setDepthStencilState:rib?dRib:dOff];[e setStencilReferenceValue:rib?ref:0];[e setRenderPipelineState:material(rows(),x.row)];soak(e,x.row);}
   size_t at=0;id<MTLBuffer>vb=lend(v.data(),v.size(),at);[e setVertexBuffer:vb offset:at*sizeof(DsVtx)atIndex:0];[e setScissorRect:rect(bit)];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:v.size()];}}
 [e endEncoding];
 float wk[16]={1};wk[3]=memcmp(z.m,f.m,24)?s.mip[t]?2:1:0;warp(z.m,f.m,wk+4);bool zap=clears(d,b-1,b);e=onto(s.live,!whole,far);
 for(const Box&q:bits){[e setScissorRect:rect(q)];if(over){[e setFragmentBytes:wk length:64 atIndex:2];[e setFragmentTexture:s.ly[t]atIndex:0];quad(e,pWarp[0]);}else quad(e,pZero);[e setFragmentTexture:s.tmp atIndex:0];if(how){const float w[16]={1,(float)how};[e setFragmentBytes:w length:64 atIndex:2];quad(e,pMixed);}else quad(e,zap?pZap:d[b-1].more&1?pAtop:pOver);}
 [e endEncoding];return true;}
#include "turns.h"
/// Live draws [k,b) with the points of those that came as runs in one row.
static std::vector<DsDraw>asRow(const DsDraw*d,size_t k,size_t b){std::vector<DsDraw>o(d+k,d+b);for(auto&x:o){Run*r=x.kind==0||x.kind==3||x.kind==2?runOf(x):nullptr;if(!r)continue;size_t n=x.count,need=(liveN+n)*sizeof(DsVtx);if(need>vbL[ring].length){id<MTLBuffer>g=[D newBufferWithLength:need*2 options:MTLResourceStorageModeShared];if(!g){x.count=0;continue;}memcpy(g.contents,vbL[ring].contents,liveN*sizeof(DsVtx));vbL[ring]=g;}
  DsVtx*v=(DsVtx*)vbL[ring].contents+liveN;if(x.kind==0&&!x.cost)for(size_t i=0;i+2<n;i+=3)memcpy(v+i,r->v.data()+n-3-i,3*sizeof(DsVtx));else memcpy(v,r->v.data(),n*sizeof(DsVtx));x.start=(uint32_t)liveN;x.ver=0;liveN+=n;}return o;}
/// The ordinary way to paint what is under the pen, for what liveRuns() can't: lines and stamps that came as runs get their corners back in one row first, as when they stay in an area.
static void runAsked(Set&s,const Con&c,const float*m,const DsDraw*d,size_t k,size_t b,id<MTLTexture>to,bool keep){bool any=false;for(size_t q=k;q<b&&!any;q++)any=(d[q].kind==0||d[q].kind==3||d[q].kind==2)&&runOf(d[q]);if(!any){run(s,c,m,d,k,b,to,keep);return;}
 auto o=asRow(d,k,b);run(s,c,m,o.data(),0,o.size(),to,keep);}
/// Brings s.live up to date. True when `bits` tells all that changed on the screen.
static bool liveRunsAt(Set&s,const Con&c,const DsFrame&f,const DsDraw*d,size_t k,size_t b,int t,bool over,bool changed,std::vector<Box>&bits){Box scr={0,0,s.w,s.h};const LState&z=s.ls[t];
 if(d[b-1].kind==0||d[b-1].kind==3){bool w=changed||lvWas.at!=stamp-1||lvWas.t!=t||lvWas.over!=over||lvWas.n!=b-k||memcmp(lvWas.m,f.m,24)||memcmp(z.m,f.m,24)||lvWas.gen!=s.mip[t].gen;lvWas.at=stamp;lvWas.t=t;lvWas.over=over;lvWas.n=b-k;lvWas.gen=s.mip[t].gen;memcpy(lvWas.m,f.m,24);return lineRuns(s,c,f,d,k,b,t,over,w,bits);}
 size_t slots=liveSlot,lay=k;manyLive=b-k>=6;std::vector<const Stroke*>v;bool in=false;
 for(size_t q=k;q<b;q++){if(d[q].kind==8){lay=q;continue;}in|=(d[q].more&2)!=0;}
 bool whole=changed||lvWas.gen!=s.mip[t].gen||lvWas.at!=stamp-1||lvWas.t!=t||lvWas.over!=over||lvWas.n!=b-k||memcmp(lvWas.m,f.m,24)||memcmp(z.m,f.m,24);
 prepareAll(s,c,f.m,d,k,b,!whole,v);
 for(size_t i=slots;i<accs.size()&&i<liveSlot;i++){Acc&a=accs[i];if(a.anew)whole=true;a.anew=false;Box q=meet(grown(a.dirt,4),scr);a.dirt={0,0,0,0};if(!q.empty())bits.push_back(q);}
 if(whole)bits={scr};else apart(bits);
 lvWas.at=stamp;lvWas.t=t;lvWas.over=over;lvWas.n=b-k;lvWas.gen=s.mip[t].gen;memcpy(lvWas.m,f.m,24);if(bits.empty())return true;const Box far=farOf(bits);
 float wk[16]={1};wk[3]=memcmp(z.m,f.m,24)?s.mip[t]?2:1:0;warp(z.m,f.m,wk+4);
 auto ground=[&](id<MTLRenderCommandEncoder>e){for(const Box&q:bits){[e setScissorRect:rect(q)];if(over){[e setFragmentBytes:wk length:64 atIndex:2];[e setFragmentTexture:s.ly[t]atIndex:0];quad(e,pWarp[0]);}else quad(e,pZero);}};
 if(in){if(!s.bef)s.bef=tex(s.w,s.h,PF,1,false);id<MTLRenderCommandEncoder>e=onto(s.bef,true,far);ground(e);[e endEncoding];}
 id<MTLRenderCommandEncoder>e=onto(s.live,!whole,far);ground(e);std::vector<Box>cut;
 for(const Box&q:bits)for(const Stroke*p:v){const Stroke&o=*p;cut.clear();for(const Box&r:o.cells){Box m=meet(r,q);if(!m.empty())cut.push_back(m);}if(cut.empty())continue;[e setScissorRect:rect(q)];cover(e,o.own?pCovB:pCov,o,c,cut.data(),cut.size());}
 [e endEncoding];if(in)for(const Box&q:bits)outside(s,c,d[lay],s.live,q);return true;}

/// Many mirror images of a wide brush: when their buffers do not fit, the whole live stroke is kept at half the size, or a quarter, until the pen
/// lifts, and laid on the screen enlarged. Without that all of it was painted anew every frame, seconds each on an older iPad.
static Set thin;
static bool liveRuns(Set&s,const Con&c,const DsFrame&f,const DsDraw*d,size_t k,size_t b,int t,bool over,bool changed,std::vector<Box>&bits){bool dabs=d[b-1].kind==4||d[b-1].kind==5,may=dabs&&!over;
 if(crowded){crowded=false;if(may&&thinBy<2)thinned(thinBy+1);}
 if(!thinBy||!may)return liveRunsAt(s,c,f,d,k,b,t,over,changed,bits);
 float q=1.f/(1<<thinBy);int n=1<<thinBy,w=(s.w+n-1)/n,h=(s.h+n-1)/n;if(thin.w!=w||thin.h!=h||!thin.live){thin=Set();thin.w=w;thin.h=h;thin.live=tex(w,h,PF,1,false);if(!thin.live)return false;changed=true;}
 DsFrame g=f;for(float&x:g.m)x*=q;LState&z=thin.ls[t];z.ok=true;memcpy(z.m,g.m,24);thin.mip[t].gen=s.mip[t].gen;std::vector<Box>o;liveRunsAt(thin,con(thin,g,false),g,d,k,b,t,over,changed,o);
 for(Box x:o){Box y=meet({(x.x0-1)*n,(x.y0-1)*n,(x.x1+1)*n,(x.y1+1)*n},{0,0,s.w,s.h});if(!y.empty())bits.push_back(y);}
 if(bits.empty())return true;float k_[16]={1};k_[3]=1;warp(g.m,f.m,k_+4);id<MTLRenderCommandEncoder>e=onto(s.live,true);[e setFragmentBytes:k_ length:64 atIndex:2];[e setFragmentTexture:thin.live atIndex:0];for(const Box&x:bits){[e setScissorRect:rect(x)];quad(e,pWarp[0]);}[e endEncoding];return true;}
