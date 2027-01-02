// How the layers are laid over each other in s.ac. What is there already is only laid again where something changed: every layer remembers how
// often its picture was painted, and where. Each of them is looked at only where it has paint. Comes in before scene().
#pragma once
struct Pack;static const Pack*packed(const Set&s,int t);static bool layTiled(id<MTLRenderCommandEncoder>e,Set&s,const Lay&y,bool live);
static uint64_t laidNo[2]; // how often the picture on the screen and the small one were laid
/// Where a layer has paint, in the view of its picture, with a little around it. All of the screen when that is not known.
static Box paintOf(const Set&s,int t,const float*m){const LState&z=s.ls[t];Box scr={0,0,s.w,s.h},o=s.mip[t].ext;if(!z.ok||z.soft||z.it.size()!=z.n||memcmp(z.m,m,24))return scr;
 for(auto&i:z.it){Box r;if(worldBox(m,i.b[0],i.b[1],i.b[2],i.b[3],4,s,r))o=join(o,grown(r,6));if(o.x0<=0&&o.y0<=0&&o.x1>=s.w&&o.y1>=s.h)break;}return meet(o,scr);}
/// Where these draws lie on the screen.
static Box boxOf(const Set&s,const float*m,const DsDraw*d,size_t a,size_t k){Box o={0,0,0,0},r;for(size_t q=a;q<k;q++)if(worldBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,4,s,r))o=join(o,grown(r,6));return meet(o,{0,0,s.w,s.h});}
/// Spots to do again. Two that lie close become one: each costs a look at every layer.
struct Spots{std::vector<Box>v;static double area(Box b){return b.empty()?0:(double)(b.x1-b.x0)*(b.y1-b.y0);}
 void add(Box b){if(b.empty())return;for(size_t i=0;i<v.size();i++){Box u=join(v[i],b);if(area(u)<=(area(v[i])+area(b))*1.2+4096||v.size()>5){v.erase(v.begin()+i);add(u);return;}}v.push_back(b);}
 Box all()const{Box o={0,0,0,0};for(auto&b:v)o=join(o,b);return o;}};
static std::vector<Lay>laysOf(Set&s,const DsFrame&f,const DsLayer*l,size_t nl,int liveAt,bool liveOver,Box lb){std::vector<Lay>o;int base=-1;uint32_t baseG=0;
 for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;if(!l[i].clip){base=l[i].visible?t:-1;baseG=l[i].grain;}if(!l[i].visible||l[i].visible==2||(l[i].clip&&base<0))continue;if((!s.ly[t]&&!packed(s,t))||(l[i].clip&&!s.ly[base]&&!packed(s,base)))continue;Lay y={t,base,{},{},0,{0,0,0,0}};bool old=memcmp(s.ls[t].m,f.m,24)&&!inParts(s,t);float*k=y.k;
  k[0]=l[i].opacity;k[1]=(float)l[i].blend;k[2]=(float)(l[i].clip?1:0);k[3]=old?1.f:0.f;if(old)warp(s.ls[t].m,f.m,k+4);k[12]=t==liveAt?(liveOver?2:1):0;k[13]=base==liveAt&&liveAt>=0?(liveOver?2:1):0;k[7]=l[i].grain;k[11]=l[i].clip?baseG:0;for(int j=0;j<4;j++)y.pal[j]=l[i].ink[j]>0xffffff?-1.f:(float)l[i].ink[j];
  Mip&p=s.mip[t];if(p.seen!=p.gen||memcmp(p.m,f.m,24)){p.box=paintOf(s,t,f.m);p.seen=p.gen;memcpy(p.m,f.m,24);}y.at=inParts(s,t)?Box{0,0,s.w,s.h}:p.box;if(t==liveAt)y.at=join(y.at,lb);float q[24];memcpy(q,k,64);q[12]=q[13]=0;memcpy(q+16,y.pal,16);q[20]=(float)t;q[21]=l[i].clip?(float)base:-1;q[22]=(inParts(s,t)?1.f:0.f)+(base>=0&&inParts(s,base)?2.f:0.f);/* the picture of a printed grain can come later than the layer: without this what was laid without it stayed, an empty page, until something was drawn */q[23]=(k[7]>0||k[11]>0)&&grG.size()>255?(float)grG[255]:0;y.key=hash(q,96);o.push_back(y);}return o;}
/// What is not the same any more as when the stack was last laid. Layers that lie as they did are only different where they were painted.
static void whatChanged(Set&s,const std::vector<Lay>&now,Spots&o){auto&was=s.lays;size_t a=0,e=0,n=std::min(was.size(),now.size());while(a<n&&was[a].key==now[a].key)a++;while(e<n-a&&was[was.size()-1-e].key==now[now.size()-1-e].key)e++;
 for(size_t i=a;i<was.size()-e;i++)o.add(was[i].at);for(size_t i=a;i<now.size()-e;i++)o.add(now[i].at);
 auto part=[&](const Lay&w,const Lay&q,int t){Mip&p=s.mip[t];if(p.laid==p.gen)return;if(p.whole){o.add(w.at);o.add(q.at);if(t!=q.t)o.add(p.box);}else o.add(p.part);};
 for(size_t i=0;i<now.size();i++){if(i>=a&&i<now.size()-e)continue;const Lay&w=i<a?was[i]:was[was.size()-(now.size()-i)];part(w,now[i],now[i].t);if(now[i].k[2]>.5)part(w,now[i],now[i].base);}}
static void laidNow(Set&s,std::vector<Lay>&now){for(int t=0;t<MAXL;t++){Mip&p=s.mip[t];if(p.gen!=p.laid){p.laid=p.gen;p.whole=false;p.part={0,0,0,0};}}s.lays=std::move(now);}
static void layOne(id<MTLRenderCommandEncoder>e,Set&s,const Con&c,const Lay&y,bool live){[e setFragmentBytes:&c length:sizeof c atIndex:1];[e setFragmentBytes:y.pal length:16 atIndex:3];if(grV.size()>255&&grV[255])[e setFragmentTexture:grV[255]atIndex:4];
 if(layTiled(e,s,y,live))return;[e setFragmentBytes:y.k length:64 atIndex:2];[e setFragmentTexture:faceOf(s,y.t)atIndex:0];[e setFragmentTexture:live?s.live:s.ly[y.t]atIndex:1];[e setFragmentTexture:faceOf(s,y.base>=0?y.base:y.t)atIndex:2];quad(e,pComp);}
/// The parts of `b` where what lies around the page can show. None of it is there well inside the page.
static void besides(const DsFrame&f,Box b,std::vector<Box>&o){const float*m=f.m;if(m[1]!=0||m[3]!=0||m[0]<=0||m[4]<=0){o.push_back(b);return;}
 Box p={(int)ceilf(f.art[0]*m[0]+m[2])+2,(int)ceilf(f.art[1]*m[4]+m[5])+2,(int)floorf((f.art[0]+f.art[2])*m[0]+m[2])-2,(int)floorf((f.art[1]+f.art[3])*m[4]+m[5])-2};p=meet(p,b);if(p.empty()){o.push_back(b);return;}
 for(Box q:{Box{b.x0,b.y0,b.x1,p.y0},Box{b.x0,p.y1,b.x1,b.y1},Box{b.x0,p.y0,p.x0,p.y1},Box{p.x1,p.y0,b.x1,p.y1}})if(!q.empty())o.push_back(q);}
/// Lays paper, layers, the page's surroundings and the sheet on `to`, in these spots. `every` looks everywhere for every layer, for checkStack().
static void layAll(Set&s,const DsFrame&f,const Con&c,const DsLayer*l,size_t nl,const std::vector<Lay>&y,const std::vector<Box>&spots,id<MTLTexture>to,bool fresh,bool live,const float*shk,bool every){
 if(&s==&M)laidNo[0]++;if(&s==&N)laidNo[1]++;
 auto r=pass(to);r.colorAttachments[0].loadAction=fresh?MTLLoadActionDontCare:MTLLoadActionLoad;spoil(r.colorAttachments[0]);Box far={0,0,0,0};for(Box b:spots)far=join(far,b);id<MTLRenderCommandEncoder>e=upTo(r,to,far);
 // The grey and white squares of a page one can see through are only a sign for that, and nothing that layers mix with: they are laid on nothing, as in a file, and the squares go behind all of it.
 const bool see=f.bg[3]>1.5f;
 for(Box b:spots){[e setScissorRect:rect(b)];if(see)quad(e,pZero);else{[e setFragmentTexture:s.art atIndex:0];quad(e,pRaw);}
  auto small=[&](id<MTLRenderPipelineState>how){[e setScissorRect:rect(b)];
  // Layers that still show an earlier view leave the rest of the canvas empty: the small picture fills it.
  if(&s==&M&&madeN&&N.ac)for(const Lay&q:y){const int t=q.t;/* only one that is laid: of those it is known where they were, and that is laid again once they are right. Below others, clipped to a layer that is hidden, the small picture stayed on the page, with that layer */if(q.k[3]<.5f||!s.ly[t])continue;float a[16]={1},b[16]={1};a[3]=b[3]=1;warp(smallM,f.m,a+4);warp(s.ls[t].m,f.m,b+4);[e setFragmentBytes:a length:64 atIndex:2];[e setFragmentBytes:b length:64 atIndex:3];[e setFragmentTexture:N.ac atIndex:0];[e setFragmentTexture:s.ly[t] atIndex:1];quad(e,how);break;}};if(!see)small(pUnder);
  for(const Lay&q:y){Box in=every?b:meet(b,q.at);if(in.empty())continue;
#if TARGET_OS_SIMULATOR
   {[e endEncoding];id<MTLTexture>u=soFar(to);r.colorAttachments[0].loadAction=MTLLoadActionLoad;e=[cmd() renderCommandEncoderWithDescriptor:r];[e setFragmentTexture:u atIndex:3];}
#endif
   [e setScissorRect:rect(in)];layOne(e,s,c,q,live);}
  if(see){small(pUnderB);[e setScissorRect:rect(b)];[e setFragmentTexture:s.art atIndex:0];quad(e,pBehind);}
  if(&s==&M){std::vector<Box>o;if(every)o.push_back(b);else besides(f,b,o);[e setFragmentBytes:&c length:sizeof c atIndex:1];for(Box q:o){[e setScissorRect:rect(q)];quad(e,pRim);}} // paint stays on the page, on the screen; a file may ask for all of it
  if(shk[1]>0){[e setScissorRect:rect(b)];[e setFragmentBytes:&c length:sizeof c atIndex:1];[e setFragmentBytes:shk length:16 atIndex:2];[e setFragmentTexture:sheetT atIndex:0];quad(e,pSheet);}}
 [e endEncoding];}
#if TARGET_OS_IPHONE
static void checkStack(Set&,const DsFrame&,const Con&,const DsLayer*,size_t,bool,const float*,const std::vector<Box>&){}
static void checkJob(const Set&,int,const float*,const DsDraw*,size_t,size_t){}
#else
/// Where a picture has any paint.
static Box realPaint(id<MTLTexture>t){if(!t)return{0,0,0,0};int w=(int)t.width,h=(int)t.height;id<MTLBuffer>b=[D newBufferWithLength:(NSUInteger)w*h*4 options:MTLResourceStorageModeShared];id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*4 destinationBytesPerImage:(NSUInteger)w*h*4];[e endEncoding];finish();const uint32_t*p=(const uint32_t*)b.contents;Box o={0,0,0,0};for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(p[(size_t)y*w+x])o=join(o,{x,y,x+1,y+1});return o;}
/// DS_CHECK=1 lays everything anew as well, everywhere, and tells where that comes out another way than what was left as it was.
static void checkStack(Set&s,const DsFrame&f,const Con&c,const DsLayer*l,size_t nl,bool live,const float*shk,const std::vector<Box>&spots){static const bool on=getenv("DS_CHECK");if(!on)return;static size_t runs;size_t B=(size_t)s.w*s.h*4;id<MTLTexture>t=tex(s.w,s.h,PF,1,false);layAll(s,f,c,l,nl,s.lays,{{0,0,s.w,s.h}},t,true,live,shk,true);
 id<MTLBuffer>b[2];id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];for(int i=0;i<2;i++){b[i]=[D newBufferWithLength:B options:MTLResourceStorageModeShared];[e copyFromTexture:i?t:s.ac sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toBuffer:b[i] destinationOffset:0 destinationBytesPerRow:s.w*4 destinationBytesPerImage:B];}[e endEncoding];finish();
 const uint8_t*p=(const uint8_t*)b[0].contents,*q=(const uint8_t*)b[1].contents;size_t n=0;int most=0;Box o={0,0,0,0};if(memcmp(p,q,B))for(size_t i=0;i<B;i++)if(p[i]!=q[i]){n++;most=std::max(most,abs(p[i]-q[i]));int x=(int)(i/4%s.w),y=(int)(i/4/s.w);o=join(o,{x,y,x+1,y+1});}runs++;if(n)printf("CHECK %s stack %zu: %zu values differ, at most %d, in %d,%d to %d,%d\n",&s==&M?"screen":&s==&N?"small":"file",runs,n,most,o.x0,o.y0,o.x1,o.y1);if(n){for(const Box&b:spots)printf("  laid again %d,%d to %d,%d\n",b.x0,b.y0,b.x1,b.y1);for(const Lay&y:s.lays){Box z=realPaint(s.ly[y.t]);bool past=!z.empty()&&(z.x0<y.at.x0||z.y0<y.at.y0||z.x1>y.at.x1||z.y1>y.at.y1);printf("  layer %d is said to lie in %d,%d to %d,%d, has paint in %d,%d to %d,%d%s\n",y.t,y.at.x0,y.at.y0,y.at.x1,y.at.y1,z.x0,z.y0,z.x1,z.y1,past?": MORE":"");}}else if(runs%10==0)printf("CHECK %zu stacks the same\n",runs);}
/// With DS_CHECK=1: tells of a layer that was painted over many frames while something on it changed, and whether it has paint where none of its strokes was.
static void checkJob(const Set&s,int t,const float*m,const DsDraw*d,size_t a,size_t k){static const bool on=getenv("DS_CHECK");if(!on||sheet_)return;std::vector<Item>v;for(size_t q=a;q<k;q++)v.push_back(item(d,q));size_t n=0;for(size_t i=0;i<std::max(v.size(),s.jobIt.size());i++)n+=i>=v.size()||i>=s.jobIt.size()||v[i].id!=s.jobIt[i].id;
 Box o={0,0,0,0},r,z=realPaint(s.ly[t]);for(auto&i:s.jobIt)if(worldBox(m,i.b[0],i.b[1],i.b[2],i.b[3],4,s,r))o=join(o,grown(r,6));const char*who=&s==&M?"screen":&s==&N?"small":&s==&K?"large":"other";if(n)printf("CHECK %s layer %d: %zu strokes changed while it was painted\n",who,t,n);if(!z.empty()&&(z.x0<o.x0||z.y0<o.y0||z.x1>o.x1||z.y1>o.y1))printf("CHECK %s layer %d: PAINT PAST its strokes\n",who,t);}
#endif
