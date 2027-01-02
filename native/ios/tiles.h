// Layers that sleep. The picture of a layer as large as the screen is 20 MB on an iPad, and nearly all of it is empty: a dozen layers of a real drawing
// had 8 MB of paint in 208. A layer nobody works on is kept as only those tiles of 32 x 32 dots that have paint, dot for dot, and laid down straight
// from them. Whoever wants to paint on it, or needs all of it, gets the whole picture again: that is copying tiles, nothing is painted for it.
#pragma once
struct Pack{id<MTLTexture>t,map,little;/* its smaller copies, from an eighth of the size on: what the list of layers shows of it */std::vector<uint16_t>at;/* 0: empty, else which tile */bool on=false;};
static Pack packM[MAXL],packN[MAXL]; /* packN: of the small pictures of the whole page: with thirty layers those came to more than all the layers on the screen */ static id<MTLTexture>cutSpareM;static const int TL=32,LITTLE=3;static const bool noTiles=getenv("DS_NOTILES");
static struct Look{id<MTLBuffer>b;uint64_t seq=0;uint32_t gen=0,dense=0,seen=0,at=0;}lookM[MAXL],lookN[MAXL]; // gen: what of the picture is being looked at; dense: too full to be worth it; seen, at: how old the picture is
static bool hasM(int t){return M.ly[t]||packM[t].on;}
static const Pack*packed(const Set&s,int t){const Pack*p=&s==&M?packM:&s==&N?packN:nullptr;return p&&!s.ly[t]&&p[t].on?p+t:nullptr;}
static void uncutN(){for(auto&c:packN)c=Pack{};for(auto&q:lookN)q=Look{};}
static void uncutM(){for(auto&c:packM)c=Pack{};for(auto&q:lookM)q=Look{};cutSpareM=nil;}
/// How many layers may have a whole picture. DS_LY says for how many MB, for tests.
static size_t mostWhole(){static const size_t mb=getenv("DS_LY")?(size_t)atoi(getenv("DS_LY"))<<20:std::max<size_t>(NSProcessInfo.processInfo.physicalMemory/20,(size_t)128<<20);return std::max<size_t>(4,mb/((size_t)M.w*M.h*16/3+1));}
/// Copies tiles between the whole picture and the packed one, those that lie next to each other in both at once.
static void copyTiles(const Set&M,const Pack&c,id<MTLTexture>whole,bool pack){int W=(M.w+TL-1)/TL,H=(M.h+TL-1)/TL,n=(int)c.t.width/TL;id<MTLBlitCommandEncoder>b=[cmd() blitCommandEncoder];
 for(int y=0;y<H;y++)for(int x=0;x<W;){int s=c.at[y*W+x];if(!s){x++;continue;}s--;int k=1;while(x+k<W&&c.at[y*W+x+k]==s+k+1&&(s+k)/n==s/n)k++;
   MTLOrigin a=MTLOriginMake(x*TL,y*TL,0),o=MTLOriginMake(s%n*TL,s/n*TL,0);MTLSize z=MTLSizeMake(std::min(k*TL,M.w-x*TL),std::min(TL,M.h-y*TL),1);
   [b copyFromTexture:pack?whole:c.t sourceSlice:0 sourceLevel:0 sourceOrigin:pack?a:o sourceSize:z toTexture:pack?c.t:whole destinationSlice:0 destinationLevel:0 destinationOrigin:pack?o:a];x+=k;}
 [b endEncoding];}
/// Whether a little picture made of these corners needs no more than the smaller copies of a layer have. The chip goes by the side that is made smaller the most, and psthumb() looks half a step sharper than that.
static bool sharpEnough(const DsVtx*v,uint32_t n,const float*m,const float*now){float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f,u0=1e9f,u1=-1e9f,v0=1e9f,v1=-1e9f;for(uint32_t j=0;j<n;j++){const DsVtx&q=v[j];x0=std::min(x0,q.x);x1=std::max(x1,q.x);y0=std::min(y0,q.y);y1=std::max(y1,q.y);u0=std::min(u0,q.u);u1=std::max(u1,q.u);v0=std::min(v0,q.v);v1=std::max(v1,q.v);}
 if(x1<=x0||y1<=y0)return false;float k=zoom(m)/zoom(now);return std::max((u1-u0)*M.w*k/(x1-x0),(v1-v0)*M.h*k/(y1-y0))>=(1<<LITTLE)*1.4143f;}
/// The whole picture of layer t again. (The names are those of the picture on the screen; the small one goes the same way.)
static void whole_(Set&M,Pack*packM,Look*lookM,id<MTLTexture>__strong&cutSpareM,int t){Pack&c=packM[t];if(!c.on)return;if(M.ly[t]){c=Pack{};return;}id<MTLTexture>x=cutSpareM;cutSpareM=nil;if(!x)x=tex(M.w,M.h,PF,1,true);if(!x)return;id<MTLRenderCommandEncoder>e=onto(x,false);[e endEncoding];if(c.t)copyTiles(M,c,x,false);M.ly[t]=x;M.mip[t].v=true;c=Pack{};lookM[t]=Look{};}
static void wholeM(int t){whole_(M,packM,lookM,cutSpareM,t);}static void wholeN(int t){id<MTLTexture>no=nil;whole_(N,packN,lookN,no,t);}
/// Puts layer t to sleep. That takes a few frames, for the chip has to tell first which tiles have paint. 1: it sleeps, 0: not yet, -1: it is too full for that.
static int sleep_(Set&M,Pack*packM,Look*lookM,id<MTLTexture>__strong&cutSpareM,bool small,int t){Look&q=lookM[t];uint32_t g=M.mip[t].gen;if(q.dense==g)return-1;int W=(M.w+TL-1)/TL,H=(M.h+TL-1)/TL;
 if(!q.b||q.gen!=g){q.b=[D newBufferWithLength:(NSUInteger)W*H*4 options:MTLResourceStorageModeShared];if(!q.b)return-1;q.gen=g;q.seq=seq;uint32_t w=W;id<MTLComputeCommandEncoder>e=[cmd() computeCommandEncoder];[e setComputePipelineState:pMask];[e setTexture:M.ly[t] atIndex:0];[e setBuffer:q.b offset:0 atIndex:0];[e setBytes:&w length:4 atIndex:1];[e dispatchThreadgroups:MTLSizeMake((M.w+15)/16,(M.h+15)/16,1)threadsPerThreadgroup:MTLSizeMake(16,16,1)];[e endEncoding];return 0;}
 if(done<q.seq)return 0;const uint32_t*p=(const uint32_t*)q.b.contents;Pack c;c.at.assign((size_t)W*H,0);int n=0;for(int i=0;i<W*H;i++)if(p[i])c.at[i]=(uint16_t)++n;q.b=nil;if(n*2>W*H||n>65000){q.dense=g;return-1;}
 if(n){int k=std::max(1,(int)ceilf(sqrtf((float)n)));c.t=tex(k*TL,(n+k-1)/k*TL,PF,1,false);if(!c.t)return-1;}
 MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Uint width:W height:H mipmapped:NO];d.usage=MTLTextureUsageShaderRead;d.storageMode=MTLStorageModeShared;c.map=[D newTextureWithDescriptor:d];if(!c.map)return-1;
 [c.map replaceRegion:MTLRegionMake2D(0,0,W,H)mipmapLevel:0 withBytes:c.at.data() bytesPerRow:W*2];if(n)copyTiles(M,c,M.ly[t],true);
 if(M.mip[t]){mips(M.ly[t]);M.mip[t].v=false;}int lv=small?(int)M.ly[t].mipmapLevelCount:0;if(lv>LITTLE){c.little=tex(std::max(1,M.w>>LITTLE),std::max(1,M.h>>LITTLE),PF,1,true);if(!c.little)return-1;id<MTLBlitCommandEncoder>b=[cmd() blitCommandEncoder];for(int i=LITTLE;i<lv&&i-LITTLE<(int)c.little.mipmapLevelCount;i++)[b copyFromTexture:M.ly[t] sourceSlice:0 sourceLevel:i toTexture:c.little destinationSlice:0 destinationLevel:i-LITTLE sliceCount:1 levelCount:1];[b endEncoding];}
 c.on=true;packM[t]=std::move(c);if(small&&!cutSpareM)cutSpareM=M.ly[t];M.ly[t]=nil;return 1;}
static int sleepM(int t){return sleep_(M,packM,lookM,cutSpareM,true,t);}
/// What the hand holds something of is painted from, and taken over, as a whole.
static bool inHand(int t){for(auto*v:{&splits,&leaving})for(auto&q:*v)if(q.of==t)return true;return false;}
static bool mayRest(int t){const LState&z=M.ls[t];return M.ly[t]&&z.ok&&!z.soft&&z.over.empty()&&z.over2.empty()&&!z.bare&&M.job!=t&&!M.dirt[t]&&t!=M.lvAt&&t!=lastLive&&!inHand(t);}
static void ages(){uint32_t now=nowms();for(int i=0;i<MAXL;i++)if(M.ly[i]&&lookM[i].seen!=M.mip[i].gen){lookM[i].seen=M.mip[i].gen;lookM[i].at=now|1;}}
/// Makes room for one more whole picture. False when layer t has to wait: others are on their way to sleep, or still being painted.
static bool roomWhole(int t){size_t n=0;for(auto y:M.ly)n+=y!=nil;if(noTiles||n<mostWhole())return true;ages();bool more=false;std::vector<int>v;
 for(int i=0;i<MAXL;i++)if(M.ly[i]&&i!=t){if(mayRest(i))v.push_back(i);else more|=M.job==i||M.ls[i].soft==2||!M.ls[i].over.empty()||M.ls[i].bare;}
 std::sort(v.begin(),v.end(),[](int a,int b){return(int32_t)(lookM[a].at-lookM[b].at)<0;});for(int i:v){int k=sleepM(i);if(k>0&&--n<mostWhole())return true;more|=!k;}return !more;}
/// At rest: layers that were left alone for two seconds go to sleep, one a frame. True while there is more to do.
static bool nap(){if(noTiles)return false;ages();uint32_t now=nowms();bool more=false;for(int i=0;i<MAXL;i++){if(!mayRest(i)||lookM[i].dense==M.mip[i].gen)continue;if(now-lookM[i].at<2000){more=true;continue;}if(sleepM(i)>=0)return true;}cutSpareM=nil;return more;}
/// The same for the small pictures: those that nothing was asked of for two seconds. usedN: since when the list of layers looks at one.
static uint32_t usedN[MAXL];
static bool napN(){if(noTiles||!N.w)return false;const uint32_t now=nowms();bool more=false;int did=0;/* a few in every picture: they are small */for(int i=0;i<MAXL;i++){const LState&z=N.ls[i];if(!N.ly[i]||!z.ok||z.soft||!z.over.empty()||N.job==i||N.dirt[i]||lookN[i].dense==N.mip[i].gen)continue;if(lookN[i].seen!=N.mip[i].gen){lookN[i].at=(lookN[i].seen?now:now-2000)|1;/* just made: at once. Changed: it may well change again */lookN[i].seen=N.mip[i].gen;}if(now-lookN[i].at<2000||now-usedN[i]<2000){more=true;continue;}
  id<MTLTexture>no=nil;if(sleep_(N,packN,lookN,no,false,i)>=0&&++did>3)return true;}return more||did;}
/// A small picture that sleeps. True when it is as it should be, or it is whole again.
static bool restsN(const DsLayer&l,const DsFrame&f,const DsDraw*d,size_t nd){const int t=l.tex%MAXL;if(N.ly[t]||!packN[t].on)return false;const LState&z=N.ls[t];size_t a=l.first,k=std::min<size_t>(a+l.count,nd);while(k>a&&d[k-1].src==1)k--;if(z.ok&&z.n==k-a&&!memcmp(z.m,f.m,24)&&((!l.dirty&&!N.dirt[t])||sameAs(z,d,a,k))){N.dirt[t]=0;return true;}wholeN(t);return false;}
/// A layer that sleeps and is gone now, deleted or merged: its picture is wanted whole, for undo or to go on the one below. So is that of the one it may have gone to.
static void wakeGone(const bool*has,const DsLayer*l,size_t nl,size_t nd){for(int u=0;u<MAXL;u++)if(!has[u]&&hasM(u)&&M.ls[u].ok){wholeM(u);for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;if(l[i].dirty&&l[i].visible&&packM[t].on&&countOf(l[i],nd)==M.ls[t].n+M.ls[u].n)wholeM(t);}}}
/// A layer that sleeps, or has no picture yet. True when there is nothing to do for it in this frame: it is as it should be, or has to wait.
static bool cutRests(const DsLayer&l,const DsFrame&f,const DsDraw*d,size_t nd,bool force,bool&wait,size_t&had){int t=l.tex%MAXL;if(M.ly[t])return false;if(force){wholeM(t);return false;}LState&z=M.ls[t];size_t a=l.first,b=std::min<size_t>(a+l.count,nd),k=b;while(k>a&&d[k-1].src)k--;
 if(packM[t].on&&k==b&&z.ok){if(moving&&memcmp(z.m,f.m,24)){wait=true;had=k-a;return true;}
  if(z.n==k-a&&!memcmp(z.m,f.m,24)&&((!l.dirty&&!M.dirt[t])||sameAs(z,d,a,k))&&!(z.moved&&!moving&&nowms()-lastEv>=400&&turnOf>=200)){M.dirt[t]=0;had=k-a;wait|=z.moved;/* to be painted exactly once nothing is asked */return true;}}
 if(k==b&&!roomWhole(t)){wait=true;if(l.dirty)M.dirt[t]=1;return true;}wholeM(t);return false;}
/// Lays a layer of which one of the pictures sleeps. False when none does.
static bool layTiled(id<MTLRenderCommandEncoder>e,Set&s,const Lay&y,bool live){const Pack*a=packed(s,y.t),*b=y.base>=0?packed(s,y.base):nullptr;if(!a&&!b)return false;static id<MTLTexture>none;if(!none)none=blank();
 float k[16];memcpy(k,y.k,64);k[14]=a?1:0;k[15]=b?1:0;id<MTLTexture>x=a?(a->t?:none):faceOf(s,y.t),z=y.base<0?x:b?(b->t?:none):faceOf(s,y.base);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentTexture:x atIndex:0];[e setFragmentTexture:live&&s.live?s.live:x atIndex:1];[e setFragmentTexture:z atIndex:2];[e setFragmentTexture:a?a->map:b->map atIndex:5];[e setFragmentTexture:b?b->map:a->map atIndex:6];quad(e,pTiled);return true;}
static void wakeN(int t){if(packN[t].on)wholeN(t);}
