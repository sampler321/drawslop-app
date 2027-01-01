// The part of Direct3D 11 that host_win.cpp draws with, on OpenGL ES 3.2: Android runs the same renderer as Windows.
// Pictures lie in memory as on Windows, top row first: vertex shaders turn y around (shaders.sh), and only `Present` turns the finished frame upright.
#pragma once
#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <GLES2/gl2ext.h>
#include <EGL/eglext.h>
#include <linux/sync_file.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
typedef uint32_t UINT;typedef int32_t LONG;typedef int64_t LONGLONG;typedef uint64_t UINT64;typedef uint8_t UINT8;typedef int32_t HRESULT;typedef int BOOL;typedef uint32_t DWORD;typedef size_t SIZE_T;
typedef void*HWND,*HCURSOR,*HANDLE;struct LARGE_INTEGER{LONGLONG QuadPart;};struct WINDOWPLACEMENT{size_t n;};
#define TRUE 1
#define FALSE 0
#define S_OK 0
#define S_FALSE 1
#define E_FAIL ((HRESULT)0x80004005)
#define FAILED(r) ((HRESULT)(r)<0)
#define SUCCEEDED(r) ((HRESULT)(r)>=0)
#define IID_PPV_ARGS(p) p
enum DXGI_FORMAT{DXGI_FORMAT_UNKNOWN,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R8G8_UNORM,DXGI_FORMAT_R8_UNORM,DXGI_FORMAT_D24_UNORM_S8_UINT,DXGI_FORMAT_R32G32_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R32_UINT};
enum{D3D11_USAGE_DEFAULT,D3D11_USAGE_DYNAMIC,D3D11_USAGE_STAGING};enum{D3D11_BIND_SHADER_RESOURCE=1,D3D11_BIND_RENDER_TARGET=2,D3D11_BIND_DEPTH_STENCIL=4,D3D11_BIND_UNORDERED_ACCESS=8,D3D11_BIND_VERTEX_BUFFER=16,D3D11_BIND_CONSTANT_BUFFER=32};
enum{D3D11_CPU_ACCESS_READ=1,D3D11_CPU_ACCESS_WRITE=2};enum{D3D11_RESOURCE_MISC_GENERATE_MIPS=1,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED=2};enum D3D11_MAP{D3D11_MAP_READ,D3D11_MAP_WRITE_DISCARD};
enum D3D11_BLEND{D3D11_BLEND_ZERO=GL_ZERO,D3D11_BLEND_ONE=GL_ONE,D3D11_BLEND_INV_SRC_ALPHA=GL_ONE_MINUS_SRC_ALPHA,D3D11_BLEND_SRC_ALPHA=GL_SRC_ALPHA,D3D11_BLEND_DEST_ALPHA=GL_DST_ALPHA,D3D11_BLEND_SRC_COLOR=GL_SRC_COLOR,D3D11_BLEND_INV_SRC1_COLOR=GL_ONE_MINUS_SRC1_COLOR_EXT,D3D11_BLEND_INV_SRC1_ALPHA=GL_ONE_MINUS_SRC1_ALPHA_EXT};
enum D3D11_BLEND_OP{D3D11_BLEND_OP_ADD=GL_FUNC_ADD,D3D11_BLEND_OP_MAX=GL_MAX};
enum D3D11_COMPARISON_FUNC{D3D11_COMPARISON_NEVER=GL_NEVER,D3D11_COMPARISON_EQUAL=GL_EQUAL,D3D11_COMPARISON_NOT_EQUAL=GL_NOTEQUAL,D3D11_COMPARISON_ALWAYS=GL_ALWAYS};
enum D3D11_STENCIL_OP{D3D11_STENCIL_OP_KEEP=GL_KEEP,D3D11_STENCIL_OP_ZERO=GL_ZERO,D3D11_STENCIL_OP_REPLACE=GL_REPLACE,D3D11_STENCIL_OP_INVERT=GL_INVERT,D3D11_STENCIL_OP_INCR=GL_INCR_WRAP,D3D11_STENCIL_OP_DECR=GL_DECR_WRAP,D3D11_STENCIL_OP_INCR_SAT=GL_INCR};
enum{D3D11_FILL_SOLID,D3D11_CULL_NONE};enum{D3D11_FILTER_MIN_MAG_MIP_LINEAR};enum{D3D11_TEXTURE_ADDRESS_WRAP=GL_REPEAT,D3D11_TEXTURE_ADDRESS_CLAMP=GL_CLAMP_TO_EDGE};
#define D3D11_FLOAT32_MAX 1e30f
enum{D3D11_INPUT_PER_VERTEX_DATA,D3D11_INPUT_PER_INSTANCE_DATA};enum{D3D11_SRV_DIMENSION_TEXTURE2DARRAY=1,D3D11_RTV_DIMENSION_TEXTURE2D};enum{D3D11_CLEAR_STENCIL=2};
enum D3D11_PRIMITIVE_TOPOLOGY{D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST=GL_TRIANGLES,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP=GL_TRIANGLE_STRIP};
enum{D3D11_QUERY_EVENT,D3D11_QUERY_TIMESTAMP,D3D11_QUERY_TIMESTAMP_DISJOINT};enum{D3D11_ASYNC_GETDATA_DONOTFLUSH=1};
enum{DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT=1,DXGI_ERROR_DEVICE_REMOVED=(int)0x887A0005,DXGI_ERROR_DEVICE_RESET=(int)0x887A0007,DXGI_ERROR_DEVICE_HUNG=(int)0x887A0006};
struct D3D11_RECT{LONG left,top,right,bottom;};struct D3D11_BOX{UINT left,top,front,right,bottom,back;};struct D3D11_VIEWPORT{float x,y,w,h,a,b;};
struct D3D11_TEXTURE2D_DESC{UINT Width,Height,MipLevels,ArraySize;DXGI_FORMAT Format;struct{UINT Count,Quality;}SampleDesc;int Usage;UINT BindFlags,CPUAccessFlags,MiscFlags;};
struct D3D11_BUFFER_DESC{UINT ByteWidth;int Usage;UINT BindFlags,CPUAccessFlags,MiscFlags,StructureByteStride;};struct D3D11_SUBRESOURCE_DATA{const void*pSysMem;UINT SysMemPitch;};struct D3D11_MAPPED_SUBRESOURCE{void*pData;UINT RowPitch;};
struct D3D11_RENDER_TARGET_BLEND_DESC{BOOL BlendEnable;D3D11_BLEND SrcBlend,DestBlend;D3D11_BLEND_OP BlendOp;D3D11_BLEND SrcBlendAlpha,DestBlendAlpha;D3D11_BLEND_OP BlendOpAlpha;UINT8 RenderTargetWriteMask;};
struct D3D11_BLEND_DESC{BOOL AlphaToCoverageEnable,IndependentBlendEnable;D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8];};
struct D3D11_DEPTH_STENCILOP_DESC{D3D11_STENCIL_OP StencilFailOp,StencilDepthFailOp,StencilPassOp;D3D11_COMPARISON_FUNC StencilFunc;};
struct D3D11_DEPTH_STENCIL_DESC{BOOL DepthEnable;int DepthWriteMask;D3D11_COMPARISON_FUNC DepthFunc;BOOL StencilEnable;UINT8 StencilReadMask,StencilWriteMask;D3D11_DEPTH_STENCILOP_DESC FrontFace,BackFace;};
struct D3D11_RASTERIZER_DESC{int FillMode,CullMode;BOOL MultisampleEnable,ScissorEnable;};struct D3D11_SAMPLER_DESC{int Filter,AddressU,AddressV,AddressW;float b;UINT a;D3D11_COMPARISON_FUNC c;float col[4];float lo,hi;};
struct D3D11_INPUT_ELEMENT_DESC{const char*n;UINT i;DXGI_FORMAT f;UINT slot,off;int cls;UINT step;};
struct D3D11_RENDER_TARGET_VIEW_DESC{DXGI_FORMAT Format;int ViewDimension;};struct D3D11_SHADER_RESOURCE_VIEW_DESC{DXGI_FORMAT Format;int ViewDimension;struct{UINT a,b,c,d;}Texture2DArray;};
struct D3D11_QUERY_DESC{int Query;UINT f;};struct D3D11_QUERY_DATA_TIMESTAMP_DISJOINT{UINT64 Frequency;BOOL Disjoint;};
static void logf(const char*f,...);static void lostCheck(bool);static bool lacking;/* there was no room for something since this was last put back, see large.h */static bool glGone; // the graphics were taken away: nothing is drawn any more, and memory shared with the chip is not there either
static void lost(const char*);
/// The first complaint of the driver since last asked, 0: none. Once the graphics are gone some drivers go on complaining for ever, so never until it is quiet.
static GLenum wrong(){GLenum r=0;for(int i=0;i<16;i++){GLenum e=glGetError();if(!e)break;if(e==GL_CONTEXT_LOST){lost("taken away while drawing");return e;}if(e==GL_OUT_OF_MEMORY)lacking=true;if(!r)r=e;}return r;}
/// Whether they are gone by now. What is read back then is empty and must not become somebody's file.
static bool gone(){if(!glGone){if(eglGetCurrentContext()==EGL_NO_CONTEXT)lost("no longer there");else wrong();}return glGone;}

struct Obj{int rc=1;virtual ~Obj(){}void AddRef(){rc++;}void Release(){if(!--rc)delete this;}};
struct ID3DBlob:Obj{std::string s;const void*GetBufferPointer(){return s.data();}size_t GetBufferSize(){return s.size();}};
static void forget(GLuint t);
struct ID3D11Resource:Obj{};
/// Memory the chip copies a picture into when it gets there. Only who looks at it (data) waits for that; 0: it can not be read, or the graphics are gone.
struct Readable{GLuint b=0;size_t n=0;uint8_t*p=0;Readable(){}Readable(const Readable&)=delete;Readable&operator=(const Readable&)=delete;~Readable(){if(b)glDeleteBuffers(1,&b);}
 bool make(size_t k){n=k;glGenBuffers(1,&b);glBindBuffer(GL_PIXEL_PACK_BUFFER,b);glBufferData(GL_PIXEL_PACK_BUFFER,(GLsizeiptr)n,0,GL_STREAM_READ);const GLenum e=wrong();glBindBuffer(GL_PIXEL_PACK_BUFFER,0);return b&&!e;}
 uint8_t*data(){if(glGone||!b)return 0;if(!p){glBindBuffer(GL_PIXEL_PACK_BUFFER,b);p=(uint8_t*)glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,(GLsizeiptr)n,GL_MAP_READ_BIT);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);if(!p)logf("a picture could not be read");}return p;}
 void done(){if(!p)return;p=0;glBindBuffer(GL_PIXEL_PACK_BUFFER,b);glUnmapBuffer(GL_PIXEL_PACK_BUFFER);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);}
 /// Asks for a part of the picture in target `f`, from byte `at` on, `row` dots from one line to the next.
 void fetch(GLuint f,GLint x,GLint y,GLsizei w,GLsizei h,size_t at,UINT row){done();glBindFramebuffer(GL_FRAMEBUFFER,f);glBindBuffer(GL_PIXEL_PACK_BUFFER,b);glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,(GLint)row);glReadPixels(x,y,w,h,GL_RGBA,GL_UNSIGNED_BYTE,(void*)(uintptr_t)at);glPixelStorei(GL_PACK_ROW_LENGTH,0);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);}};
/// A picture with four samples a dot, which the chip keeps in its own small memory: only the finished dots go out to the tablet's, and nothing has to be copied to get them. `soft`: its
/// own memory holds one sample a dot. Whoever stops painting in it and goes on later finds its dots settled. Outlines (stencil) are not kept over such a break: see ready().
struct ID3D11Texture2D;static PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC softTex=0;static PFNGLRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC softStore=0;
/// DS_SOFT=1, for tests: goes the way of a tablet on a chip that can not do it, with one sample a dot.
static bool softFeint=false;static bool softNext=true;static bool softly(){static int k=-1;if(k<0){k=0;if(getenv("DS_SOFT")){softFeint=true;k=1;logf("samples: one a dot, in the way of a tablet");return true;}GLint n=0;glGetIntegerv(GL_NUM_EXTENSIONS,&n);for(GLint i=0;i<n;i++)if(!strcmp((const char*)glGetStringi(GL_EXTENSIONS,(GLuint)i),"GL_EXT_multisampled_render_to_texture"))k=1;softTex=(PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");softStore=(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC)eglGetProcAddress("glRenderbufferStorageMultisampleEXT");if(!softTex||!softStore||getenv("DS_HARD"))k=0;logf("samples %s",k?"stay in the chip":"go through memory");}return k>0;}
/// What a picture has in common with others: outside the box it is still what it was when it got this number. [0] since it was wiped (the number goes by the colour), [1] since it was
/// last copied. Two pictures with the same number only differ within their boxes, and no more than that has to be copied.
struct Same{uint64_t id=0;LONG l=0,t=0,r=0,b=0;void none(){l=t=r=b=0;}bool empty()const{return r<=l||b<=t;}void grow(LONG L,LONG T,LONG R,LONG B){if(R<=L||B<=T)return;if(empty()){l=L;t=T;r=R;b=B;}else{l=std::min(l,L);t=std::min(t,T);r=std::max(r,R);b=std::max(b,B);}}};
/// `rough`: where the four samples of a dot may differ from each other (id 0: anywhere). Only there it has to be settled.
#include "../win/since.h"
static uint64_t contents,uploads; // numbers for what is in a picture; how often one was brought over from the processor
/// X, Y: where its corner lies on the page, for a small one that stands for a part of it (close.h). All places are those on the page.
struct ID3D11Texture2D:ID3D11Resource{LONG X=0,Y=0;D3D11_RECT page()const{return{X,Y,X+(LONG)d.Width,Y+(LONG)d.Height};}Same same[2],rough,since;/* the box that changed since who keeps an eye on it gave it a number, see face.h */Since lacks;uint64_t copyOf=0;/* where it was painted since a copy of it was made, see win/since.h; and for that copy: which one it is */uint64_t no=++contents;/* another one whenever something was painted in it */void changed(){no=++contents;copyOf=0;lacks.n=0;lacks.add(page());since.id=same[0].id=same[1].id=rough.id=0;}void changed(LONG L,LONG T,LONG R,LONG B){no=++contents;copyOf=0;if(lacks.id)lacks.add(Since::both({L,T,R,B},page()));if(since.id)since.grow(L,T,R,B);for(auto&q:same)if(q.id)q.grow(L,T,R,B);if(rough.id)rough.grow(L,T,R,B);}void settled(){rough=Same{};rough.id=1;}GLuint t=0;bool soft=false,rb=false,broke=false;ID3D11Texture2D*pair=0;/* the outlines it is painted with, and the other way round */D3D11_TEXTURE2D_DESC d;Readable cpu;~ID3D11Texture2D(){if(pair&&pair->pair==this)pair->pair=0;if(rb){if(t){forget(t);glDeleteRenderbuffers(1,&t);}}else if(t){forget(t);glDeleteTextures(1,&t);}/* one for reading has none, and 0 stands in the name of nearly every target */}void GetDesc(D3D11_TEXTURE2D_DESC*o){*o=d;}GLenum kind()const{return d.SampleDesc.Count>1&&!soft?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D;}};
/// table: the rows of strokes are read as a picture, 256 to a line.
struct ID3D11Buffer:ID3D11Resource{GLuint b=0,table=0;GLintptr at=-1;GLsizeiptr len=0;uint64_t gen=0;std::vector<uint8_t>now;/* constants: where they lie in the ring, since which half of it, and what they are */D3D11_BUFFER_DESC d;void GetDesc(D3D11_BUFFER_DESC*o){*o=d;}~ID3D11Buffer(){glDeleteBuffers(1,&b);if(table)glDeleteTextures(1,&table);}};
struct View:Obj{ID3D11Texture2D*t=0;ID3D11Buffer*b=0;void GetResource(ID3D11Resource**o){*o=t;if(t)t->AddRef();}~View(){if(t)t->Release();if(b)b->Release();}};
struct ID3D11ShaderResourceView:View{};struct ID3D11RenderTargetView:View{};struct ID3D11DepthStencilView:View{};struct ID3D11UnorderedAccessView:View{};
struct Shader:Obj{std::string src;uint32_t id;};struct ID3D11VertexShader:Shader{GLuint s=0;};struct ID3D11PixelShader:Shader{GLuint s=0;};struct Prog{GLuint p;GLint at=-1,atX=0,atY=0;/* where the corner of the picture it paints in lies on the page, see placedIn() */struct U{GLint loc;int slot,samp;bool rows;/* the table of strokes, which both kinds of shader read */};std::vector<U>u;};struct ID3D11ComputeShader:Shader{Prog p={};};
struct ID3D11BlendState:Obj{D3D11_BLEND_DESC d;};struct ID3D11DepthStencilState:Obj{D3D11_DEPTH_STENCIL_DESC d;};struct ID3D11RasterizerState:Obj{};struct ID3D11SamplerState:Obj{GLuint s=0;};
struct ID3D11InputLayout:Obj{std::vector<D3D11_INPUT_ELEMENT_DESC>e;};struct ID3D11Query:Obj{int kind=0;};
static bool dualSrc=true;static int fetchKind;/* what a mixing brush uses where two-source blending is missing: 1 EXT, 2 ARM */
static GLuint compile(GLenum k,const std::string&s,const char*n){GLuint o=glCreateShader(k);const char*p=s.c_str();glShaderSource(o,1,&p,0);glCompileShader(o);GLint ok=0;glGetShaderiv(o,GL_COMPILE_STATUS,&ok);if(!ok){char b[1500]="";glGetShaderInfoLog(o,sizeof b,0,b);logf("shader %s: %s",n,b);}return o;}
/// A shader looks at the place on the page, also where it paints in a small picture of a part of that.
static std::string placedIn(std::string s){static const char F[]="gl_FragCoord",H[]="precision highp int;";const size_t m=s.find(H);if(m==std::string::npos||s.find(F)==std::string::npos)return s;const std::string to="(gl_FragCoord+vec4(at_,0.0,0.0))";for(size_t i=0;(i=s.find(F,i))!=std::string::npos;i+=to.size())s.replace(i,sizeof F-1,to);s.insert(m+sizeof H-1,"\nuniform highp vec2 at_;");return s;}
static Prog link(GLuint a,GLuint b){Prog r;r.p=glCreateProgram();glAttachShader(r.p,a);if(b)glAttachShader(r.p,b);glLinkProgram(r.p);GLint ok=0;glGetProgramiv(r.p,GL_LINK_STATUS,&ok);if(!ok){char e[1500]="";glGetProgramInfoLog(r.p,sizeof e,0,e);logf("link: %s",e);}
 static const struct{const char*n;int s;}M[]={{"shapesT",0},{"grains",1},{"water",8},{"src",0},{"dst",1},{"basE",2},{"atlas",3},{"tipT",5},{"grT",6},{"pa",2},{"pm",3},{"qa",4},{"qm",7},{"dsT",1},{"udT",1}};
 glUseProgram(r.p);r.at=glGetUniformLocation(r.p,"at_");GLint n=0;glGetProgramiv(r.p,GL_ACTIVE_UNIFORMS,&n);for(int i=0;i<n;i++){char m[200];GLint z;GLenum t;glGetActiveUniform(r.p,i,sizeof m,0,&z,&t,m);if(t!=GL_SAMPLER_2D)continue;std::string s=m;const std::string pre="SPIRV_Cross_Combined";s=s.substr(pre.size());int samp=-1;for(auto&q:{std::pair<const char*,int>{"SPIRV_Cross_DummySampler",2},{"wrapS",0},{"clampS",1}})if(s.size()>strlen(q.first)&&!s.compare(s.size()-strlen(q.first),std::string::npos,q.first)){samp=q.second;s.resize(s.size()-strlen(q.first));break;}
  int slot=-1;for(auto&q:M)if(s==q.n)slot=q.s;GLint l=glGetUniformLocation(r.p,m);if(slot<0||samp<0)logf("unknown picture %s",m);glUniform1i(l,(GLint)r.u.size());r.u.push_back({l,slot,samp,s=="shapesT"});}
 return r;}
struct Glf{GLenum in,f,t;int px;};static Glf glf(DXGI_FORMAT f){switch(f){case DXGI_FORMAT_R16G16B16A16_FLOAT:return{GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT,8};case DXGI_FORMAT_R8G8_UNORM:return{GL_RG8,GL_RG,GL_UNSIGNED_BYTE,2};case DXGI_FORMAT_R8_UNORM:return{GL_R8,GL_RED,GL_UNSIGNED_BYTE,1};case DXGI_FORMAT_D24_UNORM_S8_UINT:return{GL_DEPTH24_STENCIL8,0,0,4};default:return{GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE,4};}}
#include "dots.h"
static std::map<std::vector<GLuint>,GLuint>fbos;
/// Only for measuring, with DS_PASS=1: how long the chip is busy with each kind of pass. It waits after every one, so all together takes longer than it would.
struct Pass{bool on=false;std::string now;double t0=0;std::map<std::string,std::pair<int,double>>all;static double ms(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
 void to(const std::string&n){if(!on||n==now)return;glFinish();const double t=ms();if(!now.empty()){auto&q=all[now];q.first++;q.second+=t-t0;}now=n;t0=t;}
 void tell(const char*w){if(!on)return;to("-");for(auto&q:all)if(q.second.second>1)logf("PASS %s | %s: %d times, %.1f ms, each %.2f",w,q.first.c_str(),q.second.first,q.second.second,q.second.second/q.second.first);all.clear();}};static Pass pass;
static std::map<GLuint,uint64_t>laidAt; // the frame whose picture is in it, see face.h
static void forget(GLuint t){laidAt.erase(t);for(auto i=fbos.begin();i!=fbos.end();)if(std::find(i->first.begin(),i->first.end(),t)!=i->first.end()){glDeleteFramebuffers(1,&i->second);i=fbos.erase(i);}else++i;}
static GLuint fbo(ID3D11Texture2D*a,ID3D11Texture2D*b,ID3D11Texture2D*z,bool plain=false/* to copy from or into, not to paint in */){const bool so=a&&a->soft&&!plain&&!softFeint;std::vector<GLuint>k={a?a->t:0,b?b->t:0,z?z->t:0};if(so)k.push_back(~0u);auto i=fbos.find(k);if(i!=fbos.end())return i->second;GLuint f;glGenFramebuffers(1,&f);glBindFramebuffer(GL_FRAMEBUFFER,f);
 if(so)softTex(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,a->t,0,(GLsizei)a->d.SampleDesc.Count);else if(a)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,a->kind(),a->t,0);if(b)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,b->kind(),b->t,0);if(z&&z->rb)glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,z->t);else if(z)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,z->kind(),z->t,0);
 GLenum d[2]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};glDrawBuffers(b?2:1,d);GLenum s=glCheckFramebufferStatus(GL_FRAMEBUFFER);if(s!=GL_FRAMEBUFFER_COMPLETE)logf("target %x",s);return fbos[k]=f;}
/// Once the graphics are gone everything can still be made, only hollow: the renderer then gets to the end of what it was doing, and the drawing is saved.
struct ID3D11Device{
 HRESULT CreateTexture2D(const D3D11_TEXTURE2D_DESC*d,const D3D11_SUBRESOURCE_DATA*i,ID3D11Texture2D**o){*o=0;wrong();auto*t=new ID3D11Texture2D;t->d=*d;if(d->Usage==D3D11_USAGE_STAGING){if(!t->cpu.make((size_t)d->Width*d->Height*4)){logf("no memory to read a picture of %ux%u",d->Width,d->Height);t->Release();return E_FAIL;}*o=t;return 0;}Glf g=glf(d->Format);UINT n=1;if(!d->MipLevels)while((std::max(d->Width,d->Height)>>n))n++;t->soft=d->SampleDesc.Count>1&&softNext&&softly();if(t->soft&&d->Format==DXGI_FORMAT_D24_UNORM_S8_UINT){t->rb=true;glGenRenderbuffers(1,&t->t);glBindRenderbuffer(GL_RENDERBUFFER,t->t);if(softFeint)glRenderbufferStorage(GL_RENDERBUFFER,g.in,(GLsizei)d->Width,(GLsizei)d->Height);else softStore(GL_RENDERBUFFER,(GLsizei)d->SampleDesc.Count,g.in,(GLsizei)d->Width,(GLsizei)d->Height);if(GLenum e=wrong();e&&!glGone){logf("outlines %ux%u failed %x",d->Width,d->Height,e);lacking=true;t->Release();return E_FAIL;}t->d.MipLevels=1;*o=t;return 0;}
  glGenTextures(1,&t->t);glActiveTexture(GL_TEXTURE15);glBindTexture(t->kind(),t->t);
  if(d->SampleDesc.Count>1&&!t->soft)glTexStorage2DMultisample(t->kind(),(GLsizei)d->SampleDesc.Count,g.in,(GLsizei)d->Width,(GLsizei)d->Height,GL_TRUE);else glTexStorage2D(GL_TEXTURE_2D,(GLsizei)n,g.in,(GLsizei)d->Width,(GLsizei)d->Height);
  if(GLenum e=wrong();e&&!glGone){logf("picture %ux%u failed %x",d->Width,d->Height,e);lacking=true;t->Release();return E_FAIL;}t->d.MipLevels=n;if(i)up(t,0,i->pSysMem,i->SysMemPitch);*o=t;return 0;}
 static void up(ID3D11Texture2D*t,const D3D11_BOX*x,const void*p,UINT pitch){t->changed();uploads++;Glf g=glf(t->d.Format);D3D11_BOX a={0,0,0,t->d.Width,t->d.Height,1};if(!x)x=&a;glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,t->t);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,(GLint)pitch/g.px);glTexSubImage2D(GL_TEXTURE_2D,0,(GLint)x->left,(GLint)x->top,(GLsizei)(x->right-x->left),(GLsizei)(x->bottom-x->top),g.f,g.t,p);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);}
 template<class V>static HRESULT view(ID3D11Texture2D*t,V**o){*o=0;if(!t)return E_FAIL;auto*v=new V;v->t=t;t->AddRef();*o=v;return 0;}template<class V>static HRESULT view(ID3D11Buffer*t,V**o){*o=0;if(!t)return E_FAIL;auto*v=new V;v->b=t;t->AddRef();*o=v;return 0;}
 HRESULT CreateShaderResourceView(ID3D11Texture2D*t,const D3D11_SHADER_RESOURCE_VIEW_DESC*,ID3D11ShaderResourceView**o){return view(t,o);}
 HRESULT CreateShaderResourceView(ID3D11Buffer*t,const void*,ID3D11ShaderResourceView**o){if(t&&!t->table){wrong();glGenTextures(1,&t->table);glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,t->table);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA32F,1024,(GLsizei)(t->d.ByteWidth/16384+1));if(GLenum e=wrong();e&&!glGone){logf("rows of %u bytes failed %x",t->d.ByteWidth,e);glDeleteTextures(1,&t->table);t->table=0;*o=0;return E_FAIL;}}return view(t,o);}
 HRESULT CreateRenderTargetView(ID3D11Texture2D*t,const D3D11_RENDER_TARGET_VIEW_DESC*,ID3D11RenderTargetView**o){return view(t,o);}HRESULT CreateDepthStencilView(ID3D11Texture2D*t,const void*,ID3D11DepthStencilView**o){return view(t,o);}
 template<class R>HRESULT CreateUnorderedAccessView(R*t,const void*,ID3D11UnorderedAccessView**o){return view(t,o);}
 HRESULT CreateBuffer(const D3D11_BUFFER_DESC*d,const void*,ID3D11Buffer**o){wrong();auto*b=new ID3D11Buffer;b->d=*d;glGenBuffers(1,&b->b);glBindBuffer(GL_COPY_WRITE_BUFFER,b->b);glBufferData(GL_COPY_WRITE_BUFFER,d->ByteWidth,0,d->Usage==D3D11_USAGE_DYNAMIC?GL_STREAM_DRAW:GL_DYNAMIC_DRAW);if(wrong()&&!glGone){lacking=true;b->Release();*o=0;return E_FAIL;}*o=b;return 0;}
 template<class S>static void sh(const void*p,size_t n,S**o){static uint32_t id;*o=new S;(*o)->src.assign((const char*)p,n);(*o)->id=++id;}
 HRESULT CreateVertexShader(const void*p,size_t n,void*,ID3D11VertexShader**o){sh(p,n,o);(*o)->s=compile(GL_VERTEX_SHADER,(*o)->src,"vertex");return 0;}HRESULT CreatePixelShader(const void*p,size_t n,void*,ID3D11PixelShader**o){sh(p,n,o);(*o)->s=compile(GL_FRAGMENT_SHADER,placedIn((*o)->src),"pixel");return 0;}
 HRESULT CreateComputeShader(const void*p,size_t n,void*,ID3D11ComputeShader**o){sh(p,n,o);(*o)->p=link(compile(GL_COMPUTE_SHADER,(*o)->src,"compute"),0);return 0;}
 HRESULT CreateInputLayout(const D3D11_INPUT_ELEMENT_DESC*e,UINT n,const void*,size_t,ID3D11InputLayout**o){*o=new ID3D11InputLayout;(*o)->e.assign(e,e+n);return 0;}
 HRESULT CreateBlendState(const D3D11_BLEND_DESC*d,ID3D11BlendState**o){*o=new ID3D11BlendState;(*o)->d=*d;return 0;}HRESULT CreateDepthStencilState(const D3D11_DEPTH_STENCIL_DESC*d,ID3D11DepthStencilState**o){*o=new ID3D11DepthStencilState;(*o)->d=*d;return 0;}HRESULT CreateRasterizerState(const void*,ID3D11RasterizerState**o){*o=new ID3D11RasterizerState;return 0;}
 HRESULT CreateSamplerState(const D3D11_SAMPLER_DESC*d,ID3D11SamplerState**o){*o=new ID3D11SamplerState;GLuint&s=(*o)->s;glGenSamplers(1,&s);glSamplerParameteri(s,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glSamplerParameteri(s,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glSamplerParameteri(s,GL_TEXTURE_WRAP_S,d->AddressU);glSamplerParameteri(s,GL_TEXTURE_WRAP_T,d->AddressV);return 0;}
 HRESULT CreateQuery(const D3D11_QUERY_DESC*d,ID3D11Query**o){*o=new ID3D11Query;(*o)->kind=d->Query;return 0;}
 /// Asked instead of showing a frame that could not be finished: that may be why.
 HRESULT GetDeviceRemovedReason(){gone();return 0;}};
/// Constants change thousands of times per frame while paint is mixed: they are written one after another into memory the graphics chip reads directly.
/// It has two halves. One is only written again once the chip is done with everything that was asked for while it was written, and nothing uses constants of an
/// earlier half: those are written once more first (ub, Dispatch). Without that wait a smudge of thousands of steps read the numbers of later ones.
struct Ring{static const GLintptr HALF=4<<20,SIZE=2*HALF;GLuint b=0;uint8_t*p=0;GLintptr at=0;GLint step=256;int cur=0;uint64_t gen=1;GLsync done[2]={};
 bool make(){static bool tried;if(tried)return p!=0;tried=true;auto f=(PFNGLBUFFERSTORAGEEXTPROC)eglGetProcAddress("glBufferStorageEXT");GLint n=0;bool has_=false;glGetIntegerv(GL_NUM_EXTENSIONS,&n);for(GLint i=0;i<n;i++)has_|=!strcmp((const char*)glGetStringi(GL_EXTENSIONS,(GLuint)i),"GL_EXT_buffer_storage");if(!f||!has_)return false;const GLbitfield k=GL_MAP_WRITE_BIT|GL_MAP_PERSISTENT_BIT_EXT|GL_MAP_COHERENT_BIT_EXT;glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT,&step);step=std::max(step,64);glGenBuffers(1,&b);glBindBuffer(GL_UNIFORM_BUFFER,b);f(GL_UNIFORM_BUFFER,SIZE,0,k);p=(uint8_t*)glMapBufferRange(GL_UNIFORM_BUFFER,0,SIZE,k);return p!=0;}
 void turn(){done[cur]=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);cur^=1;at=cur*HALF;gen++;if(!done[cur])return;GLenum r;int s=0;while((r=glClientWaitSync(done[cur],GL_SYNC_FLUSH_COMMANDS_BIT,1000000000))==GL_TIMEOUT_EXPIRED)if(++s%10==0)logf("waiting for the graphics chip for %d s",s);if(r==GL_WAIT_FAILED)glFinish();glDeleteSync(done[cur]);done[cur]=0;}
 bool put(ID3D11Buffer*x,const void*d,size_t n){if(glGone||!make())return false;GLintptr z=((GLintptr)n+step-1)/step*step;if(z>HALF)return false;if(at+z>(cur+1)*HALF)turn();memcpy(p+at,d,n);x->at=at;x->len=(GLsizeiptr)n;x->gen=gen;if(x->now.data()!=d)x->now.assign((const uint8_t*)d,(const uint8_t*)d+n);at+=z;return true;}
 /// Whether these all lie in the half that is written now; brings over the ones that do not. Without graphics nothing can be brought over: trying until it worked never ended.
 bool fresh(ID3D11Buffer*const*v,int n){if(glGone)return true;bool moved=false;for(bool again=true;again;){again=false;for(int i=0;i<n;i++)if(v[i]&&v[i]->at>=0&&v[i]->gen!=gen){put(v[i],v[i]->now.data(),v[i]->now.size());moved=again=true;}}return !moved;}};static Ring ring;
/// How long the chip is busy with a frame, so that the shared part can fit its work to the tablet (tune). Fences tell when the chip was done with something, on the
/// clock of the processor. A frame counts from when it was begun, or from when the one before it was done if that was later, to its last pass before the
/// window's own picture: that one may have to wait for the screen.
struct Watch{PFNEGLCREATESYNCKHRPROC make=0;PFNEGLDESTROYSYNCKHRPROC drop=0;PFNEGLDUPNATIVEFENCEFDANDROIDPROC file=0;bool asked=false;EGLSyncKHR a=EGL_NO_SYNC_KHR,z=EGL_NO_SYNC_KHR;int was=-1,now=-1,last=-1;/* was: the end of the frame before the one that is timed; now: the end of that one; last: of the newest frame */uint64_t from=0;bool on=false;
 static uint64_t clock(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;}
 bool can(){if(!asked){asked=true;const char*x=eglQueryString(eglGetCurrentDisplay(),EGL_EXTENSIONS);if(x&&strstr(x,"EGL_ANDROID_native_fence_sync")){make=(PFNEGLCREATESYNCKHRPROC)eglGetProcAddress("eglCreateSyncKHR");drop=(PFNEGLDESTROYSYNCKHRPROC)eglGetProcAddress("eglDestroySyncKHR");file=(PFNEGLDUPNATIVEFENCEFDANDROIDPROC)eglGetProcAddress("eglDupNativeFenceFDANDROID");}else logf("the chip can not be timed");}return make&&drop&&file;}
 static void shut(int&f){if(f>=0)close(f);f=-1;}
 void begin(){shut(was);shut(now);if(!can())return;was=last;last=-1;from=clock();on=true;}
 EGLSyncKHR fence(){return make(eglGetCurrentDisplay(),EGL_SYNC_NATIVE_FENCE_ANDROID,0);}
 void painted(){if(on)a=fence();}void turned(){if(can())z=fence();}
 /// After the frame was handed over: only then do the fences have files.
 void shown(){auto take=[&](EGLSyncKHR&s,int&f){if(s==EGL_NO_SYNC_KHR)return;shut(f);f=file(eglGetCurrentDisplay(),s);drop(eglGetCurrentDisplay(),s);s=EGL_NO_SYNC_KHR;};take(a,now);take(z,last);on=false;}
 /// When it was done; 0: not yet, 1: nobody knows.
 static uint64_t when(int f){sync_file_info i={};if(f<0||ioctl(f,SYNC_IOC_FILE_INFO,&i)||i.status<0||i.num_fences>64)return 1;if(!i.status)return 0;std::vector<sync_fence_info>v(i.num_fences);sync_file_info j={};j.num_fences=i.num_fences;j.sync_fence_info=(uint64_t)(uintptr_t)v.data();if(v.empty()||ioctl(f,SYNC_IOC_FILE_INFO,&j))return 1;uint64_t t=1;for(uint32_t k=0;k<j.num_fences&&k<v.size();k++)t=std::max<uint64_t>(t,v[k].timestamp_ns);return t;}
 /// False: not done yet.
 bool read(uint64_t&s,uint64_t&e){if(now<0){s=e=0;return true;}e=when(now);if(!e)return false;uint64_t w=was<0?1:when(was);s=std::max(from,w);if(e<=s)s=e=0;return true;}};static Watch watch;
struct ID3D11DeviceContext{
 static const int T=16;ID3D11ShaderResourceView*pv[T]={},*vv[T]={},*cv[T]={};ID3D11SamplerState*ss[2]={};ID3D11Buffer*vc[4]={},*pc[4]={},*cc[4]={};ID3D11UnorderedAccessView*uv[8]={};
 ID3D11Texture2D*rt[2]={},*ds=0;ID3D11BlendState*bl=0;ID3D11DepthStencilState*dz=0;UINT ref=0;ID3D11InputLayout*il=0;ID3D11Buffer*vb[2]={};UINT vs_[2]={},vo[2]={};GLenum top=GL_TRIANGLES;ID3D11VertexShader*vs=0;ID3D11PixelShader*ps=0;ID3D11ComputeShader*cs=0;D3D11_RECT sc={};D3D11_VIEWPORT vp={};
 GLint ox=0,oy=0;/* how far what is painted is moved, see bunch.h */std::map<uint64_t,Prog>progs;GLuint dummy=0,none=0,vao=0;uint32_t attrs=0;UINT draws=0;
 template<class A,class B>static void set(A**to,UINT a,UINT n,B*const*p){for(UINT i=0;i<n;i++)to[a+i]=p?(A*)p[i]:0;}
 /// Pictures stay as long as they are named here, as on Windows: the shader of lines looks at the pool of wet paint for every line, also after that pool made room for a larger one.
 static void hold(ID3D11ShaderResourceView**to,UINT a,UINT n,ID3D11ShaderResourceView*const*p){for(UINT i=0;i<n;i++){auto*v=p?p[i]:0,*&o=to[a+i];if(v==o)continue;if(v)v->AddRef();if(o)o->Release();o=v;}}
 void PSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*p){hold(pv,a,n,p);}void VSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*p){hold(vv,a,n,p);}void CSSetShaderResources(UINT a,UINT n,ID3D11ShaderResourceView*const*p){hold(cv,a,n,p);csNew=true;}
 void PSSetSamplers(UINT a,UINT n,ID3D11SamplerState*const*p){set(ss,a,n,p);}void CSSetSamplers(UINT a,UINT n,ID3D11SamplerState*const*p){set(ss,a,n,p);}
 void VSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*p){set(vc,a,n,p);}void PSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*p){set(pc,a,n,p);}void CSSetConstantBuffers(UINT a,UINT n,ID3D11Buffer*const*p){set(cc,a,n,p);}void CSSetUnorderedAccessViews(UINT a,UINT n,ID3D11UnorderedAccessView*const*p,const UINT*){if(uv[0]!=p[0])csNew=true;set(uv,a,n,p);if(!p[0])glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT|GL_TEXTURE_UPDATE_BARRIER_BIT);}
 // Targets may be let go of while they are still named here; they are only looked at when something is drawn.
 void OMSetRenderTargets(UINT n,ID3D11RenderTargetView*const*r,ID3D11DepthStencilView*z){rt[0]=n>0&&r&&r[0]?r[0]->t:0;rt[1]=n>1&&r[1]?r[1]->t:0;ds=z?z->t:0;}void OMSetBlendState(ID3D11BlendState*b,const float*,UINT){bl=b;}void OMSetDepthStencilState(ID3D11DepthStencilState*z,UINT r){dz=z;ref=r;}
 void RSSetState(ID3D11RasterizerState*){}void RSSetScissorRects(UINT,const D3D11_RECT*r){sc=*r;}void RSSetViewports(UINT,const D3D11_VIEWPORT*v){vp=*v;}
 void IASetInputLayout(ID3D11InputLayout*l){il=l;}void IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY t){top=(GLenum)t;}void IASetVertexBuffers(UINT a,UINT n,ID3D11Buffer*const*b,const UINT*st,const UINT*o){for(UINT i=0;i<n;i++){vb[a+i]=b[i];vs_[a+i]=st[i];vo[a+i]=o[i];}}
 void VSSetShader(ID3D11VertexShader*s,void*,UINT){vs=s;}void PSSetShader(ID3D11PixelShader*s,void*,UINT){ps=s;}void CSSetShader(ID3D11ComputeShader*s,void*,UINT){cs=s;csNew=true;}
 void ClearState(){hold(pv,0,T,0);hold(vv,0,T,0);hold(cv,0,T,0);rt[0]=rt[1]=ds=0;}void Flush(){glFlush();}
 /// Where no picture is given a shader reads nothing at all, as on Windows. OpenGL itself would give it black: the small picture of a layer that has none yet was a black square.
 void look(const Prog&p,ID3D11ShaderResourceView**v){if(!dummy){glGenSamplers(1,&dummy);glSamplerParameteri(dummy,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glSamplerParameteri(dummy,GL_TEXTURE_MAG_FILTER,GL_NEAREST);const uint8_t z[4]={};glGenTextures(1,&none);glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,none);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,1,1);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,z);}int i=0;for(auto&u:p.u){auto*x=u.slot<0?0:v[u.slot];if(!x&&u.rows)x=vv[0];glActiveTexture(GL_TEXTURE0+(GLenum)i);glBindTexture(GL_TEXTURE_2D,!x?none:x->b?x->b->table:x->t->t);glBindSampler((GLuint)i,u.samp>1||!ss[u.samp]?dummy:ss[u.samp]->s);i++;}}
 static void ub(GLuint i,ID3D11Buffer*b){if(!b)return;if(b->at>=0)glBindBufferRange(GL_UNIFORM_BUFFER,i,ring.b,b->at,b->len);else glBindBufferBase(GL_UNIFORM_BUFFER,i,b->b);}
 /// As long as `on` is given, nothing of that picture is painted or cleared but the box `r`, or copied from it but `from`: around a stroke that is kept inside an area, where the rest would be put back
 /// again. In a drawing full of them that was 36 times the work.
 struct Fence{ID3D11Texture2D*on=0;D3D11_RECT r={},from={};D3D11_RECT cut(const ID3D11Texture2D*t,D3D11_RECT o,bool copy=false)const{if(on&&t==on){const D3D11_RECT&r=copy?from:this->r;o={std::max(o.left,r.left),std::max(o.top,r.top),std::min(o.right,r.right),std::min(o.bottom,r.bottom)};o.right=std::max(o.right,o.left);o.bottom=std::max(o.bottom,o.top);}return o;}}fence;
 void clip(const D3D11_RECT&r,const ID3D11Texture2D*t){glEnable(GL_SCISSOR_TEST);glScissor(r.left-t->X,r.top-t->Y,std::max(0,r.right-r.left),std::max(0,r.bottom-r.top));}
 /// Puts a pair of shaders together before it is needed: it takes the driver many milliseconds, and used to happen in the middle of the first stroke with a brush. False: it was there.
 bool pair(ID3D11VertexShader*v,ID3D11PixelShader*p){if(!v||!p)return false;uint64_t k=(uint64_t)v->id<<32|p->id;if(progs.count(k))return false;progs.emplace(k,link(v->s,p->s));return true;}
 /// Where the vertices lie, seen from the dab `inst`.
 bool place(UINT inst,uint32_t*which=0){uint32_t on=0;if(il)for(GLuint i=0;i<il->e.size();i++){const auto&e=il->e[i];ID3D11Buffer*b=vb[e.slot];if(!b)return false;on|=1u<<i;glBindBuffer(GL_ARRAY_BUFFER,b->b);UINT o=vo[e.slot]+e.off+(e.cls==D3D11_INPUT_PER_INSTANCE_DATA?inst*vs_[e.slot]:0);const void*q=(const void*)(uintptr_t)o;if(e.f==DXGI_FORMAT_R32_UINT)glVertexAttribIPointer(i,1,GL_UNSIGNED_INT,(GLsizei)vs_[e.slot],q);else glVertexAttribPointer(i,e.f==DXGI_FORMAT_R32G32_FLOAT?2:1,GL_FLOAT,0,(GLsizei)vs_[e.slot],q);glVertexAttribDivisor(i,e.cls==D3D11_INPUT_PER_INSTANCE_DATA);}if(which)*which=on;return true;}
 const D3D11_RECT*told=0; // all that is painted now lies in there, whatever `sc` is
 bool ready(UINT inst){if(!vs||!ps||!rt[0])return false;const D3D11_RECT to=fence.cut(rt[0],sc),in=told?Since::both(to,*told):to;if(!told||Since::size(in))rt[0]->changed(in.left,in.top,in.right,in.bottom);if(rt[1])rt[1]->changed(sc.left,sc.top,sc.right,sc.bottom);uint64_t k=(uint64_t)vs->id<<32|ps->id;auto it=progs.find(k);if(it==progs.end())it=progs.emplace(k,link(vs->s,ps->s)).first;Prog&p=it->second;if(pass.on){char b[90];snprintf(b,90,"paint %s%s %ux%u #%u",rt[0]->soft?"soft":"flat",rt[1]?" two":"",rt[0]->d.Width,rt[0]->d.Height,rt[0]->t);pass.to(b);}
  {ID3D11Texture2D*z=ds;if(rt[0]->soft&&!rt[1]){ID3D11Texture2D*c=rt[0];if(z){if(c->pair!=z){if(c->pair)c->pair->pair=0;if(z->pair)z->pair->pair=0;c->pair=z;z->pair=c;}}else z=c->pair;}glBindFramebuffer(GL_FRAMEBUFFER,fbo(rt[0],rt[1],z));if(rt[0]->soft&&rt[0]->broke&&z){rt[0]->broke=false;glDisable(GL_SCISSOR_TEST);glStencilMask(0xff);GLint n=0;glClearBufferiv(GL_STENCIL,0,&n);}}glUseProgram(p.p);if(p.at>=0&&(p.atX!=rt[0]->X||p.atY!=rt[0]->Y)){p.atX=rt[0]->X;p.atY=rt[0]->Y;glUniform2f(p.at,(GLfloat)p.atX,(GLfloat)p.atY);}look(p,pv);
  {ID3D11Buffer*all[5]={pc[0],pc[1],vc[0],vc[1],pc[2]};ring.fresh(all,5);}ub(2,pc[2]);for(GLuint i=0;i<2;i++){ub(i,pc[i]);ub(4+i,vc[i]);}glViewport(ox-rt[0]->X,oy-rt[0]->Y,(GLsizei)vp.w,(GLsizei)vp.h);clip(to,rt[0]);if(tally){const double k=(double)Since::size(Since::both(in,rt[0]->page()));tally->to(rt[0],k);}
  for(GLuint i=0;i<(rt[1]?2u:1u);i++){const auto&b=bl->d.RenderTarget[bl->d.IndependentBlendEnable?i:0];bool two=b.DestBlend==D3D11_BLEND_INV_SRC1_COLOR;if(b.BlendEnable&&!(two&&!dualSrc)){glEnablei(GL_BLEND,i);glBlendFuncSeparatei(i,b.SrcBlend,b.DestBlend,b.SrcBlendAlpha,b.DestBlendAlpha);glBlendEquationSeparatei(i,(GLenum)b.BlendOp,(GLenum)b.BlendOpAlpha);}else glDisablei(GL_BLEND,i);GLboolean w=b.RenderTargetWriteMask?1:0;glColorMaski(i,w,w,w,w);}
  if(dz&&dz->d.StencilEnable&&ds){glEnable(GL_STENCIL_TEST);const auto&f=dz->d.FrontFace,&b=dz->d.BackFace;glStencilFuncSeparate(GL_FRONT,f.StencilFunc,(GLint)ref,dz->d.StencilReadMask);glStencilFuncSeparate(GL_BACK,b.StencilFunc,(GLint)ref,dz->d.StencilReadMask);glStencilMask(dz->d.StencilWriteMask);glStencilOpSeparate(GL_FRONT,f.StencilFailOp,f.StencilDepthFailOp,f.StencilPassOp);glStencilOpSeparate(GL_BACK,b.StencilFailOp,b.StencilDepthFailOp,b.StencilPassOp);}else glDisable(GL_STENCIL_TEST);
  if(!vao){glGenVertexArrays(1,&vao);glBindVertexArray(vao);glDisable(GL_DITHER);}uint32_t on=0;if(!place(inst,&on))return false;
  for(GLuint i=0;i<8;i++)if((on^attrs)>>i&1){if(on>>i&1)glEnableVertexAttribArray(i);else glDisableVertexAttribArray(i);}attrs=on;draws++;return true;}
 // Without vertices of its own (a shape over the whole picture) nothing may be read from buffers.
 void Draw(UINT n,UINT at){ID3D11InputLayout*l=il;if(vs&&vs->src.find("in vec2 v_")==std::string::npos)il=0;if(ready(0))glDrawArrays(top,(GLint)at,(GLsizei)n);il=l;}void DrawInstanced(UINT n,UINT m,UINT at,UINT from){if(!m||!ready(from))return;if(!dualSrc&&!fetchKind&&bl->d.RenderTarget[0].DestBlend==D3D11_BLEND_INV_SRC1_COLOR)halves(n,m,at,from);else glDrawArraysInstanced(top,(GLint)at,(GLsizei)n,(GLsizei)m);}
 /// A mixing brush on a chip that can neither blend with two sources nor read what is painted: c+was*(1-k), k alike for all colours. First the colours whole and the cover thinned by k, then the
 /// cover of c added. One dab after the other, for each lies on the one before: slow, but the same paint.
 void halves(UINT n,UINT m,UINT at,UINT from){GLint p=0;glGetIntegerv(GL_CURRENT_PROGRAM,&p);const GLint h=glGetUniformLocation((GLuint)p,"half_");glEnablei(GL_BLEND,0);glBlendEquationSeparatei(0,GL_FUNC_ADD,GL_FUNC_ADD);
  for(UINT k=0;k<m;k++){if(k)place(from+k);glUniform1i(h,0);glColorMaski(0,1,1,1,1);glBlendFuncSeparatei(0,GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE_MINUS_SRC_ALPHA);glDrawArraysInstanced(top,(GLint)at,(GLsizei)n,1);
   glUniform1i(h,1);glColorMaski(0,0,0,0,1);glBlendFuncSeparatei(0,GL_ZERO,GL_ONE,GL_ONE,GL_ONE);glDrawArraysInstanced(top,(GLint)at,(GLsizei)n,1);}glColorMaski(0,1,1,1,1);}
 // Steps of one kind follow each other by the hundred: only what changed since the last one is bound again.
 bool csNew=true;GLuint had[8]={};
 void Dispatch(UINT x,UINT y,UINT z){if(!cs)return;if(uv[0]&&uv[0]->t){uv[0]->t->no=++contents;uv[0]->t->since.id=0;}bool stay=ring.fresh(cc,3);if(csNew){csNew=false;glUseProgram(cs->p.p);look(cs->p,cv);for(GLuint i=0;i<2;i++)ub(i,cc[i]);memset(had,0,sizeof had);if(uv[0])glBindImageTexture(0,uv[0]->t->t,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA8);}else if(!stay)for(GLuint i=0;i<2;i++)ub(i,cc[i]);ub(2,cc[2]);for(GLuint i=1;i<6;i++)if(uv[i]&&had[i]!=uv[i]->b->b)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,i,had[i]=uv[i]->b->b);glDispatchCompute(x,y,z);glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);}
 static void blit(ID3D11Texture2D*to,ID3D11Texture2D*from,UINT w,UINT h){to->changed();if(tally)tally->to(to,(double)w*h,true);pass.to("copy all");GLuint a=fbo(from,0,0,true),b=fbo(to,0,0,true);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_READ_FRAMEBUFFER,a);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,b);glBlitFramebuffer(0,0,(GLint)w,(GLint)h,0,0,(GLint)w,(GLint)h,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
 /// Where two pictures may differ, as far as their numbers tell.
 static Same apart(const ID3D11Texture2D*t,const ID3D11Texture2D*f){Same x;const D3D11_RECT on=f->page();x.grow(on.left,on.top,on.right,on.bottom);if(t->d.Width==f->d.Width&&t->d.Height==f->d.Height)for(auto&a:t->same)for(auto&b:f->same)if(a.id&&a.id==b.id){Same u=a;u.grow(b.l,b.t,b.r,b.b);if(u.empty()){x=u;continue;}u.l=std::max(u.l,(LONG)0);u.t=std::max(u.t,(LONG)0);u.r=std::min(u.r,(LONG)f->d.Width);u.b=std::min(u.b,(LONG)f->d.Height);if((u.r-u.l)*(u.b-u.t)<(x.r-x.l)*(x.b-x.t))x=u;}return x;}
 /// Brings t, a copy of f, up to date in these boxes only, see win/since.h. What it lacks elsewhere is remembered.
 void refresh(ID3D11Texture2D*t,ID3D11Texture2D*f,const D3D11_RECT*v,size_t n){if(!t||!f)return;const Same x=apart(t,f);const D3D11_RECT in={x.l,x.t,x.r,x.b};Since&s=f->lacks;static uint64_t next;if(!s.id||t->copyOf!=s.id)s.begin(++next,in);else s.only(in);bool on=false;
  for(size_t i=0;i<n;i++){const D3D11_RECT k=fence.cut(f,Since::both(v[i],Since::both(f->page(),t->page())),true);D3D11_RECT r;if(!Since::size(k)||!s.lacks(k,r))continue;
   if(!on){on=true;if(f->soft)f->broke=true;pass.to("copy box");const GLuint a=fbo(f,0,0,true),b=fbo(t,0,0,true);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_READ_FRAMEBUFFER,a);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,b);}
   glBlitFramebuffer(r.left-f->X,r.top-f->Y,r.right-f->X,r.bottom-f->Y,r.left,r.top,r.right,r.bottom,GL_COLOR_BUFFER_BIT,GL_NEAREST);if(tally)tally->to(t,(double)Since::size(r),true);t->changed(r.left,r.top,r.right,r.bottom);s.got(r);underDid.dots+=(double)Since::size(r);}
  t->copyOf=s.id;if(on)underDid.times++;else underDid.spared++;}
 /// `last`: nothing more is painted in f, so t can simply have its picture, and f gets that of t to begin the next one in.
 bool last=false;
 void ResolveSubresource(ID3D11Texture2D*t,UINT,ID3D11Texture2D*f,UINT,DXGI_FORMAT){const bool l=last;last=false;if(!t||!f)return;if(f->soft)f->broke=true;if(l&&f->soft&&!t->soft&&t->d.Width==f->d.Width&&t->d.Height==f->d.Height&&t->d.MipLevels==1&&f->d.MipLevels==1&&t->d.Format==f->d.Format){std::swap(t->t,f->t);std::swap(t->same,f->same);std::swap(t->since,f->since);std::swap(t->no,f->no);t->lacks=f->lacks=Since{};t->copyOf=f->copyOf=0;return;}
  static uint64_t next=(uint64_t)1<<40;Same x=apart(t,f);
  if(fence.on&&f==fence.on){const D3D11_RECT k=fence.cut(f,{x.l,x.t,x.r,x.b},true);x.l=k.left;x.t=k.top;x.r=k.right;x.b=k.bottom;}
  if(!x.empty()){t->no=++contents;if(t->since.id)t->since.grow(x.l,x.t,x.r,x.b);if(tally)tally->to(t,(double)(x.r-x.l)*(x.b-x.t),true);pass.to("copy box");GLuint a=fbo(f,0,0,true),b=fbo(t,0,0,true);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_READ_FRAMEBUFFER,a);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,b);glBlitFramebuffer(x.l,x.t,x.r,x.b,x.l,x.t,x.r,x.b,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
  if(fence.on&&f==fence.on){t->changed(x.l,x.t,x.r,x.b);return;} // the rest may differ as before
  t->same[0]=f->same[0];f->same[1]=Same{};f->same[1].id=++next;t->same[1]=f->same[1];}
 void CopyResource(ID3D11Texture2D*t,ID3D11Texture2D*f){if(!t||!f)return;UINT w=f->d.Width,h=f->d.Height;if(t->d.Usage==D3D11_USAGE_STAGING)t->cpu.fetch(fbo(f,0,0),0,0,(GLsizei)std::min(w,t->d.Width),(GLsizei)std::min(h,t->d.Height),0,t->d.Width);else blit(t,f,w,h);}
 /// The part `x` of a picture, or all of it, to the place X, Y of another one, or into memory to be read.
 void CopySubresourceRegion(ID3D11Texture2D*t,UINT,UINT X,UINT Y,UINT,ID3D11Texture2D*f,UINT,const D3D11_BOX*x){if(!t||!f||X>=t->d.Width||Y>=t->d.Height)return;const D3D11_RECT on=f->page();D3D11_RECT a=on;if(x)a=Since::both({(LONG)x->left,(LONG)x->top,(LONG)x->right,(LONG)x->bottom},on);if(x){X+=(UINT)(a.left-(LONG)x->left);Y+=(UINT)(a.top-(LONG)x->top);}const GLint w=std::min<GLint>(a.right-a.left,(GLint)t->d.Width-(GLint)X),h=std::min<GLint>(a.bottom-a.top,(GLint)t->d.Height-(GLint)Y),l=a.left-f->X,o=a.top-f->Y;if(w<=0||h<=0)return;t->changed((LONG)X,(LONG)Y,(LONG)X+w,(LONG)Y+h);
  if(t->d.Usage==D3D11_USAGE_STAGING){t->cpu.fetch(fbo(f,0,0),l,o,w,h,((size_t)Y*t->d.Width+X)*4,t->d.Width);return;}
  if(f->soft)f->broke=true;GLuint q=fbo(f,0,0,true),b=fbo(t,0,0,true);if(tally)tally->to(t,(double)w*h,true);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_READ_FRAMEBUFFER,q);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,b);glBlitFramebuffer(l,o,l+w,o+h,(GLint)X,(GLint)Y,(GLint)X+w,(GLint)Y+h,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
 void CopySubresourceRegion(ID3D11Buffer*t,UINT,UINT X,UINT,UINT,ID3D11Buffer*f,UINT,const D3D11_BOX*x){glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);glBindBuffer(GL_COPY_READ_BUFFER,f->b);glBindBuffer(GL_COPY_WRITE_BUFFER,t->b);glCopyBufferSubData(GL_COPY_READ_BUFFER,GL_COPY_WRITE_BUFFER,x->left,X,x->right-x->left);}
 /// One of the smaller sizes of a picture, all of it.
 void UpdateSubresource(ID3D11Resource*r,UINT level,const D3D11_BOX*,const void*p,UINT,UINT){auto*t=(ID3D11Texture2D*)r;t->changed();uploads++;Glf g=glf(t->d.Format);glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,t->t);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glTexSubImage2D(GL_TEXTURE_2D,(GLint)level,0,0,(GLsizei)std::max(1u,t->d.Width>>level),(GLsizei)std::max(1u,t->d.Height>>level),g.f,g.t,p);}
 void UpdateSubresource(ID3D11Texture2D*t,UINT,const D3D11_BOX*x,const void*p,UINT pitch,UINT){ID3D11Device::up(t,x,p,pitch);}void UpdateSubresource(ID3D11Buffer*b,UINT,const D3D11_BOX*x,const void*p,UINT,UINT){glBindBuffer(GL_COPY_WRITE_BUFFER,b->b);glBufferSubData(GL_COPY_WRITE_BUFFER,x->left,x->right-x->left,p);}
 HRESULT Map(ID3D11Texture2D*t,UINT,D3D11_MAP,UINT,D3D11_MAPPED_SUBRESOURCE*m){m->pData=gone()?0:t->cpu.data(); /* gone: nothing was copied, empty or an older picture */ if(m->pData&&gone()){t->cpu.done();m->pData=0;} /* that waited for the chip, and it may have been taken away meanwhile */ m->RowPitch=t->d.Width*4;return m->pData?0:E_FAIL;}void Unmap(ID3D11Texture2D*t,UINT){t->cpu.done();}
 /// `n` rows of the table of strokes, from row `at` on: 256 to a line, 64 bytes each.
 void rows(ID3D11Buffer*b,const void*p,size_t at,size_t n){if(!b->table||!n)return;auto*q=(const uint8_t*)p;glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,b->table);glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
  while(n){const size_t x=at%256,k=x||n<256?std::min(n,256-x):n/256*256;glTexSubImage2D(GL_TEXTURE_2D,0,(GLint)x*4,(GLint)(at/256),(GLsizei)std::min<size_t>(k,256)*4,(GLsizei)std::max<size_t>(k/256,1),GL_RGBA,GL_FLOAT,q);q+=k*64;at+=k;n-=k;}}
 /// New contents for a buffer that changes often.
 void fill(ID3D11Buffer*b,const void*p,size_t n){if(b->d.BindFlags&D3D11_BIND_CONSTANT_BUFFER&&ring.put(b,p,n))return;
  glBindBuffer(GL_COPY_WRITE_BUFFER,b->b);glBufferData(GL_COPY_WRITE_BUFFER,(GLsizeiptr)(b->d.BindFlags&D3D11_BIND_CONSTANT_BUFFER?n:std::max<size_t>(n,4096)),n>=4096||b->d.BindFlags&D3D11_BIND_CONSTANT_BUFFER?p:0,GL_STREAM_DRAW);if(n<4096&&!(b->d.BindFlags&D3D11_BIND_CONSTANT_BUFFER))glBufferSubData(GL_COPY_WRITE_BUFFER,0,(GLsizeiptr)n,p);}
 void GenerateMips(ID3D11ShaderResourceView*v){if(!v||!v->t||v->t->d.MipLevels<2)return;glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_2D,v->t->t);glGenerateMipmap(GL_TEXTURE_2D);}
 // Cleared within the targets in use where it is one of them, as below: every other target in between is written to memory and fetched again.
 void wipe(ID3D11Texture2D*t,const float*z,const D3D11_RECT*r){if(r)t->changed(r->left,r->top,r->right,r->bottom);else{uint32_t c[4];memcpy(c,z,16);t->same[0]=Same{};t->same[0].id=1+(((uint64_t)(c[0]*31u^c[1])*2654435761u^(uint64_t)(c[2]*17u+c[3]))&0xffffffffffull)%((1ull<<40)-1);t->same[1].id=t->since.id=0;t->no=++contents;t->settled();}const int i=rt[0]&&t==rt[1]?1:0;glBindFramebuffer(GL_FRAMEBUFFER,i||t==rt[0]?fbo(rt[0],rt[1],ds):fbo(t,0,0));if(r)clip(*r,t);else glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glClearBufferfv(GL_COLOR,i,z);}
 void ClearRenderTargetView(ID3D11RenderTargetView*v,const float*z){wipe(v->t,z,0);}void ClearView(ID3D11RenderTargetView*v,const float*z,const D3D11_RECT*r,UINT){wipe(v->t,z,r);}
 // Cleared within the target in use, so that a tablet need not put its picture away and fetch it again.
 void ClearDepthStencilView(ID3D11DepthStencilView*v,int,float,UINT8 s){glBindFramebuffer(GL_FRAMEBUFFER,ds==v->t&&rt[0]?fbo(rt[0],rt[1],ds):fbo(0,0,v->t));if(fence.on&&rt[0]==fence.on&&!fence.on->soft)clip(fence.r,rt[0]);else glDisable(GL_SCISSOR_TEST);glStencilMask(0xff);GLint z=s;glClearBufferiv(GL_STENCIL,0,&z);}
 void Begin(ID3D11Query*){watch.begin();}void End(ID3D11Query*){}
 HRESULT GetData(ID3D11Query*q,void*p,UINT,UINT){if(!p){glFinish();return S_OK;}static uint64_t a,z;static bool first;if(q->kind==D3D11_QUERY_TIMESTAMP_DISJOINT){if(!watch.read(a,z))return S_FALSE;first=true;auto*o=(D3D11_QUERY_DATA_TIMESTAMP_DISJOINT*)p;o->Frequency=1000000000;o->Disjoint=z<=a;}else{*(UINT64*)p=first?a:z;first=false;}return S_OK;}
 /// What is in these two is not looked at again: painting starts anew, and a tablet need not fetch it from memory first.
 void stale(ID3D11Texture2D*a,ID3D11Texture2D*b){const GLenum k[2]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};glBindFramebuffer(GL_FRAMEBUFFER,fbo(a,b,0));glInvalidateFramebuffer(GL_FRAMEBUFFER,2,k);}
 /// What was painted here has been copied out and is not needed again: a tablet then never writes it to memory.
 void toss(ID3D11Texture2D*t,ID3D11Texture2D*z){if(!t)return;t->changed();const GLenum k[2]={GL_COLOR_ATTACHMENT0,GL_DEPTH_STENCIL_ATTACHMENT};GLuint a=fbo(t,0,z);glBindFramebuffer(GL_FRAMEBUFFER,a);glInvalidateFramebuffer(GL_FRAMEBUFFER,z?2:1,k);}
 /// The outlines are not needed any more, the paint still is: before it is copied out.
 void calm(ID3D11Texture2D*t,ID3D11Texture2D*z){if(!t||!z)return;const GLenum k=GL_DEPTH_STENCIL_ATTACHMENT;glBindFramebuffer(GL_FRAMEBUFFER,fbo(t,0,z));glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&k);}
 template<class T_>HRESULT QueryInterface(T_**o){*o=(T_*)this;AddRef();return 0;}void AddRef(){}void Release(){}};
struct ID3D11DeviceContext1:ID3D11DeviceContext{};
static EGLDisplay eD;static EGLSurface eS;static EGLContext eC;static EGLConfig eF;
/// The window: a picture of its size, turned upright when it is shown.
struct IDXGISwapChain2{ID3D11Texture2D*t=0;ID3D11Device*D=0;HRESULT ResizeBuffers(int,UINT w,UINT h,int,int){if(t)t->Release();t=0;D3D11_TEXTURE2D_DESC d={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},0,0,0,0};return D->CreateTexture2D(&d,0,&t);}
 HRESULT GetBuffer(UINT,ID3D11Texture2D**o){*o=t;if(t)t->AddRef();return 0;}
 /// A frame that would show just what is there already: it is only timed.
 void stay(){watch.painted();watch.turned();static GLsync was;GLsync now=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);glFlush();watch.shown();if(was){glClientWaitSync(was,0,60000000);glDeleteSync(was);}was=now;/* the screen holds nothing back here: one may be under way, not more */}
 HRESULT Present(UINT,UINT){if(!eS||!t)return 0;watch.painted();EGLint w=0,h=0;eglQuerySurface(eD,eS,EGL_WIDTH,&w);eglQuerySurface(eD,eS,EGL_HEIGHT,&h);GLint W=(GLint)t->d.Width,H=(GLint)t->d.Height;if(tally)tally->to(t,(double)W*H,true);pass.to("to the screen");GLuint a=fbo(t,0,0);glDisable(GL_SCISSOR_TEST);glBindFramebuffer(GL_READ_FRAMEBUFFER,a);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glBlitFramebuffer(0,0,W,H,0,h,W,h-H,GL_COLOR_BUFFER_BIT,GL_NEAREST);watch.turned();bool ok=eglSwapBuffers(eD,eS);watch.shown();lostCheck(ok);return 0;}};
