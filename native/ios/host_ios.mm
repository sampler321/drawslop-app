// iPad host: Metal renderer, touch and Apple Pencil input, files. Implements native/host.h.
// Built for macOS with DRAWSLOP_MAC it is the Mac app, see native/mac. Without that it has no window: it replays a script of events and saves pictures, to test the renderer (see test.sh).
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreText/CoreText.h>
#import <ImageIO/ImageIO.h>
#include <sys/stat.h>
#include <mach/mach.h>
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#include <os/proc.h>
#endif
#include <vector>
#include <mutex>
#include <atomic>
#include <thread>
#include <string>
#include <crt_externs.h>
#include <cmath>
#include <algorithm>
#include <map>
#include <memory>
#include "../host.h"
#include "msl.h"
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <PhotosUI/PhotosUI.h>
#else
#import <AppKit/AppKit.h>
#endif
#define API extern "C"
#ifdef DRAWSLOP_MAC
static std::atomic<float>cwWant{0},chWant{0};static NSCursor*cursor_; // the size of the window, and the pointer over it
#ifdef DRAWSLOP_MAC
static void nextTold(double ms); // see mac/app.h
static void windowLook(const float*desk); // see mac/bar.h
#endif
static std::atomic<bool>unseen{false};static const bool tests=getenv("DS_SCRIPT"); // whether the window is hidden behind others
#endif
static const int MAXL=64,AT=1024,ATH=2048,FONTS=4,RING=2;
static const MTLPixelFormat PF=MTLPixelFormatBGRA8Unorm;
static float cw=2224,ch=1668,dpi=2;static double t0_;static std::atomic<bool>force_{true};static float gpuMs;
static std::vector<DsEv>Q;static std::mutex qm;static dispatch_semaphore_t wake,tick,inflight;static std::atomic<bool>active{true},pumped{false};
static uint32_t nowms(){return(uint32_t)((CACurrentMediaTime()-t0_)*1000);}
static std::atomic<uint32_t>lastEv{0};
/// Which fingers are on the glass, and when the last of them left: a view that was let go is at rest at once, it need not be waited for.
static std::atomic<uint32_t>liftAt{0};static void lifts(const DsEv&e){static std::mutex m;static std::vector<uint32_t>down;if(e.kind!=1&&e.kind!=3&&e.kind!=11&&e.kind!=12)return;std::lock_guard<std::mutex>g(m);const uint32_t k=e.dev<<16|(e.id&0xffff);const bool some=!down.empty();std::erase(down,k);if(e.kind==12)down.clear();if(e.kind==1)down.push_back(k);liftAt=down.empty()?(some?nowms()|1:liftAt.load()):0;}
static void post(const DsEv&e){lastEv=nowms();lifts(e);{std::lock_guard<std::mutex>g(qm);Q.push_back(e);}dispatch_semaphore_signal(wake);}
static NSString*str(const uint8_t*p,size_t n){return[[NSString alloc]initWithBytes:p length:n encoding:NSUTF8StringEncoding]?:@"";}
static int64_t out(NSString*s,uint8_t*o,size_t n){NSData*d=[s dataUsingEncoding:NSUTF8StringEncoding];if(!d||d.length>n)return 0;memcpy(o,d.bytes,d.length);return(int64_t)d.length;}

// ---- renderer
static id<MTLDevice>D;static id<MTLCommandQueue>CQ;static id<MTLCommandBuffer>CB;static CAMetalLayer*ML;
#include "dab.h"
static id<MTLRenderPipelineState>pMat[19],pNull,pClear,pComp,pArt,pCopy,pRaw,pOver,pAtop,pZero,pPhoto,pUi,pThumb,pDab[2],pLaid[2],pLaid4[2],pDabL,pJoin,pHalf,pHalfL,pLean,pRim,pCov[2],pCovB[2],pCovMs[2],pMix[2][2],pOff[2],pWarp[2],pOut;id<MTLComputePipelineState>pBegin,pGrow,pStepV[2];static id<MTLDepthStencilState>dRib,dFan,dCov,dOff,dClr,dWnd,dUni,dIns;static std::vector<id<MTLTexture>>tipV,grV;static std::vector<uint32_t>tipG,grG;static uint32_t tileGen;static uint64_t stampB;
static id<MTLRenderPipelineState>pArtM,pWarpM,pUnder,pUnderB,pBehind,pFine,pFin2,pZap,pBack,pMixed,pOne,pSheet,pBurn,pTiled,pHand[4],pLook[3],pBend[3],pSmear; // plain paper, and a picture laid over it moved to the present view
static id<MTLComputePipelineState>pMask;static id<MTLBuffer>vbS,vbL[RING],vbU[RING],sb[RING];static size_t nS;
static int ring;static bool begun;static id<MTLTexture>grainT,atlasT;static DsGlyph glyphs[FONTS*95];
struct Box{int x0,y0,x1,y1;bool empty()const{return x1<=x0||y1<=y0;}};
// What a layer texture currently shows: how many draws, in which view. over: where it still shows what the pen left there instead of the finished stroke.
struct Item{uint64_t id;float b[4];bool all=false;/* a smudge or a finish: it changes as a whole */bool mix=false;/* a smudge */int pool=-1;uint32_t gen=0;uint64_t dry=0;float at[3]={0,0,0};/* wet paint, see water.h */};
struct LState{size_t n;float m[6];bool ok;int soft=0; /* soft 1: from the large picture, as good as painted; 2: only until it is painted */bool moved=false; /* some of it is a picture that was moved along with the page: a dot here and there is rounded another way, see exact */ bool half=false;bool one=false;int has[5]={0,0,0,0,0}; /* how many of its strokes are in each of its pieces, see cells.h */ int cut=0; /* whether it comes in pieces, said once when it begins to stand in: 1 yes, 2 in one go, 0 not said yet */ int cells=0; /* how many cells of the screen are painted since it was a stand-in, see view.h */ std::vector<Item>it;uint64_t made;Box over={0,0,0,0},over2={0,0,0,0};bool bare=false; /* over: where the picture is not right yet; over2: and there, after that; bare: nothing to see there */};
/// Whether a layer's picture is newer than its smaller sizes, and what is new in it since the layers were last laid over each other. = true: it was painted anew; in(): only there.
struct Mip{bool v=false,whole=true;uint32_t gen=1,seen=0,laid=0;Box part={0,0,0,0},ext={0,0,0,0},box={0,0,0,0};float m[6]={};operator bool()const{return v;}void operator=(bool b){v=b;if(b){gen++;whole=true;ext={0,0,0,0};}}
 void in(Box b){v=true;gen++;auto j=[](Box a,Box b){return a.empty()?b:b.empty()?a:Box{std::min(a.x0,b.x0),std::min(a.y0,b.y0),std::max(a.x1,b.x1),std::max(a.y1,b.y1)};};part=j(part,b);ext=j(ext,b);}}; // ext: paint there that is not of what is said to be on the layer; box: where it has paint, in view m
/// One layer as it lies in the stack: the draw that lays it, and what tells whether that would come out another way.
struct Lay{int t,base;float k[16],pal[4];uint64_t key;Box at;};
struct Set{bool file=false; /* a picture for a file, not for the screen */bool old=false,traced=false; /* pencils in their old look, or in that of 100% without specks, see tone() */std::vector<Lay>lays;id<MTLTexture>bef,msk,own,own2,ownJob;/* own: a group that keeps its own ground, see run(); own2: one within such a group; ownJob: one that takes many frames, how far it is and which one, see portions.h */size_t ownAt=0;uint64_t ownK=0;uint64_t mskK=0;id<MTLTexture>ms,st,tmp,art,ac,live,back,ly[MAXL];Mip mip[MAXL];LState ls[MAXL];int job=-1;size_t jobAt;std::vector<Item>jobIt,held,lost;int band=0,bands=0;size_t bandEnd=0,inEnd=0,heldAt=0;bool in=false;id<MTLTexture>jobBef; /* see portions.h */ float jobM[6];bool part=false,jobHalf=false,jobCell=false;Box partB={0,0,0,0};uint64_t partK=0;float artK[28];float phK[5]={},shK[4]={};uint32_t phG=0;bool drawn;MTLScissorRect was;uint32_t dirt[MAXL];int w=0,h=0;int lvAt=-1;bool lvO=false;float lvM[6];};static std::atomic<bool>lean{false};static Set M,N,K,A;static bool pending,behind,later,keepAc,madeN,moving,there;static float smallM[6],bigM[6];static id<MTLTexture>photoT;static uint32_t photoG;static id<MTLTexture>sheetT;static uint32_t sheetG;
static DsFrame lf;static std::vector<DsLayer>ll;static std::vector<DsDraw>ld;
static id<MTLCommandBuffer>cmd(){if(!CB)CB=[CQ commandBuffer];return CB;}
#include "guard.h"
#include "points.h"
static double waited; // seconds spent waiting for the GPU
static void begin(){if(begun)return;double t=CACurrentMediaTime();dispatch_semaphore_wait(inflight,DISPATCH_TIME_FOREVER);waited+=CACurrentMediaTime()-t;ring=(ring+1)%RING;begun=true;}
static size_t mostMem; // graphics memory at its highest since the last "stat"
/// DS_POISON=1: whatever was never written is magenta: a new texture, and what a pass finds that says it doesn't care what is there. A picture must
/// come out the same with it; a snap says so when it holds that colour.
static const bool poison=getenv("DS_POISON");
static void spoil(MTLRenderPassColorAttachmentDescriptor*c){if(poison&&c.loadAction==MTLLoadActionDontCare){c.loadAction=MTLLoadActionClear;c.clearColor=MTLClearColorMake(1,0,1,1);}}
static void spoil(id<MTLTexture>t,int mips){static id<MTLCommandQueue>q=[D newCommandQueue];id<MTLCommandBuffer>b=[q commandBuffer];for(int i=0;i<mips;i++){auto r=[MTLRenderPassDescriptor renderPassDescriptor];auto c=r.colorAttachments[0];c.texture=t;c.level=i;c.loadAction=MTLLoadActionClear;c.storeAction=MTLStoreActionStore;c.clearColor=MTLClearColorMake(1,0,1,1);[[b renderCommandEncoderWithDescriptor:r]endEncoding];}[b commit];[b waitUntilCompleted];}
static id<MTLTexture>tex(int w,int h,MTLPixelFormat f,int samples,bool mips){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:mips];d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;d.storageMode=MTLStorageModePrivate;
 if(samples>1){d.textureType=MTLTextureType2DMultisample;d.sampleCount=samples;d.usage=MTLTextureUsageRenderTarget;
  if([D supportsFamily:MTLGPUFamilyApple1]&&!roomy)d.storageMode=MTLStorageModeMemoryless;
 }id<MTLTexture>t=[D newTextureWithDescriptor:d];if(poison&&t&&f!=MTLPixelFormatStencil8&&d.storageMode!=MTLStorageModeMemoryless)spoil(t,(int)t.mipmapLevelCount);mostMem=std::max(mostMem,(size_t)D.currentAllocatedSize);return t;}
static const bool noFlat=getenv("DS_NOFLAT"); // to compare with how files were painted before
static void uncutM();static void uncutN();
static void size(Set&s,int w,int h){if(&s==&M)uncutM();if(&s==&N){madeN=false;uncutN();}s.w=w;s.h=h;if(&s==&A&&M.w==w&&M.h==h){s.ms=M.ms;s.st=M.st;}/* only used within a pass: one pair will do */ else{s.ms=tex(w,h,PF,4,false);s.st=tex(w,h,MTLPixelFormatStencil8,4,false);}if(&s!=&K&&&s!=&A){s.ac=tex(w,h,PF,1,&s==&M);if(!s.file||noFlat)s.art=tex(w,h,PF,1,false);}s.tmp=s.live=s.back=s.bef=s.jobBef=s.msk=s.own=s.own2=s.ownJob=nil;s.ownK=0;s.job=-1;s.drawn=false;s.was={0,0,0,0};memset(s.artK,0,sizeof s.artK);for(int i=0;i<MAXL;i++){s.ly[i]=nil;s.mip[i]=false;s.ls[i].ok=false;}}
static id<MTLLibrary>lib(int part,const std::string&user,NSError**e){int miss=0;std::string s=msl(MSL_PRE,part,user,&miss);if(part==2)s+=MSL_FAST;
#if !TARGET_OS_IPHONE
 static const bool anew=getenv("DS_FRESH");if(anew)s+="\nconstant int fresh_="+std::to_string((long)(CACurrentMediaTime()*1e3)%1000000000)+";\n"; // for tests: as at the first start, when the system has none of it yet
#endif
 MTLCompileOptions*o=[MTLCompileOptions new];o.languageVersion=MTLLanguageVersion3_1; // what iPadOS 17 has
#if TARGET_OS_SIMULATOR
 o.preprocessorMacros=@{@"NO_FETCH":@1};
#endif
 return[D newLibraryWithSource:[NSString stringWithUTF8String:s.c_str()]options:o error:e];}
static id<MTLRenderPipelineState>pipe(id<MTLLibrary>l,NSString*v,NSString*f,int samples,bool verts,int blend,NSError**e,int mat=-1,int psb=-1,MTLPixelFormat pf=PF){MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];if(psb>=0){bool on=psb;MTLFunctionConstantValues*k=[MTLFunctionConstantValues new];[k setConstantValue:&on type:MTLDataTypeBool atIndex:1];d.vertexFunction=[l newFunctionWithName:v constantValues:k error:e];d.fragmentFunction=[l newFunctionWithName:f constantValues:k error:e];if(!d.vertexFunction||!d.fragmentFunction)return nil;}else d.vertexFunction=[l newFunctionWithName:v];if(psb>=0){}else if(f&&mat>=0){MTLFunctionConstantValues*k=[MTLFunctionConstantValues new];[k setConstantValue:&mat type:MTLDataTypeInt atIndex:0];d.fragmentFunction=[l newFunctionWithName:f constantValues:k error:e];if(!d.fragmentFunction)return nil;}else if(f)d.fragmentFunction=[l newFunctionWithName:f];d.rasterSampleCount=samples;
 auto c=d.colorAttachments[0];c.pixelFormat=pf;if(blend==3){c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSource1Color;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSource1Alpha;}if(blend==1){c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;}if(blend==5){c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorZero;c.destinationRGBBlendFactor=c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;}if(blend==8){/* behind what is there */c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorOneMinusDestinationAlpha;c.destinationRGBBlendFactor=c.destinationAlphaBlendFactor=MTLBlendFactorOne;}if(blend==7){c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorZero;c.destinationRGBBlendFactor=c.destinationAlphaBlendFactor=MTLBlendFactorSourceAlpha;}if(blend==6){c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorZero;c.destinationRGBBlendFactor=MTLBlendFactorSourceColor;c.destinationAlphaBlendFactor=MTLBlendFactorOne;}if(blend==4){c.blendingEnabled=YES;c.sourceRGBBlendFactor=MTLBlendFactorDestinationAlpha;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;c.sourceAlphaBlendFactor=MTLBlendFactorZero;c.destinationAlphaBlendFactor=MTLBlendFactorOne;}if(blend==2)c.writeMask=MTLColorWriteMaskNone;
 if(samples>1)d.stencilAttachmentPixelFormat=MTLPixelFormatStencil8;
 if(verts){MTLVertexDescriptor*q=[MTLVertexDescriptor new];MTLVertexFormat f2=MTLVertexFormatFloat2,f1=MTLVertexFormatFloat,fm[6]={f2,f2,f1,f1,f1,MTLVertexFormatUInt};int of[6]={0,8,16,20,24,28};for(int i=0;i<6;i++){q.attributes[i].format=fm[i];q.attributes[i].offset=of[i];q.attributes[i].bufferIndex=0;}q.layouts[0].stride=sizeof(DsVtx);d.vertexDescriptor=q;}
 id<MTLRenderPipelineState>r=[D newRenderPipelineStateWithDescriptor:d error:e];if(!r)NSLog(@"pipeline %@ %@: %@",v,f,*e);return r;}
static id<MTLLibrary>matLib;static std::atomic<int>matGen;static std::mutex matM;
static id<MTLRenderPipelineState>material(const DsShape*r,uint32_t row){int m=std::clamp((int)(r[row&0x3fffffff].mat+.5f),0,18);std::lock_guard<std::mutex>k(matM);if(!pMat[m]){NSError*e=nil;pMat[m]=pipe(matLib,@"vs",@"ps",4,true,1,&e,m);}return pMat[m];}
static bool brush(const std::string&user,std::string*err){NSError*e=nil;id<MTLLibrary>l=lib(0,user,&e);id<MTLRenderPipelineState>p=l?pipe(l,@"vs",@"ps",4,true,1,&e,15):nil;
 if(!p){std::string m=e?e.localizedDescription.UTF8String:"compile failed";NSLog(@"brush shader: %s",m.c_str());size_t a=m.find("error:");if(a!=std::string::npos){m=m.substr(a+7);}m=m.substr(0,m.find('\n'));if(err)*err=m;return false;}
 pMat[15]=p;matLib=l;for(int i=0;i<19;i++)if(i!=15)pMat[i]=nil;
 // The rest are made in the background; whoever needs one sooner makes it on the spot.
 int g=++matGen;dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{for(int i=0;i<19;i++){if(i==15)continue;NSError*x=nil;id<MTLRenderPipelineState>q=pipe(l,@"vs",@"ps",4,true,1,&x,i);std::lock_guard<std::mutex>k(matM);if(g!=matGen)return;if(!pMat[i])pMat[i]=q;}});
 if(!pNull)pNull=pipe(l,@"vs",@"psnull",4,true,2,&e);if(!pOut)pOut=pipe(l,@"vfan",@"ffan",4,false,2,&e);return pNull&&pOut;}
static id<MTLDepthStencilState>sten(uint32_t rm,uint32_t wm,MTLCompareFunction f,MTLStencilOperation op){MTLDepthStencilDescriptor*d=[MTLDepthStencilDescriptor new];MTLStencilDescriptor*s=[MTLStencilDescriptor new];s.readMask=rm;s.writeMask=wm;s.stencilCompareFunction=f;s.depthStencilPassOperation=op;if(rm||wm)d.frontFaceStencil=d.backFaceStencil=s;return[D newDepthStencilStateWithDescriptor:d];}
static void grain(const uint8_t*px,int n){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:n height:n mipmapped:YES];d.textureType=MTLTextureType2DArray;d.arrayLength=1;d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;grainT=[D newTextureWithDescriptor:d];
 [grainT replaceRegion:MTLRegionMake2D(0,0,n,n)mipmapLevel:0 slice:0 withBytes:px bytesPerRow:n*4 bytesPerImage:n*n*4];id<MTLTexture>t=grainT;upload(^{id<MTLBlitCommandEncoder>b=[cmd() blitCommandEncoder];[b generateMipmapsForTexture:t];[b endEncoding];});}
static void weave(){const int n=256;std::vector<uint8_t>g(n*n*4);srand(1);for(int y=0;y<n;y++)for(int x=0;x<n;x++){int weave=((x/8+y/8)&1)?(x%8)*6:(y%8)*6,v=185+weave-(rand()%40);uint8_t*q=&g[(y*n+x)*4];q[0]=q[1]=q[2]=(uint8_t)std::min(255,std::max(0,v));q[3]=255;}grain(g.data(),n);}
static const float LETTER_PX[FONTS]={13,13,21,11},LETTER_WT[FONTS]={0,.3f,.35f,.23f};
static CTFontRef lettering(int f){const float z=LETTER_PX[f]*dpi;
#if TARGET_OS_IPHONE
 return(CTFontRef)CFBridgingRetain([UIFont systemFontOfSize:z weight:LETTER_WT[f]]);
#else
 return(CTFontRef)CFBridgingRetain([NSFont systemFontOfSize:z weight:LETTER_WT[f]]);
#endif
}
/// A letter beyond the plain ones: the system itself finds a font that has it.
static bool letterOf(uint32_t c,int f,std::vector<uint8_t>&px,int&w,int&h,float&adv){UniChar u[2]={(UniChar)c,0};int n=1;if(c>0xffff){u[0]=(UniChar)(0xd800+((c-0x10000)>>10));u[1]=(UniChar)(0xdc00+((c-0x10000)&1023));n=2;}NSString*s=[NSString stringWithCharacters:u length:n];if(!s)return false;const float z=LETTER_PX[f]*dpi;const int base=(int)roundf(z*1.079f);CTFontRef F=lettering(f);
 NSAttributedString*t=[[NSAttributedString alloc]initWithString:s attributes:@{(id)kCTFontAttributeName:(__bridge id)F,(id)kCTForegroundColorFromContextAttributeName:@YES}];CTLineRef l=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)t);adv=(float)CTLineGetTypographicBounds(l,0,0,0);h=(int)ceilf(z*1.33f);w=std::clamp((int)ceil(adv)+4,4,(int)AT/2);px.assign((size_t)w*h,0);
 CGColorSpaceRef cs=CGColorSpaceCreateDeviceGray();CGContextRef x=CGBitmapContextCreate(px.data(),w,h,8,w,cs,kCGImageAlphaNone);CGColorSpaceRelease(cs);if(x){CGContextSetGrayFillColor(x,1,1);CGContextSetShouldSmoothFonts(x,false);CGContextSetTextPosition(x,2,h-base);CTLineDraw(l,x);CGContextRelease(x);}CFRelease(l);CFRelease(F);return x!=0;}
static void letterIn(int x,int y,int w,int h,const uint8_t*px){if(atlasT)[atlasT replaceRegion:MTLRegionMake2D(x,y,w,h)mipmapLevel:0 withBytes:px bytesPerRow:w];}
static void lettersAgain();
static void fonts(){std::vector<uint8_t>a(AT*ATH);CGColorSpaceRef cs=CGColorSpaceCreateDeviceGray();CGContextRef c=CGBitmapContextCreate(a.data(),AT,AT,8,AT,cs,kCGImageAlphaNone);CGColorSpaceRelease(cs);CGContextSetGrayFillColor(c,1,1);CGContextSetShouldSmoothFonts(c,false);
 // Cell height and baseline follow the Windows font, so the interface lays out the same.
 int X=2,Y=2;
 for(int f=0;f<FONTS;f++){float z=LETTER_PX[f]*dpi;int H=(int)ceilf(z*1.33f),base=(int)roundf(z*1.079f);CTFontRef F=lettering(f);
  for(int i=0;i<95;i++){UniChar u=(UniChar)(32+i);CGGlyph g=0;CTFontGetGlyphsForCharacters(F,&u,&g,1);CGSize adv;CTFontGetAdvancesForGlyphs(F,kCTFontOrientationHorizontal,&g,&adv,1);int pw=(int)ceil(adv.width)+4;if(X+pw+2>AT){X=2;Y+=H+3;}
   CGPoint p={(CGFloat)X+2,(CGFloat)(AT-Y-base)};CTFontDrawGlyphs(F,&g,&p,1,c);glyphs[f*95+i]={(float)X/AT,(float)Y/ATH,(float)(X+pw)/AT,(float)(Y+H)/ATH,(float)pw,(float)H,-2,0,(float)adv.width};X+=pw+2;}
  X=2;Y+=H+3;CFRelease(F);}
 CGContextRelease(c);MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm width:AT height:ATH mipmapped:NO];d.storageMode=MTLStorageModeShared;atlasT=[D newTextureWithDescriptor:d];[atlasT replaceRegion:MTLRegionMake2D(0,0,AT,ATH)mipmapLevel:0 withBytes:a.data()bytesPerRow:AT];lettersAgain();}
#include "../letters.h"
/// Which font of the system has letters that another one lacks. Apple does not say which of the fonts in the file it is: the app finds the one that looks most like the other.
API int64_t ds_font_for(const uint8_t*f,size_t n,uint32_t which,uint32_t weight,uint32_t slant,const uint8_t*s,size_t k,uint8_t*o,size_t m){(void)weight;(void)slant;@autoreleasepool{NSString*t=str(s,k);if(!t.length)return 0;
 NSArray*all=CFBridgingRelease(CTFontManagerCreateFontDescriptorsFromURL((__bridge CFURLRef)[NSURL fileURLWithPath:str(f,n)]));CTFontRef was=all.count?CTFontCreateWithFontDescriptor((__bridge CTFontDescriptorRef)all[which<all.count?which:0],24,0):CTFontCreateUIFontForLanguage(kCTFontUIFontSystem,24,0);if(!was)return 0;
 CTFontRef to=CTFontCreateForString(was,(__bridge CFStringRef)t,CFRangeMake(0,(CFIndex)t.length));CFRelease(was);if(!to)return 0;NSURL*u=CFBridgingRelease(CTFontCopyAttribute(to,kCTFontURLAttribute));CFRelease(to);return u.path.length?out([@"-\n" stringByAppendingString:u.path],o,m):0;}}
static void leanTargets(MTLRenderPipelineDescriptor*d){d.colorAttachments[0].pixelFormat=MTLPixelFormatR16Float;d.colorAttachments[1].pixelFormat=MTLPixelFormatRG8Unorm;}
static double startMs; // how long the start had to wait for the shaders
/// Everything the chip needs to know of painting is made side by side: the four parts were compiled one after the other, 0.9 s on a fast Mac and many times that on an iPad,
/// at the first start and after each update. It begins as soon as the app does, before there is a window; gpu() waits for what is not ready by then.
static dispatch_group_t partsG;static std::atomic<bool>partsBad{false};
static void part(void(^b)(void)){dispatch_group_async(partsG,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{@autoreleasepool{b();}});}
static void broken(const char*n,NSError*e){NSLog(@"%s: %@",n,e);partsBad=true;}
#define MADE(v,...) part(^{NSError*e=nil;v=pipe(__VA_ARGS__);if(!v)broken(#v,e);})
static id<MTLRenderPipelineState>made_of(MTLRenderPipelineDescriptor*d,const char*n){NSError*e=nil;id<MTLRenderPipelineState>p=d.vertexFunction&&d.fragmentFunction?[D newRenderPipelineStateWithDescriptor:d error:&e]:nil;if(!p)broken(n,e);return p;}
static void shaders(){static std::once_flag once;std::call_once(once,[]{partsG=dispatch_group_create();D=MTLCreateSystemDefaultDevice();if(!D)return;
#if !TARGET_OS_IPHONE
 if([D respondsToSelector:@selector(setShouldMaximizeConcurrentCompilation:)])D.shouldMaximizeConcurrentCompilation=YES;
#endif
 part(^{if(!brush(HLSL_CUSTOM_DEFAULT,nullptr))broken("materials",nil);});
 part(^{NSError*x=nil;id<MTLLibrary>l=lib(1,"",&x);if(!l)return broken("shaders",x);
  MADE(pClear,l,@"vsq",nil,4,false,2,&e);
  MADE(pComp,l,@"vsq",@"pscomp",1,false,0,&e);
  MADE(pArt,l,@"vsq",@"psart",1,false,0,&e);
  MADE(pCopy,l,@"vsq",@"pscopy",4,false,0,&e);
  MADE(pRaw,l,@"vsq",@"psraw",1,false,0,&e);
  MADE(pOver,l,@"vsq",@"psraw",1,false,1,&e);
  MADE(pAtop,l,@"vsq",@"psraw",1,false,4,&e);
  MADE(pPhoto,l,@"vsq",@"psphoto",1,false,1,&e);
  MADE(pZero,l,@"vsq",@"pszero",1,false,0,&e);
  MADE(pUi,l,@"vsui",@"psui",4,true,1,&e);
  MADE(pThumb,l,@"vsui",@"psthumb",4,true,1,&e);
  MADE(pRim,l,@"vsq",@"psrim",1,false,1,&e);
  MADE(pArtM,l,@"vsq",@"psart",4,false,0,&e);
  MADE(pWarpM,l,@"vsq",@"pswm",4,false,1,&e);
  MADE(pUnder,l,@"vsq",@"psout",1,false,1,&e);MADE(pUnderB,l,@"vsq",@"psout",1,false,8,&e);MADE(pBehind,l,@"vsq",@"psraw",1,false,8,&e);
  MADE(pFine,l,@"vsq",@"psfine",1,false,0,&e);
  MADE(pFin2,l,@"vsq",@"psfin2",1,false,0,&e);
  MADE(pZap,l,@"vsq",@"psraw",1,false,5,&e);
  MADE(pBack,l,@"vsq",@"psback",1,false,0,&e);
  MADE(pMixed,l,@"vsq",@"pslaidb",1,false,0,&e);
  MADE(pOne,l,@"vsq",@"psone",4,false,0,&e);
  MADE(pSheet,l,@"vsq",@"pssheet",1,false,6,&e);
  MADE(pBurn,l,@"vsq",@"psburn",1,false,0,&e);
  for(int i=0;i<3;i++){MADE(pHand[i],l,@"vsq",@"pswm",1,false,i?i+3:1,&e);MADE(pLook[i],l,@"vsq",@"pslook",1,false,i?i+3:1,&e);MADE(pBend[i],l,@"vsq",@"psbend",1,false,i?i+3:1,&e);}
  MADE(pTiled,l,@"vsq",@"pstile",1,false,0,&e);MADE(pHand[3],l,@"vsq",@"psleft",1,false,7,&e);MADE(pSmear,l,@"vsq",@"pssmear",1,false,1,&e);
  part(^{NSError*e=nil;pMask=[D newComputePipelineStateWithFunction:[l newFunctionWithName:@"tilemask"] error:&e];if(!pMask)broken("tiles",e);});
  for(int i=0;i<2;i++){MTLPixelFormat F=i?MTLPixelFormatRGBA16Float:PF;MADE(pOff[i],l,@"vsq",@"psoff",1,false,0,&e,-1,-1,F);MADE(pWarp[i],l,@"vsq",@"pswm",1,false,0,&e,-1,-1,F);}});
 part(^{NSError*x=nil;id<MTLLibrary>q=lib(2,"",&x);if(!q)return broken("dab shaders",x);dabLib=q;
  for(int i=0;i<2;i++){MADE(pCov[i],q,@"vcov",@"fcov",1,false,1,&e,-1,i);MADE(pCovB[i],q,@"vcov",@"fcovb",1,false,0,&e,-1,i);MADE(pCovMs[i],q,@"vcov",@"fcov",4,false,1,&e,-1,i);for(int j=0;j<2;j++)MADE(pMix[j][i],q,@"vmix",@"fmix",1,false,3,&e,-1,i,j?MTLPixelFormatRGBA16Float:PF);
   MADE(pLaid[i],q,@"vcov",@"flaid",1,false,0,&e,-1,1,i?MTLPixelFormatRGBA16Unorm:MTLPixelFormatR16Unorm);
   part(^{NSError*e=nil;MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];d.vertexFunction=[q newFunctionWithName:@"vcov"];bool on=true;MTLFunctionConstantValues*k=[MTLFunctionConstantValues new];[k setConstantValue:&on type:MTLDataTypeBool atIndex:1];d.fragmentFunction=[q newFunctionWithName:@"flaid4" constantValues:k error:&e];for(int j=0;j<3+i;j++)d.colorAttachments[j].pixelFormat=MTLPixelFormatRGBA16Unorm;pLaid4[i]=made_of(d,"paper");});}
  for(int w=0;w<3;w++)part(^{NSError*e=nil;bool on=w,lay=w>1;MTLFunctionConstantValues*kv=[MTLFunctionConstantValues new];[kv setConstantValue:&on type:MTLDataTypeBool atIndex:1];[kv setConstantValue:&lay type:MTLDataTypeBool atIndex:2];MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];d.vertexFunction=[q newFunctionWithName:@"vdab" constantValues:kv error:&e];d.fragmentFunction=[q newFunctionWithName:@"fdab" constantValues:kv error:&e];dabTargets(d);id<MTLRenderPipelineState>p=made_of(d,"dabs");if(lay)pDabL=p;else pDab[w]=p;});
  // The targets of dabs, with and without blending, and of paint without its colour.
  for(int w=0;w<4;w++)part(^{MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];dabTargets(d);if(w>1)leanTargets(d);for(int i=0;i<2;i++)d.colorAttachments[i].blendingEnabled=w==0||w==3;d.vertexFunction=[q newFunctionWithName:@"vcov"];d.fragmentFunction=[q newFunctionWithName:w==0?@"fjoin":w==3?@"flean":@"fhalf"];id<MTLRenderPipelineState>p=made_of(d,"join");if(w==0)pJoin=p;else if(w==1)pHalf=p;else if(w==2)pHalfL=p;else pLean=p;});});
 part(^{NSError*x=nil;id<MTLLibrary>q=lib(3,"",&x);if(!q)return broken("mixing shaders",x);
  for(int i=0;i<4;i++)part(^{NSError*e=nil;bool on=i==1;MTLFunctionConstantValues*kv=[MTLFunctionConstantValues new];[kv setConstantValue:&on type:MTLDataTypeBool atIndex:1];id<MTLFunction>f=i<2?[q newFunctionWithName:@"kmix" constantValues:kv error:&e]:i==2?[q newFunctionWithName:@"kbegin" constantValues:kv error:&e]:[q newFunctionWithName:@"kgrow"];id<MTLComputePipelineState>p=f?[D newComputePipelineStateWithFunction:f error:&e]:nil;if(!p)broken("mixing",e);if(i<2)pStepV[i]=p;else if(i==2)pBegin=p;else pGrow=p;});});});}
#undef MADE
static bool gpu(){shaders();if(!D)return false;if(!TARGET_OS_IPHONE&&learns())speed=1e6f;CQ=[D newCommandQueue];const double since=CACurrentMediaTime();dispatch_group_wait(partsG,DISPATCH_TIME_FOREVER);if(partsBad)return false;startMs=(CACurrentMediaTime()-since)*1000;
 dRib=sten(0x7f,0x7f,MTLCompareFunctionNotEqual,MTLStencilOperationReplace);dFan=sten(0x80,0x80,MTLCompareFunctionAlways,MTLStencilOperationInvert);dCov=sten(0x80,0x80,MTLCompareFunctionNotEqual,MTLStencilOperationZero);dOff=sten(0,0,MTLCompareFunctionAlways,MTLStencilOperationKeep);dClr=sten(0xff,0xff,MTLCompareFunctionAlways,MTLStencilOperationReplace);dIns=sten(0xff,0xff,MTLCompareFunctionNotEqual,MTLStencilOperationZero);
 {MTLDepthStencilDescriptor*d=[MTLDepthStencilDescriptor new];MTLStencilDescriptor*f=[MTLStencilDescriptor new],*b=[MTLStencilDescriptor new];f.stencilCompareFunction=b.stencilCompareFunction=MTLCompareFunctionAlways;f.depthStencilPassOperation=MTLStencilOperationIncrementWrap;b.depthStencilPassOperation=MTLStencilOperationDecrementWrap;d.frontFaceStencil=f;d.backFaceStencil=b;dWnd=[D newDepthStencilStateWithDescriptor:d];f.depthStencilPassOperation=MTLStencilOperationIncrementClamp;d.frontFaceStencil=d.backFaceStencil=f;dUni=[D newDepthStencilStateWithDescriptor:d];}
 weave();
 fonts();return true;}
struct Con{float k[28];};
static Con con(const Set&s,const DsFrame&f,bool ident){Con c={{f.m[0],f.m[1],f.m[2],s.old?1.f:s.traced?-1.f:0.f,f.m[3],f.m[4],f.m[5],0,(float)s.w,(float)s.h,1.f/s.w,1.f/s.h}};if(ident){float i[8]={1,0,0,0,0,1,0,0};memcpy(c.k,i,32);}memcpy(c.k+12,f.art,16);memcpy(c.k+16,f.bg,16);memcpy(c.k+20,f.desk,16);memcpy(c.k+24,&f.paper,16);return c;}
static id<MTLBuffer>grow(id<MTLBuffer>__strong&b,const void*p,size_t n,size_t least){if(!b||b.length<n)b=[D newBufferWithLength:std::max(n*2,least)options:MTLResourceStorageModeShared];if(n)memcpy(b.contents,p,n);return b;}
/// Painting on nothing, or from nothing, may never reach the chip: a small picture nobody sees takes its place, and the log says so.
static void trouble(const char*what);static id<MTLTexture>nowhere(){static id<MTLTexture>t;if(!t){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:PF width:8192 height:8192 mipmapped:NO];d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;d.storageMode=MTLStorageModePrivate;d.width=d.height=2048;t=[D newTextureWithDescriptor:d];}trouble("a picture was missing: nothing is painted there");return t;}
static MTLRenderPassDescriptor*pass(id<MTLTexture>t){if(!t)t=nowhere();auto r=[MTLRenderPassDescriptor renderPassDescriptor];r.colorAttachments[0].texture=t;r.colorAttachments[0].loadAction=MTLLoadActionDontCare;spoil(r.colorAttachments[0]);r.colorAttachments[0].storeAction=MTLStoreActionStore;return r;}
static MTLRenderPassDescriptor*passMs(const Set&s,id<MTLTexture>to,bool clear){auto r=[MTLRenderPassDescriptor renderPassDescriptor];auto c=r.colorAttachments[0];c.texture=s.ms;c.loadAction=clear?MTLLoadActionClear:MTLLoadActionDontCare;c.clearColor=MTLClearColorMake(0,0,0,0);spoil(c);c.storeAction=MTLStoreActionMultisampleResolve;c.resolveTexture=to;r.stencilAttachment.texture=s.st;r.stencilAttachment.loadAction=MTLLoadActionClear;r.stencilAttachment.clearStencil=0;r.stencilAttachment.storeAction=MTLStoreActionDontCare;return r;}
static void wipe(id<MTLRenderCommandEncoder>e){[e setRenderPipelineState:pClear];[e setDepthStencilState:dClr];[e setStencilReferenceValue:0];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];}
static void quad(id<MTLRenderCommandEncoder>e,id<MTLRenderPipelineState>p){[e setRenderPipelineState:p];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];}

// ---- textured strokes
// Each stroke is painted into its own small buffer (colour with build-up, and the strongest single dab), then laid on its layer once.
static uint64_t lostN; // how often the graphics card started again
static const size_t POOL_MAX=64u<<20,ACC_LEAST=128u<<20;static uint64_t stamp;

static Box join(Box a,Box b){if(a.empty())return b;if(b.empty())return a;return{std::min(a.x0,b.x0),std::min(a.y0,b.y0),std::max(a.x1,b.x1),std::max(a.y1,b.y1)};}
static Box meet(Box a,Box b){return{std::max(a.x0,b.x0),std::max(a.y0,b.y0),std::min(a.x1,b.x1),std::min(a.y1,b.y1)};}
static Box grown(Box b,int k){return{b.x0-k,b.y0-k,b.x1+k,b.y1+k};}
static Box rectBox(MTLScissorRect r){return{(int)r.x,(int)r.y,(int)(r.x+r.width),(int)(r.y+r.height)};}
static MTLScissorRect rect(Box b){return{(NSUInteger)b.x0,(NSUInteger)b.y0,(NSUInteger)(b.x1-b.x0),(NSUInteger)(b.y1-b.y0)};}
struct Buf{int w,h;bool mip;id<MTLTexture>c,m;uint64_t last;bool lean=false;id<MTLTexture>cr,mr;/* lean: see lean.h; cr, mr: how the shaders read it */size_t bytes()const{return(size_t)w*h*(lean?4:mip?15:12);}id<MTLTexture>ink()const{return lean?cr:c;}id<MTLTexture>top()const{return lean?mr:m;}};typedef std::shared_ptr<Buf>Paint;static std::vector<Paint>pool;
static int bucket(int n){int k=64;while(k<n)k=k*2;return k>=256&&n<=k*3/4?k*3/4:k;}
/// Pictures made since the last time the GPU caught up. One frame that paints a whole drawing would otherwise hold on to every size of buffer it ever used.
static size_t made_;static const size_t MADE_MAX=64u<<20;
static void hand(){if(CB)breathe();}
static void unload(){if(made_<MADE_MAX)return;made_=0;size_t sum=0;for(auto&p:pool)sum+=p->bytes();std::sort(pool.begin(),pool.end(),[](const Paint&a,const Paint&b){return a->last>b->last;});for(size_t i=pool.size();i-->0&&sum>MADE_MAX/2;)if(pool[i].use_count()==1){sum-=pool[i]->bytes();pool.erase(pool.begin()+i);}
 id<MTLCommandBuffer>c=CB;hand();[c waitUntilCompleted];}
/// A buffer nobody holds; the GPU runs work in order, so it can be handed on as soon as its last use is encoded.
static Paint take(int w,int h,bool mip){w=bucket(w);h=bucket(h);for(auto&p:pool)if(p.use_count()==1&&p->w==w&&p->h==h&&p->mip==mip&&!p->lean){p->last=stamp;return p;}
 auto p=std::make_shared<Buf>();p->w=w;p->h=h;p->mip=mip;p->last=stamp;p->c=tex(w,h,MTLPixelFormatRGBA16Float,1,mip);p->m=tex(w,h,MTLPixelFormatRGBA8Unorm,1,false);if(!p->c||!p->m)return nullptr;made_+=p->bytes();pool.push_back(p);return p;}
static void sweep(){size_t sum=0;for(auto&p:pool)sum+=p->bytes();for(size_t i=0;i<pool.size();)if(pool[i].use_count()==1&&(stamp-pool[i]->last>240||(sum>POOL_MAX&&stamp-pool[i]->last>3))){sum-=pool[i]->bytes();pool.erase(pool.begin()+i);}else i++;}
/// Where a buffer sits on screen, and how much of it is used.
static Box only={0,0,1<<20,1<<20}; // where run() may draw
static bool sameSpot; // the buffers of strokes stay as large as without `only`, and just that part of them is painted: every dot then rounds the way it does in one go
struct Part{Paint p;Box at={0,0,0,0};};
struct Stroke{Part a,b,c,d;uint32_t row;bool dual,mip,own=false;Box box;std::vector<Box>cells;int ox=0,oy=0;};
static bool worldBox(const float*m,float x0,float y0,float x1,float y1,int pad,const Set&s,Box&r){float a=1e30f,b=1e30f,c=-1e30f,d=-1e30f;for(int i=0;i<4;i++){float x=i&1?x1:x0,y=i&2?y1:y0,u=m[0]*x+m[1]*y+m[2],v=m[3]*x+m[4]*y+m[5];a=std::min(a,u);b=std::min(b,v);c=std::max(c,u);d=std::max(d,v);}
 r={(int)std::floor(std::max(a-2,(float)-pad)),(int)std::floor(std::max(b-2,(float)-pad)),(int)std::ceil(std::min(c+2,(float)s.w+pad)),(int)std::ceil(std::min(d+2,(float)s.h+pad))};Box o=meet({0,0,s.w,s.h},only);if(meet(r,o).empty())return false;r=meet(r,grown(o,pad));return true;}
static float zoom(const float*m){return sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));}
static const DsShape*rows(){return(const DsShape*)sb[ring].contents;}
static id<MTLTexture>blank(){static id<MTLTexture>t;if(!t){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG8Unorm width:1 height:1 mipmapped:NO];d.storageMode=MTLStorageModeShared;t=[D newTextureWithDescriptor:d];uint8_t z[2]={0,0};[t replaceRegion:MTLRegionMake2D(0,0,1,1)mipmapLevel:0 withBytes:z bytesPerRow:2];}return t;}
static id<MTLTexture>tipAt(float i){return i>=0&&i<tipV.size()&&tipV[(size_t)i]?tipV[(size_t)i]:blank();}
/// What part of its square a tip fills, as the shader cuts it: see TIGHT.
static float tipFill(uint32_t row){const DsShape&q=rows()[(row&0x3fffffff)+1];if(q.c1[3]>-.5f||q.scale>9e4f||q.scale<=0)return 1;id<MTLTexture>t=tipAt(q.c0[0]);float w=t.width/q.scale,h=t.height/q.scale,b=std::max(w,h)-4;return b<1?1:std::clamp((w*.5f-2)/(.512f*b),.02f,1.f)*std::clamp((h*.5f-2)/(.512f*b),.02f,1.f);}
static id<MTLTexture>grAt(float i){return i>=0&&i<grV.size()&&grV[(size_t)i]?grV[(size_t)i]:blank();}
/// Wet edges and relief look at neighbouring pixels, so buffers reach a little past the stroke and the screen.
static int padOf(uint32_t row,float z){const DsShape&q=rows()[(row&0x3fffffff)+2];float r=std::max(q.c1[3]*z,1.f);return(int)std::min(200.f,row>>31?r*3+4:q.c0[3]>0?r*.2f+4:2);}
static Box dabBox(const DsVtx*v,size_t n,const Con&c,float z,int pad);static uint64_t hash(const void*p,size_t n,uint64_t h=1469598103934665603ull);static MTLScissorRect rect(Box r);
/// The paper under a stroke, for every pixel of its buffer: dabs lie on each other a hundred deep, and to look it up for each of them was most of
/// their work. `sum` is what the dabs come to in pixels, `r` where in the buffer they land. nil when it wouldn't pay, or can't be told ahead.
static const bool noPaper=getenv("DS_NOPAPER");
static std::vector<std::pair<uint32_t,uint32_t>>spans; // of the dabs at hand only these, when there are any
struct Strip{Box b;std::vector<std::pair<uint32_t,uint32_t>>of;};static std::vector<Strip>strips; // or these, each only in its own part of the buffer
/// How the paper is best handed to the dabs: 0 not at all, 1 its lightness, 2, 3 and 4 the 4, 9 or 16 bits of it a pixel meets.
static float dabBig;static id<MTLTexture>papT[4];
/// Whether each of the dabs at hand shows its tip smaller than it is: g>=1 in sampled().
static bool farDabs(const DsShape&dr,const Con&k){id<MTLTexture>t=tipAt(dr.c0[0]);float z=sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4]));if((&dr)[1].c1[1]>0&&k.k[3]<.5f)z=std::min(z,1.f); /* a pencil keeps the tip of 100% */return .512f*((float)std::max(t.width,t.height)/dr.scale-4)>1.001f*std::max(dabBig*z,.8f);}
static bool dense; // the stroke at hand lies thick enough all in all: a piece of it is painted the way the whole of it would be
static int paperKind(const Part&t,const Con&k,uint32_t row,double sum,Box r){const DsShape&dr=rows()[row+1];if(noPaper||lean||dr.c1[3]>-.5f||dr.c0[1]<0)return 0;float z=sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4])),m=grAt(dr.c0[1]).width*fabsf(dr.c0[2])/z;r=meet(r,{0,0,t.p->w,t.p->h});double all=(double)(r.x1-r.x0)*(r.y1-r.y0);if(!strips.empty()){Box u={r.x0+t.at.x0,r.y0+t.at.y0,r.x1+t.at.x0,r.y1+t.at.y0};all=0;for(auto&q:strips){Box b=meet(q.b,u);if(!b.empty())all+=(double)(b.x1-b.x0)*(b.y1-b.y0);}}if(all<=0||(!dense&&sum<all*2.5))return 0;return m<1.15f?1:m<2.2f?2:!fastKind(dr)||(size_t)t.p->w*t.p->h>3000000?0:m<3.4f?3:4; /* at most 96 MB of it */}
static bool paper(const Part&t,const Con&k,uint32_t row,int kind,Box r){static id<MTLTexture>one,four,more[4];static uint64_t was;const DsShape*q=rows()+row;const DsShape&dr=q[1];id<MTLTexture>g=grAt(dr.c0[1]);r=meet(r,{0,0,t.p->w,t.p->h});bool more_=kind==3||kind==4;int n=more_?kind:1,w=t.p->w,h=t.p->h;
 for(int i=0;i<n;i++){id<MTLTexture>__strong&p=more_?more[i]:kind==2?four:one;if(!p||(int)p.width<w||(int)p.height<h||p.width*p.height>(size_t)w*h*6){int a=std::max(w,p?(int)p.width:0),b=std::max(h,p?(int)p.height:0);if((size_t)a*b>(size_t)w*h*6){a=w;b=h;}p=tex(a,b,kind==1?MTLPixelFormatR16Unorm:MTLPixelFormatRGBA16Unorm,1,false);was=0;}if(!p)return false;papT[i]=p;}
 uint64_t key=hash(&r,16,hash(k.k,64,hash(q,sizeof(DsShape)*6,seq*8+kind)))|1;if(key==was)return true;was=key;
 auto d=[MTLRenderPassDescriptor renderPassDescriptor];for(int i=0;i<n;i++){d.colorAttachments[i].texture=papT[i];d.colorAttachments[i].loadAction=MTLLoadActionDontCare;spoil(d.colorAttachments[i]);d.colorAttachments[i].storeAction=MTLStoreActionStore;}d.renderTargetWidth=w;d.renderTargetHeight=h;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:d];
 [e setRenderPipelineState:more_?pLaid4[kind-3]:pLaid[kind-1]];[e setViewport:MTLViewport{0,0,(double)w,(double)h,0,1}];[e setScissorRect:rect(r)];float f[4]={(float)r.x0,(float)r.y0,(float)r.x1,(float)r.y1};[e setVertexBytes:f length:16 atIndex:0];[e setVertexBytes:&k length:sizeof k atIndex:1];[e setFragmentBytes:&k length:sizeof k atIndex:1];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentBytes:&row length:4 atIndex:3];[e setFragmentTexture:g atIndex:6];[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];[e endEncoding];return true;}
static double dabPx;static Box dabAt; // of the dabs that are painted next: how many pixels in all, and where
/// Paints `n` dabs from `v` (bytes into the buffer) into `t`. `keep` adds to what is there.
#include "four.h"
static void dabStateOf(id<MTLRenderCommandEncoder>e,id<MTLRenderPipelineState>p,const Con&k,id<MTLBuffer>vb,size_t at,const DsShape*q,int lay){const DsShape&dr=q[1];float z=sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4])),f[2]={std::clamp(z*(1+q[dr.seed<-5?3:5].c1[1])-1,0.f,1.f),z};id<MTLTexture>tip=tipAt(dr.c0[0]);
 [e setRenderPipelineState:p];for(int i=0;i<(lay==3||lay==4?lay:lay?1:0);i++)[e setFragmentTexture:papT[i]atIndex:7+i];[e setViewport:MTLViewport{0,0,(double)k.k[8],(double)k.k[9],0,1}];[e setVertexBuffer:vb offset:at*sizeof(DsVtx)atIndex:0];[e setVertexBytes:&k length:sizeof k atIndex:1];[e setVertexBytes:q length:sizeof(DsShape)*6 atIndex:2];[e setFragmentBytes:&k length:sizeof k atIndex:1];[e setFragmentBytes:q length:sizeof(DsShape)*6 atIndex:2];[e setFragmentBytes:f length:8 atIndex:3];[e setFragmentTexture:tip atIndex:5];[e setVertexTexture:tip atIndex:5];[e setFragmentTexture:grAt(dr.c0[1])atIndex:6];}
static double ranFour,ranOne; // dabs drawn so far, for tests: DS_COUNT=1 tells them at the end
static const bool counts=getenv("DS_COUNT")&&!atexit([]{printf("COUNT %.0f dabs four at a time, %.0f one by one\n",ranFour,ranOne);});
static const DsVtx*fourFrom;static size_t fourMany; // where they are for the processor
static size_t fourStart; // which dab of its stroke the first one at hand is: fours are counted from the first of the stroke, so a dab has the same neighbours whatever part is painted
static bool dabFour; // the dabs at hand lie so close together that four of them are drawn as one: see vfour in dab.h
/// Do they? A square around four neighbours may be at most half as large again as one of them, and they all have the colour in the first row of their brush.
static bool forBase=false; /* what smudges stand on: one by one, so it never depends on whether the shaders for four are there yet */
static bool closeFour(const DsVtx*v,size_t n,uint32_t row,float z){if(forBase)return false;static const bool no=getenv("DS_NOFOUR");auto why=[&](int r,double x){static int c[8];if(counts&&c[r]++<3)printf("WHY %d %.3f n %zu\n",r,x,n);return false;};if(no||n<8)return why(0,n);const DsShape*q=rows()+(row&0x3fffffff);const DsShape&d=q[1];if(!fastKind(d)||d.soft!=0||d.rough!=0||d.follow!=0)return why(1,fastKind(d)?d.soft+d.rough+d.follow+(d.scale>9e4f?1000:0):-1);
 for(size_t i=0;i<n;i++)if(v[i].t!=floorf(v[i].t))return why(2,v[i].t);
 id<MTLTexture>t=tipAt(d.c0[0]);float w=t.width/d.scale,h=t.height/d.scale,b=std::max(w,h)-4;const bool round=d.scale>9e4f;if(!round&&b<1)return false;const float tx=round?1:std::min((w*.5f-2)/(.512f*b),1.f),ty=round?1:std::min((h*.5f-2)/(.512f*b),1.f);if(!round&&d.c0[1]<0){float r=.8f/z;for(size_t i=0;i<n;i++)r=std::max(r,fabsf(v[i].w));if(.512f*b>1.001f*r*z)return why(5,r*z);} // a tip without grain that takes one look a dab is faster one by one
 double one=0,all=0;size_t odd=0;size_t g=n/4,step=std::max<size_t>(1,g/48);
 for(size_t a=0;a<g;a+=step){const DsVtx*u=v+a*4;float X[2]={cosf(u->u),sinf(u->u)},lo[2]={0,0},hi[2]={0,0};for(int j=1;j<4;j++)if(fabsf(fabsf(u[j].w)-fabsf(u->w))>.15f*fabsf(u->w)||fabsf(fabsf(u[j].v)-fabsf(u->v))>.02f)odd++;for(int j=0;j<4;j++){float R=std::max(fabsf(u[j].w),.8f/z),A=R*tx+1/z,B=R*std::max(fabsf(u[j].v),.02f)*ty+1/z,c=fabsf(cosf(u[j].u-u->u)),s=fabsf(sinf(u[j].u-u->u)),x=u[j].x-u->x,y=u[j].y-u->y,C[2]={x*X[0]+y*X[1],y*X[0]-x*X[1]},E[2]={A*c+B*s,A*s+B*c};one+=A*B;for(int k=0;k<2;k++){lo[k]=j?std::min(lo[k],C[k]-E[k]):-E[k];hi[k]=j?std::max(hi[k],C[k]+E[k]):E[k];}}all+=(hi[0]-lo[0])*(hi[1]-lo[1]);}
 why(3,all/one);if(odd*50>g/step*3+49)return why(4,odd);fourFrom=v;fourMany=n;return all<one*1.5;}
/// One run of dabs, `from` the first in the buffer that is set.
static void run(id<MTLRenderCommandEncoder>e,size_t from,size_t n,bool four){if(counts)(four?ranFour:ranOne)+=n;if(!four){[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:n baseInstance:from];return;}uint32_t off=(fourFirst+from)&3,r[4]={(uint32_t)from,(uint32_t)n,off,(uint32_t)std::max(fourThere,from+n)};[e setVertexBytes:r length:16 atIndex:3];[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:(off+n+3)/4];}
static void dabs(id<MTLRenderCommandEncoder>e,id<MTLRenderPipelineState>p,const Con&k,id<MTLBuffer>vb,size_t at,size_t n,uint32_t row,int lay,const Part&t,NSUInteger W,NSUInteger H,bool four){const size_t back=four&&fourThere?std::min<size_t>(fourFirst&3,at):0; /* its fours may begin a little before: stored strokes lie there whole */fourFirst-=back;fourThere+=fourThere?back:0;dabStateOf(e,p,k,vb,at-back,rows()+row,lay);[e setScissorRect:MTLScissorRect{0,0,W,H}];
 if(!strips.empty()){for(auto&q:strips){if(q.of.empty())continue;Box b=meet(q.b,{t.at.x0,t.at.y0,t.at.x0+(int)W,t.at.y0+(int)H});if(b.empty())continue;[e setScissorRect:MTLScissorRect{(NSUInteger)(b.x0-t.at.x0),(NSUInteger)(b.y0-t.at.y0),(NSUInteger)(b.x1-b.x0),(NSUInteger)(b.y1-b.y0)}];for(auto&g:q.of)run(e,g.first-at+back,g.second,four);}}
 else if(spans.empty())run(e,back,n,four);
 else for(auto&q:spans)run(e,q.first-at+back,q.second,four);fourFirst+=back;fourThere-=fourThere?back:0;}
#include "under.h"
static void paint(const Part&t,id<MTLBuffer>vb,size_t at,size_t n,const Con&c,bool keep,uint32_t row){const DsShape&dr=rows()[row+1];auto r=[MTLRenderPassDescriptor renderPassDescriptor];r.colorAttachments[0].texture=t.p->c;r.colorAttachments[1].texture=t.p->m;for(int i=0;i<2;i++){r.colorAttachments[i].loadAction=keep?MTLLoadActionLoad:MTLLoadActionClear;r.colorAttachments[i].clearColor=MTLClearColorMake(0,0,0,0);r.colorAttachments[i].storeAction=MTLStoreActionStore;}
 int w=t.at.x1-t.at.x0,h=t.at.y1-t.at.y0;r.renderTargetWidth=std::min(w,t.p->w);r.renderTargetHeight=std::min(h,t.p->h);
 Con k=c;k.k[2]-=t.at.x0;k.k[6]-=t.at.y0;k.k[8]=t.p->w;k.k[9]=t.p->h;k.k[10]=1.f/t.p->w;k.k[11]=1.f/t.p->h;Box pr={dabAt.x0-t.at.x0,dabAt.y0-t.at.y0,dabAt.x1-t.at.x0,dabAt.y1-t.at.y0};int lay=n?paperKind(t,k,row,dabPx,pr):0;id<MTLRenderPipelineState>f=n?fast(dr,lay,farDabs(dr,k),sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4]))):nil;if(!f&&lay>2)lay=0;if(lay&&!paper(t,k,row,lay,pr)){lay=0;f=nil;}
 bool four=false;if(f&&dabFour&&fourOn())if(id<MTLRenderPipelineState>q=fastFour(dr,lay,farDabs(dr,k))){if(fourFrom)fourSeen(rows()+row,fourFrom,fourMany,sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4])),lay,f,q);f=q;four=true;} // not made (yet, or not possible on this chip): one by one
 id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:r];for(const Under&u:under)joinIn(e,*u.p,t,u.b,c);under.clear();if(n){dabs(e,f?f:lay?pDabL:pDab[dr.c1[3]<-.5f],k,vb,at,n,row,lay,t,r.renderTargetWidth,r.renderTargetHeight,four);}
 [e endEncoding];}
/// The same, in pieces when it is a lot: a stroke of thousands of giant dabs is more than the chip may do at one go. The pieces add up to exactly the same paint.
static void paint(const Part&t,id<MTLBuffer>vb,const DsVtx*v,size_t at,size_t n,const Con&c,bool keep,uint32_t row){const float*m=c.k;float z2=fabsf(m[0]*m[5]-m[1]*m[4])*4,all=(float)(t.at.x1-t.at.x0)*(t.at.y1-t.at.y0);size_t from=0;float sum=0;
 {float q=sqrtf(z2)*.5f;double s=0;dabBig=0;for(size_t i=0;i<n;i++)dabBig=std::max(dabBig,fabsf(v[i].w)*std::max(1.f,sqrtf(fabsf(v[i].v))));for(size_t i=0;i<n;i++)s+=std::min(v[i].w*v[i].w*z2*std::min(fabsf(v[i].v),1.f),all);dabPx=s;dabAt=dabBox(v,n,c,q,0);dabFour=closeFour(v,n,row,q);}
 float air=tipFill(row);for(size_t i=0;i<n;i++){float a=std::min(v[i].w*v[i].w*z2*air*std::min(fabsf(v[i].v),1.f),all)+20;if(sum+work+a>slice()&&i>from){fourFirst=fourStart+from;fourThere=0;paint(t,vb,at+from,i-from,c,keep,row);keep=true;from=i;work+=sum;sum=0;breathe();}sum+=a;}
 work+=sum;fourFirst=fourStart+from;fourThere=0;paint(t,vb,at+from,n-from,c,keep,row);dabFour=false;fourFrom=nullptr;}
/// Kept dabs, from `from` on, for about `left` pixels, which are taken off it; tells how far it came. Dabs out of sight are passed over and cost
/// nothing: close up most of a stroke is.
#include "area.h"
static bool denseIn(const DsDraw&x){return cutToo&&only.x1<(1<<19)&&x.cost*256.f*tipFill(x.row)>2.5f*std::max(1.f,(x.x1-x.x0)*(x.y1-x.y0));}
static size_t lay(const Part&t,size_t at,size_t from,size_t n,const Con&c,uint32_t row,float&left){const float*m=c.k;float z=sqrtf(fabsf(m[0]*m[5]-m[1]*m[4])),air=tipFill(row);size_t i=from;const DsVtx*dv=n?pointsAt(at,n):nullptr;bool keep=from>0;const bool cut=cutToo&&only.x1<(1<<19),g=here||cut;const int H=here?here->h:1<<24;std::vector<Strip>rows;static std::vector<int>first;if(here)rows=stripsOf(*here,areaPad,first);else if(cut){rows.push_back({{-(1<<20),-(1<<20),1<<20,1<<20},{}});first={0,1};}if(cut)for(auto&q:rows){q.b=meet(q.b,grown(only,areaPad));if(q.b.empty())q.b={0,0,0,0};}
 const bool fours=n&&fourOn()&&closeFour(dv,n,row,z); /* asked for the whole stroke, or a part of it would look different from the same part in the whole */const float less=fours?.7f:1; /* they take about that much of the time, see fourPace() */
 do{double sum=0;dabBig=0;Box in={0,0,0,0};spans.clear();size_t a=i;for(;i<n&&(left>0||i==from);i++){struct{float x,y,r,round;}q={dv[i].x,dv[i].y,fabsf(dv[i].w),fabsf(dv[i].v)};float u=m[0]*q.x+m[1]*q.y+m[2],w=m[4]*q.x+m[5]*q.y+m[6],r=std::max(q.r*z,1.f),long_=std::max(1.f,q.round),R=r*std::max(1.f,sqrtf(1+q.round*q.round))+2*long_+3; /* a dab can be stretched past its own size */float x0=std::max(u-R,(float)t.at.x0),y0=std::max(w-R,(float)t.at.y0),x1=std::min(u+R,(float)t.at.x1),y1=std::min(w+R,(float)t.at.y1);if(x1<=x0||y1<=y0)continue;double part=1;int r0=0,r1=-1;if(g){double all=(double)(x1-x0)*(y1-y0),in_=0;int most=(int)first.size()-2;r0=first[std::clamp((int)floorf(y0/H),0,most)];r1=first[std::clamp((int)floorf(y1/H),0,most)+1]-1;for(int k=r0;k<=r1;k++){const Box&b=rows[k].b;in_+=std::max(0.f,std::min(x1,(float)b.x1)-std::max(x0,(float)b.x0))*(double)std::max(0.f,std::min(y1,(float)b.y1)-std::max(y0,(float)b.y0));}if(in_<=0)continue;part=in_/all;}
   float px=4*r*r*air*std::min(q.round,1.f)*(x1-x0)*(y1-y0)/(4*R*R)*part*less+20;if(work+sum+px>slice()&&sum>0)break;sum+=px;left-=px;dabBig=std::max(dabBig,q.r*std::max(1.f,sqrtf(q.round)));in=join(in,{(int)x0,(int)y0,(int)ceilf(x1),(int)ceilf(y1)});if(!spans.empty()&&spans.back().first+spans.back().second==at+i)spans.back().second++;else spans.push_back({(uint32_t)(at+i),1});
   for(int k=r0;k<=r1;k++){const Box&b=rows[k].b;if(b.empty()||x1<=b.x0||x0>=b.x1||y1<=b.y0||y0>=b.y1)continue;auto&o=rows[k].of;if(!o.empty()&&o.back().first+o.back().second==at+i)o.back().second++;else o.push_back({(uint32_t)(at+i),1});}}
  if(!spans.empty()||!keep){dabPx=sum/less;dabAt=in;work+=sum;if(g&&!spans.empty())strips.swap(rows);dabFour=!spans.empty()&&fours;fourFirst=a;fourThere=n-a;paint(t,vbS,at+a,spans.empty()?0:i-a,c,keep,row);dabFour=false;fourThere=0;if(g&&!spans.empty()){strips.swap(rows);for(auto&q:rows)q.of.clear();}keep=true;}spans.clear();if(i<n&&left>0)breathe();}while(i<n&&left>0);return i;}
static void mips(id<MTLTexture>t){id<MTLBlitCommandEncoder>b=[cmd() blitCommandEncoder];[b generateMipmapsForTexture:t];[b endEncoding];}
/// Lays a painted stroke down, only where `r` says there is any.
static void cover(id<MTLRenderCommandEncoder>e,__strong id<MTLRenderPipelineState>*ps,const Stroke&s,const Con&c,const Box*r,size_t n){struct{float k[4],r[4][4];}k={};k.k[0]=(float)s.row;k.k[1]=s.dual?1:0;const Part*q[4]={&s.a,&s.b,&s.c,&s.d};id<MTLTexture>any=s.a.p?s.a.p->ink():s.b.p->ink();if(s.a.p&&s.a.p->lean)k.k[2]=1;
 for(int i=0;i<4;i++){const Part&t=*q[i];if(t.p){float v[4]={(float)t.at.x0,(float)t.at.y0,(float)std::min(t.at.x1-t.at.x0,t.p->w),(float)std::min(t.at.y1-t.at.y0,t.p->h)};memcpy(k.r[i],v,16);}[e setFragmentTexture:t.p?t.p->ink():any atIndex:8+i*2];[e setFragmentTexture:t.p?t.p->top():any atIndex:9+i*2];}
 const DsShape*sr=rows()+s.row;float gs=sr[2].c0[2]>0?0:sr[1].seed;bool psb=sr[1].c1[3]<-.5f;[e setRenderPipelineState:ps[psb]];[e setVertexBytes:&c length:sizeof c atIndex:1];[e setFragmentBytes:&c length:sizeof c atIndex:1];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentBytes:&k length:sizeof k atIndex:3];[e setFragmentTexture:grAt(psb?(sr[2].c1[1]>0?sr[1].c0[1]:sr[4].c0[0]>=0?sr[1].seed:-1):gs)atIndex:6];
 float f[128][4];for(size_t i=0;i<n;i+=128){size_t m=std::min<size_t>(128,n-i);for(size_t j=0;j<m;j++){const Box&b=r[i+j];f[j][0]=b.x0;f[j][1]=b.y0;f[j][2]=b.x1;f[j][3]=b.y1;}[e setVertexBytes:f length:m*16 atIndex:0];[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:m];}}
/// How far a dab reaches, in dots. For an export a thin one is as thick as on the page, and so is its rim: see vsdab().
static float reachOf(float w,float z,const Con&c){float r=fabsf(w)*z;return c.k[3]<-.5f&&z>1?std::max(r,.8f*z)+z:std::max(r,1.f);}
static Box dabBox(const DsVtx*v,size_t n,const Con&c,float z,int pad){float a=1e30f,b=1e30f,x=-1e30f,y=-1e30f;const float*m=c.k;for(size_t i=0;i<n;i++){float u=m[0]*v[i].x+m[1]*v[i].y+m[2],w=m[4]*v[i].x+m[5]*v[i].y+m[6],r=reachOf(v[i].w,z,c)*1.415f+2;a=std::min(a,u-r);b=std::min(b,w-r);x=std::max(x,u+r);y=std::max(y,w+r);}
 if(!n)return{0,0,0,0};float W=c.k[8]+pad,H=c.k[9]+pad;Box o={(int)floorf(std::max(a-pad,(float)-pad)),(int)floorf(std::max(b-pad,(float)-pad)),(int)ceilf(std::min(x+pad,W)),(int)ceilf(std::min(y+pad,H))};return o;}
// The stroke under the pen is rebuilt every frame, yet only its end changes. Dabs that have settled stay in a buffer, so a frame paints
// just the last few however long the stroke is and however many mirror images it has.
#include "runs.h"
struct Acc{bool lean=false,two=false;/* settled paint kept without its colour; more than one colour seen */std::vector<DsVtx>was;Cells g;Box dirt={0,0,0,0};bool anew=true;size_t m=0,guard=16,m1=0,m2=0;Part p,old,mid;Box at={0,0,0,0},had={0,0,0,0},has={0,0,0,0};float view[6];uint32_t row=~0u;uint64_t look=0;};static std::vector<Acc>accs;
static uint64_t hash(const void*p,size_t n,uint64_t h){const uint32_t*q=(const uint32_t*)p;for(size_t i=0;i<n/4;i++)h=(h^q[i])*1099511628211ull;return h;}
static bool same(const DsVtx&a,const DsVtx&b,float tol){if(!memcmp(&a,&b,sizeof a))return true;if(fabsf(a.x-b.x)>tol||fabsf(a.y-b.y)>tol||fabsf(a.w-b.w)>tol||fabsf(a.u-b.u)>.01f||fabsf(a.v-b.v)>.01f||fabsf(a.t-b.t)>tol*4||((a.s^b.s)&0xfffff))return false;int x=(int)a.a,y=(int)b.a;for(int i=0;i<3;i++){if(abs((x&255)-(y&255))>2)return false;x>>=8;y>>=8;}return true;}
#include "lean.h"
/// Copies what lies in `b` from one buffer to another.
static void copyPart(const Part&f,const Part&t,Box b){b=meet(b,meet({f.at.x0,f.at.y0,f.at.x0+f.p->w,f.at.y0+f.p->h},{t.at.x0,t.at.y0,t.at.x0+t.p->w,t.at.y0+t.p->h}));if(b.empty())return;id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];MTLSize z=MTLSizeMake(b.x1-b.x0,b.y1-b.y0,1);MTLOrigin o=MTLOriginMake(b.x0-f.at.x0,b.y0-f.at.y0,0),g=MTLOriginMake(b.x0-t.at.x0,b.y0-t.at.y0,0);for(int i=0;i<2;i++)[e copyFromTexture:i?f.p->m:f.p->c sourceSlice:0 sourceLevel:0 sourceOrigin:o sourceSize:z toTexture:i?t.p->m:t.p->c destinationSlice:0 destinationLevel:0 destinationOrigin:g];[e endEncoding];}
/// Lays what is in `b` of one buffer over another, as if its dabs were painted there.
static void joinPart(const Part&f,const Part&t,Box b,const Con&c){if(onBoth(f,t,b).empty())return;auto r=[MTLRenderPassDescriptor renderPassDescriptor];r.colorAttachments[0].texture=t.p->c;r.colorAttachments[1].texture=t.p->m;for(int i=0;i<2;i++){r.colorAttachments[i].loadAction=MTLLoadActionLoad;r.colorAttachments[i].storeAction=MTLStoreActionStore;}
 id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:r];joinIn(e,f,t,b,c);[e endEncoding];}
#include "crowd.h"
static void liveParts(size_t slot,const DsVtx*v,size_t at,size_t n,Run*run,uint32_t row,const Con&c,const float*view,int pad,bool mip,Part&done,Part&fresh){while(accs.size()<=slot)accs.emplace_back();Acc&a=accs[slot];float z=zoom(view);uint32_t base=row&0x3fffffff;uint64_t look=hash(&rows()[base],sizeof(DsShape)*6,tileGen);
 if(memcmp(a.view,view,24)||a.row!=row||a.look!=look){a.was.clear();a.g=Cells{};a.lean=a.two=false;a.anew=true;a.m=a.m1=a.m2=0;a.p=a.old=a.mid={};a.at=a.had=a.has={0,0,0,0};a.guard=16;memcpy(a.view,view,24);a.row=row;a.look=look;}
 size_t k=0,lim=std::min(n,a.was.size());float tol=.15f/z;if(run){k=std::min(lim,run->same);run->same=n;}while(k<lim&&same(a.was[k],v[k],tol))k++;
 {float big=0;for(size_t i=0;i<2;i++){const DsVtx*q=i?v:a.was.data();for(size_t j=k,e=i?n:a.was.size();j<e;j++)big=std::max(big,fabsf(q[j].v));}int more=(int)(pad*2+2);for(size_t i=0;i<2;i++){const DsVtx*q=i?v+k:a.was.data()+k;size_t e=(i?n:a.was.size())-k;if(e)a.dirt=join(a.dirt,dabBox(q,e,c,z*std::max(1.f,sqrtf(1+big*big)/1.415f),more));}}
 auto put=[&](const Part&t,size_t f,size_t e,bool keep){size_t o=at+f;id<MTLBuffer>b=vbL[ring];if(run)b=lend(v+f,e-f,o);fourStart=f;paint(t,b,v+f,o,e-f,c,keep,v[0].s&0xfffff/* above that is which dab of its place it is: taken along, the look was read from far outside the table, and the app ended */);fourStart=0;};
 if(k<a.m){a.guard=std::min<size_t>(std::max(a.guard,(a.m-k)*2+8),4096);a.m=a.m1=a.m2=0;a.p=a.old=a.mid={};a.at=a.had=a.has={0,0,0,0};}
 if(run&&manyLive&&!mip){bool one=oneColour(rows()+base,v+k,n-k);if(!a.m&&!a.p.p&&!a.two)a.lean=one;else if(!one&&a.lean){a.lean=false;a.m=a.m1=a.m2=0;a.p=a.old=a.mid={};a.at=a.had=a.has={0,0,0,0};a.two=true;}}
 a.was.resize(k);a.was.insert(a.was.end(),v+k,v+n);
 // Dabs that looked the same a frame ago are painted once, in a buffer the new end is laid over. When it holds enough it is set aside (old), and
 // once those dabs are far enough from the pen that one is laid over all that is settled (p). So every dab is painted once, and what a frame
 // costs is what is new in it. A turn of the pen that moves some of them after all only starts from there again.
 if(k<a.m1){a.m1=a.m2=a.m;a.old=a.mid={};a.had=a.has={0,0,0,0};}else if(k<a.m2){a.m2=a.m1;a.mid={};a.has={0,0,0,0};}
 size_t held=0;for(auto&q:accs)for(const Part*x:{&q.p,&q.old,&q.mid})if(x->p)held+=x->p->bytes();
 bool bare=false; /* a new buffer with nothing in it yet: the next pass empties it */ auto room=[&](Part&t,Box&in,Box add){bare=false;Box all=join(in,add);if(t.p&&add.x0>=t.at.x0&&add.y0>=t.at.y0&&add.x1<=t.at.x1&&add.y1<=t.at.y1){in=all;return true;}int w=all.x1-all.x0,h=all.y1-all.y0;bool slim=&t==&a.p&&a.lean;if(held+(size_t)w*h*(slim?4:15)>=accMost()){crowded=true;return false;}
  Part q;{int W=std::max(w,std::min(w+w/4+64,(int)c.k[8]+2*pad+2)),H=std::max(h,std::min(h+h/4+64,(int)c.k[9]+2*pad+2));q.p=slim?takeLean(W,H):take(W,H,mip);}if(!q.p)return false;int x=all.x0-(q.p->w-w)/2,y=all.y0-(q.p->h-h)/2;q.at={x,y,x+q.p->w,y+q.p->h};bare=!t.p||in.empty();if(!bare){paint(q,nil,0,0,c,false,base);copyPart(t,q,in);}t=q;in=all;return true;};
 if(k>=a.m2+1&&n>a.m2+4){Box add=dabBox(v+a.m2,k-a.m2,c,z,pad);if(add.empty()||room(a.mid,a.has,add)){if(!add.empty()){put(a.mid,a.m2,k,!bare);a.mid.p->last=stamp;}a.m2=k;}}
 // Of a run it is known which dabs stay for good; of others that is a guess, a little behind the pen, and a wrong one starts all over.
 size_t to=run?std::min(k,run->sure):k>a.guard?k-a.guard:0;
 if(a.m1>a.m&&to>=a.m1){bool ok=a.had.empty()||room(a.p,a.at,a.had);if(ok){if(!a.had.empty()){if(bare){under.push_back({&a.old,a.had});paint(a.p,nil,0,0,c,false,base);}else joinPart(a.old,a.p,a.had,c);a.p.p->last=stamp;if(mip)mips(a.p.p->c);}a.m=a.m1;a.old={};a.had={0,0,0,0};}}
 if(a.m1==a.m&&a.m2>=a.m1+(run?1:a.guard)+8*(slot&3)){a.old=a.mid;a.had=a.has;a.m1=a.m2;a.mid={};a.has={0,0,0,0};}
 done=a.p.p&&a.m?a.p:Part{};fresh={};bool one=a.old.p&&!a.had.empty(),two=a.mid.p&&!a.has.empty();size_t from=a.m2;if(from<n||one||two){Box b=from<n?dabBox(v+from,n-from,c,z,pad):Box{0,0,0,0};if(one)b=join(b,a.had);if(two)b=join(b,a.has);if(!b.empty()){fresh.p=take(b.x1-b.x0,b.y1-b.y0,mip);fresh.at=b;if(fresh.p){
   under.clear();if(one)under.push_back({&a.old,a.had});if(two)under.push_back({&a.mid,a.has});if(from<n)put(fresh,from,n,false);else paint(fresh,nil,0,0,c,false,base);if(mip)mips(fresh.p->c);}}}}
/// The parts of the screen a set of dabs touches, as strips of cells.
static void cellsOf(const DsVtx*v,size_t n,const Con&c,float z,Box in,std::vector<Box>&o){float big=0;for(size_t i=0;i<n;i++)big=std::max(big,fabsf(v[i].w));int k=std::max(32,(int)(big*z));int w=(in.x1-in.x0+k-1)/k,h=(in.y1-in.y0+k-1)/k;if(w<1||h<1)return;static std::vector<uint8_t>g;g.assign((size_t)w*h,0);const float*m=c.k;
 for(size_t i=0;i<n;i++){float u=m[0]*v[i].x+m[1]*v[i].y+m[2]-in.x0,t=m[4]*v[i].x+m[5]*v[i].y+m[6]-in.y0,r=reachOf(v[i].w,z,c)*1.415f+2;int x0=std::max(0,(int)floorf((u-r)/k)),x1=std::min(w-1,(int)floorf((u+r)/k)),y0=std::max(0,(int)floorf((t-r)/k)),y1=std::min(h-1,(int)floorf((t+r)/k));for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)g[(size_t)y*w+x]=1;}
 for(int y=0;y<h;y++)for(int x=0;x<w;){if(!g[(size_t)y*w+x]){x++;continue;}int s=x;while(x<w&&g[(size_t)y*w+x])x++;o.push_back(meet({in.x0+s*k,in.y0+y*k,in.x0+x*k,in.y0+(y+1)*k},in));}}
static size_t liveSlot;
/// A stroke that takes longer than one frame may: its buffers fill up over a few, and run() lays it down once they are done.
struct Half{uint64_t key=0;Stroke o;uint32_t at=0;bool dual=false,full=false;};static Half half[7];static const Set*pieces;static uint64_t twoLaid; /* the second tip that was laid ahead with its stroke, + 1 */ /* the pictures of the exports, see roomR */ static Half*halfOf(const Set&s);
static uint64_t gens(uint32_t row);
static uint64_t halfKey(const Set&s,const float*m,const DsDraw&x){uint32_t k[8]={x.kind,x.start,x.count,x.row,x.ver,(uint32_t)s.w,(uint32_t)s.h,0};if(x.more&2&&x.src!=1&&x.kind==4){const DsDraw&o=edgeOf(x);k[7]=o.start*31u+o.count*7u+o.ver+1;}return hash(m,24,gens(x.row)*31+hash(&only,sizeof only,hash(k,32)))|1;}
/// Paints a stroke's buffers. False when nothing of it shows.
static bool prepare(const Set&s,const Con&c,const float*m,const DsDraw&x,const DsDraw*y,Stroke&o){if(Half*h=halfOf(s))if(h->full&&!x.src&&h->key==halfKey(s,m,x)){if(h==&half[5]&&y)twoLaid=y->start+1ull;o=std::move(h->o);*h={};return true;}Box q;int pad=padOf(x.row,zoom(m));if(!worldBox(m,x.x0,x.y0,x.x1,x.y1,pad,s,q))return false;q=grown(q,pad);Box scr=meet({0,0,s.w,s.h},only);o.row=x.row&0x3fffffff;o.own=x.row>>30&1;o.dual=y!=nullptr;o.mip=x.row>>31;o.box=meet(q,scr);
 if(x.src){size_t me=liveSlot++;Run*u=runOf(x);liveParts(me,dabsOf(x),x.start,x.count,u,x.row,c,m,pad,o.mip,o.a,o.b);if(y)liveParts(liveSlot++,dabsOf(*y),y->start,y->count,runOf(*y),y->row&0x3fffffff,c,m,2,false,o.c,o.d);if(u)accs[me].g.strips(dabsOf(x),u->sure,x.count,c,zoom(m),s.w,s.h,o.box,o.cells);else cellsOf(dabsOf(x),x.count,c,zoom(m),o.box,o.cells);return(o.a.p||o.b.p)&&!o.cells.empty();}
 if(!o.mip&&!sameSpot&&only.x1-only.x0<(1<<19))q=meet(q,grown(o.box,std::max(pad,2)));const Area*g=o.mip?nullptr:areaOf(x,m,s);if(g){o.box=meet(o.box,grown(g->box,2));if(o.box.empty())return false;} /* the buffer stays where it was: moved, every dot in it rounds another way */  // relief looks a little way around it
 o.cells={o.box};o.a={take(q.x1-q.x0,q.y1-q.y0,o.mip),q};if(!o.a.p)return false;Keep in(g,std::max(pad,2)+2,!o.mip);dense=denseIn(x);{float all=1e30f;lay(o.a,x.start,0,x.count,c,x.row&0x3fffffff,all);}if(o.mip)mips(o.a.p->c);
 if(y){o.c={take(q.x1-q.x0,q.y1-q.y0,false),q};if(!o.c.p){o.dual=false;return true;}{float all=1e30f;lay(o.c,y->start,0,y->count,c,(x.row&0x3fffffff)+2,all);}}return true;}

/// Goes on with a stroke for about `left` pixels, taken off it. True once it is all there, or not of a kind that can be done in parts.
static bool fill(const Set&s,const Con&c,const float*m,const DsDraw&x,const DsDraw*y,float&left){Half*h=halfOf(s);if(!h||x.kind!=4||x.src||!x.count)return true;uint64_t key=halfKey(s,m,x);if(h->full&&h->key==key)return true;
 if(h->key!=key){*h={};h->key=key;Box q;int pad=padOf(x.row,zoom(m));if(!worldBox(m,x.x0,x.y0,x.x1,x.y1,pad,s,q)){*h={};return true;}q=grown(q,pad);Stroke&o=h->o;o.row=x.row&0x3fffffff;o.own=x.row>>30&1;o.dual=y!=nullptr;o.mip=x.row>>31;o.box=meet(q,meet({0,0,s.w,s.h},only));const Area*g=o.mip?nullptr:areaOf(x,m,s);if(g){o.box=meet(o.box,grown(g->box,2));if(o.box.empty()){*h={};return true;}}o.cells={o.box};
  o.a={take(q.x1-q.x0,q.y1-q.y0,o.mip),q};if(!o.a.p){*h={};return true;}if(y){o.c={take(q.x1-q.x0,q.y1-q.y0,false),q};if(!o.c.p){*h={};return true;}}}
 Stroke&o=h->o;Keep in(o.mip?nullptr:areaOf(x,m,s),std::max(padOf(x.row,zoom(m)),2)+2,!o.mip);dense=denseIn(x);for(;;){const DsDraw&z=h->dual?*y:x;const Part&t=h->dual?o.c:o.a;uint32_t row=o.row+(h->dual?2:0);if(work>slice())breathe();h->at=(uint32_t)lay(t,z.start,h->at,z.count,c,row,left);t.p->last=stamp;
  if(h->at<z.count)return false;h->at=0;if(!h->dual&&y){h->dual=true;if(left<=0)return false;continue;}if(o.mip)mips(o.a.p->c);h->full=true;return true;}}

// ---- mixing and smudging
// What a mixing brush carries along is worked out once per stroke on a grid fixed to the drawing, from everything drawn before it on its
// layer, and kept as a texture of small squares. The dabs then lay it down through their tip in any view.
static const size_t CELLS=3u<<20;
// What the mixing strokes of a drawing carry is kept as far as there is room. When not all of it fits, every repaint works most of them out
// again, which takes three to six times as long: so the limit goes with the memory the system still has for the app, and drops when it warns.
static std::atomic<bool>tight{false};
#if TARGET_OS_IPHONE
// An export goes over the same smudges again and again, and nothing else grows meanwhile: it may keep more of them.
static size_t carryMax(){size_t a=os_proc_available_memory();return tight||!a?144u<<20:exporting&&a>(350u<<20)?320u<<20:std::clamp<size_t>(a/4,144u<<20,320u<<20);}static const int BASES=2;
#else
static const int asPad=getenv("DS_PAD")?atoi(getenv("DS_PAD")):0; // DS_PAD=144 keeps within that many MB here, as on an iPad that is short of memory
static size_t leftMem();static size_t carryMax(){size_t a=asPad?0:leftMem();return a?exporting&&a>(350u<<20)?320u<<20:std::clamp<size_t>(a/4,144u<<20,320u<<20):(size_t)(asPad?asPad:512)<<20;}static const int BASES=asPad?2:4;
#endif
struct Carry{id<MTLTexture>t;int last=-1,N=0,cols=0;float f=1;uint64_t used=0;bool rough=false;/* see rough in dab.h */std::vector<DsVtx>way;/* its dabs, see rub.h */size_t bytes()const{return t?t.width*t.height*4:0;}};typedef std::shared_ptr<Carry>Carried;
static std::map<uint64_t,Carried>carries;
/// What smudges carry on with while something is rubbed out, see rub.h: only for the layer on the screen that is being brought up to date (lending), never for a picture that is kept.
static std::map<uint64_t,Carried>lent;static bool lending=false;
static Carried carriedBy(uint64_t key){auto h=carries.find(key);if(h!=carries.end())return h->second;if(lending){h=lent.find(key);if(h!=lent.end())return h->second;}return nullptr;}
static size_t layerAt; // first draw of the layer at hand
struct Sim{id<MTLBuffer>cv,un,seen,f[2];int flip=0;int x=0,y=0,w=0,h=0;size_t cells=0;};static Sim scratch;
struct Base{float sg;int x,y,w,h;id<MTLTexture>t;std::vector<uint64_t>ids;uint64_t used;bool busy=false,rough=false;std::shared_ptr<Set>set;};static std::vector<std::shared_ptr<Base>>bases;
struct Step{DsVtx v;int state,m;bool first;};
static std::vector<uint64_t>idv;static uint64_t idStamp=~0ull;static const DsDraw*idFor;
static uint64_t gens(uint32_t row){const DsShape*q=rows()+(row&0x3fffffff);auto g=[](std::vector<uint32_t>&v,float i){return i>=0&&i<v.size()?v[(size_t)i]:0u;};uint32_t k[6]={g(tipG,q[1].c0[0]),g(grG,q[1].c0[1]),g(tipG,q[3].c0[0]),g(grG,q[3].c0[1]),g(grG,q[1].seed),0};return hash(k,24);}
/// Tells one draw's looks from another's, whatever the view.
static const uint32_t GROUND=10; // begins a group of the next `count` draws that keeps its own ground
static uint64_t idOf(const DsDraw&x){uint32_t k[4]={x.kind,x.ver,x.count,x.ver?0:x.start};bool dab=x.kind==4||x.kind==5||x.kind==7;uint64_t h=hash(k,16);if(x.kind!=8&&x.kind!=GROUND)h=hash(&rows()[x.row&0x3fffffff],sizeof(DsShape)*6,h);return dab?h*31+gens(x.row):h;}
static std::vector<std::pair<size_t,uint64_t>>keyV; // see keyOf
static uint64_t idAt(const DsDraw*d,size_t q){if(idStamp!=stamp||idFor!=d){idStamp=stamp;idFor=d;idv.clear();keyV.clear();}if(idv.size()<=q)idv.resize(q+1,0);if(!idv[q])idv[q]=idOf(d[q])|1;return idv[q];}
static bool touches(const DsDraw&a,const DsDraw&b,float pad){return a.x0-pad<b.x1&&a.x1+pad>b.x0&&a.y0-pad<b.y1&&a.y1+pad>b.y0;}
/// What a smudge comes out as depends on: itself, all under it, and what the smudges under it carry in turn. That last part was left out until 31 Dec: with a line taken away, a smudge over
/// a smudge over that line kept its colour until the drawing was opened again. keyV: worked out once a frame for each, and for the ground it was asked on (layerAt).
static uint64_t keyOf(const DsDraw*d,size_t q){uint64_t h=idAt(d,q);if(keyV.size()<=q)keyV.resize(q+1,{0,0});if(keyV[q].second&&keyV[q].first==layerAt)return keyV[q].second;
 for(size_t j=layerAt;j<q;j++)if(d[j].count&&touches(d[j],d[q],4)){uint64_t k=d[j].kind==7&&!d[j].src?keyOf(d,j):idAt(d,j);h=(h^k)*1099511628211ull;}
 h|=1;keyV[q]={layerAt,h};return h;}
// Dabs of one state are worked out one by one, or a few at a time where they lie very close. m is how many, first the one the state starts with.
static void steps(const DsVtx*v,size_t n,size_t from,std::vector<Step>&o,int most){for(size_t i=from;i<n;){int s=(int)v[i].t;size_t e=i;while(e<n&&(int)v[e].t==s)e++;size_t k=(e-i+most-1)/most;for(size_t j=i;j<e;j+=k)o.push_back({v[j],s,(int)std::min(k,e-j),j==i});i=e;}}
static int parts(uint32_t row){return rows()[row+4].c1[1]<1.5f?8:4;}
static void cellBox(const DsDraw&x,float sg,int N,int*o){o[0]=(int)floorf(x.x0*sg)-N/2;o[1]=(int)floorf(x.y0*sg)-N/2;o[2]=(int)ceilf(x.x1*sg)+N/2;o[3]=(int)ceilf(x.y1*sg)+N/2;}
static id<MTLBuffer>room(size_t n){return[D newBufferWithLength:n options:MTLResourceStorageModePrivate];}
static bool prepSim(Sim&s,int x,int y,int w,int h){s.x=x;s.y=y;s.w=w;s.h=h;size_t n=((size_t)w+8)*(h+8);if(n>s.cells){s.cells=n+n/4;s.cv=room(s.cells*8);s.un=room(s.cells*8);s.seen=room(s.cells*4);}for(auto&f:s.f)if(!f)f=room(64*64*16);return s.cv&&s.un&&s.seen;}
/// Runs the brush over the canvas, from the first of `v` to the last. `fresh` starts with a clean brush on the picture in `base`.
static void simulate(Sim&s,Carry&c,const std::vector<Step>&v,uint32_t row,float sg,id<MTLTexture>base,int bx,int by,bool fresh){size_t G2=(size_t)c.N*c.N*8,most=std::min<size_t>(3000,std::max<size_t>(64,(size_t)(slice()/G2)));if(v.size()>most){for(size_t i=0;i<v.size();i+=most){simulate(s,c,std::vector<Step>(v.begin()+i,v.begin()+std::min(v.size(),i+most)),row,sg,base,bx,by,fresh&&!i);breathe();}return;}DsFrame f={};f.m[0]=f.m[4]=sg;Set z;z.w=z.h=1;Con k=con(z,f,false);const DsShape*r=rows()+row;id<MTLComputeCommandEncoder>e=[cmd() computeCommandEncoder];
 [e setBytes:&k length:sizeof k atIndex:1];[e setBuffer:sb[ring]offset:0 atIndex:2];[e setBuffer:s.cv offset:0 atIndex:4];[e setBuffer:s.un offset:0 atIndex:5];[e setBuffer:s.seen offset:0 atIndex:6];[e setTexture:c.t atIndex:0];[e setTexture:tipAt(r[1].c0[0])atIndex:5];[e setTexture:grAt(r[1].c0[1])atIndex:6];[e setTexture:base atIndex:7];
 float b[20]={};b[12]=s.x;b[13]=s.y;b[14]=s.w;b[15]=s.h;b[16]=row;b[17]=c.N;b[18]=sg;b[19]=c.cols;MTLSize g=MTLSizeMake(8,8,1);
 [e setBuffer:s.f[0]offset:0 atIndex:7];[e setBuffer:s.f[1]offset:0 atIndex:8];
 if(fresh){b[0]=s.x-bx;b[1]=s.y-by;[e setBytes:b length:80 atIndex:3];[e setComputePipelineState:pBegin];[e dispatchThreadgroups:MTLSizeMake((s.w+7)/8,(s.h+7)/8,1)threadsPerThreadgroup:g];s.flip=0;}
 [e setComputePipelineState:pStepV[r[1].c1[3]<-.5f]];int G=c.N/8;for(size_t i=0;i<v.size();i++){const DsVtx&q=v[i].v;float a[12]={q.x,q.y,q.u,q.v,q.w,q.a,(float)v[i].state,(float)v[i].m,v[i].m*r[4].rough,fresh&&!i?1.f:0.f,(float)v[i].state+1,(float)(q.s>>20)+(v[i].first?0:4096)};memcpy(b,a,48);[e setBytes:b length:80 atIndex:3];[e setBuffer:s.f[s.flip]offset:0 atIndex:7];[e setBuffer:s.f[1-s.flip]offset:0 atIndex:8];[e dispatchThreadgroups:MTLSizeMake(G,G,1)threadsPerThreadgroup:g];s.flip=1-s.flip;c.last=std::max(c.last,v[i].state);}
 [e endEncoding];}
/// Gives a stroke under way more canvas without working it out again from its start: the box u at the same scale, with the layer from `base` around what is there.
static bool widen(Sim&s,Carry&c,uint32_t row,float sg,id<MTLTexture>base,int bx,int by,const int*u){Sim n;if(u[0]>s.x||u[1]>s.y||u[2]<s.x+s.w||u[3]<s.y+s.h||!prepSim(n,u[0],u[1],u[2]-u[0],u[3]-u[1]))return false;int flip=s.flip;simulate(n,c,{},row,sg,base,bx,by,true);n.f[0]=s.f[0];n.f[1]=s.f[1];n.flip=flip;
 uint32_t o[5]={(uint32_t)(s.x-n.x),(uint32_t)(s.y-n.y),(uint32_t)s.w,(uint32_t)s.h,(uint32_t)n.w};id<MTLComputeCommandEncoder>e=[cmd() computeCommandEncoder];[e setComputePipelineState:pGrow];[e setBytes:o length:sizeof o atIndex:3];[e setBuffer:n.cv offset:0 atIndex:4];[e setBuffer:n.un offset:0 atIndex:5];[e setBuffer:n.seen offset:0 atIndex:6];[e setBuffer:s.cv offset:0 atIndex:7];[e setBuffer:s.un offset:0 atIndex:8];[e setBuffer:s.seen offset:0 atIndex:9];
 [e dispatchThreadgroups:MTLSizeMake((s.w+7)/8,(s.h+7)/8,1)threadsPerThreadgroup:MTLSizeMake(8,8,1)];[e endEncoding];s=n;return true;}
static id<MTLTexture>squares(int w,int h){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:NO];d.usage=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;d.storageMode=MTLStorageModePrivate;return[D newTextureWithDescriptor:d];}
static void run(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t b,id<MTLTexture>to,bool keep);
struct Laying{uint64_t key=0;Paint p;Carried c;/* held on to until it lies there */Box r={0,0,0,0};uint32_t at=0;};static Laying laying[7];static uint64_t layOf; /* what was under the one of a piece */ static bool laidAhead(Set&s,const Con&c,const float*m,const DsDraw*d,size_t q,id<MTLTexture>to); // a finished mixing stroke being laid down bit by bit, see blend_lay.h
static bool mixAhead(Set&s,const Con&c,const float*m,const DsDraw&x,const DsDraw*d,size_t q,id<MTLTexture>to,Laying&y,bool keep,float&left,bool wait=false);
static float*baseLeft;static bool baseWait,penBase=false;/* for a smudge under the pen */static const Set*baseSet; /* what a smudge stands on, while it is painted */ static bool holds(const Set&s,const DsDraw*d,size_t q,size_t k);static bool onwards(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t k,float&left);static bool carryAhead(const DsDraw*d,size_t q,float&left);static float costOf(const DsDraw&x,const float*m,const Set&s);
/// Whether all quick shaders are there for what a smudge stands on, draws a to q and the smudge itself; else they are asked for, and it is worth a moment to wait.
/// Never longer than three seconds: then it goes on without, and what is kept is marked as rough.
static bool shadersThere(const DsDraw*d,size_t a,size_t q,bool first){static double since;if(fastNow||noFast)return true;if(first){bool was=rough;const DsShape*r=rows();for(size_t i=a;i<=q;i++){const DsDraw&x=d[i];if(!x.count||x.kind<4||x.kind==5||x.kind==6||x.kind>7)continue;const DsShape*s=r+(x.row&0x3fffffff);if(x.kind==7){fastMix(s[1],0);fastMix(s[1],1);continue;}for(float z:{1e-6f,1e6f}){fast(s[1],s[1].c0[1]<0?0:1,false,z);if(i<q&&d[i+1].kind==5)fast(s[3],s[3].c0[1]<0?0:1,false,z);}}rough=was;} /* the grain of the app's own brushes from far and from near: every smudge has a scale of its own */
 if(!fastUnder){since=0;return true;}double t=CACurrentMediaTime();if(!since)since=t;return t-since>3;}
/// Whether a layer has smudges and the shaders for what they stand on are not there yet: then it is not painted in one go, but in the portions that wait for them.
static bool smudgesWait(const DsDraw*d,size_t a,size_t k){if(fastNow||noFast)return false;for(size_t q=k;q-->a;)if(d[q].kind==7&&d[q].count&&!d[q].src)return !shadersThere(d,a,q,true);return false;}
/// The layer as it was before draw `q`, on a grid of `sg` cells per unit that holds at least the box `o`.
static std::shared_ptr<Base>baseOf(const DsDraw*d,size_t q,float sg,const int*o,size_t end){std::shared_ptr<Base>b;size_t have=0;
 for(auto&x:bases){if(x->sg!=sg||o[0]<x->x||o[1]<x->y||o[2]>x->x+x->w||o[3]>x->y+x->h)continue;size_t n=x->ids.size();if(n>q-layerAt||(b&&n<have))continue;bool ok=true;for(size_t i=0;i<n&&ok;i++)ok=x->ids[i]==idAt(d,layerAt+i);if(ok&&(x->set->in||x->set->band))ok=holds(*x->set,d,layerAt+x->set->heldAt,q); /* half way a group: only while that is the same */ if(ok){b=x;have=n;}}
 if(b&&b->busy&&have!=q-layerAt)b=nullptr;
 if(!b){int u[4]={o[0],o[1],o[2],o[3]};for(size_t j=q;j<end;j++)if(d[j].kind==7&&!d[j].src){const DsShape&X=rows()[(d[j].row&0x3fffffff)+4];if(X.c1[3]!=sg)continue;int e[4];cellBox(d[j],sg,(int)X.c1[2],e);int w[4]={std::min(u[0],e[0]),std::min(u[1],e[1]),std::max(u[2],e[2]),std::max(u[3],e[3])};if((size_t)(w[2]-w[0])*(w[3]-w[1])<=CELLS*2&&w[2]-w[0]<=8192&&w[3]-w[1]<=8192)memcpy(u,w,16);}
  for(;;){size_t n=0;for(auto&x:bases)n+=!x->busy;if(n<(size_t)BASES)break;size_t k=bases.size();for(size_t i=0;i<bases.size();i++)if(!bases[i]->busy&&(k==bases.size()||bases[i]->used<bases[k]->used))k=i;bases.erase(bases.begin()+k);}
  b=std::make_shared<Base>();b->sg=sg;b->x=u[0];b->y=u[1];b->w=std::min(8192,u[2]-u[0]);b->h=std::min(8192,u[3]-u[1]);b->t=tex(b->w,b->h,PF,1,false);b->set=std::make_shared<Set>();if(!b->t)return nullptr;Set&s=*b->set;s.old=true;s.w=b->w;s.h=b->h;s.ms=tex(s.w,s.h,PF,4,false);s.st=tex(s.w,s.h,MTLPixelFormatStencil8,4,false);bases.push_back(b);auto r=pass(b->t);r.colorAttachments[0].loadAction=MTLLoadActionClear;r.colorAttachments[0].clearColor=MTLClearColorMake(0,0,0,0);id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:r];[e endEncoding];}
 if(baseLeft&&b->ids.size()<q-layerAt&&!shadersThere(d,layerAt,q,b->ids.empty()||fastUnder>0)){baseWait=true;return nullptr;}
 const bool rough_=rough,for_=forBase,now_=fastNow;rough=b->rough;forBase=true;if(!baseLeft&&!penBase)fastNow=true; /* it can not wait, and nobody draws: what is missing is made on the spot */
 /* It may be asked for again while it is painted: by a smudge that stands on just what is there already. That one must leave the mark as it found it: on 27 Dec it
    took it away, the next smudge painted in the same set and let go of its picture, and the rest was painted on nothing. An iPad's chip hangs on that for five seconds. */
 const bool busy_=b->busy;b->used=++stampB;b->busy=true;const Set*wasB=baseSet;baseSet=b->set.get();Box was=only;only={0,0,1<<20,1<<20};float m[6]={sg,0,(float)-b->x,0,sg,(float)-b->y};DsFrame f={};memcpy(f.m,m,24);Con c=con(*b->set,f,false);
 // Only as much as this frame may do, in the same portions as the layers on the screen; the rest when it is asked for again.
 Set&u=*b->set;auto go=[&](size_t k,float&left){id<MTLTexture>back_=u.back;u.back=b->t;u.jobAt=b->ids.size();bool all=onwards(u,c,m,d,layerAt,k,left);for(size_t i=b->ids.size();i<u.jobAt;i++)b->ids.push_back(idAt(d,layerAt+i));u.back=back_;if(!u.in)u.jobBef=nil;return all;};
 if(baseLeft){if(b->ids.size()<q-layerAt&&!go(q,*baseLeft))baseWait=true;}
 else{if(u.in||u.band){float left=1e12f;go(layerAt+(u.in?u.inEnd:u.bandEnd),left);} // it can not wait: first what was begun
  for(size_t i=layerAt+b->ids.size();i<q;){size_t e=i;while(e<q&&d[e].kind!=7)e++;if(e==i)e++;run(u,c,m,d,i,e,b->t,true);for(;i<e;i++)b->ids.push_back(idAt(d,i));}}
 b->rough=rough;rough=rough_;forBase=for_;fastNow=now_;only=was;b->busy=busy_;baseSet=wasB;return baseLeft&&baseWait?nullptr:b;}
static size_t layerEnd;static bool toCome=false; // toCome: what follows the one layer is not painted yet but will be, so a picture of what lies below is made large enough for it
static size_t maskAt(const DsDraw*d,size_t q);static void outside(Set&s,const Con&c,const DsDraw&x,id<MTLTexture>to,Box r);
/// What a stroke meets: all of the layer, or only what lies within the outline it is kept in.
static id<MTLTexture>met(Base&b,const DsDraw*d,size_t q){if(!(d[q].more&2))return b.t;Set&s=*b.set;id<MTLTexture>t=tex(b.w,b.h,PF,1,false);if(!s.bef)s.bef=tex(s.w,s.h,PF,1,false);auto r=pass(s.bef);r.colorAttachments[0].loadAction=MTLLoadActionClear;r.colorAttachments[0].clearColor=MTLClearColorMake(0,0,0,0);id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:r];[e endEncoding];
 id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:b.t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(b.w,b.h,1)toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];float m[6]={b.sg,0,(float)-b.x,0,b.sg,(float)-b.y};DsFrame f={};memcpy(f.m,m,24);outside(s,con(s,f,false),d[maskAt(d,q)],t,{0,0,b.w,b.h});return t;}
/// Back within the limit, the longest unused first. What is let go stays in memory until the chip has done the work that uses it: an export, which lets go of
/// much in a row, waits for that now and then, or a smaller limit would take more memory instead of less.
static void lighten(size_t limit=~(size_t)0,const Carry*but=nullptr/* what was worked out just now and is not used yet */){static size_t gone;size_t sum=0,most=std::min(limit,carryMax());for(auto&p:carries)sum+=p.second->bytes();while(sum>most&&!carries.empty()){auto k=carries.end();for(auto i=carries.begin();i!=carries.end();++i)if(i->second.get()!=but&&(k==carries.end()||i->second->used<k->second->used))k=i;if(k==carries.end())break;size_t b=k->second->bytes();sum-=b;gone+=b;carries.erase(k);}if(gone>(64u<<20)&&limit==~(size_t)0){gone=0;if(exporting){float w=work;finish();work=w;}/* where long strokes are cut goes by the work so far: it has to stay what it would be without the wait */}}
#include "blend.h"
static id<MTLRenderCommandEncoder>onto(id<MTLTexture>t,bool keep,Box b={0,0,0,0});
static void mixDabs(id<MTLRenderCommandEncoder>e,int fmt,id<MTLBuffer>vb,size_t at,size_t n,uint32_t row,const Con&k,const Carry&c){const DsShape*r=rows()+row;float q[4]={(float)row,0,(float)c.last,c.f};id<MTLRenderPipelineState>quick=fastMix(r[1],fmt);[e setRenderPipelineState:quick?quick:pMix[fmt][r[1].c1[3]<-.5f]];[e setVertexBuffer:vb offset:at*sizeof(DsVtx)atIndex:0];[e setVertexBytes:&k length:sizeof k atIndex:1];[e setVertexBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentBytes:&k length:sizeof k atIndex:1];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentBytes:q length:16 atIndex:3];[e setFragmentTexture:tipAt(r[1].c0[0])atIndex:5];[e setVertexTexture:tipAt(r[1].c0[0])atIndex:5];[e setFragmentTexture:grAt(r[1].c0[1])atIndex:6];[e setFragmentTexture:c.t atIndex:7];
 if(quick){float z=sqrtf(fabsf(k.k[0]*k.k[5]-k.k[1]*k.k[4])),f[2]={std::clamp(z*(1+r[r[1].seed<-5?3:5].c1[1])-1,0.f,1.f),z};[e setVertexBytes:r length:sizeof(DsShape)*6 atIndex:2];[e setFragmentBytes:r length:sizeof(DsShape)*6 atIndex:2];[e setFragmentBytes:f length:8 atIndex:4];}
 [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:n];}
static void shift(id<MTLRenderCommandEncoder>e,int fmt,id<MTLTexture>t,int x,int y){if(!t)t=nowhere();int o[2]={x,y};[e setFragmentBytes:o length:8 atIndex:2];[e setFragmentTexture:t atIndex:0];quad(e,pOff[fmt]);}
/// Lays one finished mixing stroke on `to`, in fine steps so soft strokes don't band.
static void mixStroke(Set&s,const Con&c,const float*m,const DsDraw*d,size_t q,id<MTLTexture>to){const DsDraw&x=d[q];Box r;if(!x.count||!vbS||!worldBox(m,x.x0,x.y0,x.x1,x.y1,0,s,r))return;Carried k=carryOf(d,q);if(!k||!to||laidAhead(s,c,m,d,q,to))return;r=meet(r,{0,0,s.w,s.h});if(r.empty())return;int w=r.x1-r.x0,h=r.y1-r.y0;Paint p=take(w,h,false);if(!p)return;
 auto a=pass(p->c);a.renderTargetWidth=w;a.renderTargetHeight=h;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:a];shift(e,1,to,r.x0,r.y0);Con z=c;z.k[2]-=r.x0;z.k[6]-=r.y0;z.k[8]=p->w;z.k[9]=p->h;z.k[10]=1.f/p->w;z.k[11]=1.f/p->h;[e setViewport:MTLViewport{0,0,(double)p->w,(double)p->h,0,1}];[e setScissorRect:MTLScissorRect{0,0,(NSUInteger)w,(NSUInteger)h}];mixDabs(e,1,vbS,x.start,x.count,x.row&0x3fffffff,z,*k);[e endEncoding];
 e=onto(to,true,r)/* only as far as it reaches: the chip fetched and kept all of the layer for it */;[e setScissorRect:rect(r)];shift(e,0,p->c,-r.x0,-r.y0);[e endEncoding];}
// The mixing stroke under the pen: dabs that have settled are carried out for good, in the simulation and in a fine copy of the layer.
// ahead: the dabs that may still change are worked out as well, from what is settled, which is put back after that (`kept`), and anew for every picture. Without that they only showed what the last
// settled one carried: a wide brush pushed the paint along as it was, and it became something else when the pen was lifted. last: how far what is settled goes.
struct LiveMix{Sim sim,kept;bool ahead=false;int last=-1;bool cut=false;size_t more=1;
 /// Puts a copy of what is settled aside, of the rows of the canvas that steps `v` change. False: there is no room for it.
 size_t from=0,many=0;bool aside(const std::vector<Step>&v,float sg){float a=1e9f,b=-1e9f;for(auto&q:v){a=std::min(a,q.v.y);b=std::max(b,q.v.y);}const int y0=std::clamp((int)floorf(a*sg)-c.N/2-2-sim.y,0,sim.h),y1=std::clamp((int)ceilf(b*sg)+c.N/2+2-sim.y,y0,sim.h);from=(size_t)y0*sim.w;many=(size_t)(y1-y0)*sim.w;if(!many||many>(4u<<20))return false;
  if(many>kept.cells){kept.cells=many+many/2;kept.cv=room(kept.cells*8);kept.un=room(kept.cells*8);kept.seen=room(kept.cells*4);}for(auto&f:kept.f)if(!f)f=room(64*64*16);if(!kept.cv||!kept.un||!kept.seen||!kept.f[0]||!kept.f[1]){kept=Sim{};return false;}move(false);return true;}
 void back(int flip){move(true);sim.flip=flip;}
 void move(bool home){id<MTLBlitCommandEncoder>z=[cmd() blitCommandEncoder];auto copy=[&](id<MTLBuffer>s,id<MTLBuffer>k,size_t at,size_t n){[z copyFromBuffer:home?k:s sourceOffset:home?0:at toBuffer:home?s:k destinationOffset:home?at:0 size:n];};
  copy(sim.cv,kept.cv,from*8,many*8);copy(sim.un,kept.un,from*8,many*8);copy(sim.seen,kept.seen,from*4,many*4);for(int i=0;i<2;i++)copy(sim.f[i],kept.f[i],0,64*64*16);[z endEncoding];}
 Carry c;std::vector<DsVtx>was;size_t m=0,laid=0,guard=3;bool missed=false; /* missed: a guess at which dabs stay was wrong, or a long end of the stroke still moves: from now on only those that are known to are worked out for good */ /* m: so many are worked out; laid: so many lie on the picture for good. A dab blends what is carried in two steps, so it has to wait for the second */uint32_t row=~0u;uint64_t look=0;float sg=0,bb[4];std::shared_ptr<Base>base;};static std::vector<LiveMix>lm;static id<MTLTexture>lmAcc;static uint64_t lmKey;
#include "blend_live.h"
/// What the picture of it shows, since which frame, and where the dabs lay that had not settled: the next one differs from it only there and where dabs came. As lmWas in native/host_win.cpp.
static struct{id<MTLTexture>to=nil;uint64_t at=0;size_t n=0;Box box;}lmWas;static id<MTLRenderCommandEncoder>upTo(MTLRenderPassDescriptor*r,id<MTLTexture>t,Box b);
static void liveMixes(Set&s,const Con&c,const float*m,const DsDraw*d,size_t k,size_t b,id<MTLTexture>to,const float*warpK,id<MTLTexture>ly){
 uint64_t key=hash(m,24,s.w*31ull+s.h);for(size_t i=layerAt;i<k;i++)key=(key^idAt(d,i))*1099511628211ull;size_t n=0;for(size_t q=k;q<b;q++)n+=d[q].kind==7;
 bool reset=!lmAcc||(int)lmAcc.width!=s.w||(int)lmAcc.height!=s.h||key!=lmKey||lm.size()!=n;
 // A dab already laid down that turns out different means starting the picture over.
 size_t j=0;std::vector<size_t>same_(n,0);for(size_t q=k;q<b;q++)if(d[q].kind==7){if(j<lm.size()){LiveMix&a=lm[j];const DsVtx*v=dabsOf(d[q]);uint32_t row=d[q].row&0x3fffffff;uint64_t look=hash(&rows()[row],sizeof(DsShape)*6,gens(row));size_t lim=std::min<size_t>(d[q].count,a.was.size()),i=0;if(Run*u=runOf(d[q])){i=std::min(lim,u->same);u->same=d[q].count;}float tol=.1f*std::max(1.f,rows()[row+4].soft/40)*.5f;while(i<lim&&same(a.was[i],v[i],tol))i++;same_[j]=i;if(i<a.m||look!=a.look||row!=a.row){if(i<a.m)a.missed=true;if(i<a.m)a.guard=std::min<size_t>(a.guard*2+4,4096);reset=true;}}j++;}
 if(reset){std::vector<size_t>g;std::vector<char>w;for(auto&a:lm){g.push_back(a.guard);w.push_back(a.missed);}bool keepG=lm.size()==n&&key==lmKey;if(!lmAcc||(int)lmAcc.width!=s.w||(int)lmAcc.height!=s.h)lmAcc=tex(s.w,s.h,MTLPixelFormatRGBA16Float,1,false);lm.resize(n);lmKey=key;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(lmAcc)];[e setFragmentBytes:warpK length:64 atIndex:2];[e setFragmentTexture:ly atIndex:0];quad(e,pWarp[1]);[e endEncoding];
  for(size_t i=0;i<n;i++){LiveMix&a=lm[i];a.was.clear();a.m=a.laid=0;a.c=Carry{};a.last=-1;a.ahead=false;a.cut=false;a.base=nullptr;a.guard=keepG?g[i]:3;a.missed=keepG&&w[i];a.row=~0u;}std::fill(same_.begin(),same_.end(),0);}
 // The layer below has another picture, as when the stroke before this one is finished: the dabs laid so far go on that. What they carry stays.
 static uint32_t lmGen;bool anew=reset;std::vector<size_t>laid0;{int t=0;while(t<MAXL&&s.ly[t]!=ly)t++;uint32_t gen=t<MAXL?s.mip[t].gen:0;anew|=gen!=lmGen;if(!reset&&gen!=lmGen){id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(lmAcc)];[e setFragmentBytes:warpK length:64 atIndex:2];[e setFragmentTexture:ly atIndex:0];quad(e,pWarp[1]);j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=lm[j++];if(a.laid&&a.c.last>=0){size_t o=d[q].start;id<MTLBuffer>vb=vbL[ring];if(runOf(d[q]))vb=lend(dabsOf(d[q]),a.laid,o);mixDabs(e,1,vb,o,a.laid,d[q].row&0x3fffffff,c,a.c);}}[e endEncoding];}lmGen=gen;}for(auto&a:lm)laid0.push_back(a.laid);
 j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=lm[j];const DsVtx*v=dabsOf(d[q]);size_t cnt=d[q].count;uint32_t row=d[q].row&0x3fffffff;const DsShape&X=rows()[row+4];a.row=row;a.look=hash(&rows()[row],sizeof(DsShape)*6,gens(row));size_t i=same_[j];j++;
  const size_t had=a.was.size();a.was.resize(i);a.was.insert(a.was.end(),v+i,v+cnt);size_t to_=i>a.guard?i-a.guard:0;
  // Much smoothing moves a long end of the stroke. To take that for settled and then to start all over is worse than to wait for it.
  if(Run*u=runOf(d[q])){if(cnt-std::min(cnt,u->sure)>40)a.missed=true;if(a.missed)to_=std::min(to_,u->sure);}
  // Only whole states can be worked out.
  while(to_>a.m&&to_<cnt&&(int)v[to_].t==(int)v[to_-1].t)to_--;
  // Where nothing has settled yet the first one counts as settled.
  if(!to_&&!a.m&&cnt)for(to_=1;to_<cnt&&(int)v[to_].t==(int)v[0].t;)to_++;to_=std::max(to_,a.m);if(!cnt||(to_<=a.m&&a.ahead&&!a.cut&&i==cnt&&had==cnt))continue;a.c.last=a.last;a.ahead=false;
  bool fresh=a.m==0;std::vector<Step>st;steps(v,to_,a.m,st,parts(row));int o[4],N=(int)X.c1[2];auto fits=[&]{return a.base&&o[0]>=a.sim.x&&o[1]>=a.sim.y&&o[2]<=a.sim.x+a.sim.w&&o[3]<=a.sim.y+a.sim.h;};
  float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;if(a.m){x0=a.bb[0];y0=a.bb[1];x1=a.bb[2];y1=a.bb[3];}for(size_t z=a.m;z<cnt;z++){x0=std::min(x0,v[z].x);y0=std::min(y0,v[z].y);x1=std::max(x1,v[z].x);y1=std::max(y1,v[z].y);}
  a.bb[0]=x0;a.bb[1]=y0;a.bb[2]=x1;a.bb[3]=y1;DsDraw e={};e.x0=x0;e.y0=y0;e.x1=x1;e.y1=y1;if(!a.base){a.c.f=1;a.sg=X.c1[3];}N=(int)(N*a.c.f);cellBox(e,a.sg,N*2,o);
  if(!fits()){ // more canvas, then the stroke so far once more
   int pw=std::max(256,(o[2]-o[0])/2),ph=std::max(256,(o[3]-o[1])/2);int u[4]={o[0]-pw,o[1]-ph,o[2]+pw,o[3]+ph};bool finer=true;while((size_t)(u[2]-u[0])*(u[3]-u[1])>CELLS*2&&N>16){finer=false;N/=2;a.sg/=2;a.c.f/=2;for(int&z:u)z=(int)floorf(z*.5f);u[2]++;u[3]++;}
   a.base=underPen(s,d,k,a.sg,u,m,ly);
   if(!fresh&&finer&&a.base&&u[2]-u[0]<=8192&&u[3]-u[1]<=8192&&widen(a.sim,a.c,row,a.sg,met(*a.base,d,q),a.base->x,a.base->y,u)){}
   else{if(!a.base||!prepSim(a.sim,u[0],u[1],std::min(8192,u[2]-u[0]),std::min(8192,u[3]-u[1])))continue;fresh=true;st.clear();steps(v,to_,0,st,parts(row));a.c.last=-1;}}
  a.c.N=N;a.c.cols=4096/N;int need=std::min(8192,((int)v[cnt-1].t/a.c.cols+1)*N);if(!a.c.t||(int)a.c.t.height<need||(int)a.c.t.width!=a.c.cols*N){id<MTLTexture>t=squares(a.c.cols*N,std::min(8192,need*2));if(a.c.t&&!fresh){id<MTLBlitCommandEncoder>z=[cmd() blitCommandEncoder];[z copyFromTexture:a.c.t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(a.c.t.width,a.c.t.height,1)toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[z endEncoding];}a.c.t=t;}
  const id<MTLTexture>sees=fresh?met(*a.base,d,q):a.base->t;work+=st.size()*std::max(500.f,(float)N*N);if(!st.empty())simulate(a.sim,a.c,st,row,a.sg,sees,a.base->x,a.base->y,fresh);
  a.last=a.c.last;a.m=to_;size_t up=to_;while(up>a.laid&&(int)v[up-1].t>=a.c.last)up--;if(up>a.laid){
  auto r=pass(lmAcc);r.colorAttachments[0].loadAction=MTLLoadActionLoad;Box at=meet(dabBox(v+a.laid,up-a.laid,c,zoom(m),4),{0,0,s.w,s.h});if(at.empty())at={0,0,1,1};id<MTLRenderCommandEncoder>en=upTo(r,lmAcc,at);[en setScissorRect:rect(at)];/* as far as they reach: a pass fetches and keeps all of its picture */{size_t o=d[q].start+a.laid;id<MTLBuffer>vb=vbL[ring];if(runOf(d[q]))vb=lend(v+a.laid,up-a.laid,o);mixDabs(en,1,vb,o,up-a.laid,row,c,a.c);}[en endEncoding];a.laid=up;}
  st.clear();steps(v,cnt,to_,st,parts(row));
  // One picture works out only so much of what may still change; while the pen rests the next ones do more, until nothing is missing. As in host_win.cpp.
  a.more=i==cnt&&had==cnt?std::min<size_t>(a.more*4,1024):1;const size_t most=(4u<<20)/((size_t)N*N)*a.more;a.cut=st.size()>most&&a.more<1024;if(st.size()>most)st.resize(most);if(st.empty()||!a.aside(st,a.sg))a.cut=false;else{const int flip=a.sim.flip;work+=st.size()*std::max(500.f,(float)N*N);simulate(a.sim,a.c,st,row,a.sg,sees,a.base->x,a.base->y,false);a.back(flip);}a.ahead=true;}
 const Box scr={0,0,s.w,s.h};Box now={0,0,0,0},bit=lmWas.box;j=0;bool whole=anew||lmWas.to!=to||lmWas.at!=stamp-1||lmWas.n!=n;for(size_t q=k;q<b;q++){whole|=(d[q].more&2)!=0;if(d[q].kind!=7)continue;const DsVtx*v=dabsOf(d[q]);const size_t cnt=d[q].count,l=std::min<size_t>(lm[j].laid,cnt),o=std::min(laid0[j],l);if(cnt>l)now=join(now,meet(dabBox(v+l,cnt-l,c,zoom(m),4),scr));if(cnt>o)bit=join(bit,meet(dabBox(v+o,cnt-o,c,zoom(m),4),scr));j++;}
 lmWas.to=to;lmWas.at=stamp;lmWas.n=n;lmWas.box=now;if(!whole&&bit.empty())return;auto to_=pass(to);if(!whole)to_.colorAttachments[0].loadAction=MTLLoadActionLoad;id<MTLRenderCommandEncoder>e=upTo(to_,to,whole?Box{0,0,0,0}:bit);if(!whole)[e setScissorRect:rect(bit)];shift(e,0,lmAcc,0,0);j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=lm[j++];if(a.c.last>=0&&a.laid<d[q].count){size_t o=d[q].start+a.laid;id<MTLBuffer>vb=vbL[ring];if(runOf(d[q]))vb=lend(dabsOf(d[q])+a.laid,d[q].count-a.laid,o);mixDabs(e,0,vb,o,d[q].count-a.laid,d[q].row&0x3fffffff,c,a.c);}}[e endEncoding];}

// ---- layers
static std::vector<id<MTLTexture>>poolT; // pictures of wet paint, see ds_water
static void soak(id<MTLRenderCommandEncoder>e,uint32_t row){const DsShape&s=rows()[row&0x3fffffff];if(s.mat>17.5f){if(grV.size()>255&&grV[255])[e setFragmentTexture:grV[255]atIndex:4];return;}if(s.mat<15.5f)return;size_t i=(size_t)(s.follow+.5f);if(i<poolT.size()&&poolT[i])[e setFragmentTexture:poolT[i]atIndex:4];}
/// Counts the winding of an outline into the stencil; whatever comes next has to set its own state again.
/// `all`: wet strokes are many small pieces, some thinner than a pixel; whatever any of them touches is paint, whichever way it turns.
static void winding(id<MTLRenderCommandEncoder>e,id<MTLBuffer>b,uint32_t start,uint32_t n,const Con&c,bool all=false){if(n<2)return;[e setRenderPipelineState:pOut];[e setDepthStencilState:all?dUni:dWnd];[e setVertexBuffer:b offset:start*sizeof(DsVtx)atIndex:0];[e setVertexBytes:&c length:sizeof c atIndex:1];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3 instanceCount:n-1];}
static void faultLayer(id<MTLRenderCommandEncoder>e);
static id<MTLRenderCommandEncoder>upTo(MTLRenderPassDescriptor*r,id<MTLTexture>t,Box b);static Box boxOf(const Set&s,const float*m,const DsDraw*d,size_t a,size_t k);
/// `in`: where they lie, when nobody looks at the rest of `to` afterwards. The chip then leaves out what is below and to the right of it.
static void shapes(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t b,id<MTLTexture>to,Box in={0,0,0,0}){id<MTLRenderCommandEncoder>e=upTo(passMs(s,to,true),to,in);[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentTexture:grainT atIndex:1];[e setVertexBytes:&c length:sizeof c atIndex:1];uint32_t ref=0,src=99,wrow=~0u;int pk=-1;bool torn_=false;id<MTLRenderPipelineState>now=nil;
 for(size_t q=a;q<b;q++){const DsDraw&x=d[q];if(!x.count||(x.src!=1&&!vbS))continue;Box r;if(!worldBox(m,x.x0,x.y0,x.x1,x.y1,0,s,r))continue;
  if(x.kind==6){now=nil;if(wrow!=x.row||(pk!=2&&pk!=6)){wipe(e);ref=0;wrow=x.row;}{bool all=rows()[x.row&0x3fffffff].mat>15.5f;if(Run*r=runOf(x)){size_t n=std::min<size_t>(r->sure,x.count);id<MTLBuffer>b=n?keptOf(*r):nil;if(!b)n=0;if(n)winding(e,b,0,(uint32_t)n,c,all);size_t at=0;if(x.count>n){id<MTLBuffer>l=lend(r->v.data()+n,x.count-n,at);winding(e,l,(uint32_t)at,(uint32_t)(x.count-n),c,all);}}else winding(e,x.src==1?vbL[ring]:vbS,x.start,x.count,c,all);}pk=6;src=99;continue;}
  if(x.src!=src){src=x.src;[e setVertexBuffer:src==1?vbL[ring]:vbS offset:0 atIndex:0];}
  bool ins=pk==6;if(x.kind==0&&++ref>126){wipe(e);ref=1;pk=-1;now=nil;torn_=false;}
  // Paint that is a net of many triangles (a gradient that turns) leaves out a sample here and there where they meet, and its mark stays: wiped before the next fill counts, or that has holes there.
  if(x.kind==1&&torn_){wipe(e);ref=0;pk=-1;now=nil;torn_=false;}torn_|=x.kind==2&&x.count>6;
  if((int)x.kind!=pk)[e setDepthStencilState:x.kind==0?dRib:x.kind==1?dFan:x.kind==2?(ins?dIns:dCov):dOff];
  if((int)x.kind!=pk||x.kind==0)[e setStencilReferenceValue:x.kind==0?ref:0];
  {id<MTLRenderPipelineState>p=x.kind==1?pNull:material(rows(),x.row);if(p!=now){[e setRenderPipelineState:p];now=p;}pk=x.kind;if(x.kind!=1)soak(e,x.row);}
  [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:x.start vertexCount:x.count];
  // Print ink leaves out samples where paper shows, and with them their marks: they are wiped as well, or they would turn the next fill inside out.
  if(x.kind==2&&fabsf(rows()[x.row&0x3fffffff].mat-18)<.5f){[e setRenderPipelineState:pNull];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:x.start vertexCount:x.count];now=nil;pk=-1;}}
 if(&s==&M)faultLayer(e);[e endEncoding];}
#if TARGET_OS_SIMULATOR
/// The simulator's shaders can't read the pixel they draw over, so they get a copy of the picture so far, as texture 3.
static id<MTLTexture>soFar(id<MTLTexture>t){static id<MTLTexture>c;if(!c||c.width!=t.width||c.height!=t.height||c.pixelFormat!=t.pixelFormat)c=tex((int)t.width,(int)t.height,t.pixelFormat,1,false);id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(t.width,t.height,1)toTexture:c destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[e endEncoding];return c;}
#endif
static double sheet_=0; // 1: pictures begin as a full white sheet, for erasers that are shown by themselves, see hand.h
/// A pass fetches and keeps all of its picture, whatever is drawn. This ends it at the far corner of `b`, on whole tiles: nothing past that is touched.
static id<MTLRenderCommandEncoder>upTo(MTLRenderPassDescriptor*r,id<MTLTexture>t,Box b){if(!b.empty()){r.renderTargetWidth=std::clamp<NSUInteger>((std::max(b.x1,1)+31)&~31,1,t.width);r.renderTargetHeight=std::clamp<NSUInteger>((std::max(b.y1,1)+31)&~31,1,t.height);}
 id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:r];if(!b.empty())[e setViewport:MTLViewport{0,0,(double)t.width,(double)t.height,0,1}];return e;}
/// `b`: with `keep`, where it is painted.
static id<MTLRenderCommandEncoder>onto(id<MTLTexture>t,bool keep,Box b){auto r=pass(t);r.colorAttachments[0].loadAction=keep?MTLLoadActionLoad:MTLLoadActionClear;r.colorAttachments[0].clearColor=MTLClearColorMake(sheet_,sheet_,sheet_,sheet_);return upTo(r,t,keep?b:Box{0,0,0,0});}
/// A fill that takes paint away: it is painted by itself, and its shape then cut out of what is there.
/// An outline goes with the paint that fills it, which comes after it: torn from that, the paint found no outline, and erasers of artwork took nothing away.
static bool clears(const DsDraw*d,size_t q,size_t end){while(q<end&&d[q].kind==6)q++;return q<end&&d[q].kind<4&&(d[q].row>>30&1);}
/// Puts back what was there (s.bef) outside the outline that `x` is kept within, in the box `r`.
static void outside(Set&s,const Con&c,const DsDraw&x,id<MTLTexture>to,Box r){if(!s.msk){s.msk=tex(s.w,s.h,PF,1,false);s.mskK=0;}uint32_t own[4]={x.start,x.count,x.ver,1};uint64_t k=hash(c.k,48,hash(own,16));
 if(k!=s.mskK){s.mskK=k;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:passMs(s,s.msk,true)];winding(e,vbS,x.start,x.count,c);[e setDepthStencilState:dIns];[e setStencilReferenceValue:0];quad(e,pOne);[e endEncoding];}
#if TARGET_OS_SIMULATOR
 id<MTLTexture>u=soFar(to);
#endif
 id<MTLRenderCommandEncoder>e=onto(to,true,r);
#if TARGET_OS_SIMULATOR
 [e setFragmentTexture:u atIndex:3];
#endif
 [e setScissorRect:rect(r)];[e setFragmentTexture:s.bef atIndex:0];[e setFragmentTexture:s.msk atIndex:1];quad(e,pBack);[e endEncoding];}
/// The outline before draw `q`.
static size_t maskAt(const DsDraw*d,size_t q){while(q>0&&d[q].kind!=8)q--;return q;}
static void plain(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t b,id<MTLTexture>to,bool keep);static float costOf(const DsDraw&x,const float*m,const Set&s);static bool aside(const DsDraw&x,const float*m,const Set&s);
/// A group of one stroke that mixes with what is under it: ver says how (mixed() in shaders.hlsl.h). In one of those nothing begins another.
static bool inSheet;
/// Where a row of such strokes ends that can be painted on one sheet: the same way, next to each other in the list, and none over another. As sheetRow() in win/ground.h.
static size_t sheetRow(const Set&s,const float*m,const DsDraw*d,size_t q,size_t end){auto past=[&](size_t i){return std::min(end,i+1+(size_t)d[i].count);};size_t z=past(q);Box v;if(!d[q].ver||d[q].src||!worldBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,3,s,v))return z;std::vector<Box>o{v};
 while(z<end&&o.size()<64&&d[z].kind==GROUND&&d[z].ver==d[q].ver&&!d[z].src&&z+1+(size_t)d[z].count<=end){if(!worldBox(m,d[z].x0,d[z].y0,d[z].x1,d[z].y1,3,s,v)){z=past(z);continue;}for(const Box&b:o)if(!meet(b,v).empty())return z;o.push_back(v);z=past(z);}return z;}
/// Where the strokes of such a row lie.
static Box sheetBox(const Set&s,const float*m,const DsDraw*d,size_t q,size_t z){Box r={0,0,0,0},v;for(;q<z;q+=1+(size_t)d[q].count)if(worldBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,4,s,v))r=join(r,v);return meet(r,meet({0,0,s.w,s.h},only));}
/// Lays such a sheet on `to` in way `how`, in the box `r`.
static void layMixed(id<MTLTexture>to,id<MTLTexture>sheet,uint32_t how,Box r){if(r.empty())return;
#if TARGET_OS_SIMULATOR
 id<MTLTexture>u=soFar(to);
#endif
 id<MTLRenderCommandEncoder>e=onto(to,true,r);
#if TARGET_OS_SIMULATOR
 [e setFragmentTexture:u atIndex:3];
#endif
 const float k[16]={1,(float)how};[e setFragmentBytes:k length:64 atIndex:2];[e setScissorRect:rect(r)];[e setFragmentTexture:sheet atIndex:0];quad(e,pMixed);[e endEncoding];}
/// Draws d[a..b) on `to`; `keep` leaves what is there underneath.
static void run(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t b,id<MTLTexture>to,bool keep){size_t q=a;while(q<b){size_t e=q;if(d[q].kind==8){q++;continue;}
  // A group with its own ground is painted on a sheet of its own and laid down in one go: what stays inside paint, rubs out or smudges in it knows nothing of what lies under it.
  if(d[q].kind==GROUND){if(inSheet){q++;continue;}const uint32_t how=d[q].ver;size_t z=sheetRow(s,m,d,q,b);Box r=meet({0,0,s.w,s.h},only),v;if(!r.empty()&&worldBox(m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,204,s,v)){if(!keep){id<MTLRenderCommandEncoder>o=onto(to,false);[o endEncoding];keep=true;}
    id<MTLTexture>__strong&own=to==s.own?s.own2:s.own;if(!own)own=tex(s.w,s.h,PF,1,false);const double was=sheet_;const size_t at=layerAt;const bool in_=inSheet;inSheet=how!=0;sheet_=0;layerAt=q+1;run(s,c,m,d,q+1,z,own,false);layerAt=at;sheet_=was;inSheet=in_;if(how)layMixed(to,own,how,sheetBox(s,m,d,q,z));else{id<MTLRenderCommandEncoder>o=onto(to,true,r);[o setScissorRect:rect(r)];[o setFragmentTexture:own atIndex:0];quad(o,pOver);[o endEncoding];}}q=z;continue;}
  bool in=d[q].more&2;while(e<b&&d[e].kind!=GROUND&&(in?d[e].kind!=8&&(d[e].more&2):!(d[e].more&2)))e++; // the outline of what comes next may be among the plain ones: it is skipped there
  if(!in){plain(s,c,m,d,q,e,to,keep);keep=true;q=e;continue;}
  Box r={0,0,0,0},v;for(size_t i=q;i<e;i++)if(d[i].count&&worldBox(m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,0,s,v))r=join(r,meet(grown(v,d[i].kind==4?padOf(d[i].row,zoom(m)):0),meet({0,0,s.w,s.h},only)));
  if(!r.empty()){if(!keep){id<MTLRenderCommandEncoder>o=onto(to,false);[o endEncoding];keep=true;}if(!s.bef)s.bef=tex(s.w,s.h,PF,1,false);id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];MTLOrigin z=MTLOriginMake(r.x0,r.y0,0);[o copyFromTexture:to sourceSlice:0 sourceLevel:0 sourceOrigin:z sourceSize:MTLSizeMake(r.x1-r.x0,r.y1-r.y0,1)toTexture:s.bef destinationSlice:0 destinationLevel:0 destinationOrigin:z];[o endEncoding];
   plain(s,c,m,d,q,e,to,true);outside(s,c,d[maskAt(d,q)],to,r);}
  q=e;}
 if(!keep){id<MTLRenderCommandEncoder>e=onto(to,false);[e endEncoding];}}
/// All that is there so far turns into grain. It goes over the whole picture: paint that was moved out of its box later is part of it too.
static void burn(Set&s,const Con&c,const DsDraw&x,id<MTLTexture>to){if(grV.size()<=255||!grV[255])return;Box r=meet({0,0,s.w,s.h},only);if(r.empty())return;if(!s.tmp)s.tmp=tex(s.w,s.h,PF,1,false);
 id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:to sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.tmp destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];
 const DsShape&q=rows()[x.row&0x3fffffff];float k[16]={q.c1[0],q.c1[1],q.scale,q.angle,q.c1[2],q.c1[3],q.amount,0,0,0,0,0,q.c0[0],q.c0[1],q.c0[2],q.c0[3]};id<MTLRenderCommandEncoder>e=onto(to,true);[e setScissorRect:rect(r)];[e setFragmentBytes:&c length:sizeof c atIndex:1];[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentTexture:s.tmp atIndex:0];[e setFragmentTexture:grV[255]atIndex:4];quad(e,pBurn);[e endEncoding];}
static void plain(Set&s,const Con&c,const float*m,const DsDraw*d,size_t a,size_t b,id<MTLTexture>to,bool keep){size_t q=a;
 // Paint that stays inside what is there: with nothing there, there is nothing to stay in.
 // The second tip of a stroke goes with the first. When the row of strokes was cut between the two, for its buffers were large, it was counted as if it were painted once more:
 // up to 55M that took no time, and the chip was taken for far faster than it is.
 while(q<b){if(d[q].kind==8||d[q].kind==5){q++;continue;}if(work>slice())breathe();if(d[q].src!=1)work+=std::max(0.f,costOf(d[q],m,s)-(d[q].kind==7?d[q].count*4000.f:0)); /* one out of sight costs nothing, and what is taken off here went below that: the chip was then taken for far slower than it is */ if((d[q].more&1)&&!keep){id<MTLRenderCommandEncoder>e=onto(to,false);[e endEncoding];keep=true;}
  if(d[q].kind==9){if(keep)burn(s,c,d[q],to);q++;continue;}
  if(d[q].kind==7){if(!keep){id<MTLRenderCommandEncoder>e=onto(to,false);[e endEncoding];keep=true;}mixStroke(s,c,m,d,q,to);unload();q++;continue;}
  if(d[q].kind<4||d[q].kind==6){size_t e=q;bool zap=clears(d,q,b);while(e<b&&(d[e].kind<4||d[e].kind==6)&&(d[e].more&1)==(d[q].more&1)&&clears(d,e,b)==zap)e++;bool any=false;Box r;for(size_t i=q;i<e&&!any;i++)any=d[i].count&&worldBox(m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,0,s,r);
   if(any&&zap&&!keep){id<MTLRenderCommandEncoder>o=onto(to,false);[o endEncoding];keep=true;}/* laid only where they are: a strip of a few lines went over the whole screen twice, and fourteen of those in one frame took longer than all the paint in it */ const Box in=keep&&any?meet(boxOf(s,m,d,q,e),only):Box{0,0,0,0};if(keep&&in.empty())any=false;if(any){if(keep&&!s.tmp)s.tmp=tex(s.w,s.h,PF,1,false);shapes(s,c,m,d,q,e,keep?s.tmp:to,in);if(keep){id<MTLRenderCommandEncoder>o=onto(to,true,in);[o setScissorRect:rect(in)];[o setFragmentTexture:s.tmp atIndex:0];quad(o,zap?pZap:d[q].more&1?pAtop:pOver);[o endEncoding];}keep=true;}q=e;continue;}
  std::vector<Stroke>v;size_t mem=0;while(q<b&&(d[q].kind==4||d[q].kind==5)&&v.size()<64&&mem<(48u<<20)){if(d[q].kind==5||!d[q].count||aside(d[q],m,s)){q++;continue;}if(!v.empty()){if(work>slice())break;if(d[q].src!=1)work+=costOf(d[q],m,s);}const DsDraw*y=q+1<b&&d[q+1].kind==5&&d[q+1].count?&d[q+1]:nullptr;Stroke o;if(prepare(s,c,m,d[q],y,o)){for(const Part*p:{&o.a,&o.b,&o.c,&o.d})if(p->p)mem+=p->p->bytes();v.push_back(std::move(o));}q++;}
  if(v.empty())continue;Box all={0,0,0,0};for(auto&o:v)for(const Box&q:o.cells)all=join(all,q);id<MTLRenderCommandEncoder>e=onto(to,keep,all);for(auto&o:v){
#if TARGET_OS_SIMULATOR
   if(o.own){[e endEncoding];id<MTLTexture>u=soFar(to);e=onto(to,true);[e setFragmentTexture:u atIndex:3];}
#endif
   cover(e,o.own?pCovB:pCov,o,c,o.cells.data(),o.cells.size());}[e endEncoding];keep=true;v.clear();unload();}
 if(!keep){id<MTLRenderCommandEncoder>e=onto(to,false);[e endEncoding];}}
#include "water.h"
static Item item(const DsDraw*d,size_t q){const DsDraw&x=d[q];if(x.kind==7)return{keyOf(d,q),{x.x0,x.y0,x.x1,x.y1},true,true};if(x.kind==2||x.kind==6){Item o;if(wetItem(x,o))return o;}uint32_t k[5]={x.kind,x.start,x.count,x.row,x.ver};uint64_t h=hash(k,20);if(x.kind!=8&&x.kind!=GROUND)h=hash(&rows()[x.row&0x3fffffff],sizeof(DsShape)*6,h); /* a mask has no look: row 0 is the brush in hand */
 return{x.kind==4||x.kind==5?h*31+gens(x.row):h,{x.x0,x.y0,x.x1,x.y1},x.kind==9||x.kind==GROUND};}
static void note(LState&z,const DsDraw*d,size_t a,size_t k){z.it.resize(std::min(z.it.size(),k-a));for(size_t q=a+z.it.size();q<k;q++)z.it.push_back(item(d,q));z.made=lostN+1;}
/// The same things in another order: which of them went elsewhere. All others lie as they did, so only where these are anything changed.
/// `a`, `b`: the ids of before and now, sorted.
static bool stirred(const std::vector<Item>&was,const std::vector<Item>&now,const std::vector<uint64_t>&a,const std::vector<uint64_t>&b,std::vector<Item>&o){
 std::vector<size_t>u,v;for(size_t i=0;i<was.size();i++)if(std::binary_search(b.begin(),b.end(),was[i].id))u.push_back(i);for(size_t i=0;i<now.size();i++)if(std::binary_search(a.begin(),a.end(),now[i].id))v.push_back(i);if(u.size()!=v.size())return false;
 // The third of a kind stays the third of its kind.
 auto by=[](const std::vector<Item>&x){return[&x](size_t i,size_t j){int d=x[i].id!=x[j].id?0:memcmp(x[i].b,x[j].b,16);return x[i].id!=x[j].id?x[i].id<x[j].id:d?d<0:i<j;};};std::vector<size_t>p=u,q=v;std::sort(p.begin(),p.end(),by(was));std::sort(q.begin(),q.end(),by(now));std::vector<size_t>at(now.size());for(size_t i=0;i<p.size();i++){if(was[p[i]].id!=now[q[i]].id||memcmp(was[p[i]].b,now[q[i]].b,16))return false;at[q[i]]=p[i];}
 // The longest row that kept its order.
 std::vector<size_t>end,back(now.size(),SIZE_MAX);for(size_t i:v){auto e=std::lower_bound(end.begin(),end.end(),at[i],[&](size_t j,size_t x){return at[j]<x;});if(e!=end.begin())back[i]=*(e-1);if(e==end.end())end.push_back(i);else*e=i;}
 std::vector<bool>keep(now.size(),false);for(size_t i=end.empty()?SIZE_MAX:end.back();i!=SIZE_MAX;i=back[i])keep[i]=true;for(size_t i:v)if(!keep[i])o.push_back(now[i]);return true;}
#include "rub.h"
/// What part of the screen differs from the last picture of a layer. False when that can't be told. `rub`: only what lies in there of what changed; `*whole` is then all of it.
static bool differs(const Set&s,LState&z,const float*m,const DsDraw*d,size_t a,size_t k,Box&o,const float*rub=nullptr,Box*whole=nullptr){Box in={0,0,0,0};if(rub){*whole={0,0,0,0};if(worldBox(m,rub[0],rub[1],rub[2],rub[3],6,s,in))in=grown(in,2);else in={0,0,0,0};}if(z.made!=lostN+1)return false;std::vector<Item>now;now.reserve(k-a);for(size_t q=a;q<k;q++)now.push_back(item(d,q));std::vector<uint64_t>p,q;for(auto&i:z.it)p.push_back(i.id);for(auto&i:now)q.push_back(i.id);std::sort(p.begin(),p.end());std::sort(q.begin(),q.end());o={0,0,0,0};
 std::map<uint64_t,uint32_t>wetWas,wetNow;for(auto&i:z.it)if(i.pool>=0)wetWas[i.dry]=i.gen;for(auto&i:now)if(i.pool>=0)wetNow[i.dry]=i.gen;
 auto add=[&](const Item&i,bool all=false){Box r;if(!worldBox(m,i.b[0],i.b[1],i.b[2],i.b[3],4,s,r))return;r=meet(grown(r,4),{0,0,s.w,s.h});
  if(i.pool>=0&&!all){auto a=wetWas.find(i.dry),b=wetNow.find(i.dry);float w[4];if(a!=wetWas.end()&&b!=wetNow.end()&&waterBox(i,a->second,b->second,w)){Box v;if(!worldBox(m,w[0],w[1],w[2],w[3],3,s,v))return;r=meet(r,v);if(r.empty())return;}}
  if(rub){*whole=join(*whole,r);if((!i.all||(i.mix&&lending))&&!all)r=meet(r,in);}o=join(o,r);};std::vector<uint64_t>u,v;for(auto&i:z.it)if(std::binary_search(q.begin(),q.end(),i.id))u.push_back(i.id);else add(i);for(auto&i:now)if(std::binary_search(p.begin(),p.end(),i.id))v.push_back(i.id);else add(i);if(u!=v){std::vector<Item>w;if(!stirred(z.it,now,p,q,w))return false;for(auto&i:w)add(i,true);}z.it=std::move(now);return true;}
/// Whether a stroke stays clear of the part of the screen that is being painted.
static bool aside(const DsDraw&x,const float*m,const Set&s){if(const Area*g=x.row>>31?nullptr:areaOf(x,m,s))if(g->box.empty()||meet(grown(g->box,2),only).empty())return true;if(only.x1>=(1<<19)||x.src==1)return false;Box r;int p=padOf(x.row,zoom(m))+8;return!worldBox(m,x.x0,x.y0,x.x1,x.y1,p,s,r)||meet(grown(r,p),only).empty();}
/// Rough GPU work for a draw, in shaded pixels.
static float costOf(const DsDraw&x,const float*m,const Set&s){Box r;if(x.kind==8)return 0;if(x.kind==GROUND)return x.ver&&worldBox(m,x.x0,x.y0,x.x1,x.y1,0,s,r)?(float)s.w*s.h*.5f:0; /* a sheet is wiped as a whole */if(Half*h=halfOf(s))if(h->full&&((x.kind==4&&h->key==halfKey(s,m,x))||(x.kind==5&&h==&half[5]&&h->dual)))return 2e4f;if(x.kind==5&&&s==pieces&&twoLaid==x.start+1ull)return 2e4f; /* painted already, in a piece the second tip too */if(!worldBox(m,x.x0,x.y0,x.x1,x.y1,0,s,r))return 0;if(x.kind==9)return(float)s.w*s.h*4;if(x.kind<4||x.kind==6)return x.count*(x.kind==1?4.f:30.f)+(float)(r.x1-r.x0)*(r.y1-r.y0)*.3f;if(only.x1<(1<<19)){if(x.kind==4&&x.row>>31){if(aside(x,m,s))return 0;}else r=meet(r,grown(only,8));if(r.empty())return 0;} /* relief needs all of its stroke */ float z=zoom(m);z*=z;float all=std::max(1.f,(x.x1-x.x0)*(x.y1-x.y0)*z),in=(float)(r.x1-r.x0)*(r.y1-r.y0);if(const Area*g=x.row>>31?nullptr:areaOf(x,m,s)){in=(float)insideOf(*g,r);if(in<=0)return 0;} /* only where the area is that it is kept in */ return x.cost*256.f*z*(x.kind==4?tipFill(x.row):1)*std::min(1.f,in/all)+x.count*20.f+in+20000+(x.kind==7?in+x.count*4000.f:0);}
// Rows that take a pixel of view `now` to the same spot in view `was`.
static void warp(const float*was,const float*now,float*o){float det=now[0]*now[4]-now[1]*now[3],a=now[4]/det,b=-now[1]/det,c=-now[3]/det,d=now[0]/det;for(int i=0;i<2;i++){const float*w=was+i*3;float p=w[0]*a+w[1]*c,q=w[0]*b+w[1]*d;o[i*4]=p;o[i*4+1]=q;o[i*4+2]=w[2]-p*now[2]-q*now[5];o[i*4+3]=0;}}
#if TARGET_OS_IPHONE
static const float BUDGET=8e6f;
#else
static const float BUDGET=getenv("DS_SLOW")?8e6f/atof(getenv("DS_SLOW")):8e6f; // DS_SLOW=20 shows what a slow device shows
#endif
/// Whether a picture that went along with the page is painted once more at rest. A Mac has the time, and so has an iPad with an A14, an M1 or newer; an older one keeps it as it is, as it always did, and saves its battery.
static bool exact(){static const bool v=fixedSpeed>0?fixedSpeed>=1e6f:!TARGET_OS_IPHONE||[D supportsFamily:MTLGPUFamilyApple7];return v;}
static bool asHand; // scene() is at a part of a layer that is in the hand, see hand.h
/// What one frame may do besides what is under the pen.
/// With the hand off the screen a frame may take a little longer: what is still blurred gets sharp sooner.
/// Never more than this, however fast the chip seems: what a stroke costs is a guess. It goes by the kind of chip: 8 million for all was a quarter of what an iPad with an M chip does in the
/// time of one picture, so that got sharp no sooner than one of 2018. A Mac is given 64 million.
static float most_(){
#if TARGET_OS_IPHONE
 static const float v=[D supportsFamily:MTLGPUFamilyApple7]?3.2e7f:[D supportsFamily:MTLGPUFamilyApple5]?1.6e7f:8e6f;
#else
 static const float v=fixedSpeed<=0?6.4e7f:fixedSpeed>=1e6f?3.2e7f:fixedSpeed>=4.5e5f?1.6e7f:8e6f;
#endif
 return v;}
static const float AT_REST=TARGET_OS_IPHONE||fixedSpeed>0?22:14; // ms of paint in a picture once nobody touches anything: a Mac is fast enough to stay within one picture of the screen then too
static bool letGo=false; // the fingers moved the view and are off the glass since: nobody waits for an answer, so it need not be found out that nothing comes
/// How long the screen shows one picture, in ms. While somebody is busy with the page paint gets what such a time leaves beside the rest of a picture: 9 ms on a screen of 60 Hz, less on a faster one,
/// where a picture that took 9 came too late every time. DS_HZ says it for tests.
static std::atomic<float>picMs{getenv("DS_HZ")?1000.f/std::max(1,atoi(getenv("DS_HZ"))):16.7f};
static float busyMs(){const float p=picMs;return p>15?9.f:std::clamp(p*.9f-restMs,3.f,9.f);}
/// The time until the next picture as the system tells it: an iPad and some Macs change their rate as they go.
static void tickOf(double ms){if(ms>2&&ms<40){float o=picMs;picMs=o+((float)ms-o)*.2f;}}
static float budget(bool pen){float v=pace();return v>0?std::clamp(v*(pen?1.5f:letGo||nowms()-lastEv>250?AT_REST:busyMs()),pen?5e4f:3e5f,most_()):BUDGET*(pen?1:8);}
static Half*halfOf(const Set&s){return &s==baseSet?&half[6]:asHand?&half[4]:&s==&M?&half[0]:&s==&N?&half[1]:&s==&K?&half[2]:&s==&A?&half[3]:&s==pieces?&half[5]:nullptr;}
/// Layers as they looked a moment ago: undo and redo then swap a picture instead of painting a layer again. Told apart by everything that is on them.
struct Past{id<MTLTexture>t;uint64_t key;std::vector<Item>it;size_t n;uint64_t used;bool moved;};static std::vector<Past>past;static uint64_t pastNo;
static uint64_t pastKey(const std::vector<Item>&v,const float*m,const Set&s){uint64_t h=hash(m,24,(uint64_t)s.w<<32|(uint32_t)s.h);for(auto&i:v)h=(h^i.id)*1099511628211ull;return h|1;}
static size_t pastMost(){return lean?0:
#if TARGET_OS_IPHONE
 os_proc_available_memory()<(700u<<20)?1:4;
#else
 4;
#endif
}
/// Keeps the picture of a layer before it changes. Only finished ones, and only of what takes a while to paint.
static void keep(const Set&s,int t,float est){const LState&z=s.ls[t];if(&s!=&M||!z.ok||z.soft||!z.over.empty()||rubs[t].rough()||z.it.size()!=z.n||!z.n||!s.ly[t]||est<(pace()>0?pace()*4:2e6f))return;uint64_t k=pastKey(z.it,z.m,s);for(auto&p:past)if(p.key==k){p.used=++pastNo;return;}
 size_t most=pastMost();if(!most){past.clear();return;}id<MTLTexture>x=nil;while(past.size()>=most){auto i=std::min_element(past.begin(),past.end(),[](const Past&a,const Past&b){return a.used<b.used;});if((int)i->t.width==s.w&&(int)i->t.height==s.h)x=i->t;past.erase(i);}
 if(!x)x=tex(s.w,s.h,PF,1,true);if(!x)return;id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.ly[t] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:x destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];past.push_back({x,k,z.it,z.n,++pastNo,z.moved});}
/// Whether a layer that was said to have changed is what its picture shows after all: undo says so of every layer.
static bool sameAs(const LState&z,const DsDraw*d,size_t a,size_t k){if(z.made!=lostN+1||!z.over.empty()||!z.over2.empty()||z.it.size()!=k-a)return false;for(size_t q=a;q<k;q++)if(item(d,q).id!=z.it[q-a].id)return false;return true;}
/// Puts one back when the layer is again what it was; the picture there was is kept in its place, for the way back. True when it did.
static bool again_(Set&s,int t,const float*m,const DsDraw*d,size_t a,size_t k){if(&s!=&M||past.empty())return false;std::vector<Item>now;for(size_t q=a;q<k;q++)now.push_back(item(d,q));uint64_t key=pastKey(now,m,s);for(auto&p:past)if(p.key==key&&(int)p.t.width==s.w&&(int)p.t.height==s.h){p.used=++pastNo;LState&z=s.ls[t];
  bool whole=z.ok&&!z.soft&&z.over.empty()&&z.n&&z.it.size()==z.n;const bool moved=p.moved;if(whole){p.moved=z.moved;std::swap(p.t,s.ly[t]);p.key=pastKey(z.it,z.m,s);p.it=z.it;p.n=z.n;for(auto q=past.begin();q!=past.end();)if(&*q!=&p&&q->key==p.key){p.used=0;break;}else++q;}
  else{id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:p.t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.ly[t] destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];}
  z.it=std::move(now);z.n=k-a;z.made=lostN+1;memcpy(z.m,m,24);z.ok=true;z.soft=0;z.moved=moved;z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t]=true;if(s.job==t)s.job=-1;return true;}return false;}
#include "blend_lay.h"
#include "hand.h"
/// A job takes many frames, and a stroke it painted already can move in the meantime. It remembers what it painted, where that lay then: with the
/// list of now for it nobody would ever know that something is left at the old place.
/// Whether nothing but water moved in what is painted so far of the layer that is at hand.
static bool flows(const Set&s,const float*m,const DsDraw*d,size_t a,size_t k){if(s.part||s.jobCell||s.jobHalf||memcmp(s.jobM,m,24)||s.jobAt>k-a)return false;if(s.jobAt&&s.jobIt.size()!=s.jobAt)return false;
 for(size_t i=0;i<s.jobAt;i++){const Item n=item(d,a+i);const Item&w=s.jobIt[i];if(n.id!=w.id&&(n.pool<0||w.pool<0||n.dry!=w.dry))return false;}return true;}
static void painted(Set&s,const DsDraw*d,size_t a,size_t e){if(!s.jobAt)s.jobIt.clear();if(s.jobIt.size()==s.jobAt)for(size_t q=a+s.jobAt;q<e;q++)s.jobIt.push_back(item(d,q));s.jobAt=e-a;}
#include "portions.h"
/// Lines that were being painted strip by strip changed meanwhile, as water does that runs, and were begun anew: where the first strips lie they are there twice. They count as strokes that are
/// gone, so that place is painted again. Only a layer that was painted as a whole did that: where new strokes were laid on it, or a part was painted again, watercolour stayed too dark.
static void twice(Set&s,LState&z,int t,bool&wait){if(s.lost.empty())return;s.dirt[t]=1;wait=true;z.it.insert(z.it.end(),s.lost.begin(),s.lost.end());z.n=z.it.size();s.lost.clear();}
/// Brings the layers up to date and stacks them in s.ac. Work beyond `left` pixels waits for later frames; the old picture keeps showing.
// ---- The large picture: every layer once more, large and without the view, made while nothing else goes on. Whatever the view,
// a layer is then shown from it instead of being painted again: smudging and mixing would cost seconds on a slow device.
static int turnOf=0; // whose turn it is to be painted: the least of what tells how far a layer is
/// Water on top of a layer is painted apart from it. A smudge under the pen takes up what the layer shows, and only that lies under it: as long as there is one the water belongs to the layer,
/// or all of it was gone from the page until the pen was lifted. [k,b): what is painted apart. Returns where that begins then. As in native/host_win.cpp.
static size_t underSmudge(const DsDraw*d,size_t k,size_t b){bool rubs=false;for(size_t q=k;q<b&&!rubs;q++)rubs=d[q].kind==7&&d[q].src==1;if(rubs)while(k<b&&d[k].src==2)k++;return k;}
static size_t settled(const DsLayer&l,const DsDraw*d,size_t nd,bool main){size_t a=l.first,k=std::min<size_t>(a+l.count,nd);while(k>a&&(main?d[k-1].src:d[k-1].src==1))k--;if(main)k=underSmudge(d,k,std::min<size_t>(a+l.count,nd));return k-a;}
#include "crop.h"
static bool ready(const DsLayer&l,const DsFrame&f,const DsDraw*d,size_t nd,size_t n,bool any=false){if(asHand)return false;int t=l.tex%MAXL;const LState&z=K.ls[t];if(!K.w||!hasK(t)||!z.ok||z.n!=n||K.dirt[t]||l.dirty||(!any&&zoom(f.m)>zoom(bigM)*1.05f))return false;
 if(moving)return true;Box all={0,0,K.w,K.h},scr={0,0,M.w,M.h};for(size_t q=l.first;q<l.first+n;q++){Box v,o;if(!worldBox(f.m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,0,M,v)||meet(v,scr).empty())continue;float x0=d[q].x0*bigM[0]+bigM[2],y0=d[q].y0*bigM[4]+bigM[5],x1=d[q].x1*bigM[0]+bigM[2],y1=d[q].y1*bigM[4]+bigM[5];(void)o;if(x0<all.x0-2||y0<all.y0-2||x1>all.x1+2||y1>all.y1+2)return false;}return true;}
#include "stack.h"
#include "live.h"
#include "printed_live.h"
#include "view.h"
#include "cells.h"
#include "flat.h"
static int lastLive=-1; // the layer the pen drew on last: it stays whole
#include "tiles.h"
static void scene(Set&s,const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,bool force,float left){if(force&&!noFlat&&s.file)return flat(s,f,l,nl,d,nd);const float most=left;if(!asHand)wholeFrame=left;std::vector<Box>bits;bool few=false;
 // A layer without paint needs no picture, and a hidden or deleted one only the one its thumbnail shows.
 std::vector<DsLayer>L(l,l+nl);bool has[MAXL]={};for(auto&q:L){if(!q.count)q.visible=0;has[q.tex%MAXL]|=q.count&&(q.visible||&s==&M);}l=L.data();if(&s==&M&&!force)wakeGone(has,l,nl,nd);if(!force)joined(s,f,l,nl,d,nd);for(int t=0;t<MAXL&&!asHand;t++)if(!has[t]&&(s.ly[t]||(&s==&K&&hasK(t)))&&s.job!=t){if(!force)shelve(s,t);s.ly[t]=nil;if(&s==&K)cutK[t]=Cut{};s.ls[t].ok=false;}
 if(&s==&M)for(int t=0;t<MAXL;t++)if(!has[t])packM[t]=Pack{};if(&s==&N)for(int t=0;t<MAXL;t++)if(!has[t])packN[t]=Pack{};
 static size_t had[MAXL];
 Con c=con(s,f,false);bool main=&s==&M||asHand,liveOver=false,liveMixing=false;int liveAt=-1;Box lb={0,0,0,0},scr={0,0,s.w,s.h};bool once=false;bool&wait=asHand?handOne:&s==&N?behind:&s==&K||&s==&A?later:main?pending:once; // a picture for a file never waits for the screen
 if(main||&s==&N||&s==&K||&s==&A)wait=false;const int turnWas=&s==&M?turnOf:0;int turnNext=1<<20;if(&s==&M)liveSlot=0;int lifted=main?s.lvAt:-1;s.lvAt=-1;
 // A layer that was half painted and is gone now, with another drawing for one, must not keep the others waiting.
 if(s.job>=0&&!asHand){bool there=false;for(size_t i=0;i<nl;i++)there|=l[i].visible&&(int)(l[i].tex%MAXL)==s.job;if(!there)s.job=-1;}
 for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;LState&z=s.ls[t];if(!l[i].visible){if(&s!=&M)z.ok=false;else if(l[i].dirty)s.dirt[t]=1; /* hidden: its picture is as good when it is shown again */continue;}
  if(&s==&K&&!K.ly[t]&&hasK(t)){size_t a=l[i].first,k=std::min<size_t>(a+l[i].count,nd);while(k>a&&d[k-1].src==1)k--;if(z.ok&&z.n==k-a&&!memcmp(z.m,f.m,24)&&((!l[i].dirty&&!K.dirt[t])||sameAs(z,d,a,k))){K.dirt[t]=0;continue;} /* undo says of every layer that it changed */ wholeK(t);}
  if(&s==&M&&cutRests(l[i],f,d,nd,force,wait,had[t]))continue;if(&s==&N&&restsN(l[i],f,d,nd))continue;
  // The large pictures are made one after the other, for each is cut down to its paint as soon as it is done. All at once they were the most memory the app ever took.
  if(&s==&K&&!force&&!K.ly[t]){int whole=0;for(auto y:K.ly)whole+=y!=nil;if(wait||whole>2){wait=true;continue;}}
  if(!s.ly[t]){if(&s==&M&&cutSpareM){s.ly[t]=cutSpareM;cutSpareM=nil;}else s.ly[t]=tex(s.w,s.h,PF,1,true);id<MTLRenderCommandEncoder>e=onto(s.ly[t],false);[e endEncoding];z.ok=false;memcpy(z.m,f.m,24);s.mip[t]=true;}
  size_t a=l[i].first,b=std::min<size_t>(a+l[i].count,nd),k=b;while(k>a&&(main?d[k-1].src:d[k-1].src==1))k--;if(main&&!toCome)k=underSmudge(d,k,b);layerAt=a;layerEnd=toCome?nd:k;size_t n=k-a;bool put=t==lifted&&n>had[t];if(main)had[t]=n; /* the live picture goes on the layer once, when its stroke has become part of it: not while the pen still draws */ const bool late=s.dirt[t]||s.job==t;bool dirty=l[i].dirty||s.dirt[t];s.dirt[t]=0;if(!dirty&&!force&&(&s==&M||&s==&N)&&!asHand&&z.ok&&!z.soft&&n>z.n&&z.it.size()==z.n&&!memcmp(z.m,f.m,24)&&crossed(d,a,a+z.n,k))dirty=true; /* see printed.h */ const float*rub=&s==&M?rubbing(z,t,l[i].dirty,late,f.m,force):nullptr;lending=rub&&dirty&&lend(d,a,k);
  if(dirty&&(&s==&N||&s==&K)&&!z.ok&&s.job==t){s.dirt[t]=1;dirty=false;} // the first small picture is finished before it is brought up to date
  // Another view than the picture shows: that is put aside, and when this one was seen before its own picture comes back.
  if(&s==&M&&!force&&pace()>0&&z.ok&&memcmp(z.m,f.m,24)){if(!z.soft){float est=0;for(size_t q=a;q<k;q++)est+=costOf(d[q],f.m,s);stow(s,t,f.m,est);}if(!moving&&haveOld(t)){auto now=itemsOf(d,a,k);if(seenAgain(s,t,f.m,now,itemsKey(now)))dirty=false;}}
  // The canvas was only shifted: the picture goes along, and just the strips that came into sight are painted.
  static const bool noShift=getenv("DS_NOSHIFT");bool queued=false; // it could be shifted, but another layer is being painted right now
  if(!noShift&&main&&!force&&!moving&&pace()>0&&z.ok&&!z.soft&&z.over.empty()&&z.made==lostN+1&&z.it.size()==z.n&&!memcmp(z.m,f.m,8)&&!memcmp(z.m+3,f.m+3,8)&&(z.m[2]!=f.m[2]||z.m[5]!=f.m[5])){
   float ex=f.m[2]-z.m[2],ey=f.m[5]-z.m[5];int dx=(int)lroundf(ex),dy=(int)lroundf(ey);if(fabsf(ex-dx)<.02f&&fabsf(ey-dy)<.02f&&abs(dx)<s.w*3/4&&abs(dy)<s.h*3/4){if(s.job==t)s.job=-1;queued=s.job>=0;if(s.job<0){
     if(!s.back)s.back=tex(s.w,s.h,PF,1,true);int W=s.w-abs(dx),H=s.h-abs(dy);{id<MTLRenderCommandEncoder>e=onto(s.back,false);[e endEncoding];}id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.ly[t] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(std::max(0,-dx),std::max(0,-dy),0)sourceSize:MTLSizeMake(W,H,1)toTexture:s.back destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(std::max(0,dx),std::max(0,dy),0)];[o endEncoding];std::swap(s.back,s.ly[t]);z.moved=exact();
     memcpy(z.m,f.m,24);Box v=dx>0?Box{0,0,dx,s.h}:dx<0?Box{s.w+dx,0,s.w,s.h}:Box{0,0,0,0},h=dy>0?Box{0,0,s.w,dy}:dy<0?Box{0,s.h+dy,s.w,s.h}:Box{0,0,0,0};z.over=v.empty()?h:v;z.over2=v.empty()?Box{0,0,0,0}:h;z.bare=true;
     if(ready(l[i],f,d,nd,n,true)){z.bare=false;float w[16]={1};w[3]=1;warp(bigM,f.m,w+4);if(K.mip[t]){mips(K.ly[t]);K.mip[t]=false;}id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);if(showK(e,t,w))for(Box b:{v,h})if(!b.empty()){[e setScissorRect:rect(b)];quad(e,pFine);}[e endEncoding];if(haveOld(t)){uint64_t key=itemsKey(z.it);for(Box b:{v,h})if(!b.empty())standIns(s,t,f.m,key,zoom(bigM),b);}} // and what is sharper than that from views seen before
     s.mip[t]=true;dirty=true;}}}
  bool part=false,here=z.ok&&!z.soft&&!memcmp(z.m,f.m,24);
  if(main&&!force&&!splits.empty()&&(dirty||!z.ok||(asHand&&z.soft==2))){if(adopt(s,t,f.m,d,a,k)){dirty=false;if(&s==&M)rubs[t]={};}else if(!asHand&&(comes(l[i],d,a,k)||changing(t))){part=wait=true;dirty=false;s.dirt[t]=1;if(s.job==t)s.job=-1;}}
  if(dirty&&!force&&here&&sameAs(z,d,a,k)){dirty=false;z.n=n;if(s.job==t)s.job=-1;}
  if(dirty&&!force&&main){if(again_(s,t,f.m,d,a,k)){dirty=false;if(&s==&M)rubs[t]={};}else if(!s.part||s.job!=t){float all=0;for(size_t q=a;q<k;q++)all+=costOf(d[q],f.m,s);keep(s,t,all);}}
  // Running water changes it with every step: what is half painted goes on, and where the water is will be painted again after that. Begun anew each time it was never done before the water stood still.
  if(dirty&&!force&&main&&!z.ok&&s.job==t&&(!l[i].dirty||flows(s,f.m,d,a,k))){s.dirt[t]=1;dirty=false;wait=true;}
  // What changed is a part of the layer: that part alone is painted again, behind the scenes when it takes a while. Until then the old picture stays.
  if(dirty&&!force&&main&&here&&pace()>0){if(put&&s.live&&!memcmp(s.lvM,f.m,24)&&s.was.width){id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);if(s.lvO&&s.was.width)[e setScissorRect:rect(meet(grown(rectBox(s.was),4),{0,0,s.w,s.h}))];[e setFragmentTexture:s.live atIndex:0];quad(e,s.lvO?pRaw:pOver);[e endEncoding];s.mip[t].in(rectBox(s.was));z.over=join(z.over,meet(grown({(int)s.was.x,(int)s.was.y,(int)(s.was.x+s.was.width),(int)(s.was.y+s.was.height)},4),scr));}
   std::vector<Item>it=z.it;Box b,all_;if(differs(s,z,f.m,d,a,k,b,rub,&all_)){if(rub)rubs[t].owe=join(rubs[t].owe,all_);std::vector<Item>to=std::move(z.it);z.it=std::move(it);Box next={0,0,0,0};if(b.empty()&&!z.over2.empty()){b=z.over;next=z.over2;}else b=join(b,join(z.over,z.over2));if(!b.empty()){only=b;float est=0;for(size_t q=a;q<k;q++)est+=costOf(d[q],f.m,s);if(est>left){part=wait=true;dirty=false;s.dirt[t]=1;uint64_t key=pastKey(to,f.m,s);
      if(s.job==t&&!(s.part&&s.partK==key&&!memcmp(&s.partB,&b,sizeof b)&&!memcmp(s.jobM,f.m,24)))s.job=-1;
      if(s.job<0&&left>most*.5f){s.job=t;s.band=0;s.in=false;s.lost.clear();s.jobAt=0;s.part=true;s.jobHalf=s.jobCell=false;s.partB=b;s.partK=key;memcpy(s.jobM,f.m,24);if(!s.back)s.back=tex(s.w,s.h,PF,1,true);id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.ly[t] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.back destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];id<MTLRenderCommandEncoder>e=onto(s.back,true,b);[e setScissorRect:rect(b)];quad(e,pZero);[e endEncoding];}
      if(s.job==t&&left>0&&onwards(s,c,f.m,d,a,k,left)){std::swap(s.back,s.ly[t]);z.over=next;z.over2={0,0,0,0};if(next.empty())z.bare=false;s.mip[t].in(b);z.n=n;z.it=std::move(to);s.job=-1;s.dirt[t]=!next.empty();twice(s,z,t,wait);}}
      // Two edges came into sight. This one can be done at once, both together may be too much: then the other follows in the next frame.
      else if(!next.empty()){part=wait=true;dirty=false;s.dirt[t]=1;left-=est;if(s.job==t)s.job=-1;id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);[e setScissorRect:rect(b)];quad(e,pZero);[e endEncoding];run(s,c,f.m,d,a,k,s.ly[t],true);z.over=next;z.over2={0,0,0,0};s.mip[t].in(b);z.n=n;z.it=std::move(to);}
     only={0,0,1<<20,1<<20};}}else z.it=std::move(it);}
  if(dirty&&s.job==t)s.job=-1;if(dirty&&z.ok&&!force&&!memcmp(z.m,f.m,24)){Box b,all_;if(differs(s,z,f.m,d,a,k,b,rub,&all_)){if(rub)rubs[t].owe=join(rubs[t].owe,all_);b=join(b,join(z.over,z.over2));z.over2={0,0,0,0};z.bare=false;if(b.empty()){z.n=n;dirty=false;}else{only=b;float est=0;for(size_t q=a;q<k;q++)est+=costOf(d[q],f.m,s);if(est<=left){left-=est;id<MTLRenderCommandEncoder>e=onto(s.ly[t],true,b);[e setScissorRect:rect(b)];quad(e,pZero);[e endEncoding];run(s,c,f.m,d,a,k,s.ly[t],true);z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t].in(b);z.n=n;dirty=false;}only={0,0,1<<20,1<<20};}}}
  lending=false;if(dirty){z.ok=false;z.it.clear();if(&s==&M)rubs[t]={};}
  bool fits=z.ok&&!memcmp(z.m,f.m,24);
  if(main&&!force&&(!fits||z.soft)&&n>=z.n){float est=0,thick=0;bool grainy=false;for(size_t q=a;q<k;q++){float u=costOf(d[q],f.m,s);est+=u;if(d[q].kind==4&&d[q].row>>31)thick+=u;grainy|=d[q].kind==4||d[q].kind==5;}
   // Textures painted very small lose their light parts; the large picture made smaller keeps them.
   bool light=est<BUDGET*.4f&&est<=left&&!(grainy&&zoom(f.m)<1);
   bool good=!fits&&!queued&&!(light&&!moving)&&ready(l[i],f,d,nd,n),rough=!good&&!fits&&!light&&!moving&&!queued&&pace()>0&&(!z.ok||haveOld(t)||zoom(f.m)>zoom(z.m)*1.4f),large_=rough&&ready(l[i],f,d,nd,n,true);
   // The large picture of a layer that was just drawn on, or of a drawing that was just opened, is not there yet. When a view seen before has all of this one that will do:
   // one layer without anything to show would keep back all others until everything is painted.
   if(rough&&!large_)rough=haveOld(t)&&seenWhole(s,t,f.m,itemsKey(itemsOf(d,a,k)));
   if(good||rough){float w[16]={1};w[3]=1;id<MTLRenderCommandEncoder>e;if(good||large_){warp(bigM,f.m,w+4);if(K.mip[t]){mips(K.ly[t]);K.mip[t]=false;}}e=onto(s.ly[t],false);if((good||large_)&&showK(e,t,w))quad(e,pFine);[e endEncoding];z.over=z.over2={0,0,0,0};z.bare=false;
    s.mip[t]=true;z.n=n;z.it.clear();note(z,d,a,k);memcpy(z.m,f.m,24);z.ok=true;z.moved=false;z.soft=rough?2:1;z.cells=0;z.cut=0;memset(z.has,0,sizeof z.has);z.one=thick>est*.15f;z.half=rough&&(haveOld(t)?standIns(s,t,f.m,itemsKey(z.it),large_?zoom(bigM):zoom(f.m)*1e-3f):zoom(bigM)/zoom(f.m))>.3f; /* half size would hardly be sharper */ if(s.job==t)s.job=-1;fits=true;}
   // What is quick to paint gets painted for real once the view rests.
   else if(fits&&z.soft&&light&&!moving)fits=false;}
  bool fitsV=fits;if(z.soft==2&&main&&!moving)fits=false;
  // The large picture made smaller will do to look at, but it is not what painting gives: that follows, last of all, once nothing is asked for a moment.
  // So does a picture that was moved along.
  if((z.soft==1||(z.moved&&!asHand&&!dirty&&z.over.empty()&&n==z.n))&&fits&&main&&!moving&&!force&&k==b){if(nowms()-lastEv<400||turnWas<200)wait=true;else fits=false;turnNext=std::min(turnNext,200);}
  if(part){}
  else if(!fits||n<z.n||force){float est=0;if(!force)for(size_t q=a;q<k;q++)est+=costOf(d[q],f.m,s);if(!force&&est<=left&&halfOf(s)&&&s!=pieces&&smudgesWait(d,a,k))est=left*1.01f+1;
   if(force||est<=left){left-=est;run(s,c,f.m,d,a,k,s.ly[t],false);z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t]=true;z.n=n;z.it.clear();note(z,d,a,k);memcpy(z.m,f.m,24);z.ok=true;z.soft=0;z.moved=false;if(s.job==t)s.job=-1;}
   else{wait=true;bool hv=&s==&M&&z.soft==2&&fitsV&&pace()>0; /* not asked again in every frame: how fast the chip is goes up and down by three times, and each change threw away what was painted so far, for ever */ static const bool anew=getenv("DS_CUTANEW"); /* for a test: as it was */ if(hv&&(!z.cut||anew))z.cut=est>pace()*150?1:2;hv=hv&&z.cut==1;int turn=(z.soft==1||z.moved)&&fitsV?200:hv?1+(z.half?100:0)+(z.one?CELLN/2:z.cells):0;turnNext=std::min(turnNext,turn);
    if(getenv("DS_TRACE")&&main)printf("JOB t%d at%zu of%zu est%.0fM job%d soft%d half%u/%u\n",t,s.jobAt,n,est/1e6,s.job,z.soft,half[0].at,a+s.jobAt<k?d[a+s.jobAt].count:0);
    // The stroke that was just finished takes a while to be painted for good: until then its last live picture stays on the layer, or it would blink.
    if(put&&s.live&&!memcmp(s.lvM,f.m,24)&&!memcmp(z.m,f.m,24)){id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);if(s.lvO&&s.was.width)[e setScissorRect:rect(meet(grown(rectBox(s.was),4),{0,0,s.w,s.h}))];[e setFragmentTexture:s.live atIndex:0];quad(e,s.lvO?pRaw:pOver);[e endEncoding];s.mip[t].in(rectBox(s.was));}
    if(s.job>=0&&(memcmp(s.jobM,f.m,24)||(s.job==t&&s.part)))s.job=-1;if(s.job==t&&s.jobCell!=hv)s.job=-1;if(hv){cells(s,f,d,a,k,t,left,most,turn<=turnWas);}
    else{if(s.job<0&&left>most*.5f){s.job=t;s.band=0;s.in=false;s.lost.clear();s.jobAt=0;s.part=s.jobHalf=s.jobCell=false;memcpy(s.jobM,f.m,24);if(!s.back)s.back=tex(s.w,s.h,PF,1,true);}
    if(s.job==t&&left>0){if(onwards(s,c,f.m,d,a,k,left)){std::swap(s.back,s.ly[t]);z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t]=true;if(!s.lost.empty()){s.dirt[t]=1;wait=true;s.jobIt.insert(s.jobIt.end(),s.lost.begin(),s.lost.end());s.lost.clear();}checkJob(s,t,f.m,d,a,k);z.it=std::move(s.jobIt);s.jobIt.clear();z.n=z.it.size();z.made=lostN+1;memcpy(z.m,f.m,24);z.ok=true;z.soft=0;z.moved=false;s.job=-1;}}}}}
  else if(n>z.n){float est=0;for(size_t q=a+z.n;q<k;q++)est+=costOf(d[q],f.m,s);if(main&&s.job!=t&&!again_(s,t,f.m,d,a,k)){float all=est;for(size_t q=a;q<a+z.n;q++)all+=costOf(d[q],f.m,s);keep(s,t,all);}
   if(n==z.n){est=0;}bool lay=pace()>0&&halfOf(s)&&(est>left||s.job==t);
   if(!lay){left-=est;run(s,c,f.m,d,a+z.n,k,s.ly[t],true);s.mip[t].in(boxOf(s,f.m,d,a+z.n,k));z.n=n;note(z,d,a,k);}
   else{ // The new stroke is worked out behind the scenes, a bit every frame. What the pen left on the screen stays there until then.
    wait=true;if(s.job>=0&&(s.job!=t||s.part||memcmp(s.jobM,f.m,24)||s.jobAt<z.n))s.job=-1;
    if(s.job<0){s.job=t;s.band=0;s.in=false;s.lost.clear();s.jobAt=z.n;s.part=s.jobHalf=s.jobCell=false;memcpy(s.jobM,f.m,24);if(!s.back)s.back=tex(s.w,s.h,PF,1,true);id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:s.ly[t] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.back destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];}
    if(put&&s.live&&!memcmp(s.lvM,f.m,24)){id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);if(s.lvO&&s.was.width)[e setScissorRect:rect(meet(grown(rectBox(s.was),4),{0,0,s.w,s.h}))];[e setFragmentTexture:s.live atIndex:0];quad(e,s.lvO?pRaw:pOver);[e endEncoding];s.mip[t].in(s.was.width?rectBox(s.was):scr);z.over=s.was.width?join(z.over,meet(grown({(int)s.was.x,(int)s.was.y,(int)(s.was.x+s.was.width),(int)(s.was.y+s.was.height)},4),scr)):scr;}
    if(onwards(s,c,f.m,d,a,k,left)){std::swap(s.back,s.ly[t]);s.mip[t].in(join(z.over,boxOf(s,f.m,d,a+z.n,k)));z.over=z.over2={0,0,0,0};z.bare=false;z.n=n;note(z,d,a,k);s.job=-1;twice(s,z,t,wait);}}}
  if(k<b&&main){if(&s==&M)lastLive=t;if(!s.live)s.live=tex(s.w,s.h,PF,1,false);bool mixing=false,own=false;for(size_t q=k;q<b;q++){mixing|=d[q].kind==7;own|=(d[q].row>>30&1)||d[q].more||d[q].kind==GROUND;}float fit_[4];const bool fit=!mixing&&fitsIn(s,f,d,a,k,b,t,fit_);own|=fit;if(!mixing&&runsOnly(d,k,b)){liveOver=own;liveOwes=false;few=liveRuns(s,c,f,d,k,b,t,own,force,bits);if(liveOwes)wait=true;if(fit)fitLive(s,c,f.m,d,a,k,b,fit_,few?bits:std::vector<Box>{scr});}else if(mixing||own){float wk[16]={1};wk[3]=memcmp(z.m,f.m,24)?s.mip[t]?2:1:0;warp(z.m,f.m,wk+4);if(mixing){liveMixing=true;liveMixes(s,c,f.m,d,k,b,s.live,wk,s.ly[t]);size_t q=b-1;if(d[q].more&2){if(!s.bef)s.bef=tex(s.w,s.h,PF,1,false);id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(s.bef)];[e setFragmentBytes:wk length:64 atIndex:2];[e setFragmentTexture:s.ly[t]atIndex:0];quad(e,pWarp[0]);[e endEncoding];outside(s,c,d[maskAt(d,q)],s.live,scr);}}else{id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(s.live)];[e setFragmentBytes:wk length:64 atIndex:2];[e setFragmentTexture:s.ly[t]atIndex:0];quad(e,pWarp[0]);[e endEncoding];runAsked(s,c,f.m,d,k,b,s.live,true);if(fit)fitLive(s,c,f.m,d,a,k,b,fit_,{scr});}liveOver=true;}else runAsked(s,c,f.m,d,k,b,s.live,false);liveAt=t;s.lvAt=t;s.lvO=liveOver;memcpy(s.lvM,f.m,24);for(size_t q=k;q<b;q++){Box r;if(worldBox(f.m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,0,s,r))lb=join(lb,meet(grown(r,4+(d[q].kind==4?padOf(d[q].row,zoom(f.m)):0)),scr));}}}
 if(Half*h=halfOf(s)){if(s.job<0&&h->key)*h={};if(s.job<0)laying[h-half]={};}
 if(asHand){spare=left;handBusy|=wait;return;}
 if(main)turnOf=turnNext;
 if(&s==&K||&s==&A)return;
 std::vector<Box>hb;if(main)lay(f,l,nl,d,nd,hb);
 // The stacked picture is only replaced once every layer is there: until then the last one, moved along, shows more than a half-painted one.
 if(main){there=true;for(size_t i=0;i<nl;i++)there&=!l[i].visible||(s.ls[l[i].tex%MAXL].ok&&!s.ls[l[i].tex%MAXL].bare&&!memcmp(s.ls[l[i].tex%MAXL].m,f.m,24));}
 if(wait&&(main?keepAc&&!there:madeN)){s.drawn=false;return;}if(!main)madeN=!wait;
 if(main&&!liveSlot){accs.clear();lastOf.clear();thinned(0);crowded=false;}if(main&&!liveMixing&&!lm.empty()){lm.clear();lmAcc=nil;lmWas={};}
 bool fresh=force; // all of it, not only what changed
 float shk[4]={f.sheet[0],sheetT&&f.sheet[0]>0?f.sheet[1]:0,f.sheet[2],0};if(shk[1]>0)shk[3]=(float)sheetG;else shk[0]=shk[2]=0;if(memcmp(shk,s.shK,16)){memcpy(s.shK,shk,16);fresh=true;}
 Con pk=c;pk.k[25]=pk.k[27]=0;float phk[16]={};memcpy(phk,f.photo,16);phk[4]=photoT?f.photo_a:0;if(!s.drawn||memcmp(pk.k,s.artK,sizeof pk.k)||memcmp(phk,s.phK,20)||(phk[4]>0&&s.phG!=photoG)){memcpy(s.artK,pk.k,sizeof pk.k);memcpy(s.phK,phk,20);s.phG=photoG;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:pass(s.art)];[e setFragmentBytes:&c length:sizeof c atIndex:1];quad(e,pArt);if(phk[4]>0){[e setFragmentBytes:phk length:64 atIndex:2];[e setFragmentTexture:photoT atIndex:0];quad(e,pPhoto);}[e endEncoding];fresh=true;}
 // Only what changed is laid again: the surroundings of a stroke under way, the layer that was painted or got another look.
 Spots dmg;std::vector<Lay>ys=laysOf(s,f,l,nl,liveAt,liveOver,lb);if(fresh||!s.drawn)dmg.add(scr);else{whatChanged(s,ys,dmg);if(few)for(const Box&b:bits)dmg.add(b);else dmg.add(join(lb,rectBox(s.was)));for(const Box&b:hb)dmg.add(b);for(Box&b:dmg.v)b=meet(b,scr);}
 s.was=lb.empty()?MTLScissorRect{0,0,0,0}:rect(lb);laidNow(s,ys);s.drawn=true;std::erase_if(dmg.v,[](Box b){return b.empty();});if(dmg.v.empty())return;
 for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;if(l[i].visible&&s.ly[t]&&s.mip[t]&&memcmp(s.ls[t].m,f.m,24)){mips(s.ly[t]);s.mip[t]=false;}}
 layAll(s,f,c,l,nl,s.lays,dmg.v,s.ac,fresh,liveAt>=0,shk,false);checkStack(s,f,c,l,nl,liveAt>=0,shk,dmg.v);}
// Brush previews in the interface keep their painted buffers until they change.
struct Kept{std::shared_ptr<Stroke>s;uint64_t last;};static std::map<uint64_t,Kept>kept;static std::map<uint32_t,std::shared_ptr<Stroke>>uiP;
static void uiPaint(const DsVtx*u,const DsUi*x,size_t n){uiP.clear();DsFrame f={};f.m[0]=f.m[4]=1;Con c=con(M,f,true);
 for(size_t i=0;i<n;i++)if(x[i].kind==6&&x[i].count){const DsUi*y=i+1<n&&x[i+1].kind==7&&x[i+1].count?&x[i+1]:nullptr;uint32_t row=x[i].tex&0x3fffffff;
  // A sample that only moved, as in a list being scrolled, is the same picture somewhere else.
  int ox=(int)floorf(x[i].x),oy=(int)floorf(x[i].y);if(x[i].x<8||x[i].x+x[i].w>M.w-8||x[i].y<8||x[i].y+x[i].h>M.h-8)ox=oy=0;
  static std::vector<DsVtx>mv;mv.assign(u+x[i].start,u+x[i].start+x[i].count);for(auto&q:mv){q.x-=ox;q.y-=oy;}
  uint64_t k=hash(mv.data(),mv.size()*sizeof(DsVtx),gens(row)*31ull+M.w);k=hash(&rows()[row],sizeof(DsShape)*6,k);auto h=kept.find(k);while(h!=kept.end()&&h->second.last==stamp)h=kept.find(++k);if(h==kept.end()){auto s=std::make_shared<Stroke>();int pad=padOf(x[i].tex,1);Box q;if(!worldBox(f.m,x[i].x,x[i].y,x[i].x+x[i].w,x[i].y+x[i].h,pad,M,q))continue;q=grown(q,pad);s->row=row;s->dual=y;s->mip=x[i].tex>>31;s->box=meet(q,{0,0,M.w,M.h});s->a={take(q.x1-q.x0,q.y1-q.y0,s->mip),q};if(!s->a.p)continue;paint(s->a,vbU[ring],x[i].start,x[i].count,c,false,row);if(s->mip)mips(s->a.p->c);if(y){s->c={take(q.x1-q.x0,q.y1-q.y0,false),q};if(s->c.p)paint(s->c,vbU[ring],y->start,y->count,c,false,row+2);else s->dual=false;}s->ox=ox;s->oy=oy;h=kept.emplace(k,Kept{s,stamp}).first;}
  Stroke&s=*h->second.s;int dx=ox-s.ox,dy=oy-s.oy;if(dx||dy){for(Box*b:{&s.box,&s.a.at,&s.c.at}){b->x0+=dx;b->x1+=dx;b->y0+=dy;b->y1+=dy;}s.ox=ox;s.oy=oy;}
  h->second.last=stamp;s.row=row;uiP[(uint32_t)i]=h->second.s;}
 for(auto h=kept.begin();h!=kept.end();)if(stamp-h->second.last>2)h=kept.erase(h);else++h;}
/// No points at all: nothing from `at` on is used any more.
API int32_t ds_verts(uint64_t at,const DsVtx*v,size_t n,uint32_t keep){(void)keep;@autoreleasepool{if(!n){pTrim=at;return 1;}pTrim=~(size_t)0;if(!roomP(at+n))return 0;if(idleP(at,n)){memcpy(pBase+at,v,n*sizeof(DsVtx));return 1;}
 // A frame still being drawn keeps its old points: these are copied on the chip's own timeline.
 id<MTLBuffer>u=[D newBufferWithBytes:v length:n*sizeof(DsVtx)options:MTLResourceStorageModeShared];if(!u)return 0;id<MTLBuffer>to=vbS;busyP(at,n);laterP.push_back({(size_t)at,n,u,seq});upload(^{id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromBuffer:u sourceOffset:0 toBuffer:to destinationOffset:at*sizeof(DsVtx)size:n*sizeof(DsVtx)];[e endEncoding];},n*sizeof(DsVtx));return 1;}}
#include "going.h"
static void rowsSame(const DsShape*,size_t);
API void ds_shapes(const DsShape*s,size_t n){@autoreleasepool{landAll();rowsSame(s,n);begin();grow(sb[ring],s,n*sizeof(DsShape),65536);}}
static Set R; // pieces of the drawing for the vector export: one set of pictures is kept while they come in the same size
static std::vector<id<MTLTexture>>picT; // pictures of the interface: previews of drawings
static double clock_;static bool shown,opening;static id<MTLTexture>shot; // shot: on the Mac, what is on the screen
#include "faults.h"
#include "passes.h"
// While the view moves, the last finished picture moves along with it; the drawing itself is painted again once the view rests.
static struct{float m[6]={},last[6]={};bool ok=false,mip=false;uint64_t look=0;uint32_t at=0;}seen; // the view M.ac shows, the newest view and when it came
static uint64_t wetN[MAXL],wetWas[MAXL];
/// The screen turned or the window got another size. The last finished picture stays up, moved to the new view, while the layers are painted
/// again in the new size, a part per frame: `seen` still tells which view it shows. The old layers go before the new ones come, so both are never in memory together.
static id<MTLTexture>turnT;
#include "still.h"
static bool turned(){bool keep=M.drawn&&seen.ok&&M.ac;id<MTLTexture>was=turnT?turnT:keep?M.ac:nil;if(was&&!turnT&&!seen.mip)mips(was);id<MTLCommandBuffer>c=cmd();CB=nil;[c commit];uncutM();lastLive=-1;pool.clear();for(int i=0;i<MAXL;i++)M.ly[i]=nil;H=Set();M.ms=M.st=M.tmp=M.art=M.ac=M.live=M.back=M.bef=M.jobBef=M.msk=nil;[c waitUntilCompleted];
 size(M,(int)cw,(int)ch);seen.mip=true;turnT=was;return was!=nil;}
/// The whole canvas in small, for the navigator and to lie under the moving picture where that has no paint. It is brought up to date when nothing else is going on.
static void small(const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,bool now){behind=true;if(!now||f.art[2]<=0||f.art[3]<=0)return;
 float w=272*dpi,h=w*f.art[3]/f.art[2],most=std::min(230*dpi,M.h-260*dpi);if(h>most)w*=most/h; // as large as the navigator asks for
 int nw=std::clamp((int)(f.nav>=1?f.nav:w*2),64,2048),nh=std::max(1,std::min(2048,(int)(nw*f.art[3]/f.art[2]+.5f)));if(abs(N.w-nw)>1||abs(N.h-nh)>1)size(N,nw,nh);
 DsFrame g=f;float m[6]={N.w/f.art[2],0,-f.art[0]*N.w/f.art[2],0,N.h/f.art[3],-f.art[1]*N.h/f.art[3]};memcpy(g.m,m,24);memcpy(smallM,m,24);g.grid=0;
 // Water that has moved in strokes that are drawn live elsewhere shows here once it rests.
 bool wet=false;for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;uint64_t k=0;uint32_t row=~0u;for(size_t q=l[i].first;q<l[i].first+l[i].count&&q<nd;q++)if(d[q].src==2&&d[q].row!=row){row=d[q].row;k=hash(&rows()[row&0x3fffffff],sizeof(DsShape),k+1);k=hash(&d[q].x0,16,k);}if(k!=wetN[t]){if(k==wetWas[t]){N.dirt[t]=K.dirt[t]=1;wetN[t]=k;}else wet=true;}wetWas[t]=k;}
 scene(N,g,l,nl,d,nd,false,madeN?std::min(2e6f,budget(false)*.5f):budget(false)*2);behind|=wet;}
static void large(const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){static const bool off=getenv("DS_NOLARGE");if(off){later=false;return;} /* for tests: as right after opening */ if(f.art[2]<=0||f.art[3]<=0)return;size_t on=0;for(size_t i=0;i<nl;i++)on+=l[i].visible;if(!on){later=false;return;}
 // Fewer pixels each when there are many layers; in steps, so one layer more seldom starts it all over.
 float each=on<=3?6.6e6f:on<=6?4.4e6f:on<=12?2.8e6f:on<=24?1.6e6f:.9e6f,x=f.art[2]*1.16f,y=f.art[3]*1.16f,z=std::min(sqrtf(each/(x*y)),4096/std::max(x,y));int w=std::max(64,(int)(x*z)),h=std::max(64,(int)(y*z));if(K.w!=w||K.h!=h){uncutK();size(K,w,h);}
 DsFrame g=f;float m[6]={z,0,(-f.art[0]+f.art[2]*.08f)*z,0,z,(-f.art[1]+f.art[3]*.08f)*z};memcpy(g.m,m,24);memcpy(bigM,m,24);g.grid=0;scene(K,g,l,nl,d,nd,false,budget(false)*.5f);for(int i=0;i<3;i++)if(!cutOne())break;else if(!later)later=true;}
#include "ahead.h"
/// Counts the times that a tip or a paper changed that something on the drawing is painted with. Others come all the time, for the lists of brushes:
/// they are no reason to paint anything again.
static uint32_t tilesNew;static void tilesUsed(const DsDraw*d,size_t nd){static uint32_t at;if(at==tileGen)return;auto later=[](const std::vector<uint32_t>&g,float i){return i>=0&&(size_t)i<g.size()&&(int32_t)(g[(size_t)i]-at)>0;};bool used=later(grG,255);/* the grain of layers */ uint32_t was=~0u;
 for(size_t q=0;q<nd&&!used;q++){uint32_t row=d[q].row&0x3fffffff;if(d[q].kind==8||d[q].kind==GROUND||row==was)continue;was=row;const DsShape*r=rows()+row;for(int i=1;i<4&&!used;i+=2)used=later(tipG,r[i].c0[0])||later(grG,r[i].c0[1]);used|=later(grG,r[1].seed)||later(grG,r[3].seed)||later(grG,r[4].c0[0]);}
 if(used)tilesNew++;at=tileGen;}
/// How much of what is on the screen has been painted, 0 to 1, by the number of strokes: for the bar while a drawing opens.
static std::atomic<float>partPainted{1};
static void partOf(const DsFrame&f,const DsLayer*l,size_t nl){size_t all=0,did=0;for(size_t i=0;i<nl;i++){if(!l[i].visible||!l[i].count)continue;int t=l[i].tex%MAXL;const LState&z=M.ls[t];size_t n=l[i].count;all+=n;did+=z.ok&&!z.soft&&!memcmp(z.m,f.m,24)?n:M.job==t?std::min(n,M.jobAt):0;}partPainted=all?(float)did/(float)all:nl?1.f:0.f;}
API float ds_painted(void){return partPainted;}
/// Everything the finished picture depends on besides the view and the strokes themselves.
static uint64_t lookOf(const DsFrame&f,const DsLayer*l,size_t nl){uint64_t h=hash(f.sheet,16,sheetG+1469598103934665603ull)^hash(f.photo,20,hash(&f.grid,4,hash(f.art,52,photoG*31ull+tilesNew)));for(size_t i=0;i<nl;i++){DsLayer q=l[i];q.first=q.dirty=0;h=hash(&q,sizeof q,h);}return h;}
static void mend();static void ease();
#include "spare.h"
/// DS_CHECK=1: paint outside of what a draw says of itself is not cut, culled or stacked right.
static void checkBounds(const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){static const bool on=getenv("DS_CHECK");if(!on)return;static std::map<uint64_t,bool>told;for(size_t i=0;i<nl;i++)for(size_t q=l[i].first;q<l[i].first+l[i].count&&q<nd;q++){const DsDraw&x=d[q];if(x.src==1||!x.count||x.kind==8||x.kind==9||x.kind==GROUND)continue;uint64_t k=(uint64_t)x.start<<32|x.ver;if(told[k])continue;told[k]=true;
  float a=1e9f,b=1e9f,u=-1e9f,v=-1e9f;const DsVtx*at=pointsAt(x.start,x.count);for(size_t j=0;j<x.count;j++){const DsVtx&p=at[j];a=std::min(a,p.x);b=std::min(b,p.y);u=std::max(u,p.x);v=std::max(v,p.y);}float e=std::max({x.x0-a,x.y0-b,u-x.x1,v-x.y1});if(e>1)printf("CHECK bounds: layer %u draw %zu kind %u start %u ver %u: says %.0f %.0f %.0f %.0f, lies in %.0f %.0f %.0f %.0f\n",l[i].tex,q-l[i].first,x.kind,x.start,x.ver,x.x0,x.y0,x.x1,x.y1,a,b,u,v);}}
/// Set by ds_peek(): the next frame only shows what there is, with the interface over it. While an export works every other picture would cost it time.
static bool onlyBar;
API void ds_frame(const DsFrame*f,const DsLayer*l0,size_t nl0,const DsDraw*d,size_t nd,const DsVtx*lv,size_t nlv,const DsVtx*u,size_t nu,const DsUi*uc,size_t nuc){@autoreleasepool{
#ifdef DRAWSLOP_MAC
 windowLook(f->desk);
#endif
 rubFrame();faultFrame(lv,nlv,u,nu);static std::vector<DsLayer>own;sortParts(l0,nl0,own);const DsLayer*l=own.data();size_t nl=own.size();
 // The GPU is off limits in the background: keep the queued uploads and redraw everything on return.
 if(!active){if(noSpare&8||!nl)force_=true;back_=true;for(size_t i=0;i<nl;i++)if(l[i].dirty){int t=l[i].tex%MAXL;M.dirt[t]=N.dirt[t]=K.dirt[t]=1;}return;}
 bool back=back_.exchange(false);if(back)finish(); // whether all of it went well is known only then
 watchMem();again=false;mend();if(back&&!force_)goOn();
#if TARGET_OS_IPHONE
 if(static bool first=true;first){first=false;if(getenv("DS_SCRIPT")||getenv("DS_BENCH")){printf("BENCH first picture %u ms after launch\n",nowms());fflush(stdout);}}
#endif
 checkBounds(l,nl,d,nd);begin();stamp++;for(size_t i=0;i<nd;i++)if(d[i].src!=1)busyP(d[i].start,d[i].count);lentN=0;for(size_t i=0;i<nl;i++)if(l[i].dirty)N.dirt[l[i].tex%MAXL]=K.dirt[l[i].tex%MAXL]=1;bool force=force_;force_=false;
 // Back from the background, or after the GPU gave up on something: everything is painted anew, but bit by bit, while the old picture keeps showing.
 if(force&&M.w==(int)cw&&M.h==(int)ch){force=false;H=Set();for(Set*s:{&M,&N,&K}){s->job=-1;s->drawn=false;for(auto&z:s->ls){z.ok=false;z.it.clear();}}}
 if(M.w!=(int)cw||M.h!=(int)ch){if(!M.w||force){turnT=nil;size(M,(int)cw,(int)ch);force=true;}else if(!turned())force=true;
#if TARGET_OS_IPHONE || defined(DRAWSLOP_MAC)
  ML.drawableSize=CGSizeMake(cw,ch);
#endif
 }
 // No layers at all: another drawing is being opened. What the last one left behind goes, and the first picture of the new one may take more of each frame.
 if(!nl){H=Set();uncutK();uncutM();uncutN();for(Set*s:{&M,&N,&K}){s->job=-1;for(int i=0;i<MAXL;i++){s->ly[i]=nil;s->ls[i]=LState{};}}olds.clear();aheadOff();if(!opening)careful(false);opening=true;}
 grow(vbL[ring],lv,nlv*sizeof(DsVtx),1u<<20);liveN=nlv;grow(vbU[ring],u,nu*sizeof(DsVtx),1u<<21);
 bool still=true,pen=false;for(size_t i=0;i<nd&&!pen;i++)pen=d[i].src==1;for(size_t i=0;i<nl;i++)still&=!l[i].dirty;still&=!pen;if(memcmp(seen.last,f->m,24)){memcpy(seen.last,f->m,24);seen.at=nowms();}
 tilesUsed(d,nd);uint64_t look=lookOf(*f,l,nl);bool holds=false;for(auto&q:splits)holds|=q.state!=0;bool away=!force&&still&&!holds&&seen.ok&&seen.look==look&&memcmp(seen.m,f->m,24),quick=away;{const uint32_t up=liftAt;const int32_t after=(int32_t)(up-seen.at);letGo=up&&after>=-40&&after<400;moving=(int32_t)(nowms()-seen.at)<(letGo?24:80);}for(size_t i=0;i<nl&&quick;i++)quick=!l[i].visible||ready(l[i],*f,d,nd,settled(l[i],d,nd,true));if(turnT&&!away){force=true;turnT=nil;} // nothing to show meanwhile: all of it now
 {static float at[6];if(!moving&&memcmp(at,f->m,24)){memcpy(at,f->m,24);if(seen.ok&&memcmp(seen.m,f->m,24))aim(seen.m,f->m,(float)M.w,(float)M.h);else aimX=aimY=.5f;}}
 bool held=away&&!quick&&(moving||!madeN);keepAc=away;
 const bool bar=onlyBar&&!force&&seen.ok&&M.ac&&!pen;onlyBar=false; // an export has the chip: the last picture, and the interface over it
 if(bar){held=memcmp(seen.m,f->m,24)!=0;for(size_t i=0;i<nl;i++)if(l[i].dirty)M.dirt[l[i].tex%MAXL]=1;}
 else if(held){pending=true;if(!seen.mip&&zoom(f->m)<zoom(seen.m)*.95f){mips(turnT?turnT:M.ac);seen.mip=true;}}
 else{float may=budget(pen)*(opening&&!pen?4:1);if(force)leaving.clear();else may=hand(*f,own,d,nd,may);scene(M,*f,l,nl,d,nd,force,may);if(nl&&!pending)opening=false;partOf(*f,l,nl);held=away&&pending&&!there;if(held&&!seen.mip&&zoom(f->m)<zoom(seen.m)*.95f){mips(turnT?turnT:M.ac);seen.mip=true;}}
 if(!held&&!bar){memcpy(seen.m,f->m,24);seen.look=look;seen.ok=true;seen.mip=false;turnT=nil;}
 if(!bar)small(*f,l,nl,d,nd,!pen&&!changing(-1)&&(f->nav>=1||!madeN||(!held&&!pending)));
 static uint32_t calm;if((pen||moving||held||pending||!still)&&(int32_t)(nowms()-calm)>0)calm=nowms();if(lean.exchange(false)){ease();past.clear();olds.clear();{K=Set();uncutK();}H=Set();aheadOff();lighten();std::erase_if(pool,[](const Paint&p){return p.use_count()==1;});calm=nowms()+60000;}if(!bar){later=K.w||roomFor(nl*8000000);if(later&&(int32_t)(nowms()-calm)>200&&!behind&&!handBusy){large(*f,l,nl,d,nd);if(!later&&!memStep&&(int32_t)(nowms()-calm)>1500){ahead(*f,l,nl,d,nd);later=aheadMore;}}}
 if((int32_t)(nowms()-calm)>200&&!behind&&!handBusy&&!bar&&napN())later=true;
 if((int32_t)(nowms()-calm)>1500&&!behind&&!handBusy&&!bar&&nap())later=true; // layers nobody works on go to sleep
 uiPaint(u,uc,nuc);lf=*f;ll.assign(l,l+nl);ld.assign(d,d+nd);
 const bool same_=asShown(*f,u,nu,uc,nuc,held),quiet=same_&&!checkStill(nil);
 uint64_t littleN=0;id<MTLBlitCommandEncoder>mb=nil;for(size_t i=0;i<nuc&&!quiet;i++)if(uc[i].kind==2){int t=uc[i].tex%MAXL;const LState&z=M.ls[t];
  // A thumbnail reads its layer where that lay when it was painted.
  // One that sleeps shows its smaller copies: the very dots it would show awake. Only with the page far away these are too small, then its small picture does.
  DsVtx*v=(DsVtx*)vbU[ring].contents+uc[i].start;if(!M.ly[t]&&!N.ly[t]&&packN[t].on&&!sharpEnough((DsVtx*)vbU[ring].contents+uc[i].start,uc[i].count,z.m,f->m))wholeN(t);if(N.ly[t])usedN[t]=nowms()|1;bool small=!M.ly[t]&&N.ly[t]&&N.w&&!sharpEnough(v,uc[i].count,z.m,f->m);if(small)littleN|=1ull<<t;const Set&from=small?N:M;const LState&y=from.ls[t];
  if((small||hasM(t))&&(small||memcmp(z.m,f->m,24))){float w[8];warp(y.m,f->m,w);for(uint32_t j=0;j<uc[i].count;j++){float x=v[j].u*M.w,y=v[j].v*M.h;v[j].u=(w[0]*x+w[1]*y+w[2])/from.w;v[j].v=(w[4]*x+w[5]*y+w[6])/from.h;}}
  if(small&&N.mip[t]){if(!mb)mb=[cmd() blitCommandEncoder];[mb generateMipmapsForTexture:N.ly[t]];N.mip[t]=false;}
  if(M.ly[t]&&M.mip[t]){if(!mb)mb=[cmd() blitCommandEncoder];[mb generateMipmapsForTexture:M.ly[t]];M.mip[t]=false;}}
 [mb endEncoding];
#if TARGET_OS_IPHONE
 id<CAMetalDrawable>dr=quiet?nil:[ML nextDrawable];id<MTLTexture>to=dr.texture;
#elif defined(DRAWSLOP_MAC)
 // Nobody sees the window: it is painted aside, for no picture of the screen would come.
 const double asked=CACurrentMediaTime();id<CAMetalDrawable>dr=quiet||unseen?nil:[ML nextDrawable];nextTold(quiet||unseen?-1:(CACurrentMediaTime()-asked)*1000);id<MTLTexture>to=quiet?nil:unseen?screen(M.w,M.h):dr.texture;
#else
 id<MTLTexture>to=quiet?nil:screen(M.w,M.h);
#endif
 if(to&&(int)to.width==M.w&&(int)to.height==M.h&&M.ms&&M.st){id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:passMs(M,to,false)];Con cf=con(M,*f,false),ci=con(M,*f,true);
  [e setDepthStencilState:dOff];
  if(held){Con ca=cf;ca.k[24]=0;[e setFragmentBytes:&ca length:sizeof ca atIndex:1];quad(e,pArtM);
   for(int i=madeN?0:1;i<2;i++){float k[16]={1};k[3]=i&&!seen.mip?2:1;warp(i?seen.m:smallM,f->m,k+4);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentTexture:i?turnT?turnT:M.ac:N.ac atIndex:0];quad(e,pWarpM);}}
  else{[e setFragmentTexture:M.ac atIndex:0];quad(e,pCopy);}
  [e setVertexBuffer:vbU[ring]offset:0 atIndex:0];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];[e setFragmentTexture:grainT atIndex:1];[e setFragmentTexture:atlasT atIndex:3];uint32_t ref=0;bool hide=false,wnd=false;MTLScissorRect all={0,0,(NSUInteger)M.w,(NSUInteger)M.h},clip=all;
  for(size_t i=0;i<nuc;i++){const DsUi&x=uc[i];if(x.kind==3){int x0=std::clamp((int)x.x,0,M.w),y0=std::clamp((int)x.y,0,M.h),x1=std::clamp((int)(x.x+x.w),0,M.w),y1=std::clamp((int)(x.y+x.h),0,M.h);if(x.w<=0){x0=y0=0;x1=M.w;y1=M.h;}hide=x1<=x0||y1<=y0;if(!hide)[e setScissorRect:clip=MTLScissorRect{(NSUInteger)x0,(NSUInteger)y0,(NSUInteger)(x1-x0),(NSUInteger)(y1-y0)}];continue;}
   if(!x.count||hide||x.kind==7)continue;bool eng=x.kind==1||x.kind==4||x.kind==9;
   if(x.kind==6){auto p=uiP.find((uint32_t)i);if(p==uiP.end())continue;[e setDepthStencilState:dOff];cover(e,pCovMs,*p->second,ci,&p->second->box,1);[e setVertexBuffer:vbU[ring]offset:0 atIndex:0];[e setFragmentBuffer:sb[ring]offset:0 atIndex:2];continue;}
   if(x.kind==8){if(!wnd){[e setScissorRect:all];wipe(e);[e setScissorRect:clip];ref=0;}wnd=true;winding(e,vbU[ring],x.start,x.count,ci);[e setVertexBuffer:vbU[ring]offset:0 atIndex:0];continue;}
   if(x.kind==9&&wnd){[e setDepthStencilState:dIns];[e setStencilReferenceValue:0];wnd=false;[e setRenderPipelineState:material(rows(),u[x.start].s)];soak(e,u[x.start].s);[e setVertexBytes:&ci length:sizeof ci atIndex:1];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:x.start vertexCount:x.count];continue;}
   wnd=false;
   if(x.kind==1){if(++ref>126){[e setScissorRect:all];wipe(e);[e setScissorRect:clip];ref=1;}[e setDepthStencilState:dRib];[e setStencilReferenceValue:ref];}else[e setDepthStencilState:dOff];
   if(eng){[e setRenderPipelineState:material(rows(),u[x.start].s)];soak(e,u[x.start].s);[e setVertexBytes:&ci length:sizeof ci atIndex:1];}
   else{bool th=x.kind==2||x.kind==5||x.kind==10||x.kind==20;id<MTLTexture>z=x.kind==20?(x.tex<picT.size()?picT[x.tex]:nil):x.kind==10?photoT:x.kind==2?(M.ly[x.tex%MAXL]?:littleN>>(x.tex%MAXL)&1?N.ly[x.tex%MAXL]:packM[x.tex%MAXL].little):x.kind==5?N.ac:nil;if(th&&!z)continue;[e setRenderPipelineState:th?pThumb:pUi];[e setVertexBytes:&cf length:sizeof cf atIndex:1];if(z)[e setFragmentTexture:z atIndex:0];}
   [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:x.start vertexCount:x.count];}
  faultPass(e);[e endEncoding];if(same_)checkStill(to);
#ifdef DRAWSLOP_MAC
  if(tests){static id<MTLTexture>s;if(!s||s.width!=to.width||s.height!=to.height)s=tex(M.w,M.h,PF,1,false);id<MTLBlitCommandEncoder>b=[cmd() blitCommandEncoder];[b copyFromTexture:to toTexture:s];[b endEncoding];shot=s;}
#endif
 }
 else if(!quiet){notShown();again=true;trouble(!to?"no picture to draw in came in time":"the picture to draw in has another size");to=nil;}
 begun=false;
 // Shown only once it is finished, and only when nothing before it went wrong: until then the last good picture stays up.
uint32_t mine=pNow++;
#if TARGET_OS_IPHONE || defined(DRAWSLOP_MAC)
 if(!to)dr=nil;send(^(id<MTLCommandBuffer>q,bool ok){if(ok&&dr)[dr present];
#else
 send(^(id<MTLCommandBuffer>q,bool ok){if(ok&&to)shot=to;
#endif
  gpuMs=(float)((q.GPUEndTime-q.GPUStartTime)*1000);pDone=mine;dispatch_semaphore_signal(inflight);});shown=true;made_=0;sweep();}}
static void smudgesAnew(){carries.clear();lent.clear();mixNow={};for(auto&y:laying)y={};laying[6]={};bases.clear();}
/// Only what was painted for smudges before the quick shaders were ready.
static void roughAnew(){size_t n=carries.size()+bases.size();static const bool tells=getenv("DS_COUNT");if(tells){size_t r=0;for(auto&c:carries)r+=c.second->rough;if(r)printf("ROUGH %zu of %zu smudges are worked out anew for the export\n",r,carries.size());}for(auto i=carries.begin();i!=carries.end();)i=i->second->rough?carries.erase(i):std::next(i);bases.erase(std::remove_if(bases.begin(),bases.end(),[](auto&b){return b->rough;}),bases.end());bool half=mixNow.c&&mixNow.c->rough;if(half)mixNow={};if(half||n!=carries.size()+bases.size()){for(auto&y:laying)y={};laying[6]={};}}
/// After a failed frame: everything it was meant to leave behind may be missing, so it is all made again.
static void mend(){int e=bad.load();if(!e)return;
 // Nothing may be under way any more, and what was being put together belongs to the lost picture.
 int k=RING-(begun?1:0);for(int i=0;i<k;i++)dispatch_semaphore_wait(inflight,DISPATCH_TIME_FOREVER);for(int i=0;i<k;i++)dispatch_semaphore_signal(inflight);
 CB=nil;work=0;if(e==MTLCommandBufferErrorMemoryless&&!roomy){roomy=true;trouble("more shapes than fit the chip's own memory: working in main memory from now on");}if(e==MTLCommandBufferErrorOutOfMemory||lost>1)lean=true;
 CQ=[D newCommandQueue];bad=0;for(Set*s:{&M,&N}){int w=s->w,h=s->h;if(w)size(*s,w,h);}{K=Set();uncutK();}H=Set();R=Set();past.clear();olds.clear();aheadOff();madeN=false;seen.ok=false;smudgesAnew();accs.clear();lastOf.clear();lm.clear();lmAcc=nil;kept.clear();uiP.clear();pool.clear();lostN++;force_=true;replay();for(auto&l:laterP)l.seq=seq;}
/// Lets go of what only helps to paint, once nothing has been painted for a while. All of it is made again when it is needed; the pictures themselves stay.
static void ease(){for(size_t i=0;i<pool.size();)if(pool[i].use_count()==1)pool.erase(pool.begin()+i);else i++;scratch=Sim{};laying[6]={};if(!mixNow.key||stamp-mixNow.used>2)mixNow={};accs.clear();lastOf.clear();for(Set*s:{&M,&N,&K,&H})if(s->job<0){s->back=s->bef=s->jobBef=s->msk=s->own=s->ownJob=nil;s->ownK=0;}K.tmp=N.tmp=nil;lighten();}
static void rest(){trimP();while(!ups.empty()&&ups.front().at<=done)ups.pop_front();if(!begun&&!pending&&!behind&&!later){half[6]={};ease();fourPace();}}
/// Saves a finished picture. As a JPG when quality is above 0; dpi 0 leaves the print size unsaid.
static const bool benchOnSnap=getenv("DS_SCRIPT");
static bool pngOf(NSString*path,id<MTLBuffer>b,int w,int h,bool alpha,float dpi,float quality){
 if(benchOnSnap){const uint8_t*v=(const uint8_t*)b.contents;size_t bad=0,at=0;for(size_t i=0;i<(size_t)w*h;i++)if(v[i*4]>250&&v[i*4+1]<5&&v[i*4+2]>250&&!bad++)at=i;if(bad)printf("NEVER WRITTEN: %zu dots, the first at %zu,%zu\n",bad,at%w,at/w);}
 CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
 // Read where it lies: a picture made from a context is a second one as large, up to 268 MB.
 CGDataProviderRef x=CGDataProviderCreateWithData(nullptr,b.contents,(size_t)w*h*4,nullptr);CGImageRef im=CGImageCreate(w,h,8,32,(size_t)w*4,cs,(uint32_t)kCGBitmapByteOrder32Little|(uint32_t)(alpha?kCGImageAlphaPremultipliedFirst:kCGImageAlphaNoneSkipFirst),x,nullptr,false,kCGRenderingIntentDefault);
 CGImageDestinationRef o=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],quality>0?CFSTR("public.jpeg"):CFSTR("public.png"),1,0);bool ok=false;NSMutableDictionary*how=[NSMutableDictionary new];if(dpi>0)how[(__bridge id)kCGImagePropertyDPIWidth]=how[(__bridge id)kCGImagePropertyDPIHeight]=@(dpi);if(quality>0)how[(__bridge id)kCGImageDestinationLossyCompressionQuality]=@(quality);if(o){CGImageDestinationAddImage(o,im,(__bridge CFDictionaryRef)how);ok=CGImageDestinationFinalize(o);CFRelease(o);}CGImageRelease(im);CGDataProviderRelease(x);CGColorSpaceRelease(cs);return ok;}
static bool png(NSString*path,id<MTLTexture>t,bool alpha,float dpi,float quality){int w=(int)t.width,h=(int)t.height;id<MTLBuffer>b=[D newBufferWithLength:(NSUInteger)w*h*4 options:MTLResourceStorageModeShared];if(!b)return false;id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*4 destinationBytesPerImage:(NSUInteger)w*h*4];[e endEncoding];if(!finish())return false;return pngOf(path,b,w,h,alpha,dpi,quality);}
/// How many lines of a picture this wide are painted at a time. Layers go one after the other, see flat.h, but some six pictures as large are
/// needed all the same: a large one is painted in bands, with a rim that is thrown away, as the squares of a PDF. DS_BAND=512 says it for tests.
static const int BAND_RIM=48;
static size_t leftMem();
static int bandOf(int w,int h,const std::vector<DsLayer>&v){static const int say=getenv("DS_BAND")?atoi(getenv("DS_BAND")):0;if(say)return std::min(say,h);size_t n=6,l=leftMem(),most=400u<<20;(void)v;
 if(l){size_t whole=((size_t)w*h*4)+(400u<<20);most=std::clamp<size_t>(l>whole?l-whole:0,96u<<20,most);}size_t line=(size_t)w*4*n;if(line*h<=most)return h;return std::min(h,std::max(256,(int)(most/line)-2*BAND_RIM));}
#if !TARGET_OS_IPHONE
/// DS_AWAY=1: a moment after the export began the app goes off screen for two seconds, as on a tablet.
static void away(){static bool once=false;if(once||!getenv("DS_AWAY"))return;once=true;dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)3e8),dispatch_get_global_queue(0,0),^{active=false;usleep(2000000);active=true;});}
#endif
/// Makes the pictures for pieces of the drawing ready. Several layers are laid down one after the other, see flat.h; of a single one the picture is kept, for the
/// next piece may go on with it, see ds_region_go.
static void roomR(int w,int h,bool file){pieces=&R;if(!R.w){ease();K=Set();uncutK();}if(R.file!=file){R=Set{};R.file=file;}if(R.w!=w||R.h!=h){
 // The chip still holds the pictures of the size before until it is done with them: where memory can run out that is waited for, or three sets are there at once.
 size_t l=exporting&&R.w?leftMem():0;if(l&&l<(700u<<20)){float was=work;finish();work=was;goingPx=0;}size(R,w,h);}R.traced=true;}
static int32_t region(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,uint8_t*o,size_t n){@autoreleasepool{if(!n){R=Set{};half[5]={};laying[5]={};return 0;}int w=(int)f->w,h=(int)f->h;if(w<1||h<1||w>4096||h>4096||n<(size_t)w*h*4||!vbS||!active)return 0;
 FastWait wait_;stamp++;roomR(w,h,nl>1);scene(R,*f,l,nl,d,nd,true,1e12f);id<MTLBuffer>b=[D newBufferWithLength:n options:MTLResourceStorageModeShared];if(!b)return 0;
 id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:R.ac sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*4 destinationBytesPerImage:(NSUInteger)w*h*4];[e endEncoding];if(!finish())return 0;
 const uint8_t*q=(const uint8_t*)b.contents;for(size_t i=0;i<(size_t)w*h;i++){o[i*4]=q[i*4+2];o[i*4+1]=q[i*4+1];o[i*4+2]=q[i*4];o[i*4+3]=q[i*4+3];}return 1;}}
/// Off screen the graphics chip is out of reach, and it may be short of memory: wait, let go of what can be made again, and try once more. A piece is never just left out.
API int32_t ds_region(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,uint8_t*o,size_t n){if(!n)return region(f,l,nl,d,nd,o,n);
#if !TARGET_OS_IPHONE
 away();
#endif
 for(int i=0;i<6;i++){while(!active)usleep(50000);static int calls;const char*t=getenv("DS_TRIP");if(!(t&&(atoi(t)<2||++calls%atoi(t)==0))&&region(f,l,nl,d,nd,o,n))return 1;NSLog(@"region: try %d failed",i+1);@autoreleasepool{if(!bad)bad=-1;mend();}usleep(300000);}return 0;}
#include "going_api.h"
static void pngLater(NSString*,id<MTLTexture>);static bool screenTo(NSString*,int,int,const float*,float);static bool pageTo(NSString*,int,int,const float*,float);
/// A picture on its way to a file, band by band. how: 0 being packed on another thread, 1 written, 2 failed, 3 nobody wants it any more, 4 getting its name.
struct Large{NSString*path;DsFrame f;std::vector<DsLayer>v;std::vector<DsDraw>d;Set s;id<MTLBuffer>b;int w=0,h=0,band=0,tall=0,y=0,tries=0;bool alpha=false;float dpi=0,quality=0;std::shared_ptr<std::atomic<int>>how;};static Large large_;
/// The next band: 0 it failed, 1 the file is there, else how far it is, from 2 to 101. Off screen it waits; what got lost is painted again.
static int32_t largeOn(){Large&l=large_;if(l.how){int q=*l.how;if(!q||q==4)return 101;l=Large{};return q==1;}if(!l.b)return 0;if(!active){usleep(20000);return 2+(int)((int64_t)l.y*97/l.h);}
 @autoreleasepool{int top=std::clamp(l.y-BAND_RIM,0,l.h-l.tall),rows=std::min(l.band,l.h-l.y);FastWait wait_;DsFrame g=l.f;g.m[5]-=top;stamp++;scene(l.s,g,l.v.data(),l.v.size(),l.d.data(),l.d.size(),true,1e12f);
  id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:l.s.ac sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,l.y-top,0)sourceSize:MTLSizeMake(l.w,rows,1)toBuffer:l.b destinationOffset:(NSUInteger)l.y*l.w*4 destinationBytesPerRow:l.w*4 destinationBytesPerImage:(NSUInteger)l.w*rows*4];[e endEncoding];
  if(!finish()){if(++l.tries>5){l=Large{};return 0;}if(!bad)bad=-1;mend();usleep(100000);l.s=Set();l.s.file=true;size(l.s,l.w,l.tall);return 2+(int)((int64_t)l.y*97/l.h);}l.y+=rows;}
 if(l.y<l.h)return 2+(int)((int64_t)l.y*97/l.h);
 // What it was painted with goes before the picture is packed.
 l.s=Set();std::erase_if(pool,[](const Paint&p){return p.use_count()==1;});l.how=std::make_shared<std::atomic<int>>(0);auto how=l.how;NSString*to=l.path;id<MTLBuffer>b=l.b;l.b=nil;int w=l.w,h=l.h;bool a=l.alpha;float dpi=l.dpi,q=l.quality;
 dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{@autoreleasepool{NSString*t=[to stringByAppendingString:@".new"];bool ok=pngOf(t,b,w,h,a,dpi,q);int was=0;
  // Whole or not at all, and not when it was stopped meanwhile.
  if(!how->compare_exchange_strong(was,4))unlink(t.fileSystemRepresentation);else{ok=ok&&!rename(t.fileSystemRepresentation,to.fileSystemRepresentation);if(!ok)unlink(t.fileSystemRepresentation);*how=ok?1:2;}}});return 101;}
API int32_t ds_export(const uint8_t*p,size_t n,uint32_t w,uint32_t h,const float*o,size_t m){@autoreleasepool{if(!w){if(large_.how){int was=0;large_.how->compare_exchange_strong(was,3);}large_=Large{};return 0;}if(m>10&&o[10]>1)return largeOn();if(!w||!h||w>8192||h>8192||!vbS||!active||m<9)return 0;if(m>9&&o[9]>1)return screenTo(str(p,n),(int)w,(int)h,o,o[7])||pageTo(str(p,n),(int)w,(int)h,o,o[7]);FastWait wait_;ease();{K=Set();uncutK();}DsFrame f=lf;float k=w/o[2],q=h/o[3],t[6]={k,0,-o[0]*k,0,q,-o[1]*q};memcpy(f.m,t,24);f.grid=0;f.photo_a=0;f.bg[3]=1;if(o[4]>0)f.bg[3]=f.paper=0;if(o[8]>0)f.sheet[1]=0;
 std::vector<DsLayer>v(ll);if(o[5]>=0)for(size_t i=0,base=0;i<v.size();i++){if(!v[i].clip)base=i;if(i==(size_t)o[5]){v[i].visible=1;if(v[i].clip&&base<i)v[base].visible=2;}else v[i].visible=0;}if(m>11&&o[11]>0)for(auto&e:v){e.opacity=1;e.blend=0;if(o[11]<2){e.clip=0;if(e.visible==2)e.visible=0;}}/* a layer for a file with layers: that says itself how strong it is and what it stays within; 2: within the one below it here already */
 if(m>9&&o[9]>0){Set s;s.file=true;size(s,(int)w,(int)h);scene(s,f,v.data(),v.size(),ld.data(),ld.size(),true,1e12f);pngLater(str(p,n),s.ac);return 1;}
 bool steps=m>10&&o[10]>0;int band=bandOf((int)w,(int)h,v);if(steps&&band<(int)h)band=std::min(band,1024);/* what fits goes in one go: every band works out the mixing strokes in it anew */if(leftMem()&&band<(int)h){olds.clear();past.clear();aheadOff();}
 // One made in one go, as for the clipboard, may come while an export goes on step by step: that goes on after it.
 struct Keep{Large was;bool on;~Keep(){if(on)large_=std::move(was);}}keep{Large{},!steps};if(!steps)keep.was=std::move(large_);
 large_=Large{};large_.f=f;large_.v=std::move(v);large_.d=ld;large_.w=(int)w;large_.h=(int)h;large_.band=band;large_.tall=std::min((int)h,band+2*BAND_RIM);large_.path=str(p,n);large_.alpha=o[7]<=0;large_.dpi=o[6];large_.quality=o[7];
 large_.b=[D newBufferWithLength:(NSUInteger)w*h*4 options:MTLResourceStorageModeShared];if(!large_.b){large_=Large{};return 0;}large_.s.file=true;size(large_.s,(int)w,large_.tall);
 if(steps)return 2;int32_t r;while((r=largeOn())>1)if(r>=100)usleep(2000);return r;}}
API int32_t ds_texture(const uint8_t*p,size_t n){@autoreleasepool{if(!n){weave();return 1;}CGImageSourceRef s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:str(p,n)],0);if(!s)return 0;CGImageRef i=CGImageSourceCreateImageAtIndex(s,0,0);CFRelease(s);if(!i)return 0;const int z=1024;std::vector<uint8_t>b(z*z*4);CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);CGContextRef c=CGBitmapContextCreate(b.data(),z,z,8,z*4,cs,(uint32_t)kCGImageAlphaPremultipliedLast|(uint32_t)kCGBitmapByteOrder32Big);CGContextSetInterpolationQuality(c,kCGInterpolationHigh);CGContextDrawImage(c,CGRectMake(0,0,z,z),i);CGContextRelease(c);CGColorSpaceRelease(cs);CGImageRelease(i);
 for(size_t k=0;k<b.size();k+=4){int a=b[k+3];if(a&&a<255)for(int j=0;j<3;j++)b[k+j]=(uint8_t)std::min(255,b[k+j]*255/a);}grain(b.data(),z);return 1;}}
API int64_t ds_shader(const uint8_t*s,size_t n,uint8_t*e,size_t m){@autoreleasepool{std::string err;if(brush(std::string((const char*)s,n),&err))return 0;size_t k=std::min(m,err.size());memcpy(e,err.data(),k);return(int64_t)k;}}
/// Where memory can run out, views seen before and pictures painted ahead go when an export begins: nobody looks at them meanwhile.
API void ds_exporting(uint32_t on){@autoreleasepool{bool was=exporting.exchange(on!=0);if(on&&!was&&leftMem()){olds.clear();past.clear();aheadOff();}}}
API void ds_info(DsInfo*i){*i={cw,ch,dpi,(float)nowms(),0,pending?2.f:behind||later||moving||again||handBusy||(aheadWake&&(int32_t)(nowms()-aheadWake)>=0)?1.f:0.f,1,4};i->gpu_ms=gpuMs;}

API void ds_glyphs(DsGlyph*g,size_t n){memcpy(g,glyphs,sizeof(DsGlyph)*std::min<size_t>(n,FONTS*95));}
API uint64_t ds_mtime(const uint8_t*p,size_t n){@autoreleasepool{struct stat s;if(stat(str(p,n).fileSystemRepresentation,&s))return 0;return(uint64_t)s.st_mtimespec.tv_sec*1000000000ull+(uint64_t)s.st_mtimespec.tv_nsec;}}
API int32_t ds_look(uint32_t x,uint32_t y,uint32_t r,float*o,size_t n){@autoreleasepool{if(n<3||!M.ac||turnT||!seen.ok||memcmp(seen.m,lf.m,24)||!active)return 0;int x0=std::max(0,(int)x-(int)r),y0=std::max(0,(int)y-(int)r),x1=std::min(M.w,(int)(x+r+1)),y1=std::min(M.h,(int)(y+r+1)),w=x1-x0,h=y1-y0;if(w<1||h<1||r>16)return 0;
 id<MTLBuffer>b=[D newBufferWithLength:w*h*4 options:MTLResourceStorageModeShared];if(!b)return 0;id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromTexture:M.ac sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(x0,y0,0)sourceSize:MTLSizeMake(w,h,1)toBuffer:b destinationOffset:0 destinationBytesPerRow:w*4 destinationBytesPerImage:w*h*4];[e endEncoding];if(!finish())return 0;
 const uint8_t*q=(const uint8_t*)b.contents;float s[3]={};for(int i=0;i<w*h;i++)for(int k=0;k<3;k++)s[k]+=q[i*4+2-k];for(int k=0;k<3;k++)o[k]=s[k]/(w*h*255.f);return 1;}}
API int32_t ds_water(uint32_t sl,uint32_t w,uint32_t h,uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1,const uint8_t*px,size_t n){@autoreleasepool{othersNo++;if(!w||!h||w>8192||h>8192||sl>4095||n<(size_t)w*h*4||x1>w||y1>h)return 0;if(poolT.size()<=sl)poolT.resize(sl+1);id<MTLTexture>t=poolT[sl];
 if(!t||t.width!=w||t.height!=h){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:NO];d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;t=[D newTextureWithDescriptor:d];if(!t)return 0;poolT[sl]=t;x0=y0=0;x1=w;y1=h;}
 rippled(sl,x0,y0,x1,y1);
 // Copied on the GPU's own timeline as well: a frame still being drawn reads this picture.
 if(x1>x0&&y1>y0){size_t c=(size_t)(x1-x0)*4,k=y1-y0;id<MTLBuffer>u=[D newBufferWithLength:c*k options:MTLResourceStorageModeShared];if(!u)return 0;for(size_t y=0;y<k;y++)memcpy((uint8_t*)u.contents+y*c,px+((y0+y)*w+x0)*4,c);
  upload(^{id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromBuffer:u sourceOffset:0 sourceBytesPerRow:c sourceBytesPerImage:c*k sourceSize:MTLSizeMake(x1-x0,k,1)toTexture:t destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(x0,y0,0)];[e endEncoding];});}return 1;}}
/// How strongly a paper varies from dot to dot, against its own mean over 16 by 16, times 8: kept as green in its very smallest mip, which nothing else
/// reads. specked() needs it to make specks of the paper without changing how much paint there is.
static uint8_t spreadOf(const uint8_t*px,int w,int h,int c){double all=0;int n=0;for(int k=0;k<400;k++){int X=(int)((k*7919ull)%(uint32_t)std::max(w-16,1)),Y=(int)((k*104729ull)%(uint32_t)std::max(h-16,1)),W=std::min(w,16),H=std::min(h,16);double s=0,q=0;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){double v=px[((size_t)(Y+y)*w+X+x)*c]/255.;s+=v;q+=v*v;}s/=W*H;all+=q/(W*H)-s*s;n++;}return(uint8_t)std::clamp(sqrt(std::max(all/n,0.))*8*255+.5,1.,255.);}
API int32_t ds_tile(uint32_t kind,uint32_t sl,uint32_t tw,uint32_t th,const uint8_t*px,size_t n){@autoreleasepool{othersNo++;
 if(kind==2){if(sl>255)return 0;if(picT.size()<=sl)picT.resize(sl+1);picT[sl]=nil;if(!tw||!th)return 1;if(tw>8192||th>8192||n<(size_t)tw*th*4)return 0;MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:tw height:th mipmapped:YES];d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;id<MTLTexture>t=[D newTextureWithDescriptor:d];if(!t)return 0;[t replaceRegion:MTLRegionMake2D(0,0,tw,th)mipmapLevel:0 withBytes:px bytesPerRow:tw*4];upload(^{mips(t);});picT[sl]=t;return 1;}
 int c=n<(size_t)tw*th*2?1:n<(size_t)tw*th*4?2:4;if(!tw||!th||tw>8192||th>8192||sl>4095||n<(size_t)tw*th*c)return 0;MTLTextureDescriptor*td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:c==1?MTLPixelFormatR8Unorm:c==2?MTLPixelFormatRG8Unorm:MTLPixelFormatRGBA8Unorm width:tw height:th mipmapped:YES];td.storageMode=MTLStorageModeShared;td.usage=MTLTextureUsageShaderRead;id<MTLTexture>t=[D newTextureWithDescriptor:td];if(!t)return 0;tileGen++;
 {auto&v=kind?grV:tipV;auto&g=kind?grG:tipG;if(v.size()<=sl){v.resize(sl+1);g.resize(sl+1);}v[sl]=t;g[sl]=tileGen;}
 uint8_t last[2]={128,kind&&c==2?spreadOf(px,(int)tw,(int)th,c):(uint8_t)0};if(last[1]){double m=0;for(size_t i=0;i<(size_t)tw*th;i++)m+=px[i*2];last[0]=(uint8_t)(m/tw/th+.5);}
 if(tw!=th||(tw&(tw-1))){[t replaceRegion:MTLRegionMake2D(0,0,tw,th)mipmapLevel:0 withBytes:px bytesPerRow:tw*c];id<MTLBuffer>b=last[1]?[D newBufferWithBytes:last length:2 options:0]:nil;upload(^{mips(t);if(!b)return;id<MTLBlitCommandEncoder>e=[cmd() blitCommandEncoder];[e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:2 sourceBytesPerImage:2 sourceSize:MTLSizeMake(1,1,1)toTexture:t destinationSlice:0 destinationLevel:t.mipmapLevelCount-1 destinationOrigin:MTLOriginMake(0,0,0)];[e endEncoding];});return 1;}std::vector<uint8_t>a(px,px+(size_t)tw*th*c),b;
 for(int z=(int)tw,lv=0;;z/=2,lv++){if(z==1&&last[1]&&c==2)a[1]=last[1];[t replaceRegion:MTLRegionMake2D(0,0,z,z)mipmapLevel:lv withBytes:a.data()bytesPerRow:z*c];if(z==1)break;int h=z/2;b.resize(h*h*c);for(int y=0;y<h;y++)for(int x=0;x<h;x++)for(int k=0;k<c;k++)b[(y*h+x)*c+k]=(uint8_t)((a[(2*y*z+2*x)*c+k]+a[(2*y*z+2*x+1)*c+k]+a[((2*y+1)*z+2*x)*c+k]+a[((2*y+1)*z+2*x+1)*c+k]+2)/4);a.swap(b);}return 1;}}
API int32_t ds_sheet(uint32_t w,uint32_t h,const uint8_t*px,size_t n){@autoreleasepool{sheetT=nil;sheetG++;if(!w)return 1;if(w>4096||h>4096||n<(size_t)w*h*4)return 0;MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:YES];d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;id<MTLTexture>t=[D newTextureWithDescriptor:d];if(!t)return 0;[t replaceRegion:MTLRegionMake2D(0,0,w,h)mipmapLevel:0 withBytes:px bytesPerRow:w*4];upload(^{mips(t);});sheetT=t;return 1;}}
/// A picture file as a texture, upright, its longer side at most `most` pixels.
struct Pixels{int w=0,h=0;std::vector<uint8_t>b;};
/// A picture file as straight pixels; any thread may ask.
static Pixels pixels(NSString*path,int most){Pixels o;CGImageSourceRef s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],0);if(!s)return o;
 NSDictionary*q=@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(id)kCGImageSourceCreateThumbnailWithTransform:@YES,(id)kCGImageSourceThumbnailMaxPixelSize:@(most)};CGImageRef i=CGImageSourceCreateThumbnailAtIndex(s,0,(__bridge CFDictionaryRef)q);CFRelease(s);if(!i)return o;int w=(int)CGImageGetWidth(i),h=(int)CGImageGetHeight(i);std::vector<uint8_t>&b=o.b;b.resize((size_t)w*h*4);CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);CGContextRef c=CGBitmapContextCreate(b.data(),w,h,8,w*4,cs,(uint32_t)kCGImageAlphaPremultipliedLast|(uint32_t)kCGBitmapByteOrder32Big);if(c)CGContextDrawImage(c,CGRectMake(0,0,w,h),i);bool ok=c;if(c)CGContextRelease(c);CGColorSpaceRelease(cs);CGImageRelease(i);if(ok){o.w=w;o.h=h;}return o;}
static id<MTLTexture>textured(const Pixels&p){int w=p.w,h=p.h;if(!w||!h)return nil;
 MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:YES];d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;id<MTLTexture>t=[D newTextureWithDescriptor:d];if(!t)return nil;[t replaceRegion:MTLRegionMake2D(0,0,w,h)mipmapLevel:0 withBytes:p.b.data()bytesPerRow:w*4];upload(^{mips(t);});return t;}
static id<MTLTexture>picture(NSString*path,int most){return textured(pixels(path,most));}
#include "previews.h"
API int32_t ds_photo(const uint8_t*p,size_t n,float*o,size_t m){@autoreleasepool{photoT=nil;photoG++;if(!n||m<2)return 0;photoT=picture(str(p,n),2048);if(!photoT)return 0;o[0]=(float)photoT.width;o[1]=(float)photoT.height;return 1;}}
API int32_t ds_pic(uint32_t sl,const uint8_t*p,size_t n){@autoreleasepool{othersNo++;bool soon=sl&65536,large=sl&131072;sl&=65535;if(sl>255)return 0;if(picT.size()<=sl)picT.resize(sl+1);if(soon&&n)return picSoon(sl,str(p,n));forget(sl);picT[sl]=n?picture(str(p,n),large?4096:1024):nil;return picT[sl]?(int32_t)(picT[sl].width<<16|picT[sl].height):0;}}
API int32_t ds_grey(const uint8_t*p,size_t n,uint32_t most,uint8_t*o,size_t m,float*z,size_t k){@autoreleasepool{if(k<2||most<8||most>4096)return 0;CGImageSourceRef s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:str(p,n)],0);if(!s)return 0;
 CGImageRef i=CGImageSourceCreateThumbnailAtIndex(s,0,(__bridge CFDictionaryRef)@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(id)kCGImageSourceCreateThumbnailWithTransform:@YES,(id)kCGImageSourceThumbnailMaxPixelSize:@(most)});CFRelease(s);if(!i)return 0;size_t w=std::min<size_t>(CGImageGetWidth(i),most),h=std::min<size_t>(CGImageGetHeight(i),most);if(m<w*h){CGImageRelease(i);return 0;}
 CGColorSpaceRef cs=CGColorSpaceCreateDeviceGray();CGContextRef c=CGBitmapContextCreate(o,w,h,8,w,cs,kCGImageAlphaNone);CGColorSpaceRelease(cs);if(!c){CGImageRelease(i);return 0;}CGContextSetGrayFillColor(c,1,1);CGContextFillRect(c,CGRectMake(0,0,w,h));CGContextDrawImage(c,CGRectMake(0,0,w,h),i);CGContextRelease(c);CGImageRelease(i);z[0]=w;z[1]=h;return 1;}}
API int32_t ds_image(uint32_t kind,const uint8_t*p,size_t n,uint8_t*o,size_t m){@autoreleasepool{const int z=512;if(m<(size_t)z*z)return 0;CGImageSourceRef s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:str(p,n)],0);if(!s)return 0;
 // The thumbnail call also turns photos upright.
 CGImageRef i=CGImageSourceCreateThumbnailAtIndex(s,0,(__bridge CFDictionaryRef)@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(id)kCGImageSourceCreateThumbnailWithTransform:@YES,(id)kCGImageSourceThumbnailMaxPixelSize:@2048});CFRelease(s);if(!i)return 0;
 CGFloat w=CGImageGetWidth(i),h=CGImageGetHeight(i),k=kind?z/std::min(w,h):z/std::max(w,h);CGColorSpaceRef cs=CGColorSpaceCreateDeviceGray();CGContextRef c=CGBitmapContextCreate(o,z,z,8,z,cs,kCGImageAlphaNone);CGColorSpaceRelease(cs);CGContextSetGrayFillColor(c,1,1);CGContextFillRect(c,CGRectMake(0,0,z,z));CGContextSetInterpolationQuality(c,kCGInterpolationHigh);CGContextDrawImage(c,CGRectMake((z-w*k)/2,(z-h*k)/2,w*k,h*k),i);CGContextRelease(c);CGImageRelease(i);return 1;}}
API int64_t ds_files(const uint8_t*p,size_t n,uint8_t*o,size_t m){@autoreleasepool{NSString*d=str(p,n);NSMutableString*r=[NSMutableString string];for(NSString*f in [[NSFileManager.defaultManager contentsOfDirectoryAtPath:d error:nil]sortedArrayUsingSelector:@selector(compare:)]){BOOL dir=NO;if([NSFileManager.defaultManager fileExistsAtPath:[d stringByAppendingPathComponent:f]isDirectory:&dir]&&!dir)[r appendFormat:@"%@\n",f];}return out(r,o,m);}}
static std::atomic<bool>typing_{false};
#include "compose.h"
API void ds_leave(void){} // only a tablet with a back button has that
#ifdef DRAWSLOP_MAC
static void titled(NSString*s);
#else
API void ds_cursor(uint32_t k){(void)k;}
API float ds_lights(void){return 0;}
API void ds_bar(float,const float*,size_t){}
API int32_t ds_fullscreen(void){return 0;} // an app always has the whole screen here: the button hides the interface instead
#endif
static void memStat(const char*n);static void partSays(const std::string&s);
#if !TARGET_OS_IPHONE
#include <malloc/malloc.h>
/// How high the memory of the app went since the last time it was asked, looked at 25 times a second, and what of that was graphics and what the heap. For DS_PARTS.
static std::atomic<uint64_t>topAll{0},topGfx{0},topHeap{0};
static uint64_t footNow(){task_vm_info_data_t v;mach_msg_type_number_t c=TASK_VM_INFO_COUNT;return task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&c)?0:v.phys_footprint;}
static void topLook(){uint64_t f=footNow();if(f<=topAll)return;topAll=f;topGfx=D.currentAllocatedSize;malloc_statistics_t m;malloc_zone_statistics(nullptr,&m);topHeap=m.size_in_use;}
#endif
API void ds_title(const uint8_t*p,size_t n){
#ifdef DRAWSLOP_MAC
 @autoreleasepool{titled(str(p,n));}
#endif
#if !TARGET_OS_IPHONE
 // DS_PARTS=1: what each part of an export by script took: time, processor time of all cores, and time of the chip.
 static const bool on=getenv("DS_PARTS");if(!on)return;static double t,c,w,x;static std::string was;static bool looks=false;if(!looks){looks=true;std::thread([]{for(;;){topLook();usleep(40000);}}).detach();}double T=CACurrentMediaTime()*1000,C=clock()/(double)CLOCKS_PER_SEC*1000,W=chipMs,X=chipPx/1e6;if(!was.empty())printf("part %-10s %6.0f ms, processor %6.0f ms, chip %6.0f ms, %7.0fM pixels: %6.0f ms on an iPad, graphics %4zu MB, at most %4zu, waited for shaders %.0f ms so far\n",was.c_str(),T-t,C-c,W-w,X-x,(X-x)*1e3/150,(size_t)D.currentAllocatedSize>>20,mostMem>>20,fastMs);mostMem=D.currentAllocatedSize;topLook();if(!was.empty()){printf("mem  %-10s highest %4llu MB: graphics %4llu, heap %4llu; now %4llu\n",was.c_str(),topAll.load()>>20,topGfx.load()>>20,topHeap.load()>>20,footNow()>>20);memStat(was.c_str());}topAll=0;t=T;c=C;w=W;x=X;was.assign((const char*)p,n);partSays(was);fflush(stdout);
#endif
 (void)p;(void)n;}
#include "export_log.h"
#include "crash.h"
/// Where the memory goes, in MB: all of the app, now and at its worst, and what the pictures and buffers hold.
static double cutsMbM(){size_t b=cutSpareM.allocatedSize;for(auto&c:packM)b+=c.t.allocatedSize+c.map.allocatedSize+c.little.allocatedSize;return b/1048576.;}
static double cutsMbN(){size_t b=0;for(auto&c:packN)b+=c.t.allocatedSize+c.map.allocatedSize;return b/1048576.;}
static double cutsMb(){size_t b=cutSpare.allocatedSize;for(auto&c:cutK)b+=c.t.allocatedSize;return b/1048576.;}
static void memStat(const char*n){task_vm_info_data_t v;mach_msg_type_number_t c=TASK_VM_INFO_COUNT;if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&c))return;auto mb=[](double b){return b/1048576;};auto set=[&](const Set&s){size_t b=0;for(id<MTLTexture>t:{s.bef,s.jobBef,s.msk,s.ms,s.st,s.tmp,s.art,s.ac,s.live,s.back})b+=t.allocatedSize;for(auto t:s.ly)b+=t.allocatedSize;return mb(b);};
 size_t p=0,q=0,r=0,t=0,m=0;for(auto&x:pool)p+=x->c.allocatedSize+x->m.allocatedSize;for(auto&x:carries)q+=x.second->bytes();for(auto&x:bases){r+=x->t.allocatedSize;if(x->set)r+=(size_t)(set(*x->set)*1048576);}for(auto*l:{&tipV,&grV,&poolT})for(auto&x:*l)t+=x.allocatedSize;for(auto&x:laterP)m+=x.from.length;
 size_t o=0,u=0,y=0,g=0,w=0,e=0;for(auto&x:olds)o+=x.bytes();for(auto&x:past)u+=x.t.allocatedSize;for(auto&x:picT)y+=x.allocatedSize;y+=photoT.allocatedSize+sheetT.allocatedSize+grainT.allocatedSize+atlasT.allocatedSize;for(auto&x:ups)g+=x.bytes;auto sim=[](const Sim&x){return x.cv.length+x.un.length+x.seen.length;};w=sim(scratch)+sim(mixNow.sim)+lmAcc.allocatedSize+turnT.allocatedSize;for(auto&x:lm)w+=sim(x.sim)+x.c.bytes();w+=(size_t)((set(R)+set(A)+set(H))*1048576);for(auto&x:ld)if(x.src!=1)e=std::max(e,(size_t)x.start+x.count);
 malloc_statistics_t hp;malloc_zone_statistics(nullptr,&hp);printf("%s heap: %.0f MB in use, %.0f held\n",n,mb(hp.size_in_use),mb(hp.size_allocated));
 printf("%s memory: %.0f MB, worst %.0f, graphics %.0f: points %.0f, screen %.0f, small %.0f, large %.0f, strokes %.0f, mixing %.0f + %.0f, tips and papers %.0f, live %.0f, points on their way %.0f, views seen before %.0f, undo pictures %.0f, interface %.0f, uploads %.0f, other %.0f; in use %.0f of the points\n",n,mb(v.phys_footprint),mb(v.ledger_phys_footprint_peak),mb(D.currentAllocatedSize),mb(vbS.length),set(M)+cutsMbM(),set(N)+cutsMbN(),set(K)+cutsMb(),mb(p),mb(q),mb(r),mb(t),mb(vbL[0].length+vbL[1].length+vbU[0].length+vbU[1].length+sb[0].length+sb[1].length),mb(m),mb(o),mb(u),mb(y),mb(g),mb(w),mb(e*sizeof(DsVtx)));}
/// DS_PARTS=1: what all of it took, for tests: brush pixels and time of the chip, processor time, memory now and at its worst.
static void tellAll(){if(!getenv("DS_PARTS"))return;atexit([]{task_vm_info_data_t v;mach_msg_type_number_t n=TASK_VM_INFO_COUNT;task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&n);printf("whole chip %.0f ms %.0fM pixels, processor %.0f ms, memory %.0f worst %.0f MB\n",chipMs.load(),chipPx.load()/1e6,clock()/(double)CLOCKS_PER_SEC*1000,v.phys_footprint/1048576.,v.ledger_phys_footprint_peak/1048576.);fflush(stdout);});}
/// DS_PARTS=1: the longest the app was not listening, from one look at the pen to the next: that long the bar stands still and nobody can stop. An iPad: the processor of
/// this thread 2.75 times as long, and 100 million brush pixels a second.
static std::string partNow="opening";
#if !TARGET_OS_IPHONE
static void cancelBegins(const std::string&s);
static void cancelTold();
#endif
#if TARGET_OS_IPHONE
static void partSays(const std::string&s){partNow=s;}
#else
// The slow chip of the tests starts with nothing to do: at full speed all of the opening is handed in at once, 11 seconds of it for an iPad, where the screen paints in portions.
static void partSays(const std::string&s){if(partNow=="opening"){chipFree=CACurrentMediaTime();chipDone.clear();}partNow=s;cancelBegins(s);cancelTold();}
#endif
static void listenTold(){static const bool on=getenv("DS_PARTS");if(!on)return;static double c,x,k;struct Wait{double ms,cpu,px;std::string s;};static std::vector<Wait>top;static bool once=false;timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);double C=t.tv_sec*1e3+t.tv_nsec/1e6,X=chipPx/1e6,K=CACurrentMediaTime()*1000;if(once&&partNow!="opening"){Wait w{chipPace?(K-k)+(C-c)*1.75:(C-c)*2.75+(X-x)*10,C-c,X-x,partNow};if(w.ms>60){top.push_back(w);std::sort(top.begin(),top.end(),[](const Wait&a,const Wait&b){return a.ms>b.ms;});if(top.size()>12)top.pop_back();}}
 if(!once){once=true;atexit([]{for(auto&w:top)printf("wait %-9s about %5.0f ms on an iPad: this thread %5.0f ms, %5.0fM pixels\n",w.s.c_str(),w.ms,w.cpu,w.px);fflush(stdout);});}c=C;x=X;k=K;}
static void common(){tellAll();startLog();t0_=CACurrentMediaTime();wake=dispatch_semaphore_create(0);tick=dispatch_semaphore_create(0);inflight=dispatch_semaphore_create(RING);}

#if TARGET_OS_IPHONE
// ---- iPad
extern "C" int blood_main(int,char**,char**);
static UIViewController*VC;
static void onMain(void(^b)(void)){if(NSThread.isMainThread)b();else dispatch_async(dispatch_get_main_queue(),b);}
static void typedAway();
@interface Canvas:UIView @property(nonatomic,readonly)bool touched; @end
@implementation Canvas{NSMapTable<UITouch*,NSNumber*>*ids;uint32_t next;}
+(Class)layerClass{return CAMetalLayer.class;}
-(instancetype)initWithFrame:(CGRect)f{self=[super initWithFrame:f];self.multipleTouchEnabled=YES;ids=[NSMapTable strongToStrongObjectsMapTable];UIHoverGestureRecognizer*h=[[UIHoverGestureRecognizer alloc]initWithTarget:self action:@selector(hover:)];h.cancelsTouchesInView=NO;[self addGestureRecognizer:h];return self;}
-(BOOL)canBecomeFirstResponder{return YES;}
-(bool)touched{return ids.count>0;}
/// The app is left with a pen or finger still down: what is being drawn ends here, so that it is in what is saved next. The system takes the touches away only after that.
-(void)letGo{for(UITouch*t in ids){CGPoint p=[t locationInView:self];DsEv e={};e.kind=11;e.flags=256;e.dev=t.type==UITouchTypePencil?1:t.type==UITouchTypeIndirectPointer?0:2;e.id=[ids objectForKey:t].unsignedIntValue;e.x=(float)p.x*dpi;e.y=(float)p.y*dpi;e.t=nowms();post(e);}}
-(void)layoutSubviews{[super layoutSubviews];float s=(float)self.window.screen.nativeScale?:2,w=roundf(self.bounds.size.width*s),h=roundf(self.bounds.size.height*s);if(w<64||h<64)return;if(!pumped){cw=w;ch=h;}DsEv e={};e.kind=8;e.x=w;e.y=h;e.t=nowms();post(e);}
static uint32_t mods(UIKeyModifierFlags m){return(m&(UIKeyModifierControl|UIKeyModifierCommand)?8:0)|(m&UIKeyModifierShift?16:0)|(m&UIKeyModifierAlternate?32:0);}
/// How the Pencil is held, as a pen tablet says it: the angles of its shadows on an upright wall along x and one along y.
static void leaning(DsEv&e,float al,float az){float q=1/tanf(std::max(.05f,al));e.tx=atanf(cosf(az)*q)*57.29578f;e.ty=atanf(sinf(az)*q)*57.29578f;}
/// A Pencil held just above the glass (newer iPads), or a mouse or trackpad. While something touches, the touches tell where it is.
-(void)hover:(UIHoverGestureRecognizer*)g{if(ids.count)return;DsEv e={};e.t=nowms();e.id=1;if(g.state!=UIGestureRecognizerStateBegan&&g.state!=UIGestureRecognizerStateChanged){e.kind=14;post(e);return;}
 CGPoint p=[g locationInView:self];e.kind=10;e.x=(float)p.x*dpi;e.y=(float)p.y*dpi;e.p=.5f;e.flags=mods(g.modifierFlags);
 if(@available(iOS 16.4,*)){float al=(float)g.altitudeAngle;if(g.zOffset>0||al<1.56f){e.dev=1;leaning(e,al,(float)[g azimuthAngleInView:self]);if(@available(iOS 17.5,*))e.tw=(float)g.rollAngle*57.29578f;}}post(e);}
-(void)send:(NSSet<UITouch*>*)ts event:(UIEvent*)ev kind:(uint32_t)k{float s=dpi;
 for(UITouch*t in ts){NSNumber*n=[ids objectForKey:t];if(!n){n=@(++next);[ids setObject:n forKey:t];}bool pen=t.type==UITouchTypePencil,mouse=t.type==UITouchTypeIndirectPointer;
  NSArray<UITouch*>*all=k==2||k==3?[ev coalescedTouchesForTouch:t]:nil;if(!all.count)all=@[t];size_t left=all.count; // the last points of a flick arrive together with its end
  for(UITouch*c in all){left--;CGPoint p=pen?[c preciseLocationInView:self]:[c locationInView:self];DsEv e={};e.kind=k==3&&left?2:k;e.dev=pen?1:mouse?0:2;e.id=n.unsignedIntValue;e.flags=mods(ev.modifierFlags);if(mouse&&(ev.buttonMask&UIEventButtonMaskSecondary))e.flags|=2;e.x=(float)p.x*s;e.y=(float)p.y*s;e.t=(uint32_t)(std::max(0.,c.timestamp-t0_)*1000);
   // A normal Pencil press reads as 1.0 of about 4.2, so the low end is lifted to match a pen tablet.
   // Force is measured along the Pencil: leaning it the same press on the paper reads lower, so that is made up for.
   double lie=pen?std::max(.5,sin((double)c.altitudeAngle)):1;e.p=pen&&c.maximumPossibleForce>0?powf((float)std::clamp(c.force/c.maximumPossibleForce/lie,0.,1.),.6f):.5f;
   if(pen)leaning(e,(float)c.altitudeAngle,(float)[c azimuthAngleInView:self]);if(@available(iOS 17.5,*))if(pen)e.tw=(float)c.rollAngle*57.29578f;/* only a Pencil Pro; the others say 0 */post(e);}
  if(k==3||k==11)[ids removeObjectForKey:t];}}
-(void)touchesBegan:(NSSet*)t withEvent:(UIEvent*)e{if(typing_)typedAway();[self send:t event:e kind:1];}
-(void)touchesMoved:(NSSet*)t withEvent:(UIEvent*)e{[self send:t event:e kind:2];}
-(void)touchesEnded:(NSSet*)t withEvent:(UIEvent*)e{[self send:t event:e kind:3];}
-(void)touchesCancelled:(NSSet*)t withEvent:(UIEvent*)e{[self send:t event:e kind:11];}
/// What is printed on the two keys right of P, as far as they have been pressed: nobody else tells.
static std::atomic<uint16_t>signs_[2];
/// The number Windows gives a key. Letters and signs go by what the keyboard types; numbers and the two keys right of P by their place, and so does all of another alphabet.
static uint32_t vk(UIKey*k){long u=k.keyCode;if(u>=UIKeyboardHIDUsageKeyboard1&&u<=UIKeyboardHIDUsageKeyboard9)return(uint32_t)(49+u-UIKeyboardHIDUsageKeyboard1);if(u>=UIKeyboardHIDUsageKeypad1&&u<=UIKeyboardHIDUsageKeypad9)return(uint32_t)(49+u-UIKeyboardHIDUsageKeypad1);if(u>=UIKeyboardHIDUsageKeyboardF1&&u<=UIKeyboardHIDUsageKeyboardF12)return(uint32_t)(112+u-UIKeyboardHIDUsageKeyboardF1);
 switch(u){case UIKeyboardHIDUsageKeyboard0:case UIKeyboardHIDUsageKeypad0:return 48;case UIKeyboardHIDUsageKeyboardReturnOrEnter:case UIKeyboardHIDUsageKeypadEnter:return 13;case UIKeyboardHIDUsageKeyboardEscape:return 27;case UIKeyboardHIDUsageKeyboardDeleteOrBackspace:return 8;case UIKeyboardHIDUsageKeyboardDeleteForward:return 46;case UIKeyboardHIDUsageKeyboardTab:return 9;case UIKeyboardHIDUsageKeyboardSpacebar:return 32;case UIKeyboardHIDUsageKeyboardLeftArrow:return 37;case UIKeyboardHIDUsageKeyboardUpArrow:return 38;case UIKeyboardHIDUsageKeyboardRightArrow:return 39;case UIKeyboardHIDUsageKeyboardDownArrow:return 40;
  case UIKeyboardHIDUsageKeyboardPageUp:return 33;case UIKeyboardHIDUsageKeyboardPageDown:return 34;case UIKeyboardHIDUsageKeyboardEnd:return 35;case UIKeyboardHIDUsageKeyboardHome:return 36;case UIKeyboardHIDUsageKeypadPlus:return 187;case UIKeyboardHIDUsageKeypadHyphen:return 189;
  case UIKeyboardHIDUsageKeyboardLeftShift:case UIKeyboardHIDUsageKeyboardRightShift:return 16;case UIKeyboardHIDUsageKeyboardLeftControl:case UIKeyboardHIDUsageKeyboardRightControl:case UIKeyboardHIDUsageKeyboardLeftGUI:case UIKeyboardHIDUsageKeyboardRightGUI:return 17;case UIKeyboardHIDUsageKeyboardLeftAlt:case UIKeyboardHIDUsageKeyboardRightAlt:return 18;}
 NSString*s=k.charactersIgnoringModifiers.uppercaseString;unichar c=s.length==1?[s characterAtIndex:0]:0;if(c>='A'&&c<='Z')return c;
 if(u==UIKeyboardHIDUsageKeyboardOpenBracket||u==UIKeyboardHIDUsageKeyboardCloseBracket){bool r=u==UIKeyboardHIDUsageKeyboardCloseBracket;if(c>32&&!(k.modifierFlags&(UIKeyModifierShift|UIKeyModifierAlternate)))signs_[r]=c;return r?221:219;}
 switch(c){case'[':return 219;case']':return 221;case'=':case'+':return 187;case'-':case'_':return 189;case',':case'<':return 188;case'.':case'>':return 190;case';':case':':return 186;case'/':case'?':return 191;case'`':case'~':return 192;case'\\':case'|':return 220;case'\'':case'"':return 222;}
 if(c>32&&c<128)return 0;if(u>=UIKeyboardHIDUsageKeyboardA&&u<=UIKeyboardHIDUsageKeyboardZ)return(uint32_t)(65+u-UIKeyboardHIDUsageKeyboardA);
 switch(u){case UIKeyboardHIDUsageKeyboardEqualSign:return 187;case UIKeyboardHIDUsageKeyboardHyphen:return 189;case UIKeyboardHIDUsageKeyboardComma:return 188;case UIKeyboardHIDUsageKeyboardPeriod:return 190;case UIKeyboardHIDUsageKeyboardSlash:return 191;case UIKeyboardHIDUsageKeyboardSemicolon:return 186;case UIKeyboardHIDUsageKeyboardQuote:return 222;case UIKeyboardHIDUsageKeyboardBackslash:return 220;case UIKeyboardHIDUsageKeyboardGraveAccentAndTilde:return 192;}return 0;}
-(void)typed:(uint32_t)c{DsEv e={};e.kind=13;e.key=c;e.t=nowms();post(e);}
-(void)keys:(NSSet<UIPress*>*)ps kind:(uint32_t)k{for(UIPress*p in ps)if(p.key){uint32_t v=vk(p.key);if(!v)continue;if(k==5&&typing_){if(marked_.length&&v!=16&&v!=17&&v!=18)continue;/* it chooses or puts together, and is none for the app */if(walks(v))typedAway();}DsEv e={};e.kind=k;e.key=v;e.flags=mods(p.key.modifierFlags);e.t=nowms();post(e);}}
-(void)pressesBegan:(NSSet<UIPress*>*)p withEvent:(UIPressesEvent*)e{[self keys:p kind:5];if(typing_)[super pressesBegan:p withEvent:e];}
-(void)pressesEnded:(NSSet<UIPress*>*)p withEvent:(UIPressesEvent*)e{[self keys:p kind:6];if(typing_)[super pressesEnded:p withEvent:e];}
-(void)pressesCancelled:(NSSet<UIPress*>*)p withEvent:(UIPressesEvent*)e{[self keys:p kind:6];}
@end
#include "reach.h"
// Takes text for a search field the app draws itself: an unseen view that brings up the keyboard. Key presses still reach the canvas behind it.
#include "typer.h"
@interface Typer:UIView<UITextInput> @property(nonatomic)UITextSmartQuotesType smartQuotesType;@property(nonatomic)UITextSmartDashesType smartDashesType;@property(nonatomic)UITextSmartInsertDeleteType smartInsertDeleteType;@property(nonatomic,copy)NSDictionary<NSAttributedStringKey,id>*markedTextStyle;@property(nonatomic,weak)id<UITextInputDelegate>inputDelegate; @property(nonatomic)UITextAutocorrectionType autocorrectionType;@property(nonatomic)UITextAutocapitalizationType autocapitalizationType;@property(nonatomic)UITextSpellCheckingType spellCheckingType;@property(nonatomic)UIReturnKeyType returnKeyType; @end
@implementation Typer{UITextInputStringTokenizer*words;}
-(BOOL)canBecomeFirstResponder{return YES;}
-(BOOL)hasText{return YES;}
-(void)insertText:(NSString*)s{cmpPut(s,NSMakeRange(NSNotFound,0));}
-(void)deleteBackward{if(marked_.length){NSString*s=[marked_ substringToIndex:[marked_ rangeOfComposedCharacterSequenceAtIndex:marked_.length-1].location];cmpMark(s,NSMakeRange(s.length,0),NSMakeRange(NSNotFound,0));}else cmpBack();}
// What the system asks for to put letters together: places are numbers in cmpText().
-(NSString*)textInRange:(UITextRange*)r{NSString*t=cmpText();NSRange q=NSIntersectionRange(span(r),NSMakeRange(0,t.length));return[t substringWithRange:q];}
-(void)replaceRange:(UITextRange*)r withText:(NSString*)s{cmpPut(s,span(r));}
-(UITextRange*)selectedTextRange{return[LetterSpan of:cmpSel()];}
-(void)setSelectedTextRange:(UITextRange*)r{} // the caret is the app's, and stays at the end of what was typed
-(UITextRange*)markedTextRange{return marked_.length?[LetterSpan of:NSMakeRange(saidNow().length,marked_.length)]:nil;}
-(void)setMarkedText:(NSString*)s selectedRange:(NSRange)q{cmpMark(s?:@"",q,NSMakeRange(NSNotFound,0));}
-(void)unmarkText{cmpKeep();}
-(UITextPosition*)beginningOfDocument{return[LetterSpot at:0];}
-(UITextPosition*)endOfDocument{return[LetterSpot at:cmpText().length];}
-(UITextRange*)textRangeFromPosition:(UITextPosition*)a toPosition:(UITextPosition*)b{const NSInteger x=((LetterSpot*)a).n,y=((LetterSpot*)b).n;return[LetterSpan of:NSMakeRange(std::min(x,y),std::abs(x-y))];}
-(UITextPosition*)positionFromPosition:(UITextPosition*)a offset:(NSInteger)k{const NSInteger n=((LetterSpot*)a).n+k;return n<0||n>(NSInteger)cmpText().length?nil:[LetterSpot at:n];}
-(UITextPosition*)positionFromPosition:(UITextPosition*)a inDirection:(UITextLayoutDirection)d offset:(NSInteger)k{return[self positionFromPosition:a offset:d==UITextLayoutDirectionLeft||d==UITextLayoutDirectionUp?-k:k];}
-(NSComparisonResult)comparePosition:(UITextPosition*)a toPosition:(UITextPosition*)b{const NSInteger x=((LetterSpot*)a).n,y=((LetterSpot*)b).n;return x<y?NSOrderedAscending:x>y?NSOrderedDescending:NSOrderedSame;}
-(NSInteger)offsetFromPosition:(UITextPosition*)a toPosition:(UITextPosition*)b{return((LetterSpot*)b).n-((LetterSpot*)a).n;}
-(id<UITextInputTokenizer>)tokenizer{if(!words)words=[[UITextInputStringTokenizer alloc]initWithTextInput:self];return words;}
-(UITextPosition*)positionWithinRange:(UITextRange*)r farthestInDirection:(UITextLayoutDirection)d{return d==UITextLayoutDirectionLeft||d==UITextLayoutDirectionUp?r.start:r.end;}
-(UITextRange*)characterRangeByExtendingPosition:(UITextPosition*)a inDirection:(UITextLayoutDirection)d{const NSInteger n=((LetterSpot*)a).n;const bool back=d==UITextLayoutDirectionLeft||d==UITextLayoutDirectionUp;return back?[LetterSpan of:NSMakeRange(0,n)]:[LetterSpan of:NSMakeRange(n,cmpText().length-n)];}
-(NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition*)a inDirection:(UITextStorageDirection)d{return NSWritingDirectionLeftToRight;}
-(void)setBaseWritingDirection:(NSWritingDirection)d forRange:(UITextRange*)r{}
/// The choices for a real keyboard stand at the caret.
-(CGRect)caretRectForPosition:(UITextPosition*)a{return CGRectMake(caretX/dpi,caretY/dpi,2,std::max(caretH/dpi,16.f));}
-(CGRect)firstRectForRange:(UITextRange*)r{return[self caretRectForPosition:r.start];}
-(NSArray<UITextSelectionRect*>*)selectionRectsForRange:(UITextRange*)r{return @[];}
-(UITextPosition*)closestPositionToPoint:(CGPoint)p{return self.endOfDocument;}
-(UITextPosition*)closestPositionToPoint:(CGPoint)p withinRange:(UITextRange*)r{return r.end;}
-(UITextRange*)characterRangeAtPoint:(CGPoint)p{return nil;}
// The keyboard has a key of its own to put it away.
-(BOOL)resignFirstResponder{cmpKeep();saidGone();bool was=typing_.exchange(false);BOOL r=[super resignFirstResponder];if(was){[(Canvas*)self.superview typed:27];UIView*v=self.superview;dispatch_async(dispatch_get_main_queue(),^{[v becomeFirstResponder];});}return r;}
@end
static Typer*typer_;
/// The caret is put somewhere else, by a finger or an arrow: what was being put together stays as it is, and the system begins anew.
static void typedAway(){if(!typer_||(!marked_.length&&!saidNow().length))return;id<UITextInputDelegate>q=typer_.inputDelegate;[q textWillChange:typer_];[q selectionWillChange:typer_];cmpKeep();saidGone();[q selectionDidChange:typer_];[q textDidChange:typer_];}
@interface Root:UIViewController @end
@implementation Root
-(void)loadView{Canvas*c=[[Canvas alloc]initWithFrame:UIScreen.mainScreen.bounds];self.view=c;static Reach*reach;reach=[Reach new];[reach start:c];ML=(CAMetalLayer*)c.layer;
#if TARGET_OS_SIMULATOR
 // DS_SIZE=2224x1668 gives the app the pixels of another iPad, in the top left corner of the simulated one.
 float w,h,s=(float)UIScreen.mainScreen.nativeScale;if(const char*z=getenv("DS_SIZE"))if(sscanf(z,"%fx%f",&w,&h)==2){self.view=[UIView new];c.frame=CGRectMake(0,0,w/s,h/s);[self.view addSubview:c];}
#endif
}
-(void)viewDidAppear:(BOOL)a{[super viewDidAppear:a];[self.view becomeFirstResponder];}
-(BOOL)prefersStatusBarHidden{return YES;}
-(UIInterfaceOrientationMask)supportedInterfaceOrientations{return UIInterfaceOrientationMaskAll;}
-(BOOL)prefersHomeIndicatorAutoHidden{return YES;}
-(UIRectEdge)preferredScreenEdgesDeferringSystemGestures{return UIRectEdgeAll;}
@end
// Shader editor: a plain text sheet. The app notices the saved file and recompiles.
@interface Editor:UIViewController @property NSString*path; @end
@implementation Editor{UITextView*tv;}
-(void)viewDidLoad{[super viewDidLoad];self.title=@"Brush shader";tv=[[UITextView alloc]initWithFrame:self.view.bounds];tv.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;tv.font=[UIFont monospacedSystemFontOfSize:14 weight:UIFontWeightRegular];tv.autocorrectionType=UITextAutocorrectionTypeNo;tv.autocapitalizationType=UITextAutocapitalizationTypeNone;tv.smartQuotesType=UITextSmartQuotesTypeNo;tv.smartDashesType=UITextSmartDashesTypeNo;tv.text=[NSString stringWithContentsOfFile:self.path encoding:NSUTF8StringEncoding error:nil];[self.view addSubview:tv];
 self.navigationItem.leftBarButtonItem=[[UIBarButtonItem alloc]initWithBarButtonSystemItem:UIBarButtonSystemItemClose target:self action:@selector(shut)];self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"Apply" style:UIBarButtonItemStyleDone target:self action:@selector(save)];}
-(void)save{[tv.text writeToFile:self.path atomically:YES encoding:NSUTF8StringEncoding error:nil];}
-(void)shut{[self dismissViewControllerAnimated:YES completion:nil];}
@end
API void ds_menu(uint32_t,uint32_t,uint32_t){}
API int64_t ds_key_name(uint32_t k,uint8_t*o,size_t n){@autoreleasepool{uint16_t c=k==219?signs_[0].load():k==221?signs_[1].load():0;return c?out([NSString stringWithCharacters:&c length:1],o,n):0;}}
API void ds_typing(uint32_t on){onMain(^{Typer*t=typer_;UIView*v=VC.view;if(!t){t=typer_=[[Typer alloc]initWithFrame:CGRectMake(0,0,1,1)];t.userInteractionEnabled=NO;t.autocorrectionType=UITextAutocorrectionTypeNo;t.autocapitalizationType=UITextAutocapitalizationTypeNone;t.spellCheckingType=UITextSpellCheckingTypeNo;t.smartQuotesType=UITextSmartQuotesTypeNo;t.smartDashesType=UITextSmartDashesTypeNo;t.smartInsertDeleteType=UITextSmartInsertDeleteTypeNo;t.returnKeyType=UIReturnKeySearch;t.inputAssistantItem.leadingBarButtonGroups=@[];t.inputAssistantItem.trailingBarButtonGroups=@[];[v addSubview:t];}
 t.returnKeyType=on==2?UIReturnKeyDone:UIReturnKeySearch;typing_=on;if(on)[t becomeFirstResponder];else if(t.isFirstResponder){[t resignFirstResponder];[v becomeFirstResponder];}});}
API void ds_reveal(const uint8_t*p,size_t n){NSString*s=str(p,n);onMain(^{Editor*e=[Editor new];e.path=s;[VC presentViewController:[[UINavigationController alloc]initWithRootViewController:e]animated:YES completion:nil];});}
// File dialogs. The app thread waits here while the main thread shows them.
static NSString*docs(){return NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;}
/// The path of a file within Documents as the app itself spells it, or nil for a file elsewhere.
static NSString*own(NSString*p){NSString*d=[docs() stringByResolvingSymlinksInPath],*q=[p stringByResolvingSymlinksInPath];return[q hasPrefix:[d stringByAppendingString:@"/"]]?[docs() stringByAppendingPathComponent:[q substringFromIndex:d.length+1]]:nil;}
// Files opened where they are, in iCloud Drive or another app. Permission for one lasts as long as the app runs, so a bookmark of it is kept for the next time.
static NSURL*held;static NSMutableDictionary<NSString*,NSURL*>*held_;
static void hold(NSURL*u,NSString*path){if(!held_)held_=[NSMutableDictionary new];if(held&&![held isEqual:u]){[held stopAccessingSecurityScopedResource];[held_ removeAllObjects];}held=u;held_[path]=u;
 NSData*b=[u bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark includingResourceValuesForKeys:nil relativeToURL:nil error:nil];if(!b)return;NSUserDefaults*s=NSUserDefaults.standardUserDefaults;NSMutableDictionary*m=[([s dictionaryForKey:@"opened"]?:@{}) mutableCopy];m[path]=b;[s setObject:m forKey:@"opened"];}
/// Makes a picked file readable at its own path and remembers it. The path, or nil when it cannot be read.
static NSString*reach(NSURL*u){if(!u)return nil;if(NSString*p=own(u.path))return p;if(![u startAccessingSecurityScopedResource])return nil;__block bool ok=false;NSError*e=nil;[[[NSFileCoordinator alloc]initWithFilePresenter:nil]coordinateReadingItemAtURL:u options:0 error:&e byAccessor:^(NSURL*n){ok=[NSFileManager.defaultManager isReadableFileAtPath:n.path];}];
 if(!ok){NSLog(@"open: %@",e);[u stopAccessingSecurityScopedResource];return nil;}hold(u,u.path);return u.path;}
/// Writes a file back to where it was opened. Files of the app itself are none of its business: -1.
API int32_t ds_put(const uint8_t*p,size_t n,const uint8_t*d,size_t m){@autoreleasepool{NSString*path=str(p,n);if(own(path))return -1;NSURL*u=held_[path];
 if(!u){NSData*b=[NSUserDefaults.standardUserDefaults dictionaryForKey:@"opened"][path];BOOL old=NO;if(b)u=[NSURL URLByResolvingBookmarkData:b options:0 relativeToURL:nil bookmarkDataIsStale:&old error:nil];if(!u||![u startAccessingSecurityScopedResource])return 0;hold(u,path);}
 if(!m)return[NSFileManager.defaultManager isWritableFileAtPath:u.path]?1:0;
 NSData*b=[NSData dataWithBytes:d length:m];__block bool ok=false;__block NSError*w=nil;NSError*e=nil;[[[NSFileCoordinator alloc]initWithFilePresenter:nil]coordinateWritingItemAtURL:u options:NSFileCoordinatorWritingForReplacing error:&e byAccessor:^(NSURL*t){NSError*x=nil;ok=[b writeToURL:t options:NSDataWritingAtomic error:&x]||[b writeToURL:t options:0 error:&x];w=x;}];
 if(!ok)NSLog(@"save: %@ %@",e,w);return ok?1:0;}}
@interface Picker:NSObject<UIDocumentPickerDelegate,PHPickerViewControllerDelegate> @property(copy)void(^done)(NSString*);@property BOOL stays,folder; @end
#include "backup.h"
@implementation Picker
-(void)documentPicker:(UIDocumentPickerViewController*)c didPickDocumentsAtURLs:(NSArray<NSURL*>*)u{void(^done)(NSString*)=self.done;NSURL*f=u.firstObject;if(self.folder){done(vaultPicked(f));return;}if(!self.stays){done(f.path);return;}
 // A file that stays where it is may still have to come from the cloud first.
 dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{done(reach(f));});}
-(void)picker:(PHPickerViewController*)c didFinishPicking:(NSArray<PHPickerResult*>*)r{[c dismissViewControllerAnimated:YES completion:nil];NSItemProvider*p=r.firstObject.itemProvider;void(^done)(NSString*)=self.done;if(!p){done(nil);return;}
 [p loadFileRepresentationForTypeIdentifier:UTTypeImage.identifier completionHandler:^(NSURL*u,NSError*e){if(!u){done(nil);return;}NSString*to=[NSTemporaryDirectory() stringByAppendingPathComponent:[@"picked." stringByAppendingString:u.pathExtension.length?u.pathExtension:@"jpg"]];[NSFileManager.defaultManager removeItemAtPath:to error:nil];done([NSFileManager.defaultManager copyItemAtPath:u.path toPath:to error:nil]?to:nil);}];}
-(void)documentPickerWasCancelled:(UIDocumentPickerViewController*)c{self.done(nil);}
@end
/// The name the app proposes, put in the buffer before it asks.
static NSString*named(const uint8_t*o,size_t n){size_t k=0;while(k<n&&o[k])k++;NSString*s=k?str(o,k):nil;return s.length?s:@"Untitled";}
static void askName(NSString*ext,NSString*was,void(^done)(NSString*)){UIAlertController*a=[UIAlertController alertControllerWithTitle:@"Save as" message:@"Saved in Files, On My iPad, Drawslop." preferredStyle:UIAlertControllerStyleAlert];__weak UIAlertController*wa=a;[a addTextFieldWithConfigurationHandler:^(UITextField*f){f.text=was;f.clearButtonMode=UITextFieldViewModeAlways;}];
 [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:^(UIAlertAction*x){done(nil);}]];
 [a addAction:[UIAlertAction actionWithTitle:@"Save" style:UIAlertActionStyleDefault handler:^(UIAlertAction*x){NSString*s=[[wa.textFields.firstObject.text stringByReplacingOccurrencesOfString:@"/" withString:@"-"]stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];while([s hasPrefix:@"."])s=[s substringFromIndex:1];if(!s.length)s=@"Untitled";NSString*p=[docs() stringByAppendingPathComponent:[s.pathExtension isEqualToString:ext]?s:[s stringByAppendingPathExtension:ext]];
  if(![NSFileManager.defaultManager fileExistsAtPath:p]){done(p);return;}
  UIAlertController*r=[UIAlertController alertControllerWithTitle:[NSString stringWithFormat:@"Replace “%@”?",p.lastPathComponent]message:nil preferredStyle:UIAlertControllerStyleAlert];[r addAction:[UIAlertAction actionWithTitle:@"Rename" style:UIAlertActionStyleCancel handler:^(UIAlertAction*y){askName(ext,s,done);}]];[r addAction:[UIAlertAction actionWithTitle:@"Replace" style:UIAlertActionStyleDestructive handler:^(UIAlertAction*y){done(p);}]];[VC presentViewController:r animated:YES completion:nil];}]];
 [VC presentViewController:a animated:YES completion:nil];}
API int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){@autoreleasepool{k=std::min(k,14u);static NSString*const X[]={@"slop",@"slop",@"svg",@"png",@"svg",@"png",@"slopbrush",@"slopbrush",@"pdf",@"jpg",@"ai",@"psd",@"ttf",@"ase"};bool save=k==0||k==2||k==3||k==6||(k>=8&&k<12);__block NSString*r=nil;dispatch_semaphore_t s=dispatch_semaphore_create(0);void(^done)(NSString*)=^(NSString*p){r=p;dispatch_semaphore_signal(s);};static Picker*pk;
 onMain(^{if(save){askName(X[k],named(o,n),done);return;}pk=[Picker new];pk.done=done;
  void(^photos)(void)=^{PHPickerConfiguration*g=[PHPickerConfiguration new];g.filter=PHPickerFilter.imagesFilter;PHPickerViewController*v=[[PHPickerViewController alloc]initWithConfiguration:g];v.delegate=pk;v.modalInPresentation=YES;[VC presentViewController:v animated:YES completion:nil];};
  void(^files)(void)=^{NSArray*t=k==4?@[UTTypeSVG]:k==5?@[UTTypeImage]:k==14?@[UTTypeFolder]:@[UTTypeItem];UIDocumentPickerViewController*c=[[UIDocumentPickerViewController alloc]initForOpeningContentTypes:t asCopy:k!=1&&k!=14];pk.stays=k==1;pk.folder=k==14;c.delegate=pk;if(k==1||k==7)c.directoryURL=[NSURL fileURLWithPath:docs()];[VC presentViewController:c animated:YES completion:nil];};
  if(k!=5){files();return;}UIAlertController*a=[UIAlertController alertControllerWithTitle:@"Choose a picture" message:nil preferredStyle:UIAlertControllerStyleAlert];[a addAction:[UIAlertAction actionWithTitle:@"Photos" style:UIAlertActionStyleDefault handler:^(UIAlertAction*x){photos();}]];[a addAction:[UIAlertAction actionWithTitle:@"Files" style:UIAlertActionStyleDefault handler:^(UIAlertAction*x){files();}]];[a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:^(UIAlertAction*x){done(nil);}]];[VC presentViewController:a animated:YES completion:nil];});
 dispatch_semaphore_wait(s,DISPATCH_TIME_FOREVER);return r?out(r,o,n):0;}}
/// The share menu, for a file that is there already, or several, one per line: AirDrop, Files, cloud folders. An empty path only asks whether there is one.
API int32_t ds_share(const uint8_t*p,size_t n){if(!n)return 1;@autoreleasepool{NSMutableArray*u=[NSMutableArray array];for(NSString*s in [str(p,n) componentsSeparatedByString:@"\n"])if(s.length&&[NSFileManager.defaultManager fileExistsAtPath:s])[u addObject:[NSURL fileURLWithPath:s]];if(!u.count)return 0;onMain(^{UIActivityViewController*v=[[UIActivityViewController alloc]initWithActivityItems:u applicationActivities:nil];UIPopoverPresentationController*q=v.popoverPresentationController;q.sourceView=VC.view;CGRect b=VC.view.bounds;q.sourceRect=CGRectMake(b.size.width-52,26,1,1);q.permittedArrowDirections=UIPopoverArrowDirectionUp;[VC presentViewController:v animated:YES completion:nil];});return 1;}}
/// A drawing another app or a tap in Files hands over; copied, so the original stays as it is.
/// Several may come at once, or while the one before is still opening: each has a folder of its own and waits its turn.
static std::mutex om;static NSMutableArray<NSString*>*handed;
static void hand(NSURL*u){if(!u.isFileURL)return;bool in=[u startAccessingSecurityScopedResource];NSString*d=[NSTemporaryDirectory() stringByAppendingPathComponent:@"opened"];NSFileManager*m=NSFileManager.defaultManager;static int nth=0;if(!nth++)[m removeItemAtPath:d error:nil];/* what was left from last time */d=[d stringByAppendingPathComponent:@(nth).stringValue];[m createDirectoryAtPath:d withIntermediateDirectories:YES attributes:nil error:nil];NSString*to=[d stringByAppendingPathComponent:u.lastPathComponent];if([m copyItemAtURL:u toURL:[NSURL fileURLWithPath:to] error:nil]){std::lock_guard<std::mutex>g(om);if(!handed)handed=[NSMutableArray array];[handed addObject:to];}if(in)[u stopAccessingSecurityScopedResource];DsEv e={};e.kind=8;e.x=cw;e.y=ch;e.t=nowms();post(e);}
API int64_t ds_opened(uint8_t*o,size_t n){std::lock_guard<std::mutex>g(om);NSString*s=handed.firstObject;if(!s)return 0;[handed removeObjectAtIndex:0];/* it is painted, and the next one taken, in the round after something happened: so something does, as on Windows */DsEv e={};e.kind=14;e.t=nowms();post(e);return out(s,o,n);}
#include "clip.h"
// Brush sets packed into the app are unpacked once, into a folder the user can manage in Files.
/// Brush sets that came with the app go into Documents once. A newer version replaces a set only if it was left alone; a set that was thrown away stays away.
static void unpack(NSString*from,NSString*to){NSFileManager*m=NSFileManager.defaultManager;NSUserDefaults*u=NSUserDefaults.standardUserDefaults;NSMutableDictionary*had=[([u dictionaryForKey:@"sets"]?:@{}) mutableCopy];
 auto size=[&](NSString*p){return @([m attributesOfItemAtPath:p error:nil].fileSize);};auto put=[&](NSString*a,NSString*b){NSString*t=[b stringByAppendingString:@".new"];[m removeItemAtPath:t error:nil];return[m copyItemAtPath:a toPath:t error:nil]&&rename(t.fileSystemRepresentation,b.fileSystemRepresentation)==0;};
 [m createDirectoryAtPath:[to stringByAppendingPathComponent:@"pics"] withIntermediateDirectories:YES attributes:nil error:nil];
 for(NSString*f in[m contentsOfDirectoryAtPath:[from stringByAppendingPathComponent:@"pics"] error:nil]){NSString*q=[@"pics" stringByAppendingPathComponent:f],*b=[to stringByAppendingPathComponent:q];if(![m fileExistsAtPath:b])put([from stringByAppendingPathComponent:q],b);}
 for(NSString*f in[m contentsOfDirectoryAtPath:from error:nil]){if(![f hasSuffix:@".slopbrush"])continue;NSString*a=[from stringByAppendingPathComponent:f],*b=[to stringByAppendingPathComponent:f];NSNumber*now=size(a),*old=had[f];if([old isEqual:now])continue;
  bool there=[m fileExistsAtPath:b];if(old?there&&[size(b) isEqual:old]:!there){if(!put(a,b))continue;}had[f]=now;}
 [u setObject:had forKey:@"sets"];}
API int64_t ds_datadir(uint8_t*o,size_t n){@autoreleasepool{if(getenv("DS_SCRIPT")){NSString*t=[docs() stringByAppendingPathComponent:@"bench"];[NSFileManager.defaultManager createDirectoryAtPath:t withIntermediateDirectories:YES attributes:nil error:nil];if(!getenv("DS_KEEP"))[NSFileManager.defaultManager removeItemAtPath:[t stringByAppendingPathComponent:@"autosave.slop"] error:nil];return out(t,o,n);}
 if(getenv("DS_BENCH")){NSString*t=[NSTemporaryDirectory() stringByAppendingPathComponent:@"bench"];[NSFileManager.defaultManager removeItemAtPath:t error:nil];[NSFileManager.defaultManager createDirectoryAtPath:t withIntermediateDirectories:YES attributes:nil error:nil];return out(t,o,n);}NSString*to=[docs() stringByAppendingPathComponent:@"Brushes"],*from=[NSBundle.mainBundle pathForResource:@"Brushes" ofType:nil];if(from)unpack(from,to);return out(docs(),o,n);}}
// Self-test: started with DS_BENCH=1 the app draws by itself in an empty scratch folder and prints the time its frames take.
static const bool benchOn=getenv("DS_BENCH")||getenv("DS_SCRIPT");static std::vector<double>bench[3];static std::mutex bm;
static void benchStat(const char*n){std::lock_guard<std::mutex>g(bm);const char*k[3]={"app","gpu","interval"};for(int i=0;i<3;i++){auto&v=bench[i];std::sort(v.begin(),v.end());double q=0;for(double x:v)q+=x;size_t c=v.size();printf("BENCH %s %s: %zu frames, mean %.2f, 95%% %.2f, worst %.2f ms\n",n,k[i],c,c?q/c:0,c?v[c*95/100]:0,c?v.back():0);v.clear();}memStat(n);fflush(stdout);}
/// With DS_SCRIPT=name it plays that script from Documents instead: the lines the Mac host takes, for a 2224 wide view, at 240 pen points a second.
static void benchScript(const char*name){FILE*f=fopen([docs() stringByAppendingPathComponent:@(name)].fileSystemRepresentation,"r");char b[600],w[400];float ms;if(!f){printf("BENCH no script\n");fflush(stdout);return;}usleep(2500000);benchStat("start");
 while(fgets(b,sizeof b,f)){DsEv e={};if(sscanf(b,"wait %f",&ms)==1){usleep(ms*1000);continue;}if(sscanf(b,"stat %399s",w)==1){benchStat(w);continue;}
  // Letters as the system gives them, as on the Mac (see mac/app.h): "mark TEXT", "put TEXT", "swap TEXT".
  {const char*p=!strncmp(b,"mark ",5)?b+5:!strncmp(b,"put ",4)?b+4:!strncmp(b,"swap ",5)?b+5:nullptr;if(p){NSString*t=[@(p) stringByTrimmingCharactersInSet:NSCharacterSet.newlineCharacterSet];const char how=*b;dispatch_sync(dispatch_get_main_queue(),^{Typer*y=typer_;if(!y){puts("BENCH nobody types");return;}
    if(how=='m')[y setMarkedText:t selectedRange:NSMakeRange(0,std::min<NSUInteger>(1,t.length))];else if(how=='s')[y replaceRange:[y textRangeFromPosition:[y positionFromPosition:y.endOfDocument offset:-1] toPosition:y.endOfDocument] withText:t];else[y insertText:t];
    printf("BENCH letters %c: first responder %d, in the works %d\n",how,y.isFirstResponder,(int)[y textInRange:y.markedTextRange?:[LetterSpan of:NSMakeRange(0,0)]].length);});fflush(stdout);continue;}}if(sscanf(b,"%u %u %u %u %f %f %f %u %f %f %f",&e.kind,&e.dev,&e.id,&e.flags,&e.x,&e.y,&e.p,&e.key,&e.tx,&e.ty,&e.tw)<7)continue;if(e.kind!=8){e.x*=cw/2224;e.y*=cw/2224;}e.t=nowms();post(e);if(e.kind==2)usleep(4166);}
 fclose(f);printf("BENCH done\n");fflush(stdout);}
static void benchRun(){if(const char*n=getenv("DS_SCRIPT"))return benchScript(n);float K=cw/1400;auto ev=[&](uint32_t k,uint32_t dev,uint32_t id,float x,float y,float p){DsEv e={};e.kind=k;e.dev=dev;e.id=id;e.x=x*K;e.y=y*K;e.p=p;e.t=nowms();post(e);};auto nap=[](int ms){usleep(ms*1000);};
 auto tap=[&](float x,float y){ev(1,0,1,x,y,.5f);nap(60);ev(3,0,1,x,y,.5f);nap(500);};
 auto line=[&](int n,auto f){for(int i=0;i<n;i++){CGPoint p=f(i);ev(i?2:1,1,7,p.x,p.y,.3f+.5f*fabsf(sinf(i*.01f)));usleep(4166);}CGPoint p=f(n-1);ev(3,1,7,p.x,p.y,0);nap(60);};
 auto spiral=[&](int n,float o){line(n,[=](int i){float r=30+i*.36f,a=i*.014f+o;return CGPointMake(710+r*cosf(a)*1.2f,560+r*sinf(a));});};
 auto hatch=[&](int m){for(int j=0;j<m;j++)line(60,[=](int i){return CGPointMake(300+j%8*100+i*2,250+(j/8)*60+30*sinf(i*.13f));});};
 nap(2500);benchStat("start");
 for(int b=0;b<2;b++){tap(410,33);tap(217,264);if(b){ev(4,0,1,450,600,-4);nap(500);}tap(450,b?700:370);benchStat(b?"pick Wash":"pick Watercolor");
  tap(1367,219);tap(1007,189);tap(1367,219);spiral(900,0);benchStat("long stroke");tap(1367,219);tap(1264,189);tap(1367,219);benchStat("menus");spiral(900,1);benchStat("long stroke, 6 mirrors");hatch(24);benchStat("24 strokes, 6 mirrors");
  tap(1367,219);tap(1007,189);tap(1367,219);hatch(16);benchStat("16 strokes after, no mirrors");}
 for(int k=0;k<2;k++){ev(1,2,1,600,560,.5f);ev(1,2,2,800,560,.5f);for(int i=0;i<240;i++){float q=1+2*i/240.f;if(k)q=1/q;ev(2,2,1,700-100*q,560,.5f);ev(2,2,2,700+100*q,560,.5f);nap(8);}ev(3,2,1,700,560,.5f);ev(3,2,2,700,560,.5f);nap(700);benchStat(k?"zoom out":"zoom in");}
 tap(469,33);line(300,[](int i){return CGPointMake(450+i*1.6f,400+i*.8f);});benchStat("erase");for(int i=0;i<6;i++)tap(105,33);benchStat("undo");printf("BENCH done\n");fflush(stdout);}
API int32_t ds_open(void){@autoreleasepool{if(!gpu()){printf("BENCH graphics failed\n");fflush(stdout);
 // Without graphics there is no interface either: say so, and leave closing to the user.
 onMain(^{UILabel*l=[[UILabel alloc]initWithFrame:VC.view.bounds];l.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;l.text=@"Drawslop could not start its graphics.\n\nClose the app and open it again. If that does not help, restart the iPad.\nYour drawings are safe.";l.numberOfLines=0;l.textAlignment=NSTextAlignmentCenter;l.textColor=UIColor.whiteColor;l.font=[UIFont systemFontOfSize:20];l.backgroundColor=[UIColor colorWithWhite:.11 alpha:1];[VC.view addSubview:l];});for(;;)sleep(1000);}if(benchOn)[NSThread detachNewThreadWithBlock:^{benchRun();}];return 1;}}
/// What has happened by now, without ever waiting: for work that holds the app up, see listens() in exports.blood.
API int64_t ds_peek(DsEv*o,size_t n){onlyBar=true;std::lock_guard<std::mutex>g(qm);size_t k=std::min(n,Q.size());for(size_t i=0;i<k;i++)if(Q[i].kind==8){cw=Q[i].x;ch=Q[i].y;}memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}
API int64_t ds_pump(DsEv*o,size_t n,uint32_t wait){@autoreleasepool{pumped=true;{std::lock_guard<std::mutex>g(om);if(handed.count)wait=std::min(wait,250u);/* a file that waits its turn is asked for again */}
 static double left_,last_;if(shown){double t=CACurrentMediaTime();if(benchOn&&t-last_<1){std::lock_guard<std::mutex>g(bm);bench[0].push_back((t-left_-waited)*1000);bench[1].push_back(gpuMs);bench[2].push_back((t-last_)*1000);}last_=t;waited=0;}struct L{~L(){left_=CACurrentMediaTime();}}lv;
 if(shown){shown=false;while(!dispatch_semaphore_wait(tick,DISPATCH_TIME_NOW)){}dispatch_semaphore_wait(tick,dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_MSEC));
  // A chip that is behind is waited for here, before the pen is asked where it is: afterwards the answer would be a frame old when it is drawn.
  if(!begun&&!dispatch_semaphore_wait(inflight,dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_MSEC)))dispatch_semaphore_signal(inflight);}
 for(;;){{std::lock_guard<std::mutex>g(qm);if(!Q.empty()){while(!dispatch_semaphore_wait(wake,DISPATCH_TIME_NOW)){}size_t k=std::min(n,Q.size());for(size_t i=0;i<k;i++)if(Q[i].kind==8){cw=Q[i].x;ch=Q[i].y;}memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}}
  static bool gone=false;if(active)gone=false;else if(!gone){gone=true;@autoreleasepool{leave();}}
  static double lull;static bool rested;if(shown){lull=0;}if(active&&!wait){lull=0;rested=false;return 0;}double t=CACurrentMediaTime();if(!lull)lull=t;if(!rested&&t-lull>1.5){rested=true;@autoreleasepool{rest();}}
  if(dispatch_semaphore_wait(wake,dispatch_time(DISPATCH_TIME_NOW,(int64_t)(active?wait:1000)*NSEC_PER_MSEC))&&active)return 0;}}}
// One window. The scene can go away and come back while the app lives on, so the app itself is started only once.
@interface SceneDelegate:UIResponder<UIWindowSceneDelegate> @property(nonatomic,strong)UIWindow*window; @end
@implementation SceneDelegate
-(void)scene:(UIScene*)sc willConnectToSession:(UISceneSession*)ss options:(UISceneConnectionOptions*)o{if(![sc isKindOfClass:UIWindowScene.class])return;for(UIOpenURLContext*q in o.URLContexts)hand(q.URL);UIWindowScene*ws=(UIWindowScene*)sc;static bool up;if(!VC)VC=[Root new];self.window=[[UIWindow alloc]initWithWindowScene:ws];
 self.window.backgroundColor=[UIColor colorWithWhite:.11 alpha:1];self.window.rootViewController=VC;[self.window makeKeyAndVisible];if(up)return;up=true;
 dpi=(float)ws.screen.nativeScale;[self.window layoutIfNeeded];UIApplication.sharedApplication.idleTimerDisabled=YES;
 ML.device=MTLCreateSystemDefaultDevice();ML.pixelFormat=PF;ML.framebufferOnly=YES;ML.opaque=YES;ML.maximumDrawableCount=3;ML.contentsScale=dpi;ML.contentsGravity=kCAGravityCenter;ML.backgroundColor=[UIColor colorWithWhite:.067 alpha:1].CGColor;/* while the screen turns the last picture stays as it is instead of being stretched */ML.drawableSize=CGSizeMake(cw,ch);
 CADisplayLink*l=[CADisplayLink displayLinkWithTarget:UIApplication.sharedApplication.delegate selector:@selector(vsync:)];l.preferredFrameRateRange=CAFrameRateRangeMake(60,120,120);[l addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
 NSThread*t=[[NSThread alloc]initWithBlock:^{static char nm[]="drawslop";char*v[]={nm,nullptr};blood_main(1,v,*_NSGetEnviron());NSLog(@"app loop ended");boxOn(false);exit(0);}];t.stackSize=16<<20;t.qualityOfService=NSQualityOfServiceUserInteractive;[t start];}
-(void)scene:(UIScene*)sc openURLContexts:(NSSet<UIOpenURLContext*>*)c{for(UIOpenURLContext*q in c)hand(q.URL);}
-(void)sceneDidBecomeActive:(UIScene*)sc{boxOn(true);}
-(void)sceneWillResignActive:(UIScene*)sc{boxOn(false);UIApplication*a=UIApplication.sharedApplication;__block UIBackgroundTaskIdentifier b=[a beginBackgroundTaskWithExpirationHandler:^{[a endBackgroundTask:b];b=UIBackgroundTaskInvalid;}];if([VC.view isKindOfClass:Canvas.class])[(Canvas*)VC.view letGo];typedAway();DsEv e={};e.t=nowms();e.kind=6;post(e);/* every key is up: nobody tells when they are let go elsewhere */e.kind=12;post(e);dispatch_after(dispatch_time(DISPATCH_TIME_NOW,4*NSEC_PER_SEC),dispatch_get_main_queue(),^{if(b!=UIBackgroundTaskInvalid)[a endBackgroundTask:b];b=UIBackgroundTaskInvalid;});}
-(void)sceneDidEnterBackground:(UIScene*)sc{active=false;}
-(void)sceneWillEnterForeground:(UIScene*)sc{if(noSpare&8)force_=true;back_=true;active=true;DsEv e={};e.kind=8;e.x=cw;e.y=ch;e.t=nowms();post(e);}
@end
@interface AppDelegate:UIResponder<UIApplicationDelegate> @end
@implementation AppDelegate
-(BOOL)application:(UIApplication*)a didFinishLaunchingWithOptions:(NSDictionary*)o{common();boxStart(getenv("DS_SCRIPT")||getenv("DS_BENCH")?[docs() stringByAppendingPathComponent:@"bench"]:docs());return YES;}
-(void)applicationWillTerminate:(UIApplication*)a{boxOn(false);}
-(void)vsync:(CADisplayLink*)l{tickOf((l.targetTimestamp-l.timestamp)*1000);dispatch_semaphore_signal(tick);}
/// The app may be closed next, so the drawing is kept now.
-(void)applicationDidReceiveMemoryWarning:(UIApplication*)a{lean=tight=true;if(box)box->low=1;trouble("the iPad is short of memory");DsEv e={};e.kind=12;e.t=nowms();post(e);}
@end
#include "../mac/update.h"
int main(int c,char**v){@autoreleasepool{dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{shaders();});return UIApplicationMain(c,v,nil,NSStringFromClass(AppDelegate.class));}}
#elif defined(DRAWSLOP_MAC)
static void cancelBegins(const std::string&){} // only the test host measures how long a cancel takes
static void cancelTold(){}
#include "../mac/app.h"
#else
// ---- macOS test host. See told.h for "env" lines. DS_SCRIPT holds one step per line: "kind dev id flags x y p [key [tilt x, tilt y[, turned], in degrees]]", "wait MS", "snap FILE", "stat NAME" "away MS" (off screen for a while, and everything is painted anew after that, to compare with) or "gone MS" (the same as an iPad does it: on it goes), or "size W H" to turn the screen. DS_SIZE=WxHxDPI is the size it starts with. DS_TRACE=1 prints the time of every frame. DS_HOLD=1500 waits so many ms before it starts, for a profile of the very beginning. The first step waits until the drawing is open and painted; DS_EARLY=1: not.
#include "told.h"
static const double wall0=CACurrentMediaTime(); // when the app began, by the clock on the wall
static FILE*script;static std::vector<double>gpuT;
API int32_t ds_open(void){@autoreleasepool{common();if(getenv("DS_BOX"))boxStart(@(getenv("DS_DATA")?:"."));if(const char*z=getenv("DS_HOLD"))usleep(atoi(z)*1000);if(const char*z=getenv("DS_SIZE"))sscanf(z,"%fx%fx%f",&cw,&ch,&dpi);const char*p=getenv("DS_SCRIPT");script=p?fopen(p,"r"):nullptr;if(!script||!gpu())return false;printf("START shaders waited for %.0f ms, first round after %.0f ms\n",startMs,(CACurrentMediaTime()-t0_)*1000);countPasses();return true;}}
API int64_t ds_datadir(uint8_t*o,size_t n){@autoreleasepool{return out(@(getenv("DS_DATA")?:""),o,n);}}
API int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){(void)k;return out(@(getenv("DS_DIALOG")?:""),o,n);}
API int32_t ds_share(const uint8_t*p,size_t n){if(n)printf("share %.*s\n",(int)n,p);return getenv("DS_SHARE")!=nullptr;}
API int64_t ds_opened(uint8_t*o,size_t n){static bool once;const char*s=getenv("DS_OPEN");if(once||!s)return 0;once=true;return out(@(s),o,n);}
API int64_t ds_clip(uint32_t how,const uint8_t*p,size_t n,uint8_t*o,size_t m){(void)how;(void)p;(void)n;(void)o;(void)m;return 0;}
API void ds_reveal(const uint8_t*p,size_t n){(void)p;(void)n;}
API int32_t ds_put(const uint8_t*p,size_t n,const uint8_t*d,size_t m){(void)p;(void)n;(void)d;(void)m;return -1;}
API int32_t ds_backup(uint32_t,const uint8_t*,size_t,const uint8_t*,size_t){return -1;}
API int64_t ds_update(uint32_t what,uint8_t*o,size_t n){(void)what;(void)o;(void)n;return 0;}
API void ds_typing(uint32_t on){typing_=on;}
API void ds_menu(uint32_t,uint32_t,uint32_t){}
API int64_t ds_key_name(uint32_t,uint8_t*,size_t){return 0;}
/// Work per frame since the last "stat": time in the app and on the GPU.
static double own(){timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;} // what the app's own thread really worked: the clock on the wall says nothing on a busy Mac
static std::vector<double>cpuT,ownT,worT;static double own_,ownQuiet,all_; // ownQuiet: the same between two frames, all_: every thread together
static double left_,quiet_; // quiet_: the longest the app was busy without showing a frame, as while saving
static void stat(const char*n){{timespec t;clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t);double a=t.tv_sec*1e3+t.tv_nsec/1e6;printf("%s without a frame: %.2f ms own, all threads %.0f ms\n",n,ownQuiet,a-all_);all_=a;ownQuiet=0;}if(quiet_>1)printf("%s busy between frames: %.2f ms\n",n,quiet_);quiet_=0;memStat(n);blurStat(n);for(auto*v:{&cpuT,&gpuT,&chipT,&ownT,&worT}){std::sort(v->begin(),v->end());double q=0;for(double x:*v)q+=x;size_t k=v->size();printf("%s %s: %zu frames, mean %.2f, 95%% %.2f, worst %.2f ms\n",n,v==&cpuT?"cpu":v==&gpuT?"gpu":v==&chipT?"chip":v==&ownT?"own":"work",k,k?q/k:0,k?(*v)[k*95/100]:0,k?v->back():0);v->clear();}printf("%s graphics memory: %zu MB, at most %zu MB\n",n,(size_t)D.currentAllocatedSize>>20,mostMem>>20);mostMem=0;}
/// The same without waiting. DS_CANCEL="own 700": somebody presses Escape 700 ms after that part of an export began; how long it takes until that is heard, and until the app goes on.
static double cancelAt,cancelHeard;static bool cancelDone;
static void cancelBegins(const std::string&s){static const char*c=getenv("DS_CANCEL");char p[40];float ms;if(c&&!cancelAt&&sscanf(c,"%39s %f",p,&ms)==2&&s==p)cancelAt=CACurrentMediaTime()+ms/1000;}
/// Heard: when somebody was listening. Stopped: when the app went on with its rounds. On the screen: when the chip had done what it still had, and could show that.
static void cancelTold(){if(!cancelHeard||cancelDone)return;cancelDone=true;double t=CACurrentMediaTime();printf("wait cancel heard after %.0f ms, stopped after %.0f ms, on the screen after %.0f ms\n",(cancelHeard-cancelAt)*1000,(t-cancelAt)*1000,(std::max(t,chipFree)-cancelAt)*1000);fflush(stdout);}
static bool cancelNow(DsEv*o){if(!cancelAt||cancelHeard||CACurrentMediaTime()<cancelAt)return false;cancelHeard=CACurrentMediaTime();o[0]=DsEv{};o[0].kind=5;o[0].key=27;return true;}
API int64_t ds_peek(DsEv*o,size_t n){onlyBar=true;if(!n)return 0;listenTold();return n&&cancelNow(o)?1:0;}
API int64_t ds_pump(DsEv*o,size_t n,uint32_t wait){@autoreleasepool{(void)n;listenTold();if(n&&cancelNow(o))return 1;static double hold;static int idle;if(!wait)idle=0;else if(++idle==190)rest();{static const bool ask=getenv("DS_PACE");if(ask&&!begun)fourPace();} /* a script never rests */if(!shown)ownQuiet=std::max(ownQuiet,own()-own_);if(!shown&&left_>0)quiet_=std::max(quiet_,(CACurrentMediaTime()-left_)*1000);if(shown){shown=false;cpuT.push_back((CACurrentMediaTime()-left_)*1000);ownT.push_back(own()-own_);if(!deep){for(int i=0;i<RING;i++)dispatch_semaphore_wait(inflight,DISPATCH_TIME_FOREVER);for(int i=0;i<RING;i++)dispatch_semaphore_signal(inflight);}gpuT.push_back(gpuMs);watch();static const bool all=getenv("DS_TRACE");if(all)printf("frame at %.0f cpu %.2f gpu %.2f own %.2f pace %.0f wall %.0f\n",clock_,cpuT.back(),gpuMs,ownT.back(),pace()/1e3,(CACurrentMediaTime()-wall0)*1e3);printf("work %.2f\n",workDone/1e6);blurred(clock_,workDone);worT.push_back(workDone/1e6);workDone=0;tellPasses();static const bool mem=getenv("DS_MEM");if(mem)memStat("frame");}struct L{~L(){left_=CACurrentMediaTime();own_=own();}}lv;t0_=CACurrentMediaTime()-clock_/1000;clock_+=8;static bool gone=false;if(active)gone=false;else if(!gone){gone=true;leave();}if(hold>clock_)return 0;if(!active){if(noSpare&8)force_=true;active=back_=true;};char b[512];
 // The script begins once the drawing is open and painted: its clock runs ahead of that, and robots drew on a page that was still coming in. DS_EARLY=1 begins at once.
 {static bool go=getenv("DS_EARLY"),came=false;static const double from=CACurrentMediaTime();if(!go){came|=opening;bool late=CACurrentMediaTime()-from>120;if((!came||opening)&&!late){usleep(500);return 0;}go=true;printf(late?"SCRIPT begins although the drawing is NOT OPEN\n":"SCRIPT begins, the drawing is open and painted, clock %.0f, %.0f ms after the start\n",clock_,(CACurrentMediaTime()-wall0)*1e3);}}
 while(fgets(b,sizeof b,script)){DsEv e={};char f[400];float ms;if(sscanf(b,"wait %f",&ms)==1){hold=clock_+ms;return 0;}if(sscanf(b,"away %f",&ms)==1){force_=true;active=false;hold=clock_+ms;return 0;}if(sscanf(b,"anew %f",&ms)==1){smudgesAnew();force_=true;active=false;hold=clock_+ms;return 0;}/* the same, and what smudges picked up is worked out again too */if(sscanf(b,"gone %f",&ms)==1){active=false;hold=clock_+ms;return 0;}if(sscanf(b,"stat %399s",f)==1){stat(f);continue;}if(sscanf(b,"snap %399s",f)==1){if(!shot||!png(@(f),shot,false)){fprintf(stderr,"snap failed\n");exit(1);}printf("snap %s gpu %.2f ms\n",f,gpuMs);continue;}
  if(sscanf(b,"size %f %f",&cw,&ch)==2){e.kind=8;e.x=cw;e.y=ch;e.t=(uint32_t)clock_;o[0]=e;return 1;}
  if(sscanf(b,"%u %u %u %u %f %f %f %u %f %f %f",&e.kind,&e.dev,&e.id,&e.flags,&e.x,&e.y,&e.p,&e.key,&e.tx,&e.ty,&e.tw)>=7){e.t=(uint32_t)clock_;lastEv=nowms();lifts(e);touched(clock_);o[0]=e;return 1;}}return-1;}}
#endif
