// Small pictures of drawings, made and read without anybody waiting for them. Included by host_ios.mm.
/// A finished picture on its way to a file: once the graphics chip has painted it, another thread packs and writes it. The file is there whole or not at all.
static void pngLater(NSString*path,id<MTLTexture>t){int w=(int)t.width,h=(int)t.height;id<MTLBuffer>b=[D newBufferWithLength:(NSUInteger)w*h*4 options:MTLResourceStorageModeShared];if(!b)return;
 id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*4 destinationBytesPerImage:(NSUInteger)w*h*4];[e endEncoding];
 send(^(id<MTLCommandBuffer>q,bool ok){(void)q;if(!ok)return;dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{@autoreleasepool{NSString*to=[path stringByAppendingString:@".new"];if(pngOf(to,b,w,h,false,0,0))rename(to.fileSystemRepresentation,path.fileSystemRepresentation);}});});}
/// A picture asked for ahead of time: where it goes, which file, and what came of it. no: only the last one asked for a place counts.
struct Coming{NSString*path;uint32_t no=0;bool done=false;Pixels p;};static std::map<uint32_t,Coming>coming;static std::mutex comingM;
static void forget(uint32_t sl){std::lock_guard<std::mutex>g(comingM);coming.erase(sl);}
/// -1 until it has been read; ask again with the same path. Then as ds_pic.
static int32_t picSoon(uint32_t sl,NSString*path){static NSOperationQueue*q;static uint32_t no;if(!q){q=[NSOperationQueue new];q.maxConcurrentOperationCount=2;q.qualityOfService=NSQualityOfServiceUserInitiated;}Pixels p;
 {std::lock_guard<std::mutex>g(comingM);auto i=coming.find(sl);if(i!=coming.end()&&[i->second.path isEqualToString:path]){if(!i->second.done)return-1;p=std::move(i->second.p);coming.erase(i);}
  else{uint32_t k=++no;Coming c;c.path=path;c.no=k;coming[sl]=std::move(c);picT[sl]=nil;[q addOperationWithBlock:^{@autoreleasepool{auto mine=[&]{auto i=coming.find(sl);return i!=coming.end()&&i->second.no==k?&i->second:nullptr;};{std::lock_guard<std::mutex>g(comingM);if(!mine())return;}
   Pixels r=pixels(path,640);std::lock_guard<std::mutex>g(comingM);if(Coming*c=mine()){c->p=std::move(r);c->done=true;}}}];return-1;}}
 picT[sl]=textured(p);return picT[sl]?(int32_t)(p.w<<16|p.h):0;}
/// A piece of a finished picture, x0,y0 and cw_ x ch_ pixels, on its way to a file, made smaller when it is larger than w x h.
/// Pictures on their way to a file. The Mac waits for them before it ends.
static dispatch_group_t onTheWay(){static dispatch_group_t g=dispatch_group_create();return g;}
static bool pieceLater(NSString*path,id<MTLTexture>from,int x0,int y0,int cw_,int ch_,int w,int h,float quality){
 id<MTLBuffer>b=[D newBufferWithLength:(NSUInteger)cw_*ch_*4 options:MTLResourceStorageModeShared];if(!b)return false;
 id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:from sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(x0,y0,0)sourceSize:MTLSizeMake(cw_,ch_,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:cw_*4 destinationBytesPerImage:(NSUInteger)cw_*ch_*4];[e endEncoding];
 float k=std::min({1.f,(float)w/cw_,(float)h/ch_});int tw=std::max(1,(int)lroundf(cw_*k)),th=std::max(1,(int)lroundf(ch_*k));
 dispatch_group_enter(onTheWay());send(^(id<MTLCommandBuffer>q,bool ok){(void)q;if(ok)dispatch_group_async(onTheWay(),dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{@autoreleasepool{NSString*to=[path stringByAppendingString:@".new"];id<MTLBuffer>r=b;
  if(tw<cw_||th<ch_){r=[D newBufferWithLength:(NSUInteger)tw*th*4 options:MTLResourceStorageModeShared];if(!r)return;CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);uint32_t how=(uint32_t)kCGBitmapByteOrder32Little|(uint32_t)kCGImageAlphaNoneSkipFirst;
   CGContextRef f=CGBitmapContextCreate(b.contents,cw_,ch_,8,cw_*4,cs,how),t=CGBitmapContextCreate(r.contents,tw,th,8,tw*4,cs,how);CGImageRef i=CGBitmapContextCreateImage(f);CGContextSetInterpolationQuality(t,kCGInterpolationHigh);CGContextDrawImage(t,CGRectMake(0,0,tw,th),i);CGImageRelease(i);CGContextRelease(f);CGContextRelease(t);CGColorSpaceRelease(cs);}
  if(pngOf(to,r,tw,th,false,0,quality))rename(to.fileSystemRepresentation,path.fileSystemRepresentation);}});dispatch_group_leave(onTheWay());});return true;}
/// The whole page from the large pictures of the layers, laid over each other: for when the screen shows only a part of it. They have to be up to date. When they
/// are not and there is no time to wait, the small picture of the page has to do.
static bool pageTo(NSString*path,int w,int h,const float*o,float quality){if(moving||again||bad||lf.photo_a>0||memcmp(o,lf.art,16))return false;for(auto&q:ld)if(q.src==1)return false;
 bool all=K.w>0&&bigM[0]>0;for(size_t i=0;i<ll.size()&&all;i++){const DsLayer&q=ll[i];int t=q.tex%MAXL;if(!q.visible||!q.count)continue;const LState&z=K.ls[t];all=!q.dirty&&hasK(t)&&z.ok&&!K.dirt[t]&&z.n==settled(q,ld.data(),ld.size(),false)&&!memcmp(z.m,bigM,24);}
 if(!all)return madeN&&!behind&&N.ac&&N.w>64&&pieceLater(path,N.ac,0,0,N.w,N.h,w,h,quality);
 int x0=(int)lroundf(o[0]*bigM[0]+bigM[2]),y0=(int)lroundf(o[1]*bigM[4]+bigM[5]),x1=(int)lroundf((o[0]+o[2])*bigM[0]+bigM[2]),y1=(int)lroundf((o[1]+o[3])*bigM[4]+bigM[5]);if(x0<0||y0<0||x1>K.w||y1>K.h||x1-x0<8||y1-y0<8)return false;
 // Whole pixels aside from how they were painted, so every pixel stays what it is.
 Set s;s.w=x1-x0;s.h=y1-y0;s.ac=tex(s.w,s.h,PF,1,false);s.art=tex(s.w,s.h,PF,1,false);DsFrame f=lf;memcpy(f.m,bigM,24);f.m[2]-=x0;f.m[5]-=y0;f.grid=0;std::vector<DsLayer>L(ll);
 // A picture cut to its paint is laid where it belongs. A layer and those clipped to it are looked up at one place, so these have to be whole.
 std::vector<char>held(L.size());for(size_t i=0,base=0;i<L.size();i++){if(!L[i].clip)base=i;else held[i]=held[base]=1;}
 for(size_t i=0;i<L.size();i++){auto&q=L[i];int t=q.tex%MAXL;if(!q.count)q.visible=0;if(!q.visible)continue;if(held[i])wholeK(t);const Cut&u=cutK[t];if(u.none){q.visible=0;continue;}
  if(u.t){s.ly[t]=u.t;s.ls[t]=K.ls[t];s.ls[t].m[2]-=u.at.x0;s.ls[t].m[5]-=u.at.y0;continue;}
  if(K.mip[t]){mips(K.ly[t]);K.mip[t]=false;}s.ly[t]=K.ly[t];s.ls[t]=K.ls[t];}
 Con c=con(s,f,false);id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(s.art)];[e setFragmentBytes:&c length:sizeof c atIndex:1];quad(e,pArt);[e endEncoding];
 float shk[4]={f.sheet[0],sheetT&&f.sheet[0]>0?f.sheet[1]:0,f.sheet[2],0};if(shk[1]>0)shk[3]=(float)sheetG;else shk[0]=shk[2]=0;
 layAll(s,f,c,L.data(),L.size(),laysOf(s,f,L.data(),L.size(),-1,false,{0,0,0,0}),{{0,0,s.w,s.h}},s.ac,true,false,shk,true);return pieceLater(path,s.ac,0,0,s.w,s.h,w,h,quality);}
/// The part of the finished picture on the screen that shows this piece of the canvas, as a file: nothing is painted for it. False when it is not all there, upright, finished and without anything over it.
/// Made smaller when it is larger than w x h.
static bool screenTo(NSString*path,int w,int h,const float*o,float quality){const float*m=lf.m;if(!M.ac||!M.drawn||turnT||!seen.ok||memcmp(seen.m,m,24)||pending||behind||later||moving||again||bad||m[1]!=0||m[3]!=0||m[0]<=0||m[4]<=0||lf.grid>0||lf.photo_a>0)return false;
 int x0=(int)lroundf(m[0]*o[0]+m[2]),y0=(int)lroundf(m[4]*o[1]+m[5]),x1=(int)lroundf(m[0]*(o[0]+o[2])+m[2]),y1=(int)lroundf(m[4]*(o[1]+o[3])+m[5]),cw_=x1-x0,ch_=y1-y0;if(x0<0||y0<0||x1>M.w||y1>M.h||cw_<8||ch_<8)return false;
 return pieceLater(path,M.ac,x0,y0,cw_,ch_,w,h,quality);}
