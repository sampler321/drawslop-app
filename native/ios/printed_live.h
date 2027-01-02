// A printed stroke under the pen that crosses one on its layer, see printed.h: where they cross the two are painted together while it is drawn, or the crossing would change its look when the pen lifts.
#pragma once
static struct{uint64_t at=0;int t=-1;bool no=false;}fitWas; // too much for one picture: then it is the old way until this stroke is done
/// Whether that is so for the live draws [k,b) of layer t. in: where, in the drawing.
static bool fitsIn(Set&s,const DsFrame&f,const DsDraw*d,size_t a,size_t k,size_t b,int t,float*in){if(&s!=&M)return false;const LState&z=s.ls[t];const bool on=fitWas.t==t&&fitWas.at==stamp-1;fitWas.t=t;fitWas.at=stamp;if(!on)fitWas.no=false;if(fitWas.no||!z.ok||z.soft||z.n!=k-a||!z.over.empty()||!z.over2.empty()||memcmp(z.m,f.m,24))return false;
 for(size_t q=k;q<b;q++)if(d[q].kind==GROUND||d[q].kind==8||d[q].src!=1||(d[q].more&2))return false;if(!crossed(d,a,k,b,in))return false;
 Box x;if(!worldBox(f.m,in[0],in[1],in[2],in[3],0,s,x))return false;const Box was=only;only=meet(x,{0,0,s.w,s.h});float est=0;bool odd=false;for(size_t q=a;q<k&&!odd;q++){odd=d[q].kind==7||d[q].kind==9||d[q].kind==GROUND;est+=costOf(d[q],f.m,s);}only=was;
 if(odd||est>(pace()>0?pace()*8:2e7f)){fitWas.no=true;return false;}return true;}
/// Paints all of the layer with them, in the parts of `in` that are in one of `bits`.
static void fitLive(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t k,size_t b,const float*in,const std::vector<Box>&bits){Box x;if(!worldBox(m,in[0],in[1],in[2],in[3],0,s,x))return;x=meet(x,{0,0,s.w,s.h});std::vector<DsDraw>o;
 for(const Box&q:bits){const Box r=meet(q,x);if(r.empty())continue;if(o.empty()){o.assign(d+a,d+k);auto live=asRow(d,k,b);o.insert(o.end(),live.begin(),live.end());}only=r;id<MTLRenderCommandEncoder>e=onto(s.live,true,r);[e setScissorRect:rect(r)];quad(e,pZero);[e endEncoding];run(s,c,m,o.data(),0,o.size(),s.live,true);only={0,0,1<<20,1<<20};}}
