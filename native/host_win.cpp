// Thin Win32 + D3D11 host: window, WM_POINTER input, GPU submission, glyph atlas, WIC, dialogs.
// Everything about drawing, documents and tools lives in Blood (src/*.blood).
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <d3d11_1.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <dwmapi.h>
#include <wincodec.h>
#endif
#include <string>
#include <map>
#include <memory>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cmath>
#undef near // windows.h takes these two words for itself
#undef far
extern "C" {
#include "host.h"
}
#include "shaders.hlsl.h"
#define SAFE(x) do{ if(x){(x)->Release();(x)=nullptr;} }while(0)
#define API extern "C"
#ifdef _WIN32
#define TOSS
#define CALM
#define LAST
#define WITH_DS(r) 0
#define DID_LAYERS
enum{DOT_OTHER,DOT_UNDER,DOT_LINE,DOT_DAB,DOT_COPY,DOT_LAY,DOT_STACK,DOT_FACE,DOT_SHOW};struct DotsFor{DotsFor(int){}~DotsFor(){}}; // only counted where chips are slow, see android/dots.h
// Ask Optimus and PowerXpress laptops for the discrete GPU.
extern "C"{__declspec(dllexport) DWORD NvOptimusEnablement=1;__declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;}
#else
#include "android/d3d.h"
#define TOSS C->toss(msT,dsT);
#define CALM C->calm(msT,dsT);
#define LAST C->last=true;
#define DID_LAYERS tally->layers+=did.layer;
#define WITH_DS(r) ((r)==msR?dsV:0) // the same target as the strokes that follow: a tablet writes one to memory before it goes on with another
#endif
static const int MAXL=64; static const UINT AT=1024,ATH=2048; /* the picture of letters: plain ones above, all others below, see letters.h */ static const int FONTS=4;
#ifdef _WIN32
#include "win/spot.h"
typedef Chip Chip1;
#define APART(t,f) marks(t),marks(f)
#define READS 0
#define SEEN (D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET) // what is copied to a box at a time
#define KEPT (D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE) // four samples a dot, that are brought together a box at a time
#else
typedef ID3D11DeviceContext Chip;typedef ID3D11DeviceContext1 Chip1;static ID3D11Texture2D&marks(ID3D11Texture2D*t){return*t;}
#define APART(t,f) t,f
#define READS bytesV // see android/fetch.h
#define SEEN D3D11_BIND_SHADER_RESOURCE
#define KEPT D3D11_BIND_RENDER_TARGET
#endif
static HWND W; static UINT cw=1280,ch=800; static float dpi=1; static bool sized=false; static bool closing=false;
static std::vector<DsEv> Q; static LARGE_INTEGER qf,q0; static HCURSOR cur; static bool full=false; static WINDOWPLACEMENT wp0={sizeof(wp0)};
static ID3D11Device*D; static Chip*C; static IDXGISwapChain2*S; static HANDLE waitObj; static UINT ms=4; // samples per pixel, as on the iPad: ragged rims leave out samples by number (SV_Coverage in `ps`), so more of them would thin every stroke
static ID3D11VertexShader*vs,*vsq,*vsui; static ID3D11PixelShader*ps,*psn,*psly,*psc,*psa,*pscp,*psu,*pst;
static ID3D11InputLayout*il,*ilui; static ID3D11Buffer*vbS,*vbL,*vbU,*sb,*cbF,*cbI,*cbC; static ID3D11ShaderResourceView*sbv,*atlasV,*grainV;
static UINT nS,nL,nU,nSh; static ID3D11BlendState*bOver,*bNone,*bNoCol,*bZap; static ID3D11RasterizerState*rs; static ID3D11SamplerState*sW,*sC;
static ID3D11VertexShader*vsf;static ID3D11InputLayout*ilf;static ID3D11DepthStencilState*dWnd,*dUni,*dIns,*dRib,*dFan,*dCov,*dOff; static ID3D11Texture2D*msT,*dsT,*acT[2]; static ID3D11RenderTargetView*msR,*acR[2]; static ID3D11DepthStencilView*dsV; static ID3D11ShaderResourceView*acV[2];
static ID3D11Texture2D*lyT[MAXL]; static ID3D11ShaderResourceView*lyV[MAXL]; static UINT tw,th; static DsGlyph glyphs[FONTS*95]; static float cpums;
static const uint32_t RM=0x3fffffff; // a draw's row without its flags
static std::vector<DsShape>shp;static std::vector<DsVtx>liveV;static std::vector<ID3D11ShaderResourceView*>tipV,grV;static std::vector<uint32_t>tipG,grG;static uint32_t tileGen;
static ID3D11ShaderResourceView*tipAt(float i){return i>=0&&i<tipV.size()?tipV[(size_t)i]:0;}static ID3D11ShaderResourceView*grAt(float i){return i>=0&&i<grV.size()?grV[(size_t)i]:0;}
#ifdef _WIN32
static void logf(const char*f,...){va_list a;va_start(a,f);char b[2048];vsnprintf(b,2048,f,a);va_end(a);OutputDebugStringA(b);wchar_t p[MAX_PATH];
 GetModuleFileNameW(0,p,MAX_PATH);wcscat_s(p,L".log");FILE*h;if(!_wfopen_s(&h,p,L"a")&&h){fputs(b,h);fputs("\n",h);fclose(h);}}
static std::wstring wide(const uint8_t*p,size_t n){int k=MultiByteToWideChar(CP_UTF8,0,(char*)p,(int)n,0,0);std::wstring s(k,0);MultiByteToWideChar(CP_UTF8,0,(char*)p,(int)n,&s[0],k);return s;}
static int64_t narrow(const wchar_t*w,uint8_t*o,size_t n){int k=WideCharToMultiByte(CP_UTF8,0,w,-1,(char*)o,(int)n,0,0);return k>0?k-1:0;}
static uint32_t nowms(){LARGE_INTEGER q;QueryPerformanceCounter(&q);return(uint32_t)((q.QuadPart-q0.QuadPart)*1000/qf.QuadPart);}
/// The right Alt of many keyboards writes the third letter on a key (AltGr), and Windows then says that Ctrl is down as well. It is not: Alt it is, as on the iPad.
static bool altGr(){if(GetKeyState(VK_RMENU)>=0||GetKeyState(VK_LCONTROL)>=0||GetKeyState(VK_RCONTROL)<0)return false;static HKL of;static bool has;HKL k=GetKeyboardLayout(0);if(k!=of){of=k;has=false;for(int c=33;c<0x20ad&&!has;c=c==0x17f?0x20ac:c+1){SHORT v=VkKeyScanExW((WCHAR)c,k);has=v!=-1&&(v>>8&7)>=6;}}return has;}
static uint32_t mods(){return(GetKeyState(VK_CONTROL)<0&&!altGr()?8:0)|(GetKeyState(VK_SHIFT)<0?16:0)|(GetKeyState(VK_MENU)<0?32:0);}
static uint32_t touched; // when something was last done with the app
static void push(uint32_t k,uint32_t dev,uint32_t id,uint32_t fl,float x,float y,float p){DsEv e={};e.kind=k;e.dev=dev;e.id=id;e.flags=fl|mods();e.x=x;e.y=y;e.p=p;e.t=touched=nowms();Q.push_back(e);}
// A test copy can play pen input from a file without a window, as the Mac test host does: DS_SCRIPT names it, DS_DATA the data folder. See scripted() below.
static FILE*script;static ID3D11Texture2D*shotT;static double gpuNow;static bool testCopy(){static int t=-1;if(t<0){wchar_t me[MAX_PATH]=L"",user[MAX_PATH]=L"";GetModuleFileNameW(0,me,MAX_PATH);DWORD k=GetEnvironmentVariableW(L"USERPROFILE",user,MAX_PATH);if(k>=MAX_PATH||_wcsnicmp(me,user,k)||me[k]!=L'\\')k=0;t=wcsstr(me+k,L"-test")?1:0;}return t==1;} // the user's own folder does not count: somebody may be called "jan-test"
static uint32_t downFlags;static bool opening=false,dark_=false,backTest=false; // the screen is off: Windows then holds back every picture for 0.23 s, and a test behind the scenes would only measure that
/// A mouse is let go exactly where it is. The app takes the place of a release with care, as a pen that lifts can say anything, and passes it over when the
/// stroke is short, fast or was at rest: so the last bit of the way goes to it as a move of its own. `rough`: the time comes in steps of up to 16 ms, and points of one step would be passed over.
static void mouseWay(bool rough){static DsEv was;static bool missed;DsEv e=Q.back();auto late=[](uint32_t t){return t<=was.t&&was.t-t<5000;}; // missed: the last move had the time of the one before it, so it is not in the stroke yet
 if(rough&&e.kind!=10&&late(e.t))e.t=was.t+1;
 if(e.kind==3&&(was.kind==1||was.kind==2)&&(missed||e.x!=was.x||e.y!=was.y)){DsEv m=e;m.kind=2;if(late(m.t))m.t=was.t+1;if(e.t<=m.t)e.t=m.t+1;Q.back()=m;Q.push_back(e);}else Q.back()=e;
 missed=e.kind==2&&late(e.t);was=e;}
/// A plain mouse message counts from when it happened, not from when it is read: several read at once had one time, and all but the first of them were passed over.
static void mouse(uint32_t kind,LPARAM l){push(kind,0,1,0,(float)GET_X_LPARAM(l),(float)GET_Y_LPARAM(l),.5f);uint32_t&t=Q.back().t,ago=GetTickCount()-(uint32_t)GetMessageTime();if(ago<t&&ago<5000)t-=ago;mouseWay(true);}
/// Whether a button of the mouse that means something is down, as far as the app knows, and where the mouse was then.
static bool mouseHeld,mouseOff;static float mouseX,mouseY;
static bool scripted(DsEv*o,int64_t&got);
static void boxOff();static bool leaving; // Windows is about to end the session, see win/crash.h
#include "win/hands.h"
// Which tablet the pen is on, as a number made of its name: every tablet can have a pen with its own settings. Windows does not tell two pens of one tablet apart.
static uint32_t penOf(HANDLE h){static HANDLE was=0;static uint32_t key=0;if(h==was)return key;was=h;key=0;POINTER_DEVICE_INFO v={};if(!h||!GetPointerDevice(h,&v))return 0;
 uint32_t k=2166136261u;for(int i=0;i<POINTER_DEVICE_PRODUCT_STRING_MAX&&v.productString[i];i++)k=(k^(uint32_t)v.productString[i])*16777619u;return key=v.productString[0]?k:0;}
static void pointer(UINT msg,WPARAM wp){
 UINT id=GET_POINTERID_WPARAM(wp);POINTER_INPUT_TYPE ty=PT_POINTER;GetPointerType(id,&ty);uint32_t dev=ty==PT_PEN?1:ty==PT_TOUCH?2:0;
 uint32_t kind=msg==WM_POINTERDOWN?1:msg==WM_POINTERUP?3:2; POINT org={0,0};ClientToScreen(W,&org);
 // Windows tells only the first button of a mouse that goes down and the last that comes up. The two at the thumb are keys, 5 and 6, so they must not begin a stroke or keep one going.
 const uint32_t BUTTONS=POINTER_FLAG_FIRSTBUTTON|POINTER_FLAG_SECONDBUTTON|POINTER_FLAG_THIRDBUTTON;bool mouse_=ty==PT_MOUSE;
 if(mouse_){mouseOff=false;POINTER_INFO i={};if(!GetPointerInfo(id,&i))return;bool on=msg!=WM_POINTERUP&&(i.pointerFlags&BUTTONS);auto c=i.ButtonChangeType;if(c>=POINTER_CHANGE_FOURTHBUTTON_DOWN&&c<=POINTER_CHANGE_FIFTHBUTTON_UP){push(c==POINTER_CHANGE_FOURTHBUTTON_DOWN||c==POINTER_CHANGE_FIFTHBUTTON_DOWN?5:6,0,0,0,0,0,0);Q.back().key=c<=POINTER_CHANGE_FOURTHBUTTON_UP?5:6;}bool goes=msg==WM_POINTERDOWN||c==POINTER_CHANGE_FIRSTBUTTON_DOWN||c==POINTER_CHANGE_SECONDBUTTON_DOWN||c==POINTER_CHANGE_THIRDBUTTON_DOWN;
  // It moves with no button down, and nobody said that it came up: it did while another window had the mouse. The stroke ends where it was last seen.
  if(mouseHeld&&msg==WM_POINTERUPDATE&&!(i.pointerFlags&POINTER_FLAG_INCONTACT)){push(3,0,id,downFlags,mouseX,mouseY,.5f);mouseHeld=false;}
  kind=on?(mouseHeld&&msg!=WM_POINTERDOWN?2:goes?1:2):mouseHeld&&msg!=WM_POINTERDOWN?3:2;mouseHeld=on&&(mouseHeld||goes);
  // Nudged on the desk while a pen or finger is on the glass: a slider under the pen would jump to it.
  if(kind==2&&!mouseHeld&&glassHeld())return;}
 // The other way round: a pen left lying on its tablet hovers on while the mouse draws or holds a slider, and that would jump to the pen.
 if(dev==1&&kind==2&&mouseHeld&&!IS_POINTER_INCONTACT_WPARAM(wp))return;
 auto emit=[&](const POINTER_INFO&i,const POINTER_PEN_INFO*pi,float pr,bool last){
  float x=(float)i.ptPixelLocationRaw.x-org.x,y=(float)i.ptPixelLocationRaw.y-org.y; // subpixel from himetric
  if(dev==1){RECT dr,sr;static HANDLE ld=0;static RECT Dr,Sr;static bool ok=false;if(ld!=i.sourceDevice||kind==1){/* anew at every stroke: a tablet that is turned, or a screen with another size, keeps the same pen */ld=i.sourceDevice;ok=GetPointerDeviceRects(ld,&dr,&sr);Dr=dr;Sr=sr;}
   if(ok&&Dr.right>Dr.left&&Dr.bottom>Dr.top){float hx=Sr.left+(float)(i.ptHimetricLocationRaw.x-Dr.left)*(Sr.right-Sr.left)/(Dr.right-Dr.left)-org.x,hy=Sr.top+(float)(i.ptHimetricLocationRaw.y-Dr.top)*(Sr.bottom-Sr.top)/(Dr.bottom-Dr.top)-org.y;
    if(fabsf(hx-x)<2&&fabsf(hy-y)<2){x=hx;y=hy;}}}
  uint32_t f=0;if(pi&&(pi->penFlags&(PEN_FLAG_ERASER|PEN_FLAG_INVERTED)))f|=1;if(i.pointerFlags&POINTER_FLAG_SECONDBUTTON)f|=2;if(pi&&(pi->penFlags&PEN_FLAG_BARREL))f|=2;if(i.pointerFlags&POINTER_FLAG_THIRDBUTTON)f|=4;
  uint32_t k=kind;const bool touches=mouse_?(i.pointerFlags&BUTTONS)!=0:(i.pointerFlags&POINTER_FLAG_INCONTACT)!=0;if(kind==2&&!touches)k=10;if(k==1)downFlags=f;if(k==3)f=downFlags;
  if(kind==1&&!last)return;if(k==3&&!last)k=touches?2:10;if(mouse_){mouseX=x;mouseY=y;} push(k,dev,id,f,x,y,pr);DsEv&e=Q.back();if(pi){if(pi->penMask&PEN_MASK_TILT_X)e.tx=(float)pi->tiltX;if(pi->penMask&PEN_MASK_TILT_Y)e.ty=(float)pi->tiltY;if(pi->penMask&PEN_MASK_ROTATION)e.tw=(float)pi->rotation;e.key=penOf(i.sourceDevice);}
  if(qf.QuadPart&&i.PerformanceCount)e.t=(uint32_t)(((LONGLONG)i.PerformanceCount-q0.QuadPart)*1000/qf.QuadPart);else if(i.dwTime){uint32_t ago=GetTickCount()-i.dwTime;if(ago<e.t&&ago<5000)e.t-=ago;}if(dev==0)mouseWay(!i.PerformanceCount);};
 if(dev==1){UINT32 n=0;GetPointerPenInfoHistory(id,&n,0);if(!n)n=1;std::vector<POINTER_PEN_INFO>h(n);if(GetPointerPenInfoHistory(id,&n,h.data()))for(int k=(int)n-1;k>=0;k--)emit(h[k].pointerInfo,&h[k],(h[k].penMask&PEN_MASK_PRESSURE)?h[k].pressure/1024.f:.5f,k==0);}
 else{UINT32 n=0;GetPointerInfoHistory(id,&n,0);if(!n)n=1;std::vector<POINTER_INFO>h(n);if(GetPointerInfoHistory(id,&n,h.data()))for(int k=(int)n-1;k>=0;k--)emit(h[k],0,.5f,k==0);}
 // Let go outside the window: Windows said that it left while the button was still down, and does not say it again.
 if(mouse_&&kind==3&&(mouseX<0||mouseY<0||mouseX>=cw||mouseY>=ch))push(14,0,id,0,0,0,0);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){LRESULT done;if(hands(h,m,w,l,done))return done;switch(m){
 case WM_POINTERDOWN:SetFocus(h);case WM_POINTERUPDATE:case WM_POINTERUP:{POINTER_INPUT_TYPE t;UINT id=GET_POINTERID_WPARAM(w);if(GetPointerType(id,&t)){pointer(m,w);return 0;}break;}
 // The pen went out of reach, or the pointer left the window.
 case WM_POINTERLEAVE:if(!IS_POINTER_INCONTACT_WPARAM(w)){push(14,0,GET_POINTERID_WPARAM(w),0,0,0,0);return 0;}break;
 // On the title bar or the edge of the window it is not over the page either: the ring of the brush would stay behind.
 case WM_NCPOINTERUPDATE:{POINTER_INPUT_TYPE t;UINT id=GET_POINTERID_WPARAM(w);if(GetPointerType(id,&t)&&t==PT_MOUSE&&!mouseHeld&&!mouseOff){mouseOff=true;push(14,0,id,0,0,0,0);}break;}
 case WM_LBUTTONDOWN:SetCapture(h);mouse(1,l);return 0;
 case WM_LBUTTONUP:ReleaseCapture();mouse(3,l);return 0;
 case WM_MOUSEMOVE:mouse((w&MK_LBUTTON)?2:10,l);return 0;
 case WM_POINTERWHEEL:case WM_MOUSEWHEEL:{POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);push(4,0,1,0,(float)p.x,(float)p.y,GET_WHEEL_DELTA_WPARAM(w)/120.f);return 0;}
 case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_KEYUP:case WM_SYSKEYUP:{bool d=m==WM_KEYDOWN||m==WM_SYSKEYDOWN,again=d&&(l>>30&1);uint32_t k=keyOf(w,l);if(!k)break;
  if(again&&k==VK_ESCAPE)return 0; // what goes on while a key is held, and what happens once, the app knows
  push(d?5:6,0,0,again?64:0,0,0,0);Q.back().key=k;if(k==VK_F4&&m==WM_SYSKEYDOWN)break;return 0;}
 case WM_SYSCHAR:return 0;
 case WM_CHAR:if(w<32&&w!=10&&(mods()&8))return 0;/* Ctrl+H, Ctrl+M and Ctrl+[ are no Backspace, Return and Escape */{/* an emoji comes in two halves, and neither of them alone is a letter */static uint32_t half;uint32_t c=(uint32_t)w;if(c>=0xD800&&c<0xDC00){half=c;return 0;}if(c>=0xDC00&&c<0xE000){if(!half)return 0;c=0x10000+((half-0xD800)<<10)+(c-0xDC00);}half=0;push(13,0,0,0,0,0,0);Q.back().key=c;}return 0;
 case WM_SIZE:if(w!=SIZE_MINIMIZED){cw=std::max<UINT>(LOWORD(l),64);ch=std::max<UINT>(HIWORD(l),64);sized=true;push(8,0,0,0,(float)cw,(float)ch,0);}return 0;
 case WM_DPICHANGED:{void rescale(float);rescale(HIWORD(w)/96.f);RECT*r=(RECT*)l;SetWindowPos(h,0,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);return 0;}
 case WM_GETMINMAXINFO:{const UINT q=GetDpiForWindow(h);const LONG z=(LONG)(600*(q?q/96.f:dpi));POINT&t=((MINMAXINFO*)l)->ptMinTrackSize;t={z,z};MONITORINFO mi={sizeof mi};if(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))t={std::min(z,mi.rcWork.right-mi.rcWork.left),std::min(z,mi.rcWork.bottom-mi.rcWork.top)};return 0;} // never more than the screen has: 600 points are 1200 dots at 200 %
 case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){SetCursor(cur);return 1;}break;
 case 0x02CC:return 0x00000001|0x00000008|0x00010000|0x00080000; // no press-and-hold, no flicks
 case WM_POWERBROADCAST:if(w==PBT_POWERSETTINGCHANGE){auto*q=(POWERBROADCAST_SETTING*)l;if(!memcmp(&q->PowerSetting,&GUID_CONSOLE_DISPLAY_STATE,sizeof(GUID))){dark_=q->Data[0]==0;logf("screen %s",dark_?"off":q->Data[0]==1?"on":"dimmed");}}return 1;
 // Shutting down or logging off: the app saves as when it is put away, before Windows asks again; being ended after that is no crash.
 case WM_QUERYENDSESSION:leaving=true;push(12,0,0,0,0,0,0);return 1; case WM_ENDSESSION:if(w)boxOff();else leaving=false;return 0;
 case WM_ERASEBKGND:return 1; case WM_CLOSE:closing=true;push(9,0,0,0,0,0,0);return 0;}
 return DefWindowProcW(h,m,w,l);}
#include "win/shade.h"
/// How long ago the app was started, in ms.
static double sinceStart();static std::string startNote;static void startStep(const char*what){char b[64];snprintf(b,64,"%s%s %.0f",startNote.empty()?"":", ",what,sinceStart());startNote+=b;}
static double sinceStart(){FILETIME a,b,c,d,n;if(!GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d))return 0;GetSystemTimePreciseAsFileTime(&n);auto v=[](FILETIME t){return(double)(((uint64_t)t.dwHighDateTime<<32)|t.dwLowDateTime);};return(v(n)-v(a))/1e4;}
#else
#ifdef __ANDROID__
#include "android/port.h" // Android: the same renderer on OpenGL ES, see native/android
#else
#include "linux/port.h" // Linux: the same renderer on OpenGL ES, see native/linux
#endif
#endif
// Paint buffers for textured dabs: colour with build-up and strongest dab, for the main and the dual tip.
struct Paint{ID3D11Texture2D*t[4];ID3D11RenderTargetView*r[4];ID3D11ShaderResourceView*v[4];};static Paint pt;
// Spare layer textures: the live stroke's composite, and the redraw in progress. artT is the paper for artK, stackA where the layers for stackK lie on it.
struct Extra{ID3D11Texture2D*liveT,*backT,*artT;ID3D11ShaderResourceView*liveV,*backV;uint64_t artK,stackK;int stackA;};static Extra ex;static ID3D11ShaderResourceView*phV;static std::vector<ID3D11ShaderResourceView*>picV;static uint32_t photoG;static ID3D11ShaderResourceView*sheetV;static uint32_t sheetG;static ID3D11PixelShader*pssh;static ID3D11BlendState*bMul,*bBehind;static ID3D11PixelShader*psph;
// What lies under a stroke that has to know, and room for mixing in finer steps than a layer has.
static bool toFile,filePaints; // a file is being made, and its pictures are too: ds_export says itself how large they are
static bool scant; // a picture that painting needs could not be made: a file made now would miss something, see ds_export
static ID3D11Texture2D*udT;static ID3D11ShaderResourceView*udV;struct Fine{ID3D11Texture2D*t;ID3D11RenderTargetView*r;ID3D11ShaderResourceView*v;void drop(){SAFE(v);SAFE(r);SAFE(t);}};static Fine mx;
static bool fineTex(Fine&f){if(f.t)return f.r&&f.v;D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R16G16B16A16_FLOAT,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE};if(FAILED(D->CreateTexture2D(&d,0,&f.t))){scant=true;return false;}D->CreateRenderTargetView(f.t,0,&f.r);D->CreateShaderResourceView(f.t,0,&f.v);return f.r&&f.v;}
/// Brings the copy of what is painted so far up to date: where a stroke will look at it. Without boxes all of it.
static bool under(const D3D11_RECT*in=0,size_t n=0){if(!msT)return false;if(!udT){D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,SEEN};if(FAILED(D->CreateTexture2D(&d,0,&udT))){scant=true;return false;}D->CreateShaderResourceView(udT,0,&udV);}const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};if(!in||copyAll()){in=&all;n=1;}
 ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(0,0,0);if(copyAll()){underDid.times++;const auto x=Chip::apart(APART(udT,msT));underDid.dots+=(double)Since::size({x.l,x.t,x.r,x.b});C->ResolveSubresource(udT,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);}else C->refresh(udT,msT,in,n);return udV!=0;}
/// What the page looked like when it was last laid. k: for which layers the one in acT[a] is right; r: where it has a line on it that is still being drawn; t: -2, something is dragged. slowly: the same for a page that is getting sharp.
#include "win/squares.h"
static Patch underAt; // where ex.artT has the layers under the pen already
static struct{uint64_t k=0;int t=-1,a=0;D3D11_RECT r={};ID3D11Texture2D*in=0,*in1=0;}lastLive;static struct{bool owes=false;uint64_t k=0;uint32_t at=0,left=0;/* so many pictures have gone without it since */int a=0;ID3D11Texture2D*in=0;}slowly;
/// Somebody painted in it, or it is another picture.
static void pageGone(){lastLive.k=slowly.k=0;}
// What a layer texture currently shows: how many draws, in which view.
/// Whether something is out of date; `n` is another one whenever it became so.
struct Due{bool on=false;uint32_t n=0;Due&operator=(bool b){static uint32_t all;on=b;if(b)n=++all;return*this;}operator bool()const{return on;}};
struct LState{UINT n;float m[6];bool ok;Due due;};static LState ls[MAXL]; // due: the smaller copies are out of date
static bool handHas[MAXL];static float handSheet; // see win/hand.h
/// What a frame painted, for the log when it was slow: lines, strokes of dabs, dabs laid ahead, strokes that smudge, cuts, settled, layers done, smaller copies.
struct Did{UINT line=0,stroke=0,dab=0,mix=0,cut=0,settled=0,layer=0,mip=0,wide=0;};static Did did,didProbed;
/// A finished picture that is shown smaller than it is. Only where these have smaller copies, see texs(): an empty one made the navigator half see-through.
static void smaller(ID3D11ShaderResourceView*v){
#ifndef _WIN32
 if(v)C->GenerateMips(v);
#else
 (void)v;
#endif
}
/// `now`: the view it is looked at in. From closer by than it was painted nobody sees them.
static void sharp(int t,const float*now=0){if(now){const float*m=ls[t].m;if(fabsf(now[0]*now[4]-now[1]*now[3])>=fabsf(m[0]*m[4]-m[1]*m[3]))return;}if(ls[t].due&&lyV[t]){did.mip++;ls[t].due=false;C->GenerateMips(lyV[t]);}}
static struct{int t=-1;UINT at;float m[6];UINT from=0;/* so many draws were on the layer already when it was begun: they stay as they are */UINT to=0;/* with that it was told in which box it works: for so many draws */bool draft=false;/* smudges that are not worked out yet are left out, see drafts */UINT inAt=0,inTo=0;/* strokes with one mask that come one by one: the first of them, and where they end */}job;static bool pending,navOwes=false,dirt[MAXL]; // the screen is not finished yet; only the navigator is not; layers that changed since the navigator was painted
static uint64_t inkGen; // how often the paint buffers were begun anew
static bool paintTex(int from){for(int i=from;i<from+2;i++)if(!pt.t[i]){inkGen++;bool c=!(i&1);D3D11_TEXTURE2D_DESC d={tw,th,(UINT)(i?1:0),1,c?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,(UINT)(i?0:D3D11_RESOURCE_MISC_GENERATE_MIPS)};
 if(FAILED(D->CreateTexture2D(&d,0,&pt.t[i]))){scant=true;logf("paint buffer failed");return false;}D3D11_RENDER_TARGET_VIEW_DESC r={};r.Format=d.Format;r.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;D->CreateRenderTargetView(pt.t[i],&r,&pt.r[i]);D->CreateShaderResourceView(pt.t[i],0,&pt.v[i]);}return true;}
/// Lets go of everything but the layers.
static void lean(){
#ifdef _WIN32
 if(C)C->forget();
#endif
 for(int i=0;i<4;i++){SAFE(pt.v[i]);SAFE(pt.r[i]);SAFE(pt.t[i]);}SAFE(udV);SAFE(udT);mx.drop();SAFE(ex.liveV);SAFE(ex.liveT);SAFE(ex.backV);SAFE(ex.backT);SAFE(ex.artT);ex.stackK=0;SAFE(msR);SAFE(dsV);SAFE(msT);SAFE(dsT);for(int i=0;i<2;i++){SAFE(acR[i]);SAFE(acV[i]);SAFE(acT[i]);}}
static void drop(){lean();for(int i=0;i<MAXL;i++){SAFE(lyV[i]);SAFE(lyT[i]);}}
/// Whether there is something to paint in: with too little memory for this size there is not, and to clear or copy what is not there ends the program.
static bool canPaint(){return msT&&msR&&dsV&&acR[0]&&acR[1]&&acV[0]&&acV[1];}
static void texs(bool all=true){if(toFile&&!filePaints)return;if(all)drop();else lean();for(auto&q:ls)q.ok=false;job.t=-1;
 D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{ms,0},D3D11_USAGE_DEFAULT,KEPT};if(SUCCEEDED(D->CreateTexture2D(&d,0,&msT)))D->CreateRenderTargetView(msT,0,&msR);
 d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&d,0,&dsT)))D->CreateDepthStencilView(dsT,0,&dsV);
 d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
#ifndef _WIN32
 d.MipLevels=0;d.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS; // it becomes a still that is made smaller, see android/glide.h
#endif
 if(all)for(int i=0;i<2;i++)if(SUCCEEDED(D->CreateTexture2D(&d,0,&acT[i]))){D->CreateRenderTargetView(acT[i],0,&acR[i]);D->CreateShaderResourceView(acT[i],0,&acV[i]);}if(!msR||!dsV||(all&&!canPaint()))scant=true;}
/// `all`: with room for its smaller copies from the start. Otherwise it gets that when they are asked for, where the system can do so, see larger() in android/d3d.h.
static bool resolved(ID3D11Texture2D*&o,ID3D11ShaderResourceView*&v,bool all=false){
#ifdef _WIN32
 all=true;
#endif
 if(o)return false;D3D11_TEXTURE2D_DESC d={tw,th,(UINT)(all?0:1),1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};if(FAILED(D->CreateTexture2D(&d,0,&o))){o=0;static int told;if(told++<20)logf("no memory for a layer of %ux%u",tw,th);}else D->CreateShaderResourceView(o,0,&v);if(!v)scant=true;return true;}
static bool layerTex(int i){return resolved(lyT[i],lyV[i]);}
/// The window has another size. What the layers show goes along, as far as it fits, and is looked at while they are painted again a bit every frame: all of a heavy
/// drawing in one frame held everything up. False when there was nothing to take along.
static bool refit(){ID3D11Texture2D*t[MAXL];ID3D11ShaderResourceView*v[MAXL];bool any=false;for(int i=0;i<MAXL;i++){t[i]=lyT[i];v[i]=lyV[i];lyT[i]=0;lyV[i]=0;}texs();
 if(!canPaint()){for(int i=0;i<MAXL;i++){SAFE(v[i]);SAFE(t[i]);}C->Flush();texs();return false;} // no room beside the old ones: without them
 for(int i=0;i<MAXL;i++){SAFE(v[i]);if(!t[i])continue;layerTex(i);ID3D11RenderTargetView*r=0;if(lyT[i]&&lyV[i])D->CreateRenderTargetView(lyT[i],0,&r);if(r){const float z[4]={};C->ClearRenderTargetView(r,z);D3D11_TEXTURE2D_DESC d;t[i]->GetDesc(&d);LONG X=0,Y=0;
#ifdef _WIN32
  if(const Pic*p=known(t[i]))if(p->fullW){X=p->X;Y=p->Y;}
#endif
  D3D11_BOX b={0,0,0,std::min(tw-std::min(tw,(UINT)X),d.Width),std::min(th-std::min(th,(UINT)Y),d.Height),1};if(b.right&&b.bottom)C->CopySubresourceRegion(lyT[i],0,(UINT)X,(UINT)Y,0,t[i],0,&b);ls[i].due=true;any=true;}SAFE(r);SAFE(t[i]);if(i%4==3)C->Flush();/* the old ones go now, and not all at the end: many layers would take twice their room */}
 return any;}
// The navigator renders the same layers into its own small set of targets.
static bool loose;static int looseHow; // lines were painted in msT with four samples a dot and are not one yet, see settle()
struct TS{ID3D11Texture2D*msT,*dsT,*acT[2],*lyT[MAXL];ID3D11RenderTargetView*msR,*acR[2];ID3D11DepthStencilView*dsV;ID3D11ShaderResourceView*acV[2],*lyV[MAXL];UINT tw,th;Paint pt;Extra ex;LState ls[MAXL];ID3D11Texture2D*udT;ID3D11ShaderResourceView*udV;Fine mx;int old=0;bool loose=false;int looseHow=0;};static int old_=0; // m0.w of the shader: 1 pencils in their old look, for what a smudge stands on; -1 for pieces of exports, the tip as at 100 % and no fine specks, or a hard pencil comes out the darker the larger the piece is painted
static TS nv;static int navI;static bool inNav;
static void swapset(TS&nv){std::swap(nv.loose,loose);std::swap(nv.looseHow,looseHow);std::swap(nv.old,old_);std::swap(nv.udT,udT);std::swap(nv.udV,udV);std::swap(nv.mx,mx);std::swap(nv.msT,msT);std::swap(nv.dsT,dsT);std::swap(nv.acT,acT);std::swap(nv.lyT,lyT);std::swap(nv.msR,msR);std::swap(nv.acR,acR);std::swap(nv.dsV,dsV);std::swap(nv.acV,acV);std::swap(nv.lyV,lyV);std::swap(nv.tw,tw);std::swap(nv.th,th);std::swap(nv.pt,pt);std::swap(nv.ex,ex);std::swap(nv.ls,ls);}
static ID3D11Buffer*mkbuf(UINT bytes,UINT bind,bool dyn,UINT stride=0){D3D11_BUFFER_DESC d={bytes,dyn?D3D11_USAGE_DYNAMIC:D3D11_USAGE_DEFAULT,bind,(UINT)(dyn?D3D11_CPU_ACCESS_WRITE:0),(UINT)(stride?D3D11_RESOURCE_MISC_BUFFER_STRUCTURED:0),stride};ID3D11Buffer*b=0;HRESULT r=D->CreateBuffer(&d,0,&b);if(FAILED(r))logf("buffer %u failed %08x",bytes,r);return b;}
static bool torn; // something this frame needs did not get through: it is not shown, the last good picture stays up
#ifdef _WIN32
static void put(ID3D11Buffer*b,const void*p,size_t n){if(!n)return;if(!b){torn=true;return;}D3D11_MAPPED_SUBRESOURCE m;HRESULT r=C->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&m);if(SUCCEEDED(r)){memcpy(m.pData,p,n);C->Unmap(b,0);}else{torn=true;logf("buffer map failed %08x",r);}}
#else
static void put(ID3D11Buffer*b,const void*p,size_t n){if(!n)return;if(!b){torn=true;return;}C->fill(b,p,n);}
#endif
#ifdef _WIN32
// Every letter is drawn Q times as large and brought back: at its own size GDI pulls it onto whole dots, and on a screen at 100% it was another letter.
static const float LETTERS[FONTS]={13.f,13.f,21.f,11.f};static const int WEIGHTS[FONTS]={400,600,650,500};
static HFONT lettering(int f,int q){return CreateFontW(-(int)lroundf(LETTERS[f]*dpi*q),0,0,0,WEIGHTS[f],0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");}
static bool letterOf(uint32_t c,int f,std::vector<uint8_t>&px,int&w,int&h,float&adv){const int Q=dpi>2?4:8;HDC dc=CreateCompatibleDC(0);if(!dc)return false;wchar_t s[3]={(wchar_t)c,0,0};int n=1;if(c>0xffff){s[0]=(wchar_t)(0xd800+((c-0x10000)>>10));s[1]=(wchar_t)(0xdc00+((c-0x10000)&1023));n=2;}
 HFONT hf=lettering(f,1);HGDIOBJ o=SelectObject(dc,hf);TEXTMETRICW tm,big;GetTextMetricsW(dc,&tm);SelectObject(dc,o);DeleteObject(hf);hf=lettering(f,Q);o=SelectObject(dc,hf);GetTextMetricsW(dc,&big);SIZE z={};GetTextExtentPoint32W(dc,s,n,&z);adv=(float)z.cx/Q;h=tm.tmHeight;w=std::min((int)((z.cx+Q-1)/Q)+4,(int)AT/2);const int R=w*Q,B=h*Q;
 // Windows itself takes a letter this font lacks from one that has it.
 BITMAPINFO bi={{sizeof(BITMAPINFOHEADER),R,-B,1,32}};void*bits=0;HBITMAP bm=CreateDIBSection(dc,&bi,0,&bits,0,0);if(bm&&bits){HGDIOBJ b0=SelectObject(dc,bm);SetTextColor(dc,0xffffff);SetBkMode(dc,TRANSPARENT);memset(bits,0,(size_t)R*4*B);TextOutW(dc,2*Q,tm.tmAscent*Q-big.tmAscent,s,n);GdiFlush();px.assign((size_t)w*h,0);
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){unsigned k=0;for(int v=0;v<Q;v++){const uint8_t*r=(const uint8_t*)bits+((size_t)(y*Q+v)*R+x*Q)*4+1;for(int u=0;u<Q;u++)k+=r[u*4];}px[(size_t)y*w+x]=(uint8_t)((k+Q*Q/2)/(Q*Q));}SelectObject(dc,b0);}
 if(bm)DeleteObject(bm);SelectObject(dc,o);DeleteObject(hf);DeleteDC(dc);return!px.empty();}
static void lettersAgain();
static void fonts(){SAFE(atlasV);const int Q=dpi>2?4:8,R=(int)(44*dpi)*Q;BITMAPINFO bi={{sizeof(BITMAPINFOHEADER),R,-R,1,32}};void*bits=0;HDC dc=CreateCompatibleDC(0);HBITMAP bm=CreateDIBSection(dc,&bi,0,&bits,0,0);HGDIOBJ b0=SelectObject(dc,bm);std::vector<uint8_t>a(AT*ATH);
 SetTextColor(dc,0xffffff);SetBkMode(dc,TRANSPARENT);int X=2,Y=2;const auto font=lettering;
 for(int f=0;f<FONTS;f++){HFONT hf=font(f,1);HGDIOBJ o=SelectObject(dc,hf);TEXTMETRICW tm,big;GetTextMetricsW(dc,&tm);SelectObject(dc,o);DeleteObject(hf);hf=font(f,Q);o=SelectObject(dc,hf);GetTextMetricsW(dc,&big);const int ph=tm.tmHeight,down=tm.tmAscent*Q-big.tmAscent; // the line it stands on is a whole dot, where it was
  for(int c=0;c<95;c++){wchar_t s[2]={(wchar_t)(32+c),0};SIZE z;GetTextExtentPoint32W(dc,s,1,&z);int pw=std::min((z.cx+Q-1)/Q+4,(LONG)R/Q);if(X+pw+2>(int)AT){X=2;Y+=ph+3;}
   if(bits&&Y+ph<(int)AT){memset(bits,0,(size_t)R*4*std::min(R,ph*Q));TextOutW(dc,2*Q,down,s,1);GdiFlush();for(int y=0;y<ph&&(y+1)*Q<=R;y++)for(int x=0;x<pw;x++){unsigned n=0;for(int v=0;v<Q;v++){const uint8_t*r=(const uint8_t*)bits+((size_t)(y*Q+v)*R+x*Q)*4+1;for(int u=0;u<Q;u++)n+=r[u*4];}a[(size_t)(Y+y)*AT+X+x]=(uint8_t)((n+Q*Q/2)/(Q*Q));}}
   DsGlyph&g=glyphs[f*95+c];g={(float)X/AT,(float)Y/ATH,(float)(X+pw)/AT,(float)(Y+ph)/ATH,(float)pw,(float)ph,-2,0,(float)z.cx/Q};X+=pw+2;}X=2;Y+=ph+3;SelectObject(dc,o);DeleteObject(hf);}
 SelectObject(dc,b0);D3D11_TEXTURE2D_DESC d={AT,ATH,1,1,DXGI_FORMAT_R8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};D3D11_SUBRESOURCE_DATA sd={a.data(),AT};ID3D11Texture2D*t;D->CreateTexture2D(&d,&sd,&t);D->CreateShaderResourceView(t,0,&atlasV);SAFE(t);DeleteObject(bm);DeleteDC(dc);lettersAgain();}
#include "win/font_for.h"
#else
static void fonts();
#endif
static void letterIn(int x,int y,int w,int h,const uint8_t*px){if(!atlasV)return;ID3D11Resource*r=0;atlasV->GetResource(&r);if(!r)return;const D3D11_BOX b={(UINT)x,(UINT)y,0,(UINT)(x+w),(UINT)(y+h),1};C->UpdateSubresource((ID3D11Texture2D*)r,0,&b,px,(UINT)w,0);SAFE(r);}
#include "letters.h"
/// Another screen, another size of lettering; the app asks for the new glyphs when it sees the scale change.
void rescale(float to){if(to==dpi)return;dpi=to;if(D&&SUCCEEDED(D->GetDeviceRemovedReason()))fonts();}
static void itemsGone(); // another brush shader or paper: what lies on the layers looks new, see win/part.h
static bool brushPS(const std::string&user,std::string*err){std::string s=std::string(HLSL_COMMON)+user+HLSL_MAIN;ID3DBlob*b=comp(s,"ps","ps_5_0",err);if(!b)return false;ID3D11PixelShader*n=0;D->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),0,&n);SAFE(b);if(!n)return false;SAFE(ps);ps=n;itemsGone();return true;}
static void grain(const uint8_t*px,UINT n){itemsGone();SAFE(grainV);D3D11_TEXTURE2D_DESC d={n,n,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t;D->CreateTexture2D(&d,0,&t);if(!t)return;C->UpdateSubresource(t,0,0,px,n*4,0);D3D11_SHADER_RESOURCE_VIEW_DESC v={};v.Format=d.Format;v.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;v.Texture2DArray={0,(UINT)-1,0,1};D->CreateShaderResourceView(t,&v,&grainV);if(grainV)C->GenerateMips(grainV);SAFE(t);}
static void weave(){const UINT n=256;uint64_t rn=1;std::vector<uint8_t>g(n*n*4); // the same specks as on the iPad
   for(UINT y=0;y<n;y++)for(UINT x=0;x<n;x++){int weave=((x/8+y/8)&1)?(int)(x%8)*6:(int)(y%8)*6;rn=rn*16807%2147483647;int v=185+weave-(int)(rn%40);uint8_t*q=&g[(y*n+x)*4];q[0]=q[1]=q[2]=(uint8_t)std::min(255,std::max(0,v));q[3]=255;}grain(g.data(),n);}
#ifdef _WIN32
static void setup(){DXGI_SWAP_CHAIN_DESC1 d={};d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=3;/* of two the one is on the screen and the other waits for it: the chip then stood still in every picture until the screen was done, 16 ms on a laptop, and all that goes by how long it takes went by that */d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;d.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;d.Scaling=DXGI_SCALING_NONE;
 IDXGIDevice1*x;D->QueryInterface(&x);IDXGIAdapter*a;x->GetAdapter(&a);DXGI_ADAPTER_DESC ad;a->GetDesc(&ad);logf("adapter %ls",ad.Description);IDXGIFactory2*f;a->GetParent(IID_PPV_ARGS(&f));IDXGISwapChain1*s1=0;HRESULT r=f->CreateSwapChainForHwnd(D,W,&d,0,0,&s1);if(FAILED(r)){logf("swapchain %08x",r);noStart();return;}
 s1->QueryInterface(&S);S->SetMaximumFrameLatency(1);waitObj=S->GetFrameLatencyWaitableObject();f->MakeWindowAssociation(W,DXGI_MWA_NO_ALT_ENTER);SAFE(s1);SAFE(f);SAFE(a);SAFE(x);}
#endif
static void dabSetup();
static ID3D11PixelShader*psr;
#ifdef _WIN32
static ID3D11PixelShader**partPS; // as pslay, pscomp, pswarp, psload and psthumb
#endif
API int64_t ds_datadir(uint8_t*,size_t);
API int32_t ds_open(void){
#ifdef _WIN32
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);CoInitializeEx(0,COINIT_APARTMENTTHREADED);QueryPerformanceFrequency(&qf);QueryPerformanceCounter(&q0);
 if(testCopy()){wchar_t b[MAX_PATH];if(GetEnvironmentVariableW(L"DS_SCRIPT",b,MAX_PATH))_wfopen_s(&script,b,L"r");}
 lostPause();if(!firstOne())ExitProcess(0);
 if(!GetEnvironmentVariableW(L"DS_SHADERS",0,0)){uint8_t b[1024];ds_datadir(b,sizeof b);} // the note about a crash begins here: a graphics driver may fail while it starts, see win/crash.h
 EnableMouseInPointer(TRUE);HINSTANCE I=GetModuleHandle(0);cur=LoadCursor(0,IDC_ARROW);WNDCLASSW c={};c.lpfnWndProc=proc;c.hInstance=I;c.lpszClassName=className();c.hbrBackground=CreateSolidBrush(RGB(30,30,32));c.hIcon=LoadIconW(I,MAKEINTRESOURCEW(1));RegisterClassW(&c);
 dpi=GetDpiForSystem()/96.f;bool big;const RECT at=placed(big);W=CreateWindowExW(0,className(),L"Drawslop",WS_OVERLAPPEDWINDOW,at.left,at.top,at.right-at.left,at.bottom-at.top,0,0,I,0);if(!W)return 0;letters(false);dpi=GetDpiForWindow(W)/96.f;
 RegisterPowerSettingNotification(W,&GUID_CONSOLE_DISPLAY_STATE,DEVICE_NOTIFY_WINDOW_HANDLE); // only for the log
 barColour(false);DragAcceptFiles(W,TRUE);
 BOOL off=FALSE;for(int f=1;f<=11;f++)SetWindowFeedbackSetting(W,(FEEDBACK_TYPE)f,0,4,&off);RECT rc;GetClientRect(W,&rc);cw=rc.right;ch=rc.bottom;if(script){cw=2224;ch=1668;dpi=2;char z[64];float q[3];if(DWORD k=GetEnvironmentVariableA("DS_SIZE",z,64))if(k<64&&sscanf_s(z,"%fx%fx%f",q,q+1,q+2)==3&&q[0]>0&&q[1]>0&&q[2]>0){cw=q[0];ch=q[1];dpi=q[2];}}
 const bool back=testCopy()&&GetEnvironmentVariableW(L"DS_BACK",0,0)>0; // a test behind everything else, that never takes the keyboard
 backTest=back;if(GetEnvironmentVariableW(L"DS_SHADERS",0,0)>0){}else if(!script){if(back){SetWindowPos(W,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);ShowWindow(W,SW_SHOWNOACTIVATE);SetWindowPos(W,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);}else{ShowWindow(W,big?SW_SHOWMAXIMIZED:SW_SHOWNORMAL);atexit(keepPlace);}HDC h=GetDC(W);GetClientRect(W,&rc);FillRect(h,&rc,c.hbrBackground);ReleaseDC(W,h);GdiFlush();logf("window after %.0f ms",sinceStart());} // it is there at once; the picture follows
 shadeRead();
 D3D_FEATURE_LEVEL fl=D3D_FEATURE_LEVEL_11_0;IDXGIAdapter1*best=0;{IDXGIFactory6*f6=0;if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f6)))){f6->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&best));f6->Release();}}ID3D11DeviceContext*own=0;HRESULT r=D3D11CreateDevice(best,best?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_HARDWARE,0,D3D11_CREATE_DEVICE_BGRA_SUPPORT,&fl,1,D3D11_SDK_VERSION,&D,0,&own);if(FAILED(r)){r=D3D11CreateDevice(0,D3D_DRIVER_TYPE_WARP,0,0,&fl,1,D3D11_SDK_VERSION,&D,0,&own);if(FAILED(r)){logf("device %08x",r);return noStart();}}C=new Chip(D,own);
 if(GetEnvironmentVariableW(L"DS_SHADERS",0,0)>0){DeleteFileW(shadeFile().c_str());} // the build asks for a file with all of them, see below
 startStep("device");if(!script)setup();startStep("screen");if(!S&&!testCopy()&&!GetEnvironmentVariableW(L"DS_SHADERS",0,0))return 0; // the test copy may run without a screen
#else
 if(!openWindow())noGraphics();
#endif
 std::string cm=HLSL_COMMON,mn=cm+HLSL_CUSTOM_DEFAULT+HLSL_MAIN,cp=cm+HLSL_BLEND+HLSL_COMP;
 static const D3D11_INPUT_ELEMENT_DESC e[]={{"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",1,DXGI_FORMAT_R32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",2,DXGI_FORMAT_R32_FLOAT,0,20,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",3,DXGI_FORMAT_R32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",4,DXGI_FORMAT_R32_UINT,0,28,D3D11_INPUT_PER_VERTEX_DATA,0}};
 shade(mn,"vs","vs_5_0",true,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vs);D->CreateInputLayout(e,6,b->GetBufferPointer(),b->GetBufferSize(),&il);});
 shade(mn,"vsfan","vs_5_0",true,[](ID3DBlob*b){D3D11_INPUT_ELEMENT_DESC q[]={{"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_INSTANCE_DATA,1},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_INSTANCE_DATA,1},{"TEXCOORD",2,DXGI_FORMAT_R32_FLOAT,0,20,D3D11_INPUT_PER_INSTANCE_DATA,1},{"TEXCOORD",5,DXGI_FORMAT_R32G32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1}};D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vsf);D->CreateInputLayout(q,4,b->GetBufferPointer(),b->GetBufferSize(),&ilf);});
 auto P=[&](const std::string&s,const char*n,ID3D11PixelShader**o){shade(s,n,"ps_5_0",true,[o](ID3DBlob*q){D->CreatePixelShader(q->GetBufferPointer(),q->GetBufferSize(),0,o);});};
 P(mn,"ps",&ps);P(mn,"psnull",&psn);P(cp,"pscomp",&psc);
 P(cp,"pslay",&psly);
#ifdef _WIN32
 // The same for layers whose picture is only the part with paint, see win/fit.h: outside of that there is nothing.
 {std::string q=cp;auto all=[&](const std::string&a,const std::string&b){for(size_t i=0;(i=q.find(a,i))!=std::string::npos;i+=b.size())q.replace(i,a.size(),b);};
  const size_t at=q.find("float4 pswarp(");const std::string head=q.substr(0,at);q=q.substr(at);all("old(src,","oldP(src,inS,");all("old(basE,","oldP(basE,inB,");all("src.Load(","atP(src,inS,");all("basE.Load(","atP(basE,inB,");all("src.SampleBias(clampS,i.uv,-.5)","biasP(src,inS,i.uv)");
  q=head+"cbuffer PartsB:register(b3){float4 inS;float4 inB;};\nfloat4 atP(Texture2D t,float4 q,int3 p){int2 o=p.xy-(int2)q.xy;uint2 z;t.GetDimensions(z.x,z.y);return any(o<0)||any(o>=(int2)z)?0:t.Load(int3(o,0));}\nfloat4 oldP(Texture2D t,float4 a,float2 q){float2 z;t.GetDimensions(z.x,z.y);float2 u=(float2(dot(k2.xyz,float3(q,1)),dot(k3.xyz,float3(q,1)))-a.xy)/z;return any(u<0)||any(u>1)?0:t.SampleLevel(clampS,u,max(0,.5*log2(abs(k2.x*k3.y-k2.y*k3.x))));}\nfloat4 biasP(Texture2D t,float4 a,float2 v){float2 z;t.GetDimensions(z.x,z.y);float2 u=(v*a.zw-a.xy)/z;float4 c=t.SampleBias(clampS,u,-.5);return any(u<0)||any(u>1)?0:c;}\n"+q;
  static ID3D11PixelShader*o[5];P(q,"pslay",&o[0]);P(q,"pscomp",&o[1]);P(q,"pswarp",&o[2]);P(q,"psload",&o[3]);P(q,"psthumb",&o[4]);partPS=o;}
#endif
 P(cp,"psart",&psa);P(cp,"psrim",&psr);P(cp,"pscopy",&pscp);P(cp,"psui",&psu);P(cp,"psthumb",&pst);shade(cp,"vsq","vs_5_0",true,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vsq);});
 shade(cp,"vsui","vs_5_0",true,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vsui);D->CreateInputLayout(e,6,b->GetBufferPointer(),b->GetBufferSize(),&ilui);});
 cbF=mkbuf(sizeof(float)*28,D3D11_BIND_CONSTANT_BUFFER,true);cbI=mkbuf(sizeof(float)*28,D3D11_BIND_CONSTANT_BUFFER,true);cbC=mkbuf(64,D3D11_BIND_CONSTANT_BUFFER,true);
 D3D11_BLEND_DESC bd={};bd.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&bd,&bOver);bd.RenderTarget[0].SrcBlend=bd.RenderTarget[0].SrcBlendAlpha=D3D11_BLEND_ZERO;D->CreateBlendState(&bd,&bZap);bd.RenderTarget[0].BlendEnable=FALSE;D->CreateBlendState(&bd,&bNone);bd.RenderTarget[0].RenderTargetWriteMask=0;D->CreateBlendState(&bd,&bNoCol);
 dabSetup();shadeGo();startStep("shaders asked");
#ifdef _WIN32
 if(GetEnvironmentVariableW(L"DS_SHADERS",0,0)>0){shadeWait(1);shadeEnd();ExitProcess(0);}
#endif
 D3D11_RASTERIZER_DESC rd={D3D11_FILL_SOLID,D3D11_CULL_NONE};rd.MultisampleEnable=TRUE;rd.ScissorEnable=TRUE;D->CreateRasterizerState(&rd,&rs);
 D3D11_SAMPLER_DESC s={D3D11_FILTER_MIN_MAG_MIP_LINEAR,D3D11_TEXTURE_ADDRESS_WRAP,D3D11_TEXTURE_ADDRESS_WRAP,D3D11_TEXTURE_ADDRESS_WRAP,0,1,D3D11_COMPARISON_NEVER,{},0,D3D11_FLOAT32_MAX};D->CreateSamplerState(&s,&sW);s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;D->CreateSamplerState(&s,&sC);
 auto Z=[&](UINT8 rm,UINT8 wm,D3D11_COMPARISON_FUNC fn,D3D11_STENCIL_OP pass,bool on,ID3D11DepthStencilState**o){D3D11_DEPTH_STENCIL_DESC z={};z.StencilEnable=on;z.StencilReadMask=rm;z.StencilWriteMask=wm;z.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,pass,fn};z.BackFace=z.FrontFace;z.DepthFunc=D3D11_COMPARISON_ALWAYS;D->CreateDepthStencilState(&z,o);};
 Z(0x7f,0x7f,D3D11_COMPARISON_NOT_EQUAL,D3D11_STENCIL_OP_REPLACE,true,&dRib);Z(0x80,0x80,D3D11_COMPARISON_ALWAYS,D3D11_STENCIL_OP_INVERT,true,&dFan);Z(0x80,0x80,D3D11_COMPARISON_NOT_EQUAL,D3D11_STENCIL_OP_ZERO,true,&dCov);Z(0,0,D3D11_COMPARISON_ALWAYS,D3D11_STENCIL_OP_KEEP,false,&dOff);
 {D3D11_DEPTH_STENCIL_DESC z={};z.StencilEnable=TRUE;z.StencilReadMask=z.StencilWriteMask=0xff;z.DepthFunc=D3D11_COMPARISON_ALWAYS;z.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_INCR,D3D11_COMPARISON_ALWAYS};z.BackFace=z.FrontFace;z.BackFace.StencilPassOp=D3D11_STENCIL_OP_DECR;D->CreateDepthStencilState(&z,&dWnd);z.FrontFace.StencilPassOp=z.BackFace.StencilPassOp=D3D11_STENCIL_OP_INCR_SAT;D->CreateDepthStencilState(&z,&dUni);Z(0xff,0xff,D3D11_COMPARISON_NOT_EQUAL,D3D11_STENCIL_OP_ZERO,true,&dIns);}
 weave();
#ifdef _WIN32
 startStep("grain");fonts();startStep("letters");DEVMODEW dm={};dm.dmSize=sizeof dm;EnumDisplaySettingsW(0,ENUM_CURRENT_SETTINGS,&dm);logf("refresh %lu Hz",dm.dmDisplayFrequency);logf("ready %ux%u dpi %.2f msaa %u",cw,ch,dpi,ms);return 1;}
#else
 fonts();logf("ready %ux%u dpi %.2f",cw,ch,dpi);return 1;}
#endif
static double clock_;
/// DS_REAL=1: in a script time goes on within a frame as well, so what works for some milliseconds at a time (a fill) ends when it should.
static double inFrame();
static uint32_t penAt;static bool penWas=false; // when a pen was last seen over the glass or on it
static void penSeen(const DsEv&e){if(e.dev==1&&(e.kind==10||(e.kind>0&&e.kind<4))){penWas=true;penAt=nowms();}}
static bool easily=false; // what is painted now only helps later, and a pen may come down any moment: in small portions
static bool wholeDue(),wholeWants(); // see win/whole.h
#ifndef _WIN32
static bool aheadWants(); // see android/sharp_page.h
#else
static bool aheadWants(){return false;}
#endif
#ifdef __ANDROID__
static const bool ownClock=false; // a script plays in real time there: with the clock of the other tests nothing ever moved on, so no water ran and no message went
#else
static const bool ownClock=true;
#endif
API void ds_info(DsInfo*i){*i={(float)cw,(float)ch,dpi,script&&ownClock?(float)(clock_+inFrame()):(float)nowms(),cpums,pending?2.f:navOwes||wholeDue()||wholeWants()||aheadWants()?1.f:0.f,1,ms};} // 2: the screen itself is not finished, as on the iPad. With 1 the bar while a drawing opens, its last picture and a selection just put down left before the paint was there
API void ds_glyphs(DsGlyph*g,size_t n){memcpy(g,glyphs,sizeof(DsGlyph)*std::min<size_t>(n,FONTS*95));}
static bool shown;static LARGE_INTEGER woke;static double screenWait,handed; // since the last frame, in ms
#ifdef _WIN32
API int64_t ds_pump(DsEv*o,size_t n,uint32_t wait){
 {int64_t g;if(script&&scripted(o,g)){if(g>0)touched=nowms();return g;}}
 if(shown&&dark_&&backTest){shown=false;C->Flush();Sleep(6);}if(waitObj&&shown){shown=false;LARGE_INTEGER a,b;QueryPerformanceCounter(&a);paceFrame((a.QuadPart-woke.QuadPart)*1000./qf.QuadPart-handed,gpuNow);QueryPerformanceCounter(&b);screenWait+=(b.QuadPart-a.QuadPart)*1000./qf.QuadPart;}
 if(Q.empty()&&wait)MsgWaitForMultipleObjectsEx(0,0,wait,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
 MSG m;bool was=leaving;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT)return -1;TranslateMessage(&m);DispatchMessageW(&m);if(leaving&&!was)break;}
 QueryPerformanceCounter(&woke);size_t k=std::min(n,Q.size());memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}
/// What has happened by now, without ever waiting: for work that holds the app up, see listens() in exports.blood.
API int64_t ds_peek(DsEv*o,size_t n){if(script)return 0;MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT){PostQuitMessage((int)m.wParam);break;}TranslateMessage(&m);DispatchMessageW(&m);}if(closing&&n){/* told to close: an export with live strokes stops as with Cancel, or it would keep the window for minutes */push(5,0,0,0,0,0,0);Q.back().key=VK_ESCAPE;}
 size_t k=std::min(n,Q.size());memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}
#endif
static std::map<uint64_t,std::vector<DsVtx>>&kept();
static void spareGone();
/// Another buffer for the points, for `cap` of them; the first `have` come along.
static bool roomV(uint64_t cap,uint64_t have){if(cap*sizeof(DsVtx)>0xffffffffull)return false;ID3D11Buffer*b=mkbuf((UINT)(cap*sizeof(DsVtx)),D3D11_BIND_VERTEX_BUFFER,false);if(!b)return false;have=std::min<uint64_t>(have,nS);if(vbS&&have){D3D11_BOX x={0,0,0,(UINT)(have*sizeof(DsVtx)),1,1};C->CopySubresourceRegion(b,0,0,0,0,vbS,0,&x);}UINT st[2]={sizeof(DsVtx),sizeof(DsVtx)},o[2]={};ID3D11Buffer*two[2]={b,b};C->IASetVertexBuffers(0,2,two,st,o);/* nothing may still draw from the old one */SAFE(vbS);vbS=b;nS=(UINT)cap;return true;}
/// Without points: from `off` on none are used any more. What was kept of those goes, and the buffer becomes smaller once it is far too large and ten frames brought no new points.
#include "win/near.h"
API int32_t ds_verts(uint64_t off,const DsVtx*v,size_t n,uint32_t keep){static int calm;auto&k=kept();if(!n){nearGone(off);if(!tw)spareGone();/* a file was made: it left without a size, see ds_export */k.erase(k.lower_bound(off),k.end());const uint64_t to=std::max<uint64_t>(off+off/2,1u<<18);if(!vbS||nS<=to*2)calm=0;else if(++calm>=10){calm=0;roomV(to,off);}return 1;}
 calm=0;auto i=k.lower_bound(off);while(i!=k.end()&&i->first<off+n)i=k.erase(i);if(keep)k[off].assign(v,v+n);
 const uint64_t need=off+n;if(need>nS&&!roomV(std::max<uint64_t>(need*2,1u<<18),nS)&&!roomV(need+need/8,nS)&&!roomV(need,nS))return 0;
 nearIs(off,v,n);if(n){D3D11_BOX x={(UINT)(off*sizeof(DsVtx)),0,0,(UINT)((off+n)*sizeof(DsVtx)),1,1};C->UpdateSubresource(vbS,0,&x,v,0,0);}return 1;}
/// When there was no memory for them the next frame asks again, as on the iPad; until then the last good picture stays.
/// All rows come with every frame, those of 1600 strokes are some 700 KB, and hardly ever is one of them another than before: only what differs goes to the chip.
API void ds_shapes(const DsShape*s,size_t n){static size_t there;/* so many rows of shp are in the buffer */if(!sbv||n>nSh)there=0;const size_t m=std::min({n,there,shp.size()});size_t a=0,e=n;const size_t some=64;while(a+some<=m&&!memcmp(s+a,&shp[a],some*sizeof*s))a+=some;while(a<m&&!memcmp(s+a,&shp[a],sizeof*s))a++;if(n<=m){while(e>=a+some&&!memcmp(s+e-some,&shp[e-some],some*sizeof*s))e-=some;while(e>a&&!memcmp(s+e-1,&shp[e-1],sizeof*s))e--;}
 if(a==n){shp.resize(n);shp.resize(n+8);there=n;return;}
 if(n<=there&&shp.size()==n+8)memcpy(&shp[a],s+a,(e-a)*sizeof*s);else{shp.assign(s,s+n);shp.resize(n+8);}if(n>nSh||(n&&!sbv)){SAFE(sbv);SAFE(sb);nSh=(UINT)std::max<size_t>(n*2,1024);sb=mkbuf(nSh*sizeof(DsShape),D3D11_BIND_SHADER_RESOURCE,
#ifdef _WIN32
  false
#else
  true
#endif
  ,sizeof(DsShape));if(sb)D->CreateShaderResourceView(sb,0,&sbv);if(!sbv)SAFE(sb);}
#ifdef _WIN32
 if(!sb){torn=true;there=0;return;}const D3D11_BOX x={(UINT)(a*sizeof*s),0,0,(UINT)(e*sizeof*s),1,1};C->UpdateSubresource(sb,0,&x,s+a,0,0);there=n;}
#else
 if(!sb){torn=true;there=0;return;}C->rows(sb,s+a,a,e-a);there=wrong()?0:n;/* what did not get through goes whole with the next frame */}
#endif
static void dyn(ID3D11Buffer*&b,UINT&cap,const DsVtx*v,size_t n){if(n>cap||!b){SAFE(b);cap=(UINT)std::max<size_t>(n*2,65536);b=mkbuf(cap*sizeof(DsVtx),D3D11_BIND_VERTEX_BUFFER,true);}put(b,v,n*sizeof(DsVtx));}
static void bindV(ID3D11Buffer*b){UINT st=sizeof(DsVtx),o=0;C->IASetVertexBuffers(0,1,&b,&st,&o);}
// Counts the winding of an outline into the stencil; whatever comes next has to set its own shaders again.
// `all`: wet strokes are many small pieces; whatever any of them touches is paint, whichever way it turns.
static void outline(ID3D11Buffer*b,UINT start,UINT n,bool all=false){if(n<2)return;ID3D11Buffer*bs[2]={b,b};UINT st[2]={sizeof(DsVtx),sizeof(DsVtx)},o[2]={start*(UINT)sizeof(DsVtx),(start+1)*(UINT)sizeof(DsVtx)};C->IASetVertexBuffers(0,2,bs,st,o);C->IASetInputLayout(ilf);C->VSSetShader(vsf,0,0);C->PSSetShader(psn,0,0);C->OMSetBlendState(bNoCol,0,~0u);C->OMSetDepthStencilState(all?dUni:dWnd,0);C->DrawInstanced(3,n-1,0,0);bindV(b);C->IASetInputLayout(il);C->VSSetShader(vs,0,0);}
static void quad(ID3D11PixelShader*p,ID3D11RenderTargetView*r){C->OMSetRenderTargets(1,&r,WITH_DS(r));C->OMSetBlendState(bNone,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(p,0,0);C->Draw(3,0);}
/// Only the box `r`, for a shader that asks for no more than where a dot is. Not a shape over all of it that is cut off: without a graphics card (llvmpipe) half the samples of the row
/// above such a cut and of the column left of it are painted as well, and there lay old paint. It was seen as a thin line along the box of a smudge.
#ifdef _WIN32
static void boxed(const D3D11_RECT&){C->VSSetShader(vsq,0,0);C->Draw(3,0);}
#else
static ID3D11VertexShader*vscv;static void comC(const float*k,size_t n);
static void boxed(const D3D11_RECT&r){const float k[4]={(float)r.left,(float)r.top,(float)r.right,(float)r.bottom};comC(k,4);C->VSSetShader(vscv,0,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);C->Draw(4,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);}
#endif
static void quad(ID3D11PixelShader*p,ID3D11RenderTargetView*r,const D3D11_RECT&in){C->OMSetRenderTargets(1,&r,WITH_DS(r));C->OMSetBlendState(bNone,0,~0u);C->PSSetShader(p,0,0);boxed(in);}
static void viewport(UINT w,UINT h){D3D11_VIEWPORT v={0,0,(float)w,(float)h,0,1};D3D11_RECT r={0,0,(LONG)w,(LONG)h};C->RSSetViewports(1,&v);C->RSSetScissorRects(1,&r);}
static double dabDots(const float*m,const DsVtx*v,size_t n,const D3D11_RECT&r);static float viewNow[6]={1,0,0,0,1,0};static float zoomNow=1; // dots to a unit in the view that is being painted
static ID3D11Buffer*cbS,*cbB;static void cbuf(ID3D11Buffer*b,const DsFrame*f,bool ident){if(b!=cbS){zoomNow=ident?1:sqrtf(fabsf(f->m[0]*f->m[4]-f->m[1]*f->m[3]));if(!ident)memcpy(viewNow,f->m,24);}float k[28]={f->m[0],f->m[1],f->m[2],(float)old_,f->m[3],f->m[4],f->m[5],0,(float)tw,(float)th,1.f/tw,1.f/th};if(ident){float i[8]={1,0,0,0,0,1,0,0};memcpy(k,i,32);}memcpy(k+12,f->art,16);memcpy(k+16,f->bg,16);memcpy(k+20,f->desk,16);memcpy(k+24,&f->paper,16);put(b,k,sizeof k);}
static DsFrame lf;static std::vector<DsLayer>ll;static std::vector<DsDraw>ld;static int accI;
/// Stands in for a tip or paper that is not there, such as one of a brush file from another computer whose picture stayed behind: no paint at all, as on
/// the iPad. Where nothing is bound its size reads as 0, and the tip shaders divide by that.
static ID3D11ShaderResourceView*blank(){static ID3D11ShaderResourceView*v;if(v)return v;D3D11_TEXTURE2D_DESC d={1,1,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};ID3D11Texture2D*t=0;const uint8_t z[4]={};if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->UpdateSubresource(t,0,0,z,4,0);D->CreateShaderResourceView(t,0,&v);SAFE(t);return v;}
static ID3D11ShaderResourceView*tipOr(float i){auto*v=tipAt(i);return v?v:blank();}static ID3D11ShaderResourceView*grOr(float i){auto*v=grAt(i);return v?v:blank();}
static ID3D11VertexShader*vsd;
#ifdef _WIN32
static ID3D11VertexShader*vscv;
#endif
static ID3D11PixelShader*psd[2],*pscv[2],*pscb[2],*pscf[2]/* as pscb, but it reads what it is painted over by itself, see android/fetch.h */,*pswp,*psld,*psbn,*pslm;static ID3D11InputLayout*ild;static ID3D11BlendState*bDab,*bAtop;static Chip1*C1;
static void comC(const float*k,size_t n){float z[16]={};memcpy(z,k,n*4);put(cbC,z,64);}
static bool screenBox(const float*m,float x0,float y0,float x1,float y1,D3D11_RECT&r){float a=1e30f,b=1e30f,c=-1e30f,d=-1e30f;for(int i=0;i<4;i++){float x=i&1?x1:x0,y=i&2?y1:y0,u=m[0]*x+m[1]*y+m[2],v=m[3]*x+m[4]*y+m[5];a=std::min(a,u);b=std::min(b,v);c=std::max(c,u);d=std::max(d,v);}
 // In a piece for an export a thin pencil is as thick as on the page and has a rim of one of its dots (vsdab, m0.w=-1): further than the box of its dabs, which would cut it off.
 float e=2;if(old_<0){float z=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));if(z>1)e+=2.6f*z;}
 r={(LONG)std::max(0.f,a-e),(LONG)std::max(0.f,b-e),(LONG)std::min((float)tw,c+e),(LONG)std::min((float)th,d+e)};return r.right>r.left&&r.bottom>r.top;}
/// How far around a stroke its wet edge and its relief look for paint, in dots (padOf() in native/ios/host_ios.mm).
/// A hard edge is as soft as the paint changes from one dot to the next, so it looks one dot past the stroke. What another stroke had left there drew a thin line beside it, as long as that one was.
static int padOf(uint32_t row){const DsShape&x=shp[row+4];const int least=x.angle>1.5f&&x.amount>0?2:0;if(shp[row+1].c1[3]<-.5f)return least;const DsShape&b=shp[row+2];float r=std::max(b.c1[3]*zoomNow,1.f);return(int)std::min(8192.f,b.c0[0]+b.c0[1]>0?r*3+4:b.c0[3]>0?r*.2f+4:least);}
/// The dabs that matter of the stroke that is painted, first and how many, when not all do: see fewDabs() in win/near.h.
static const Runs*fewOf=0,*fewOf2=0;
static LONG inkX,inkY; // where the paint of a stroke lies, seen from its place on the page
#ifndef _WIN32
/// The rows of the stroke that is painted next, as constants: see shadergen.cpp.
static void ownRows(uint32_t row){static ID3D11Buffer*b;struct{DsShape s[7];float snug[4];}o={};if(!b)b=mkbuf(sizeof o,D3D11_BIND_CONSTANT_BUFFER,true);for(uint32_t i=0;i<6&&row+i<shp.size();i++)o.s[i]=shp[row+i];const DsShape&q=o.s[1];o.s[6]=o.s[q.seed<-5?3:5];o.snug[0]=o.snug[1]=1;
 if(q.c1[3]<-.5f&&q.scale>0&&q.scale<9e4f)if(auto*v=tipAt(q.c0[0])){const float w=v->t->d.Width/q.scale,h=v->t->d.Height/q.scale,m=.512f*(std::max(w,h)-4);if(m>.5f){o.snug[0]=std::clamp((w*.5f-2)/m,.02f,1.f);o.snug[1]=std::clamp((h*.5f-2)/m,.02f,1.f);}}
 put(b,&o,sizeof o);C->PSSetConstantBuffers(2,1,&b);}
#else
static void ownRows(uint32_t){}
#endif
static void paint(ID3D11Buffer*vb,UINT start,UINT n,int at,const D3D11_RECT&q,uint32_t row,bool fresh=true){const DsShape&dr=shp[row+1];ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(2,&pt.r[at],0);float z[4]={};
 ownRows(row);inkGen+=fresh;DotsFor dots_(DOT_DAB);
#ifndef _WIN32
 if(fresh&&padOf(at?row-2:row)<1)C->stale(pt.t[at],pt.t[at+1]); // but where the finish looks at smaller copies of it
#endif
 if(!fresh);else if(C1){/* what is left there of other strokes would count as this one's paint, and its edge came out pale beside them */const LONG p=at?0:padOf(row);D3D11_RECT w={std::max<LONG>(0,q.left-p),std::max<LONG>(0,q.top-p),std::min<LONG>(tw,q.right+p),std::min<LONG>(th,q.bottom+p)};C1->ClearView(pt.r[at],z,&w,1);C1->ClearView(pt.r[at+1],z,&w,1);}else{C->ClearRenderTargetView(pt.r[at],z);C->ClearRenderTargetView(pt.r[at+1],z);}
 C->RSSetScissorRects(1,&q);C->OMSetBlendState(bDab,0,~0u);C->OMSetDepthStencilState(dOff,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);C->IASetInputLayout(ild);bindV(vb);C->VSSetShader(vsd,0,0);C->PSSetShader(psd[dr.c1[3]<-.5f],0,0);
 C->VSSetShaderResources(0,1,&sbv);ID3D11ShaderResourceView*sv[7]={sbv,0,0,0,0,tipOr(dr.c0[0]),grOr(dr.c0[1])};C->PSSetShaderResources(0,7,sv);
#ifndef _WIN32
 tally->apart=vb==vbL;if(tally->apart){auto of=[&](UINT a,UINT k){if((size_t)a+k<=liveV.size())tally->now[DOT_DAB]+=dabDots(viewNow,liveV.data()+a,k,q);};if(fewOf&&fewOf->size())for(auto&k:*fewOf)of(k.first,k.second);else of(start,n);}struct Same_{~Same_(){tally->apart=false;}}same_;
#endif
 if(fewOf&&fewOf->size())for(auto&k:*fewOf)C->DrawInstanced(4,k.second,0,k.first);else C->DrawInstanced(4,n,0,start);}
#include "win/reach.h"
/// Whether a stroke that blends reads what is under it while it paints, and needs no copy. Where the samples stay in the chip, or its dabs were painted ahead, a copy would cost a trip of the
/// whole picture to memory and back. Else it only saves the copy, and some chips work out every sample for it: not worth it for a large one.
static bool fetches(bool psb,bool laid,const D3D11_RECT&r){if(!pscf[psb]||loose||copyAll())return false;
#ifdef __ANDROID__
 return laid||msT->soft||Since::size(r)*3<(int64_t)tw*th;
#elif !defined(_WIN32)
 static const bool on=getenv("DS_FETCH")!=0;(void)laid;(void)r;return on; // a PC's chip copies faster than it does this; for tests
#else
 (void)laid;(void)r;return false;
#endif
}
static void underAhead(size_t q);
/// Lays picture `k` (what comC takes for vscov) down in each of these boxes.
static void boxes(float*k,size_t n,const Boxes&v,const D3D11_RECT&clip){for(auto&b:v){const D3D11_RECT r=Since::both(b,clip);if(!Since::size(r))continue;k[0]=(float)b.left;k[1]=(float)b.top;k[2]=(float)b.right;k[3]=(float)b.bottom;comC(k,n);C->RSSetScissorRects(1,&r);C->Draw(4,0);underDid.laid+=(double)Since::size(r);}}
// One textured stroke: dabs into the paint buffer, then the finished stroke onto `out`.
static void dabStroke(ID3D11Buffer*vb,UINT start,UINT n,UINT row,ID3D11Buffer*vb2,UINT start2,UINT n2,const D3D11_RECT&q,const D3D11_RECT&clip,ID3D11RenderTargetView*out,bool own=false,bool laid=false/* its dabs are in the paint buffers already */,const Boxes*in=0/* where it lies */,size_t which=~(size_t)0){
 if(!paintTex(0)||(n2&&!paintTex(2)))return;D3D11_RECT all={0,0,(LONG)tw,(LONG)th};if(!laid){did.stroke++;paint(vb,start,n,0,q,row&RM);if(n2){std::swap(fewOf,fewOf2);paint(vb2,start2,n2,2,q,(row&RM)+2);std::swap(fewOf,fewOf2);}}const Boxes one(1,q);if(!in)in=&one;const bool psb=shp[(row&RM)+1].c1[3]<-.5f,self=own&&out==msR&&fetches(psb,laid,q);if(self)underDid.fetched++;else if(own){if(laid&&which!=~(size_t)0&&!copyAll())underAhead(which);if(!under(in->data(),in->size()))own=false;}
 DotsFor dots_(DOT_LAY);ID3D11ShaderResourceView*nul[8]={};C->OMSetRenderTargets(1,&out,0);C->PSSetShaderResources(0,8,nul);if(row>>31)C->GenerateMips(pt.v[0]);row&=RM;const DsShape*sr=&shp[row];ownRows(row);float k[10]={(float)q.left,(float)q.top,(float)q.right,(float)q.bottom,(float)row,n2?1.f:0.f,0,0,(float)inkX,(float)inkY};
 ID3D11ShaderResourceView*sv[8]={sbv,self?READS:own?udV:0,pt.v[0],pt.v[1],n2?pt.v[2]:0,0,grOr(psb?(sr[2].c1[1]>0?sr[1].c0[1]:sr[4].c0[0]>=0?sr[1].seed:-1):sr[2].c0[2]>0?0:sr[1].seed),n2?pt.v[3]:0};C->PSSetShaderResources(0,8,sv);C->OMSetBlendState(own?bNone:bOver,0,~0u);C->IASetInputLayout(0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);C->VSSetShader(vscv,0,0);C->PSSetShader((self?pscf:own?pscb:pscv)[psb],0,0);boxes(k,10,*in,clip);
 C->PSSetShaderResources(0,8,nul);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->RSSetScissorRects(1,&all);}
static float drawCost(const DsDraw&x,const float*m){if(x.kind==8)return 0;if(x.kind==10){D3D11_RECT r;return screenBox(m,x.x0,x.y0,x.x1,x.y1,r)?x.ver?std::min(tw*(float)th*3,(float)(r.right-r.left)*(r.bottom-r.top)*4+2e5f):tw*(float)th*3:0;}/* a group out of sight is not painted, see ground() */if(x.kind==9)return tw*(float)th*4;if(x.kind<4)return x.count*20.f;float z=fabsf(m[0]*m[4]-m[1]*m[3]);D3D11_RECT r;if(!screenBox(m,x.x0,x.y0,x.x1,x.y1,r))return 0;float all=std::max(1.f,(x.x1-x.x0)*(x.y1-x.y0)*z),in=(float)(r.right-r.left)*(r.bottom-r.top);return x.cost*256.f*z*std::min(1.f,in/all)+x.count*40.f+in*2+60000+(x.kind==7?in+x.count*4000.f:0);}
void warp(const float*was,const float*now,float*o);
// ---- mixing and smudging, as in host_ios.mm: what the brush carries is worked out once per stroke on a grid fixed to the drawing.
static ID3D11VertexShader*vsm;static ID3D11PixelShader*psm[2];static ID3D11ComputeShader*csB,*csM[2];static ID3D11BlendState*bMix;
static void run(const DsFrame*f,const DsDraw*d,size_t a,size_t b);
static void begin(ID3D11ShaderResourceView*from,const float*was,const float*now);static void finish(ID3D11Texture2D*t,bool more=false/* msT is painted in again after this, see onward() */);
/// Goes on in msT, which still has every sample of what was painted before.
static void onward(){if(!msR||!dsV)return;ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);C->OMSetDepthStencilState(dOff,0);}
static const size_t CELLS=3u<<20;static uint64_t stampB;
/// How much of what smudges carry is kept to be used again, see carrySteps().
// The title bar is the system's own here; only the Mac app has its buttons in the bar of the app.
API float ds_lights(void){return 0;}
API void ds_bar(float,const float*,size_t){}
API void ds_caret(float,float,float){}
#ifndef __ANDROID__
API void ds_leave(void){} // only a tablet with a back button has that
#endif
#ifndef _WIN32
static bool exporting; // see ds_exporting()
static int roomStep=0; // how tight memory is: 1 under 500 MB, 2 under 300, see android/tight.h
API uint32_t ds_left(void);
/// As carryMax() of the iPad: it goes with the room there is, and an export, which goes over the same smudges again and again, may keep more when that is little.
static size_t carryMax(){const size_t most=(size_t)512<<20,l=ds_left();return !l?most:exporting&&l>350?(size_t)320<<20:std::clamp<size_t>(l<<18,(size_t)144<<20,exporting?(size_t)320<<20:most);}
/// What one picture needs may be more than that. Not for a file: all its smudges are in one picture, and twice as much could be too much for the tablet.
static const struct CarryMax{operator size_t()const{return carryMax();}size_t operator*(int n)const{return carryMax()*(exporting?1:n);}}CARRY_MAX;
static size_t carryGone; // bytes let go of since an export last waited for the chip, see simulate()
#else
static const size_t CARRY_MAX=512u<<20;
#endif
#ifdef _WIN32
API uint32_t ds_left(void);
#endif
/// So many pictures of what lies under smudges are kept: each layer needs its own, and each size of brush.
static int basesMost(){
#ifndef _WIN32
 if(roomStep||exporting)return 3;
#endif
 static uint32_t at=0;static int n=3;if(!at||nowms()-at>2000){at=nowms()|1;const uint32_t l=ds_left();n=!l||l>1500?7:3;}return n;}
struct Carry{ID3D11Texture2D*t=0;ID3D11ShaderResourceView*v=0;ID3D11UnorderedAccessView*u=0;int w=0,h=0,last=-1,N=0,cols=0;float f=1;uint64_t used=0;std::vector<DsVtx>way;/* its dabs, see win/lend.h */size_t bytes()const{return(size_t)w*h*4;}void drop(){SAFE(u);SAFE(v);SAFE(t);w=h=0;}Carry(){}Carry(const Carry&)=delete;Carry&operator=(const Carry&)=delete;~Carry(){
#ifndef _WIN32
 carryGone+=bytes();
#endif
 drop();}
 bool make(int W,int H){D3D11_TEXTURE2D_DESC d={(UINT)W,(UINT)H,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS};if(FAILED(D->CreateTexture2D(&d,0,&t)))return false;D->CreateShaderResourceView(t,0,&v);D->CreateUnorderedAccessView(t,0,&u);w=W;h=H;return v&&u;}};
typedef std::shared_ptr<Carry>Carried;static std::map<uint64_t,Carried>carries;static std::vector<uint64_t>lentTo;static bool roughAt(int t);static void lendBack(bool all=false);/* see win/lend.h */static std::map<uint64_t,std::vector<DsVtx>>mixV;static size_t layerAt,layerEnd;static bool toCome=false,goOn=false;
struct Cells{ID3D11Buffer*b=0;ID3D11UnorderedAccessView*u=0;void drop(){SAFE(u);SAFE(b);}bool make(UINT n,UINT stride){drop();D3D11_BUFFER_DESC d={n*stride,D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS,0,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,stride};if(FAILED(D->CreateBuffer(&d,0,&b)))return false;return SUCCEEDED(D->CreateUnorderedAccessView(b,0,&u));}};
struct Sim{Cells cv,un,seen,f[2];int flip=0,x=0,y=0,w=0,h=0;size_t cells=0;void swap(Sim&o){std::swap(cv,o.cv);std::swap(un,o.un);std::swap(seen,o.seen);std::swap(f[0],o.f[0]);std::swap(f[1],o.f[1]);std::swap(flip,o.flip);std::swap(x,o.x);std::swap(y,o.y);std::swap(w,o.w);std::swap(h,o.h);std::swap(cells,o.cells);}Sim(){}Sim(const Sim&)=delete;Sim&operator=(const Sim&)=delete;~Sim(){cv.drop();un.drop();seen.drop();f[0].drop();f[1].drop();}
 bool prep(int X,int Y,int W,int H){x=X;y=Y;w=W;h=H;size_t n=((size_t)W+8)*(H+8);if(n>cells||!cv.u){cells=n+n/4;if(!cv.make((UINT)cells,8)||
#ifndef _WIN32 // three buffers, not five: GLES 3.2 shaders.sh packs `seen` into `un` and both rows of f into f[0]
  !un.make((UINT)cells,16)){cells=0;return false;}}if(!f[0].u&&!f[0].make(2*64*64,16))return false;return true;}};static Sim scratch;
#else
  !un.make((UINT)cells,8)||!seen.make((UINT)cells,4)){cells=0;return false;}}for(auto&q:f)if(!q.u&&!q.make(64*64,16))return false;return true;}};static Sim scratch;
#endif
static bool moreMixes(const DsDraw*d,size_t q,size_t end);static void basesRest();
struct Base{float sg;int x,y,w,h;std::vector<uint64_t>ids;uint64_t used=0;bool busy=false,half=false;/* its target still has all samples of what is painted so far */TS set={};~Base(){swapset(set);drop();swapset(set);}};static std::vector<std::shared_ptr<Base>>bases;
struct Step{DsVtx v;int state,m;bool first;};static std::vector<uint64_t>idv;static uint64_t idStamp=~0ull,stamp;static const DsDraw*idFor;
static uint64_t hash(const void*p,size_t n,uint64_t h=1469598103934665603ull){const uint32_t*q=(const uint32_t*)p;for(size_t i=0;i<n/4;i++)h=(h^q[i])*1099511628211ull;return h;}
static uint64_t gens(uint32_t row){const DsShape*q=&shp[row&RM];auto g=[](std::vector<uint32_t>&v,float i){return i>=0&&i<v.size()?v[(size_t)i]:0u;};uint32_t k[6]={g(tipG,q[1].c0[0]),g(grG,q[1].c0[1]),g(tipG,q[3].c0[0]),g(grG,q[3].c0[1]),g(grG,q[1].seed),0};return hash(k,24);}
static std::vector<uint32_t>poolG; // how often each picture of wet paint has changed: a stroke in it looks new each time. Not so for oils: all share one picture, each
// keeps its own place in it, and a new one leaves the others as they are. Counted as new, every smudge over them was worked out again after each stroke of oil.
/// What of a pool changed, the last times: in cells of its picture, see waterBox() in win/part.h.
struct Ripple{uint32_t gen;int x0,y0,x1,y1;};static std::vector<std::vector<Ripple>>ripples;
static uint32_t poolGen(const DsShape&s){size_t i=(size_t)(s.follow+.5f);return s.mat<15.5f||s.mat>16.5f||i>=poolG.size()?0:poolG[i];}
static uint64_t idOf(const DsDraw&x){uint32_t k[4]={x.kind,x.ver,x.count,x.ver?0:x.start};bool dab=x.kind==4||x.kind==5||x.kind==7;uint64_t h=hash(k,16);if(x.kind==10||x.kind==8)return h; /* a group or a mask has no look of its own: row 0 is the brush in hand */ h=hash(&shp[x.row&RM],sizeof(DsShape)*6,h);return dab?h*31+gens(x.row):h+poolGen(shp[x.row&RM]);}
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
static int parts(uint32_t row){return shp[row+4].c1[1]<1.5f?8:4;}
static void cellBox(const DsDraw&x,float sg,int N,int*o){o[0]=(int)floorf(x.x0*sg)-N/2;o[1]=(int)floorf(x.y0*sg)-N/2;o[2]=(int)ceilf(x.x1*sg)+N/2;o[3]=(int)ceilf(x.y1*sg)+N/2;}
/// One step of it. `first`: of the stroke.
static void simStep(Sim&s,Carry&c,const Step&v,uint32_t row,float sg,bool first){const DsShape*r=&shp[row];const DsVtx&q=v.v;float b[24]={q.x,q.y,q.u,q.v,q.w,q.a,(float)v.state,(float)v.m,v.m*r[4].rough,first?1.f:0.f,(float)v.state+1,(float)(q.s>>20)+(v.first?0:4096),(float)s.x,(float)s.y,(float)s.w,(float)s.h,(float)row,(float)c.N,sg,(float)c.cols,s.flip*4096.f/* Android: where the row that is read begins */};put(cbB,b,96);
#ifndef _WIN32
 ID3D11UnorderedAccessView*u[6]={c.u,s.cv.u,s.un.u,s.f[0].u};
#else
 ID3D11UnorderedAccessView*u[6]={c.u,s.cv.u,s.un.u,s.seen.u,s.f[s.flip].u,s.f[1-s.flip].u};
#endif
 C->CSSetUnorderedAccessViews(0,6,u,0);const UINT G=c.N/8;C->Dispatch(G,G,1);s.flip=1-s.flip;c.last=std::max(c.last,v.state);}
/// begun: the canvas has what lies under the stroke already, and only the first step is still to be made as the first.
static void simulate(Sim&s,Carry&c,const std::vector<Step>&v,uint32_t row,float sg,ID3D11ShaderResourceView*base,int bx,int by,bool fresh,bool begun=false){
#ifndef _WIN32
 // What was let go of stays in memory until the chip has done the work that uses it: an export, which lets go of much in a row, waits for that, as on the iPad.
 if(exporting&&carryGone>(64u<<20)){carryGone=0;glFinish();}
#endif
 DsFrame f={};f.m[0]=f.m[4]=sg;{const int was=old_;old_=0;cbuf(cbS,&f,false);old_=was;}const DsShape*r=&shp[row];ID3D11ShaderResourceView*nul[8]={};C->OMSetRenderTargets(0,0,0);C->PSSetShaderResources(0,8,nul);
 ID3D11ShaderResourceView*sv[7]={sbv,base,0,0,0,tipOr(r[1].c0[0]),grOr(r[1].c0[1])};C->CSSetShaderResources(0,7,sv);ID3D11SamplerState*ss[2]={sW,sC};C->CSSetSamplers(0,2,ss);ID3D11Buffer*cb[3]={cbS,cbC,cbB};C->CSSetConstantBuffers(0,3,cb);
 float b[24]={};b[12]=(float)s.x;b[13]=(float)s.y;b[14]=(float)s.w;b[15]=(float)s.h;b[16]=(float)row;b[17]=(float)c.N;b[18]=sg;b[19]=(float)c.cols;
#ifndef _WIN32
 auto bind=[&]{ID3D11UnorderedAccessView*u[6]={c.u,s.cv.u,s.un.u,s.f[0].u};C->CSSetUnorderedAccessViews(0,6,u,0);};
#else
 auto bind=[&]{ID3D11UnorderedAccessView*u[6]={c.u,s.cv.u,s.un.u,s.seen.u,s.f[s.flip].u,s.f[1-s.flip].u};C->CSSetUnorderedAccessViews(0,6,u,0);};
#endif
 if(fresh&&!begun){s.flip=0;bind();b[0]=(float)(s.x-bx);b[1]=(float)(s.y-by);put(cbB,b,96);C->CSSetShader(csB,0,0);C->Dispatch((s.w+7)/8,(s.h+7)/8,1);}
 C->CSSetShader(csM[r[1].c1[3]<-.5f],0,0);for(size_t i=0;i<v.size();i++)simStep(s,c,v[i],row,sg,fresh&&!i);
 ID3D11UnorderedAccessView*nu[6]={};C->CSSetUnorderedAccessViews(0,6,nu,0);C->CSSetShaderResources(0,7,nul);}
#include "win/widen.h"
/// Lets go of the pictures of what lies under smudges, all but the `keep` used last: each can take hundreds of MB.
static void widesGone();static void hiddenGone();static void basesGone(size_t keep){if(!keep){widesGone();hiddenGone();}while(bases.size()>keep){size_t k=bases.size();for(size_t i=0;i<bases.size();i++)if(!bases[i]->busy&&(k==bases.size()||bases[i]->used<bases[k]->used))k=i;if(k==bases.size())break;bases.erase(bases.begin()+k);}}
/// What a frame may still do for what lies under a stroke, or nothing where it can not wait; and whether it has to be asked for again.
static float*baseLeft;static bool baseWait;static bool baseRoomy=false; // roomy: a smudge is being made wider: with some room around it what lies under it is not painted again for every step
static bool carryAhead(const DsDraw*d,size_t q,float&left);static Carried carryOf(const DsDraw*d,size_t q);static size_t portion(const DsDraw*d,size_t q,size_t end,const float*m,float&left);
static size_t pastGround(const DsDraw*d,size_t q,size_t end);
/// The layer as it was before draw `q`, on a grid of `sg` cells per unit that holds at least the box `o`.
static std::shared_ptr<Base>baseOf(const DsDraw*d,size_t q,float sg,const int*o,size_t end){std::shared_ptr<Base>b;size_t have=0;
 for(auto&x:bases){if(x->sg!=sg||o[0]<x->x||o[1]<x->y||o[2]>x->x+x->w||o[3]>x->y+x->h)continue;size_t n=x->ids.size();if(n>q-layerAt||(b&&n<have))continue;bool ok=true;for(size_t i=0;i<n&&ok;i++)ok=x->ids[i]==idAt(d,layerAt+i);if(ok){b=x;have=n;}}
 if(b&&b->busy)b=nullptr; // its place holds the pictures of whoever asked for it: to look into it now crashed (own1, turned; the same trap as 17e13b7 on the iPad)
 if(!b){int u[4]={o[0],o[1],o[2],o[3]};for(size_t j=q;j<end;j++)if(d[j].kind==7&&!d[j].src){const DsShape&X=shp[(d[j].row&RM)+4];if(X.c1[3]!=sg)continue;int e[4];cellBox(d[j],sg,(int)X.c1[2],e);int w[4]={std::min(u[0],e[0]),std::min(u[1],e[1]),std::max(u[2],e[2]),std::max(u[3],e[3])};if((size_t)(w[2]-w[0])*(w[3]-w[1])<=CELLS*2&&w[2]-w[0]<=8192&&w[3]-w[1]<=8192)memcpy(u,w,16);}
  if(baseRoomy){const int p=std::clamp(std::max(u[2]-u[0],u[3]-u[1])/8,32,256),w[4]={u[0]-p,u[1]-p,u[2]+p,u[3]+p};if((size_t)(w[2]-w[0])*(w[3]-w[1])<=CELLS*2&&w[2]-w[0]<=8192&&w[3]-w[1]<=8192)memcpy(u,w,16);}
  for(;;){size_t n=0;for(auto&x:bases)n+=!x->busy;if(n<(size_t)basesMost())break;size_t k=bases.size();for(size_t i=0;i<bases.size();i++)if(!bases[i]->busy&&(k==bases.size()||bases[i]->used<bases[k]->used))k=i;bases.erase(bases.begin()+k);}
  b=std::make_shared<Base>();b->set.old=1;b->sg=sg;b->x=u[0];b->y=u[1];b->w=std::min(8192,u[2]-u[0]);b->h=std::min(8192,u[3]-u[1]);bases.push_back(b);}
 b->used=++stampB;size_t at=b->ids.size();if(b->set.lyT[0]&&at==q-layerAt)return b;
 // Is there something to paint it in? Without memory not, and what a smudge picks up from an empty picture would be wrong, and kept. Views put aside go first.
 auto room=[&]{auto oj=job;UINT oms=ms;swapset(b->set);ms=std::min(ms,4u);tw=b->w;th=b->h;if(!msR||!dsV){b->half=false;texs(false);if(!msR||!dsV){widesGone();C->Flush();texs(false);}}const bool ok=msR&&dsV;if(!ok)lean();swapset(b->set);ms=oms;job=oj;return ok;};
 auto gone=[&]{bases.erase(std::remove(bases.begin(),bases.end(),b),bases.end());return std::shared_ptr<Base>();};
 auto finish=[](ID3D11Texture2D*t,auto...more){if(t&&msT)::finish(t,more...);}; // for one of them there may have been no memory
 // The next strokes of it, to `end` at most; without `left` all of them. Says where it got to.
 auto paint=[&](size_t end,float*left){size_t from=layerAt+b->ids.size(),to=end;b->busy=true;auto oj=job;UINT oms=ms;swapset(b->set);ms=std::min(ms,4u);tw=b->w;th=b->h;bool on=b->half&&msT;if(!msT)texs(false);job=oj;bool had=lyT[0]!=0;layerTex(0);DsFrame f={};f.m[0]=f.m[4]=sg;f.m[2]=(float)-b->x;f.m[5]=(float)-b->y;f.w=(float)tw;f.h=(float)th;
  viewport(tw,th);cbuf(cbF,&f,false);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);if(on)onward();else begin(had?lyV[0]:0,f.m,f.m);if(left)to=portion(d,from,end,f.m,*left);run(&f,d,from,to);b->half=to<q&&(size_t)tw*th<=(8u<<20);finish(lyT[0],b->half);
  // Only the picture is worth keeping.
  // Its target takes four times what the picture takes: kept from portion to portion only while it is small. Taken up again from the picture it is as if settled, see settle().
  // While more smudges of this layer wait for the same picture it stays: to let go of it after each, and make it again for the next, was hundreds of MB for every smudge of a drawing that is opened.
  if(!b->half&&!((size_t)tw*th<=(8u<<20)&&baseLeft&&moreMixes(d,q,layerEnd)&&[&]{int k=0;for(auto&x:bases)k+=x!=b&&x->set.msT;return k<3;}()))lean();swapset(b->set);ms=oms;b->busy=false;for(size_t i=from;i<to;i++)b->ids.push_back(idAt(d,i));};
 // What a smudge among them carries is worked out before this picture is taken in hand: it may stand on just this one.
 if(!baseLeft){while(b->ids.size()<q-layerAt){size_t i=layerAt+b->ids.size(),e=i;while(e<q&&d[e].kind==8)e++;if(e<q&&d[e].kind==7&&d[e].count){carryOf(d,e);b->used=++stampB;}if(e<q)e=pastGround(d,e,q);while(e<q){size_t y=e;while(y<q&&d[y].kind==8)y++;if(y<q&&d[y].kind==7)break;e=y>e?y:pastGround(d,e,q);}if(layerAt+b->ids.size()<e){if(!room())return gone();paint(e,0);if(!b->set.lyV[0])return gone();}}
  if(!b->set.lyT[0]&&room())paint(q,0);return b->set.lyT[0]&&b->set.lyV[0]?b:gone();}
 while(b->ids.size()<q-layerAt){size_t z=layerAt+b->ids.size();while(z<q&&d[z].kind==8)z++;if(*baseLeft<=0||(z<q&&d[z].kind==7&&!carryAhead(d,z,*baseLeft))){baseWait=true;return nullptr;}b->used=++stampB;if(b->ids.size()<q-layerAt){if(!room())return gone();paint(q,baseLeft);if(!b->set.lyV[0])return gone();}}
 if(!b->set.lyT[0]&&room())paint(q,0);return b->set.lyT[0]&&b->set.lyV[0]?b:gone();}
static void again(const DsFrame*f){viewport(tw,th);cbuf(cbF,f,false);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);}
struct Bef;static Bef*before();static void outside(const Bef&o,const DsDraw&x,const D3D11_RECT&r);static size_t maskAt(const DsDraw*d,size_t q);
/// What a stroke meets: all of the layer, or only what lies within the outline it is kept in.
static ID3D11ShaderResourceView*met(Base&b,const DsDraw*d,size_t q){if(!(d[q].more&2))return b.set.lyV[0];static ID3D11Texture2D*t;static ID3D11ShaderResourceView*v;SAFE(v);SAFE(t);auto oj=job;UINT oms=ms;swapset(b.set);ms=std::min(ms,4u);tw=b.w;th=b.h;if(!msT)texs(false);job=oj;DsFrame f={};f.m[0]=f.m[4]=b.sg;f.m[2]=(float)-b.x;f.m[5]=(float)-b.y;viewport(tw,th);cbuf(cbF,&f,false);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);begin(0,0,0);Bef*o=before();begin(lyV[0],f.m,f.m);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};if(o&&dsV)outside(*o,d[maskAt(d,q)],all);
 D3D11_TEXTURE2D_DESC e={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,SEEN};if(msT&&SUCCEEDED(D->CreateTexture2D(&e,0,&t))){D->CreateShaderResourceView(t,0,&v);C->OMSetRenderTargets(0,0,0);C->ResolveSubresource(t,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);}if(!v)scant=true;lean();swapset(b.set);ms=oms;return v;}
static void mixDabs(ID3D11RenderTargetView*out,const D3D11_RECT&r,ID3D11Buffer*vb,UINT start,UINT n,uint32_t row,const Carry&c){const DsShape*q=&shp[row];float k[8]={0,0,0,0,(float)row,0,(float)c.last,c.f};comC(k,8);ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&out,0);C->RSSetScissorRects(1,&r);C->OMSetBlendState(bMix,0,~0u);C->OMSetDepthStencilState(dOff,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);C->IASetInputLayout(ild);bindV(vb);C->VSSetShader(vsm,0,0);C->PSSetShader(psm[q[1].c1[3]<-.5f],0,0);
 C->VSSetShaderResources(0,1,&sbv);ID3D11ShaderResourceView*sv[7]={sbv,c.v,0,0,0,tipOr(q[1].c0[0]),grOr(q[1].c0[1])};C->PSSetShaderResources(0,7,sv);C->DrawInstanced(4,n,0,start);C->PSSetShaderResources(0,8,nul);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&all);}
/// Copies one screen-sized picture onto another, inside `r`.
static void over(ID3D11ShaderResourceView*from,ID3D11RenderTargetView*to,const D3D11_RECT&r){ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&to,0);C->PSSetShaderResources(0,1,&from);C->OMSetDepthStencilState(dOff,0);C->RSSetScissorRects(1,&r);quad(psld,to,r);C->PSSetShaderResources(0,1,nul);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&all);}
/// How many brush pixels a frame may do. It goes by how long the last ones took: some 9 ms for the brushes, besides what laying the layers over each other takes
/// in every frame (`idleMs`), so that a frame stays a frame and a view gets sharp soon; 14 while nothing has touched the app for a quarter of a second.
static float share=2.5e7f,spent,navSpent,probed,idleMs=2;
/// While the pen draws, what else is unfinished gets a sixth of its usual time, as on the iPad: the stroke goes first.
#ifdef __ANDROID__
static const float REST=4e6f; // nobody waits for the next picture then, but for the page to be sharp; yet the pen may come down again any moment
#else
static const float REST=0;
#endif
/// DS_SLOW=3, for tests: a chip that can do no more than so many millions a frame, whatever this one is. What is heavy is painted in many portions then, as on a tablet.
static float slowest(){static const float most=script&&getenv("DS_SLOW")?(float)atof(getenv("DS_SLOW"))*1e6f:0;return most;}
static float mayDo(const DsDraw*d,size_t n){if(slowest()>0)share=std::min(share,slowest());for(size_t i=0;i<n;i++)if(d[i].src==1)return share/6; return nowms()-touched>250?std::max(share,REST)*(REST>0?2.f:1.5f):share;}
#ifdef __ANDROID__
static const float LEAST=3e6f,IDLE=20; // a tablet's chip is slower than any of a PC
#else
static const float LEAST=6e6f,IDLE=12;
#endif
#include "win/aim.h"
static double screenMs(); // how long the screen shows one picture; each system has its own
/// So long may the brushes take in a frame. A screen that shows 144 pictures a second is over with one before 9 ms are.
/// DS_HZ=144, for tests: as if the screen did so many; without it a test takes it for 60, wherever it runs.
/// What every frame needs besides (`idleMs`) has to fit in as well: where it does not, the picture takes two turns of the screen anyway, and gets the work of two.
static float aimMs(){static const double hz=script&&getenv("DS_HZ")?std::max(24.,atof(getenv("DS_HZ"))):60;return paintMs(script?1000/hz:screenMs(),idleMs);}
/// Little work says little about how much would fit, unless that little took too long already. That was not looked at until 31 Dec: on a laptop a full layer that took 18 ms was painted for every
/// picture of a page that moves, for the share was thought to be more than twice as much, and nothing ever said otherwise.
/// Dots in millions.
static void underTell(){const Under&u=underDid;if(u.times+u.spared+u.fetched+u.widened)logf("under strokes: %u times copied, %.1fM dots; %u spared, %u ahead, %u read in place; laid down %.1fM; %u canvases widened",u.times,u.dots/1e6,u.spared,u.ahead,u.fetched,u.laid/1e6,u.widened);underDid=Under{};}
static void tune(float ms){if(ms>12)if(ms>40){const Did&q=didProbed;logf("slow frame, chip %.0f ms: %.1fM of %.1fM; lines %u (over %u K dots), strokes %u, dabs ahead %u, smudges %u, cuts %u, settled %u, layers done %u, smaller copies %u",ms,probed/1e6,share/1e6,q.line,q.wide,q.stroke,q.dab,q.mix,q.cut,q.settled,q.layer,q.mip);}if(ms<=0)return;if(probed<share*.05f){idleMs+=(std::min(ms,IDLE)-idleMs)*.3f;return;}const float work=std::max(ms-idleMs,1.f),aim=aimMs();if(probed>share*.4f||work>aim*1.1f)share*=std::clamp(probed/work*aim/share,.5f,1.3f),share=std::clamp(share,LEAST,1e8f);}
/// Only this part of the picture is being painted, see win/part.h: what stays clear of it is left out.
static bool partly=false;static D3D11_RECT part;static bool inPart(const D3D11_RECT&r){return !partly||(r.left<part.right&&r.right>part.left&&r.top<part.bottom&&r.bottom>part.top);}
#include "win/ahead.h"
#include "win/printed.h"
#include "win/pen_under.h"
/// Lays one finished mixing stroke on the picture in msT, in fine steps so soft strokes don't band.
static void mixStroke(const DsFrame*f,const DsDraw*d,size_t q,const D3D11_RECT&r){const DsDraw&x=d[q];if(!vbS)return;did.mix++;Carried k=carryOf(d,q);again(f);Boxes in;reachOf(f->m,x,r,in);if(!k||!under(in.data(),in.size())||!fineTex(mx))return;for(auto&b:in)over(udV,mx.r,b);mixDabs(mx.r,r,vbS,x.start,x.count,x.row&RM,*k);for(auto&b:in)over(mx.v,msR,b);}
// The mixing stroke under the pen: dabs that have settled are carried out for good, in the simulation and in a fine copy of the layer.
// m: so many are worked out; laid: so many lie on the picture for good: a dab blends what is carried in two steps, so it has to wait for the second. missed: a guess at which
// dabs stay was wrong, or a long end of the stroke still moves: from now on only those that are known to stay are worked out for good. As on the iPad.
// ahead: the dabs that may still change are worked out as well, from what is settled, which is put back after that, and anew for every picture. Without that they only showed what the last settled one
// carried: a wide brush pushed the paint along as it was, and it became something else when the pen was lifted. last: how far what is settled goes.
#ifndef _WIN32
#include "android/close.h"
#endif
struct LiveMix{Sim sim;Carry c;Cells was_[5];size_t wasN=0;bool ahead=false;int last=-1;bool cut=false;size_t more=1;~LiveMix(){for(auto&q:was_)q.drop();}
 std::vector<Cells*>parts_(){
#ifndef _WIN32
  return{&sim.cv,&sim.un,&sim.f[0]};}
#else
  return{&sim.cv,&sim.un,&sim.f[0],&sim.f[1],&sim.seen};}
#endif
 /// Puts a copy of what is settled aside, of the rows from `y0` to `y1` of the canvas: only there do steps `v` change it. False: there is no room for it.
 size_t from=0,many=0;bool aside(const std::vector<Step>&v,float sg){float a=1e9f,b=-1e9f;for(auto&q:v){a=std::min(a,q.v.y);b=std::max(b,q.v.y);}const int y0=std::clamp((int)floorf(a*sg)-c.N/2-2-sim.y,0,sim.h),y1=std::clamp((int)ceilf(b*sg)+c.N/2+2-sim.y,y0,sim.h);from=(size_t)y0*sim.w;many=(size_t)(y1-y0)*sim.w;if(!many||many>(4u<<20))return false;
  auto p=parts_();const bool more=many>wasN;for(size_t i=0;i<p.size();i++){D3D11_BUFFER_DESC e;p[i]->b->GetDesc(&e);const bool all=i==2||i==3;if(all?!was_[i].b:more)if(!was_[i].make(all?e.ByteWidth/e.StructureByteStride:(UINT)(many+many/2),e.StructureByteStride)){wasN=0;return false;}}if(more)wasN=many+many/2;move(false);return true;}
 void back(){move(true);}
 void move(bool home){auto p=parts_();for(size_t i=0;i<p.size();i++){D3D11_BUFFER_DESC e;p[i]->b->GetDesc(&e);const bool all=i==2||i==3;const UINT z=e.StructureByteStride,at=all?0:(UINT)from*z,n=all?e.ByteWidth:(UINT)many*z;const D3D11_BOX x={home?0:at,0,0,(home?0:at)+n,1,1};C->CopySubresourceRegion(home?p[i]->b:was_[i].b,0,home?at:0,0,0,home?was_[i].b:p[i]->b,0,&x);}}
 std::vector<DsVtx>was;size_t m=0,laid=0,guard=3;int held=0;/* for so many pictures dabs have waited to be laid for good */bool missed=false;uint32_t row=~0u;uint64_t look=0;float sg=0;std::shared_ptr<Base>base;};static std::vector<std::unique_ptr<LiveMix>>lm;static Fine lmA;static Patch lmAt;/* where the layer is in it already */static UINT lmW,lmH;static uint64_t lmKey,lmGen;static std::vector<std::pair<uint32_t,size_t>>sureAt; // of the runs in this frame: where each starts, and how many of it stay
static bool same(const DsVtx&a,const DsVtx&b,float tol){if(!memcmp(&a,&b,sizeof a))return true;if(fabsf(a.x-b.x)>tol||fabsf(a.y-b.y)>tol||fabsf(a.w-b.w)>tol||fabsf(a.u-b.u)>.01f||fabsf(a.v-b.v)>.01f||fabsf(a.t-b.t)>tol*4||((a.s^b.s)&0xfffff))return false;int x=(int)a.a,y=(int)b.a;for(int i=0;i<3;i++){if(abs((x&255)-(y&255))>2)return false;x>>=8;y>>=8;}return true;}
// Where the dabs lie that had not settled in the last picture, and what picture that was: only there and where dabs came since does the next one differ.
static struct{ID3D11Texture2D*at=0;uint64_t live=0,gen=0;D3D11_RECT box={};}lmWas;static bool mixSpot(const D3D11_RECT&r);static bool mixCan();static void mixFirst();
/// Adds what dabs [a,b) of `v` can reach on the screen to `o`.
static void dabsReach(const float*m,const DsVtx*v,size_t a,size_t b,D3D11_RECT&o){const float z=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));for(size_t i=a;i<b;i++){const float X=m[0]*v[i].x+m[1]*v[i].y+m[2],Y=m[3]*v[i].x+m[4]*v[i].y+m[5],r=6+1.4143f*fabsf(v[i].w)*std::max(1.f,fabsf(v[i].v))*z;
 if(!(X+r>0&&Y+r>0&&X-r<tw&&Y-r<th))continue;o.left=std::min(o.left,(LONG)std::max(0.f,floorf(X-r)));o.top=std::min(o.top,(LONG)std::max(0.f,floorf(Y-r)));o.right=std::max(o.right,(LONG)std::min((float)tw,ceilf(X+r)));o.bottom=std::max(o.bottom,(LONG)std::min((float)th,ceilf(Y+r)));}}
/// `spot`: nothing is in the picture yet, and it may be done where it changed only. True: that was so, and it lies on the live picture already.
static bool liveMixes(const DsFrame*f,const DsDraw*d,size_t k,size_t b,const float*was,ID3D11ShaderResourceView*ly,size_t done,bool spot,ID3D11Texture2D*lay_=0/* the picture of the layer */){float size[2]={(float)tw,(float)th};uint64_t key=hash(size,8,hash(f->m,24));for(size_t i=layerAt;i<k;i++)key=(key^idAt(d,i))*1099511628211ull;size_t n=0;for(size_t q=k;q<b;q++)n+=d[q].kind==7;
 bool sized_=lmA.t&&lmW==tw&&lmH==th,reset=!sized_||key!=lmKey||lm.size()!=n;size_t j=0;std::vector<size_t>keep(n,0);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};
 for(size_t q=k;q<b;q++)if(d[q].kind==7){if(j<lm.size()){LiveMix&a=*lm[j];const DsVtx*v=liveV.data()+d[q].start;uint32_t row=d[q].row&RM;uint64_t look=hash(&shp[row],sizeof(DsShape)*6,gens(row));size_t lim=std::min<size_t>(d[q].count,a.was.size()),i=0;float tol=.05f*std::max(1.f,shp[row+4].soft/40);while(i<lim&&same(a.was[i],v[i],tol))i++;keep[j]=i;if(i<a.m||look!=a.look||row!=a.row){if(i<a.m&&a.laid){a.missed=true;a.guard=std::min<size_t>(a.guard*2+4,4096);}reset=true;}}j++;}
 auto below=[&]{lmAt.none();};
 // Brings the layer into it where box `r` has none yet.
 auto fill=[&](const D3D11_RECT&r){for(auto&x:lmAt.take(r)){if(!memcmp(was,f->m,24)){over(ly,lmA.r,x);continue;}float w[12]={};warp(was,f->m,w+4);comC(w,12);ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&lmA.r,0);C->PSSetShaderResources(0,1,&ly);C->OMSetDepthStencilState(dOff,0);C->RSSetScissorRects(1,&x);quad(pswp,lmA.r);C->RSSetScissorRects(1,&all);C->PSSetShaderResources(0,1,nul);}};
 auto laid=[&](const DsDraw&x,size_t from,size_t to,uint32_t row,const Carry&c){D3D11_RECT w={(LONG)tw,(LONG)th,0,0};dabsReach(f->m,liveV.data()+x.start,from,to,w);if(w.right<=w.left||w.bottom<=w.top)return;fill(w);again(f);mixDabs(lmA.r,w,vbL,x.start+(UINT)from,(UINT)(to-from),row,c);};
 const uint64_t gen=hash(was,24,(uint64_t)(uintptr_t)ly*31+done);const bool anew=reset||gen!=lmGen;std::vector<size_t>laid0;
 if(reset){std::vector<std::pair<size_t,bool>>g;for(auto&a:lm)g.push_back({a->guard,a->missed});bool kg=lm.size()==n&&key==lmKey;if(!sized_){lmA.drop();lmW=tw;lmH=th;}if(!fineTex(lmA)){begin(ly,was,f->m);return false;}/* no memory: the layer without the stroke, not an empty one */lm.clear();for(size_t i=0;i<n;i++){lm.emplace_back(new LiveMix);if(kg){lm[i]->guard=g[i].first;lm[i]->missed=g[i].second;}}lmKey=key;below();std::fill(keep.begin(),keep.end(),0);}
 // The layer below has another picture, as when it got sharp or the stroke before this one is finished: the dabs laid so far go on that. What they carry stays.
 else if(gen!=lmGen){below();j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=*lm[j++];if(a.laid&&a.c.last>=0)laid(d[q],0,a.laid,d[q].row&RM,a.c);}again(f);}lmGen=gen;for(auto&a:lm)laid0.push_back(a->laid);
 j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=*lm[j];const DsVtx*v=liveV.data()+d[q].start;size_t cnt=d[q].count;uint32_t row=d[q].row&RM;const DsShape&X=shp[row+4];a.row=row;a.look=hash(&shp[row],sizeof(DsShape)*6,gens(row));size_t i=keep[j];j++;
  const size_t had=a.was.size();a.was.resize(i);a.was.insert(a.was.end(),v+i,v+cnt);size_t to=i>a.guard?i-a.guard:0;
  // Much smoothing moves a long end of the stroke. To take that for settled and then to start all over is worse than to wait for it.
  for(auto&u:sureAt)if(u.first==d[q].start){if(cnt-std::min(cnt,u.second)>40)a.missed=true;if(a.missed)to=std::min(to,u.second);}
  while(to>a.m&&to<cnt&&(int)v[to].t==(int)v[to-1].t)to--;
  // Of a brush with thousands of dabs nothing may have settled yet. Then the first one counts as settled: the rest is shown with what that carries, and not at all without it.
  if(!to&&!a.m&&cnt)for(to=1;to<cnt&&(int)v[to].t==(int)v[0].t;)to++;to=std::max(to,a.m);if(!cnt||(to<=a.m&&a.ahead&&!a.cut&&i==cnt&&had==cnt))continue;a.c.last=a.last;a.ahead=false;
  bool fresh=a.m==0;std::vector<Step>st;steps(v,to,a.m,st,parts(row));int o[4],N=(int)X.c1[2];DsDraw e={};e.x0=e.y0=1e9f;e.x1=e.y1=-1e9f;for(size_t z=0;z<cnt;z++){e.x0=std::min(e.x0,v[z].x);e.y0=std::min(e.y0,v[z].y);e.x1=std::max(e.x1,v[z].x);e.y1=std::max(e.y1,v[z].y);}
  if(!a.base){a.c.f=1;a.sg=X.c1[3];}N=(int)(N*a.c.f);
  // What it carries at every step has to fit in one picture, as for a finished stroke: coarser when there are too many steps, or the end of the line is missing.
  bool coarser=false;while(N>16&&((int)v[cnt-1].t/(4096/N)+1)*N>8192){N/=2;a.sg/=2;a.c.f/=2;coarser=true;}cellBox(e,a.sg,N*2,o);
  if(coarser||!(a.base&&o[0]>=a.sim.x&&o[1]>=a.sim.y&&o[2]<=a.sim.x+a.sim.w&&o[3]<=a.sim.y+a.sim.h)){ // more canvas, then the stroke so far once more
   int pw=std::max(256,(o[2]-o[0])/2),ph=std::max(256,(o[3]-o[1])/2);int u[4]={o[0]-pw,o[1]-ph,o[2]+pw,o[3]+ph};while((size_t)(u[2]-u[0])*(u[3]-u[1])>CELLS*2&&N>16){N/=2;a.sg/=2;a.c.f/=2;for(int&z:u)z=(int)floorf(z*.5f);u[2]++;u[3]++;coarser=true;}
   a.base=underPen(d,k,a.sg,u,was,ly);again(f);ID3D11ShaderResourceView*on=0;if(!fresh&&!coarser&&a.base&&u[2]-u[0]<=8192&&u[3]-u[1]<=8192){on=(d[q].more&2)?met(*a.base,d,q):a.base->set.lyV[0];again(f);}
   if(on&&widen(a.sim,a.c,row,a.sg,on,a.base->x,a.base->y,u))underDid.widened++;else if(!a.base||!a.sim.prep(u[0],u[1],std::min(8192,u[2]-u[0]),std::min(8192,u[3]-u[1])))continue;else{fresh=true;st.clear();steps(v,to,0,st,parts(row));a.c.last=-1;}}
  a.c.N=N;a.c.cols=4096/N;int need=std::min(8192,((int)v[cnt-1].t/a.c.cols+1)*N);if(!a.c.t||a.c.h<need||a.c.w!=a.c.cols*N){Carry t;if(!t.make(a.c.cols*N,std::min(8192,need*2)))continue;if(a.c.t&&!fresh)C->CopySubresourceRegion(t.t,0,0,0,0,a.c.t,0,0);std::swap(t.t,a.c.t);std::swap(t.v,a.c.v);std::swap(t.u,a.c.u);std::swap(t.w,a.c.w);std::swap(t.h,a.c.h);}
  ID3D11ShaderResourceView*sees=a.base->set.lyV[0];if(fresh&&(d[q].more&2)){sees=met(*a.base,d,q);again(f);}if(!st.empty())simulate(a.sim,a.c,st,row,a.sg,sees,a.base->x,a.base->y,fresh);a.last=a.c.last;a.m=to;size_t up=to;while(up>a.laid&&(int)v[up-1].t>=a.c.last)up--;
#ifndef _WIN32
  // That picture is as large as the window, in fine steps: a tablet fetches and writes all of it for a few dabs, as much as for all the rest of a frame. So they wait for some more; until then they are shown with those that may still change.
  if(up>a.laid&&spot&&!anew&&msT&&msT->soft&&a.held<8){D3D11_RECT w={(LONG)tw,(LONG)th,0,0};dabsReach(f->m,v,a.laid,up,w);if(w.right<=w.left||Since::size(w)*6<(int64_t)tw*th){a.held++;up=a.laid;}}
#endif
  if(up>a.laid){a.held=0;laid(d[q],a.laid,up,row,a.c);a.laid=up;}
  st.clear();steps(v,cnt,to,st,parts(row));
  // One picture works out only so much of what may still change. While the pen rests the next ones do more, until nothing is missing: the end of a fast smudge kept the one colour it had got to.
  a.more=i==cnt&&had==cnt?std::min<size_t>(a.more*4,1024):1;const size_t most=(4u<<20)/((size_t)N*N)*a.more;a.cut=st.size()>most&&a.more<1024;if(st.size()>most)st.resize(most);if(st.empty()||!a.aside(st,a.sg))a.cut=false;else{const int flip=a.sim.flip;simulate(a.sim,a.c,st,row,a.sg,sees,a.base->x,a.base->y,false);a.back();a.sim.flip=flip;}a.ahead=true;}
 bool few=false;
 if(spot){const D3D11_RECT none={(LONG)tw,(LONG)th,0,0};D3D11_RECT now=none,r=lmWas.box;j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){const DsVtx*v=liveV.data()+d[q].start;dabsReach(f->m,v,lm[j]->laid,d[q].count,now);dabsReach(f->m,v,std::min(laid0[j],lm[j]->laid),d[q].count,r);j++;}
  few=!anew&&lmWas.gen==gen&&lmWas.at==ex.liveT&&ex.liveT&&lmWas.live==marks(ex.liveT).no&&mixSpot(r);lmWas.box=now;lmWas.gen=gen;if(few&&(r.right<=r.left||r.bottom<=r.top))return true;
  // The first picture of it, or another layer below: that is brought over as it is, and only where the smudge lies is it painted.
  if(!few&&lay_&&ex.liveT&&!memcmp(was,f->m,24)&&mixCan()){r={(LONG)tw,(LONG)th,0,0};for(size_t q=k;q<b;q++)if(d[q].kind==7)dabsReach(f->m,liveV.data()+d[q].start,0,d[q].count,r);C->OMSetRenderTargets(0,0,0);{DotsFor k_(DOT_COPY);C->CopyResource(ex.liveT,lay_);}lmWas.at=ex.liveT;lmWas.live=marks(ex.liveT).no;mixFirst();few=true;if(r.right<=r.left||r.bottom<=r.top)return true;}
  if(few)all=r;}
 fill(all);if(spot&&!few)begin(0,0,0);
#ifndef _WIN32
 Close close_(few?all:D3D11_RECT{});if(few&&msT->soft&&!close_.p)C->toss(msT,dsT);
#endif
 again(f);{DotsFor k_(DOT_UNDER);over(lmA.v,msR,all);}DotsFor dots_(DOT_LINE);j=0;for(size_t q=k;q<b;q++)if(d[q].kind==7){LiveMix&a=*lm[j++];if(a.c.last>=0&&a.laid<d[q].count)mixDabs(msR,all,vbL,d[q].start+(UINT)a.laid,(UINT)(d[q].count-a.laid),d[q].row&RM,a.c);}
 if(few){DotsFor k_(DOT_COPY);C->OMSetRenderTargets(0,0,0);CALM const D3D11_BOX x={(UINT)all.left,(UINT)all.top,0,(UINT)all.right,(UINT)all.bottom,1};C->CopySubresourceRegion(ex.liveT,0,x.left,x.top,0,msT,0,&x);lmWas.live=marks(ex.liveT).no;}
 return few;}
static std::map<uint64_t,std::vector<DsVtx>>&kept(){return mixV;}
static void drawRun(const DsFrame*f,const DsDraw*d,size_t a,size_t b){run(f,d,a,b);}
static std::vector<ID3D11Texture2D*>poolT;static std::vector<ID3D11ShaderResourceView*>poolV; // pictures of wet paint, see ds_water
static void soak(uint32_t row){const DsShape&s=shp[row&RM];if(s.mat>17.5f){if(grV.size()>255&&grV[255])C->PSSetShaderResources(8,1,&grV[255]);return;}if(s.mat<15.5f)return;size_t i=(size_t)(s.follow+.5f);if(i<poolV.size()&&poolV[i])C->PSSetShaderResources(8,1,&poolV[i]);}
// What a layer was before a stroke that is kept within an outline, per size of picture.
struct Bef{UINT w=0,h=0;ID3D11Texture2D*t=0;ID3D11ShaderResourceView*v=0;bool busy=false;};static Bef befs[3];static int befI;static ID3D11DepthStencilState*dOut;
/// Nobody else gets this one as long as it is held. A smudge that is kept inside an area works out what lies under it in between, and that has outlines to keep to as well:
/// it took the picture that was still to be put back, and the paint around the area was gone.
struct Hold{Bef*b;Hold(Bef*x):b(x){if(b)b->busy=true;}~Hold(){if(b)b->busy=false;}Hold(const Hold&)=delete;Hold&operator=(const Hold&)=delete;};
static Bef*before(){if(!msT)return 0;Bef*o=0;for(auto&b:befs)if(!b.busy&&b.t&&b.w==tw&&b.h==th)o=&b;if(!o){for(int i=0;i<3&&!o;i++){Bef&b=befs[befI++%3];if(!b.busy)o=&b;}if(!o)return 0;SAFE(o->v);SAFE(o->t);D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,SEEN};if(FAILED(D->CreateTexture2D(&d,0,&o->t))){scant=true;return 0;}D->CreateShaderResourceView(o->t,0,&o->v);o->w=tw;o->h=th;}
 ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(0,0,0);C->ResolveSubresource(o->t,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);return o->v?o:0;}
static void sheetsGone();
/// After an export: pictures as large as what was painted for it, up to hundreds of MB each, that nothing asks for again.
static void spareGone(){
#ifdef _WIN32
 C->forget();
#else
 spareTex.gone();
#endif
 for(auto&b:befs){SAFE(b.v);SAFE(b.t);b.w=b.h=0;}sheetsGone();}
/// Puts back what was there outside the outline `x`, in the box `r`.
static void outside(const Bef&o,const DsDraw&x,const D3D11_RECT&r){did.cut++;if(!dOut){D3D11_DEPTH_STENCIL_DESC z={};z.StencilEnable=TRUE;z.StencilReadMask=0xff;z.DepthFunc=D3D11_COMPARISON_ALWAYS;z.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_COMPARISON_EQUAL};z.BackFace=z.FrontFace;D->CreateDepthStencilState(&z,&dOut);}
 ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->IASetInputLayout(il);C->RSSetScissorRects(1,&r);outline(vbS,x.start,x.count);
 C->PSSetShaderResources(0,1,&o.v);C->OMSetBlendState(bNone,0,~0u);C->OMSetDepthStencilState(dOut,0);C->PSSetShader(psld,0,0);boxed(r);C->PSSetShaderResources(0,1,nul);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&all);C->OMSetDepthStencilState(dOff,0);}
static size_t maskAt(const DsDraw*d,size_t q){while(q>0&&d[q].kind!=8)q--;return q;}
/// Lines next to each other are painted with four samples a dot and then count as one picture, before anything else goes over them: as on the iPad, where each such group
/// is laid down by itself. Left to where a frame or a layer ends, borders of what lies over them came out by how fast the machine is.
static void settle(){did.settled++;loose=false;{const Same&k=marks(msT).rough;const D3D11_RECT r={k.l,k.t,k.r,k.b};if(k.id&&!copyAll()?!under(&r,1):!under())return;}C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);ID3D11ShaderResourceView*no=0;C->OMSetRenderTargets(1,&msR,0);C->PSSetShaderResources(0,1,&udV);
 // Only where something was painted since the last time: everywhere else the samples of a dot are alike already.
 const D3D11_RECT was=C->sc;const Same&k=marks(msT).rough;if(k.id){D3D11_RECT r={std::max(k.l,(LONG)0),std::max(k.t,(LONG)0),std::min(k.r,(LONG)tw),std::min(k.b,(LONG)th)};if(r.right>r.left&&r.bottom>r.top){C->RSSetScissorRects(1,&r);quad(psld,msR,r);}}else{const D3D11_RECT r={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&r);quad(psld,msR);}marks(msT).settled();C->RSSetScissorRects(1,&was);
 C->PSSetShaderResources(0,1,&no);}
static void plain(const DsFrame*f,const DsDraw*d,size_t a,size_t b);
/// Of a stroke of dabs just what lies there, with a rim for its relief. One whose finish looks at its smaller copies is needed whole.
static void partOf(uint32_t row,const float*m,D3D11_RECT&r){if(!partly||row>>31)return;const LONG p=16+(LONG)ceilf(std::max(0.f,shp[(row&RM)+2].c1[3])*sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]))*.2f);r={std::max(r.left,part.left-p),std::max(r.top,part.top-p),std::min(r.right,part.right+p),std::min(r.bottom,part.bottom+p)};}
#include "win/within.h"
#include "win/ground.h"
#include "win/to_file.h"
#ifndef _WIN32
// Java packs and writes them, see android/app.h: these take the place of the two empty ones in to_file.h.
static int32_t fileOut(const std::string&path,ID3D11Texture2D*from,UINT w,UINT h,float dpi,float quality);static int32_t packOn();static void packStop();
#define fileOn packOn
#define fileStop packStop
#endif
#ifndef _WIN32
#include "android/bunch.h"
#else
struct BunchTo{BunchTo(const DsDraw*,size_t){}};static void underAhead(size_t){}
#endif
static void grow(D3D11_RECT&r,LONG p);
static int oldWay=0; // for measuring: the word "way N" in a test script goes back to how it was. 1: a tablet paints all of a line anew, 2: no dabs are kept
#include "win/kept.h"
/// While this is there only what lies in the outline of the strokes q to e, which take the box `r`, is painted, copied and cleared, see Fence in android/d3d.h. `none`: that is out of sight.
struct Fenced{bool none=false,mine=false;D3D11_RECT in={};Fenced(const float*m,const DsDraw*d,size_t q,size_t e,D3D11_RECT r){static const bool off=getenv("DS_PAINTALL");if(off)return;for(size_t i=q;i<e;i++)if(d[i].kind==7||d[i].kind==9)return; // these look around
  const DsDraw&k=d[maskAt(d,q)];D3D11_RECT v;const int is=ringBox(m,k,v);if(is){if(is<0){none=true;return;}r={std::max(r.left,v.left-3),std::max(r.top,v.top-3),std::min(r.right,v.right+3),std::min(r.bottom,v.bottom+3)};}
  none=r.right<=r.left||r.bottom<=r.top;if(!none){in=r;C->fence.on=msT;by(6);C->fence.from=C->fence.r;int dabs=0;for(size_t i=q;i<e;i++)dabs+=d[i].kind==4;if(!partly&&dabs==1&&old_>=0){partly=mine=true;part=in;}/* only the dabs that reach it; in a file a thin pencil has a wider rim, see screenBox() */}}
 /// How far around it. More is put back than was painted, and more is copied than either: at the edge of a box a chip may paint some samples of the next dot along, a faint line.
 void by(LONG p){C->fence.r=in;grow(C->fence.r,p);}
 ~Fenced(){C->fence.on=0;if(mine)partly=false;}Fenced(const Fenced&)=delete;};
static void run(const DsFrame*f,const DsDraw*d,size_t a,size_t b){if(!msR||!dsV)return;const BunchTo to_(d,b);size_t q=a;while(q<b){size_t e=q;if(d[q].kind==8){q++;continue;}if(d[q].kind==GROUND){if(inSheet){q++;continue;}size_t z=sheetRow(f->m,d,q,b);ground(f,d,q,z);q=z;continue;}bool in=d[q].more&2;while(e<b&&d[e].kind!=GROUND&&(in?d[e].kind!=8&&(d[e].more&2):!(d[e].more&2)))e++;if(!in){plain(f,d,q,e);q=e;continue;}
  D3D11_RECT r={(LONG)tw,(LONG)th,0,0},v;for(size_t i=q;i<e;i++)if(d[i].count&&screenBox(f->m,d[i].x0,d[i].y0,d[i].x1,d[i].y1,v)){r.left=std::min(r.left,v.left);r.top=std::min(r.top,v.top);r.right=std::max(r.right,v.right);r.bottom=std::max(r.bottom,v.bottom);}
  const int kept_=partly?within(f->m,d,q,e,r):0;if(kept_>0){if(loose)settle();if(kept_==1){plain(f,d,q,e);looseHow=-1;}q=e;continue;} // the outline does not go through what is painted here
  if(!inPart(r)){if(loose)settle();}else if(r.right>r.left&&r.bottom>r.top){if(loose)settle();Fenced only_(f->m,d,q,e,r);if(only_.none){q=e;continue;}Bef*o=before();Hold held(o);only_.by(0);plain(f,d,q,e);if(loose)settle();only_.by(3);if(o){grow(r,3);outside(*o,d[maskAt(d,q)],r);loose=true;looseHow=-1;/* the cut goes through dots: settled before whatever comes next */}}q=e;}}
static void plain(const DsFrame*f,const DsDraw*d,size_t a,size_t b){DotsFor dots_(DOT_LINE);D3D11_RECT all={0,0,(LONG)tw,(LONG)th};ID3D11ShaderResourceView*sv[2]={sbv,grainV};bool fresh=true,torn_=false;UINT ref=126/* not counted yet: the marks of what was painted here before, or of an outline that was cut to, are wiped first, or a line would leave out what they cover */,src=99,wrow=~0u,inl=0,zap=0;int pk=-1;
 for(size_t q=a;q<b;q++){const DsDraw&x=d[q];if(!x.count||x.kind==5||x.kind==8)continue;const uint32_t top=x.kind==6&&q+1<b&&d[q+1].kind==2?d[q+1].row:x.row;/* an outline does not say that it rubs out, what fills it does: they stay together */const int how=lines(x)?1+(x.more&3)+(int)(top>>30&1)*4:0;if(loose&&how!=looseHow){settle();fresh=true;pk=-1;src=99;}
  if(x.kind==9){Bef*o=psbn&&grV.size()>255&&grV[255]?before():0;if(!o)continue;const DsShape&s=shp[x.row&RM];float k[16]={s.c1[0],s.c1[1],s.scale,s.angle,s.c1[2],s.c1[3],s.amount,0,0,0,0,0,s.c0[0],s.c0[1],s.c0[2],s.c0[3]};comC(k,16);
   C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->OMSetDepthStencilState(dOff,0);C->PSSetShaderResources(0,1,&o->v);C->PSSetShaderResources(8,1,&grV[255]);quad(psbn,msR);ID3D11ShaderResourceView*no=0;C->PSSetShaderResources(0,1,&no);fresh=true;pk=-1;src=99;continue;} // all that is there so far turns into grain
  if((size_t)x.start+x.count>(x.src==1?nL:nS)){scant=true;continue;} // its points found no room
  D3D11_RECT r;if(!screenBox(f->m,x.x0,x.y0,x.x1,x.y1,r)||!inPart(r))continue;
  if(x.kind==4){partOf(x.row,f->m,r);const DsDraw*y=q+1<b&&d[q+1].kind==5?&d[q+1]:0;bool laid=false;Few few_(f->m,x,y,r);if(few_.none)continue;
#ifndef _WIN32
   if(const auto*w=partly?0:bunched(f,d,q,r)){laid=true;inkX=w->x-r.left;inkY=w->y-r.top;}
#endif
   if(!laid&&paintTex(0)&&(!y||paintTex(2))&&keptPaint(f->m,x,y,r))laid=true;
   Boxes in;reachOf(f->m,x,r,in);dabStroke(x.src?vbL:vbS,x.start,x.count,x.row,y&&y->src?vbL:vbS,y?y->start:0,y?y->count:0,r,all,msR,x.row>>30&1,laid,&in,q);inkX=inkY=0;fresh=true;pk=-1;src=99;continue;}
  if(x.kind==7){if(!x.src)mixStroke(f,d,q,r);fresh=true;pk=-1;src=99;continue;}
  if(fresh){C->OMSetRenderTargets(1,&msR,dsV);C->PSSetShaderResources(0,2,sv);C->IASetInputLayout(il);C->VSSetShader(vs,0,0);fresh=false;}
  if(x.src!=src){src=x.src;bindV(src==1?vbL:vbS);}
  if(x.kind==6){if(wrow!=x.row||(pk!=2&&pk!=6)){C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);ref=0;wrow=x.row;}outline(src==1?vbL:vbS,x.start,x.count,shp[x.row&RM].mat>15.5f);pk=6;continue;}
  bool ins=pk==6;if(x.kind==0?++ref>126:x.kind==1&&(ref==126||torn_)){torn_=false;C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);ref=x.kind==0;}
  // Paint that is a net of many triangles (a gradient that turns) leaves out a sample here and there where they meet, and its mark stays: wiped before the next fill counts, or that has holes there.
  torn_|=x.kind==2&&x.count>6;
  if((int)x.kind!=pk||x.kind==0)C->OMSetDepthStencilState(x.kind==0?dRib:x.kind==1?dFan:x.kind==2?(ins?dIns:dCov):dOff,x.kind==0?ref:0);
  if((int)x.kind!=pk||x.more!=inl||x.kind==2||(x.row>>30&1)!=zap){inl=x.more;zap=x.row>>30&1;C->OMSetBlendState(x.kind==1?bNoCol:zap?bZap:x.more&1?bAtop:bOver,0,~0u);C->PSSetShader(x.kind==1?psn:ps,0,0);pk=x.kind;}if(x.kind!=1)soak(x.row);
  // What they paint lies in their box. The whole window was settled after every line, and what comes next took a copy of all of it.
  const D3D11_RECT lie={r.left-4,r.top-4,r.right+4,r.bottom+4};if(x.kind<3&&!copyAll())C->told=&lie;C->Draw(x.count,x.start);C->told=0;
  // Print ink leaves out samples where paper shows, and with them their marks: they are wiped as well, or they would turn the next fill inside out.
  if(x.kind==2&&fabsf(shp[x.row&RM].mat-18)<.5f){C->OMSetDepthStencilState(ins?dIns:dCov,0);C->OMSetBlendState(bNoCol,0,~0u);C->PSSetShader(psn,0,0);C->Draw(x.count,x.start);pk=-1;}did.line++;did.wide+=(UINT)((r.right-r.left)*(r.bottom-r.top)/1000);loose=true;looseHow=how;}
 C->OMSetDepthStencilState(dOff,0);}
static void begin(ID3D11ShaderResourceView*from,const float*was,const float*now){if(!msR||!dsV)return;DotsFor dots_(DOT_UNDER);ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(1,&msR,dsV);C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);loose=false;float z[4]={handSheet,handSheet,handSheet,handSheet};if(!from){C->ClearRenderTargetView(msR,z);return;}
 bool same=!memcmp(was,now,24);if(!same){float k[12]={};void warp(const float*,const float*,float*);warp(was,now,k+4);comC(k,12);}C->PSSetShaderResources(0,1,&from);C->OMSetDepthStencilState(dOff,0);quad(same?psld:pswp,msR);C->PSSetShaderResources(0,1,nul);
 marks(msT).settled(); // laid from a finished picture: the samples of a dot are alike
}
static void finish(ID3D11Texture2D*t,bool more){C->OMSetRenderTargets(0,0,0);CALM if(!more){LAST}C->ResolveSubresource(t,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);if(!more){TOSS}}
// Rows that take a pixel of view `now` to the same spot in view `was`.
void warp(const float*was,const float*now,float*o){float det=now[0]*now[4]-now[1]*now[3],a=now[4]/det,b=-now[1]/det,c=-now[3]/det,d=now[0]/det;for(int i=0;i<2;i++){const float*w=was+i*3;float p=w[0]*a+w[1]*c,q=w[0]*b+w[1]*d;o[i*4]=p;o[i*4+1]=q;o[i*4+2]=w[2]-p*now[2]-q*now[5];o[i*4+3]=0;}}
/// A layer full of smudges takes seconds when a drawing is opened, and nothing of it was there until the last of them was. So all else that is on it is shown first. on: that was done, for view m.
/// lookUp: the last picture of the drawing lies over the page, and nobody would see it.
static struct{bool on=false;float m[6];}drafts[MAXL];static bool lookUp=false;
/// Lets go of the pictures of layers that are not in the drawing any more. When another one is opened there are none for a frame: a hidden layer of the new one showed
/// a layer of the last one as its thumbnail.
static void wideGone(int t);static void layersGone(const DsLayer*l,size_t nl){static bool was[MAXL];bool has[MAXL]={};for(size_t i=0;i<nl;i++)has[l[i].tex%MAXL]=true;for(int t=0;t<MAXL;t++)if(was[t]&&!has[t]){SAFE(lyV[t]);SAFE(lyT[t]);wideGone(t);ls[t]=LState{};drafts[t].on=false;dirt[t]=true;ex.stackK=0;}memcpy(was,has,sizeof was);}
/// How much of the picture is painted for this view, 0 to 1: for the bar while a drawing opens. As on the iPad.
static float partPainted=1;static void paintedOf(const DsFrame*f,const DsLayer*l,size_t nl){size_t all=0,got=0;for(size_t i=0;i<nl;i++){if(!l[i].visible||!l[i].count)continue;const int t=l[i].tex%MAXL;const LState&z=ls[t];const size_t n=l[i].count;all+=n;got+=z.ok&&!memcmp(z.m,f->m,24)?n:job.t==t?std::min<size_t>(n,job.at):0;}partPainted=all?(float)got/(float)all:nl?1.f:0.f;}
#ifndef TOSS
#define TOSS // Android tells its chip here what need not be kept
#endif
#ifndef CALM
#define CALM
#define LAST
#endif
/// The target of a layer that is painted over several frames. It keeps all four samples of every dot until the last stroke is there: laid down as one after each
/// portion, edges would come out otherwise, and by how fast the machine is. So the picture is the one that painting in one go gives.
struct Slow{ID3D11Texture2D*t=0;ID3D11RenderTargetView*r=0;UINT w=0,h=0,ms=0;int rest=0,how=0;bool loose=false;Bef was; /* what was there before strokes with one mask */
 /// For a layer that has paint in a part of the window only, a small picture that stands for that, see android/fit.h. on: this layer is painted in it.
 struct{ID3D11Texture2D*t=0,*z=0;ID3D11RenderTargetView*r=0;ID3D11DepthStencilView*v=0;UINT w=0,h=0,ms=0;D3D11_RECT box={};bool on=false,add=false;/* add: it is only that box of the layer, for what comes on top of it */void drop(){SAFE(r);SAFE(v);SAFE(t);SAFE(z);w=h=0;on=false;}}part;
 void drop(){SAFE(r);SAFE(t);SAFE(was.v);SAFE(was.t);w=h=0;part.drop();}void swap(){std::swap(::loose,loose);std::swap(looseHow,how);if(part.on){std::swap(msT,part.t);std::swap(msR,part.r);std::swap(dsT,part.z);std::swap(dsV,part.v);return;}std::swap(msT,t);std::swap(msR,r);}
 /// Before a layer is begun: draws [a,c) go in the small one where that saves something, else in the large one.
 void aim(bool may,const float*m,const DsDraw*d,size_t a,size_t c);void aimAt(D3D11_RECT q);bool done(ID3D11Texture2D*to);
 bool ready(){rest=0;if(r&&w==tw&&h==th&&ms==::ms)return true;drop();D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{::ms,0},D3D11_USAGE_DEFAULT,KEPT};if(FAILED(D->CreateTexture2D(&d,0,&t)))return false;D->CreateRenderTargetView(t,0,&r);w=tw;h=th;ms=::ms;return r!=0;}
 /// Keeps what is in msT until the last stroke with one mask is there.
 bool keep(){if(!was.t){D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,SEEN};if(FAILED(D->CreateTexture2D(&d,0,&was.t)))return false;D->CreateShaderResourceView(was.t,0,&was.v);was.w=tw;was.h=th;}if(!was.v)return false;ID3D11ShaderResourceView*nul[8]={};C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(0,0,0);C->ResolveSubresource(was.t,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);return true;}};static Slow slow;
/// What is new on the page in this frame: nothing, all of it, or only box `r` of layer `t`. Then the rest of the page is what it was, and only that box of it has to be laid again.
struct Changed{bool on=false,all=false;int t=-1;D3D11_RECT r={};Changed(bool b=false){*this=b;}Changed&operator=(bool b){on=all=b;return*this;}void operator|=(bool b){if(b)*this=true;}operator bool()const{return on;}
 void spot(int k,const D3D11_RECT&q){if(all)return;if(!on){on=true;t=k;r=q;}else if(t!=k)all=true;else if(!Since::size(r))r=q;else if(Since::size(q))r={std::min(r.left,q.left),std::min(r.top,q.top),std::max(r.right,q.right),std::max(r.bottom,q.bottom)};}};
#include "win/group_ahead.h"
#include "win/part.h"
#include "win/shift.h"
#ifndef _WIN32
static void glideGone();static bool glideLook();static ID3D11PixelShader*psst;static bool behind=false; // see android/glide.h; behind: the layers are painted out of sight, and laid over each other when all are there
#endif
#include "win/seen.h"
#include "win/hand.h"
/// The interface and an ordinary stroke under the pen are painted in a picture whose four samples a dot never leave the chip, see `soft` in android/d3d.h: on a tablet
/// going through memory with them took more time than all the rest of a frame. Everything else keeps its samples, or the rims of paint inside an outline would be harder.
#include "win/fit_box.h"
#ifndef _WIN32
static struct{ID3D11Texture2D*t=0,*z=0;ID3D11RenderTargetView*r=0;ID3D11DepthStencilView*v=0;UINT w=0,h=0;bool in=false;}quick;
static void quickGone(){SAFE(quick.r);SAFE(quick.v);SAFE(quick.t);SAFE(quick.z);quick.w=quick.h=0;}
struct Quick{bool on=false;static void turn(){std::swap(quick.t,msT);std::swap(quick.r,msR);std::swap(quick.z,dsT);std::swap(quick.v,dsV);}
 Quick(bool want){if(!want||quick.in||(msT&&msT->soft)||!tw||!th||!softly())return;if(quick.w!=tw||quick.h!=th){quickGone();const bool l=lacking;D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{ms,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};if(SUCCEEDED(D->CreateTexture2D(&d,0,&quick.t)))D->CreateRenderTargetView(quick.t,0,&quick.r);
   d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&d,0,&quick.z)))D->CreateDepthStencilView(quick.z,0,&quick.v);lacking=l;quick.w=tw;quick.h=th;}
  if(!quick.r||!quick.v)return;on=quick.in=true;turn();}
 ~Quick(){if(on){turn();quick.in=false;}}Quick(const Quick&)=delete;};
#include "android/fit.h"
#else
struct Quick{Quick(bool){}};
#include "win/fit.h"
#endif
#ifndef _WIN32
// Here a picture becomes whole by itself when somebody paints in it, see whole() in android/d3d.h.
static bool isPart(int){return false;}static void wholeLayer(int,bool=true){}static void allWhole(){}static void partGoes(int){}static bool fitLate(const DsFrame*,const DsDraw*,size_t,size_t,int){return false;}/* see Slow::aim() */
#endif
/// The last picture of a layer with the line under the pen on it: outside of `box` it is the layer as it is, so the next one only has to be made anew there and where the line is now.
static const bool paintAll=getenv("DS_PAINTALL"); // every frame paints all of the window, to compare with
static struct{int t=-1;float m[6];ID3D11Texture2D*at=0;uint64_t live=0,layer=0;D3D11_RECT box;double ranAt=0;/* running water was painted in part, last then: all of it follows once it is still, as in win/part.h */}liveLast;static struct{int n=0;D3D11_RECT r;}liveNew;/* how many lines under the pen were only painted where they changed in this picture, and where that was */
#ifndef _WIN32
void Slow::aim(bool may,const float*m,const DsDraw*d,size_t a,size_t c){part.on=part.add=false;D3D11_RECT q;if(!may||Fit::off()||inNav||toFile||!msT||!Fit::box(m,d,a,c,q))return;aimAt(q);}
void Slow::aimAt(D3D11_RECT q){part.on=part.add=false;const int k=Fit::which(q);if(k<0)return;const Fit::Size z=Fit::size(k);const UINT four=msT->d.SampleDesc.Count;
 if(!part.t||part.w!=z.w||part.h!=z.h||part.ms!=four){part.drop();const bool l=lacking;D3D11_TEXTURE2D_DESC e={z.w,z.h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{four,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};if(SUCCEEDED(D->CreateTexture2D(&e,0,&part.t)))D->CreateRenderTargetView(part.t,0,&part.r);
  e.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;e.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&e,0,&part.z)))D->CreateDepthStencilView(part.z,0,&part.v);lacking=l;part.w=z.w;part.h=z.h;part.ms=four;if(!part.r||!part.v){part.drop();return;}}
 part.t->X=part.z->X=q.left;part.t->Y=part.z->Y=q.top;part.t->changed();part.box=q;part.on=true;}
/// What was painted in the small one, which is msT now, becomes picture `to`. False: it was the large one.
bool Slow::done(ID3D11Texture2D*to){if(!part.on)return false;const D3D11_RECT&q=part.box;C->OMSetRenderTargets(0,0,0);C->calm(msT,dsT);if(part.add){const D3D11_BOX x={(UINT)q.left,(UINT)q.top,0,(UINT)q.right,(UINT)q.bottom,1};C->CopySubresourceRegion(to,0,x.left,x.top,0,msT,0,&x);C->toss(msT,dsT);return true;}if(to&&to->part(q.left,q.top,(UINT)(q.right-q.left),(UINT)(q.bottom-q.top),tw,th))C->CopySubresourceRegion(to,0,0,0,0,msT,0,0);else finish(to);C->toss(msT,dsT);return true;}
#else
void Slow::aim(bool,const float*,const DsDraw*,size_t,size_t){}void Slow::aimAt(D3D11_RECT){}bool Slow::done(ID3D11Texture2D*){return false;}
#endif
#include "win/tip.h"
#ifdef _WIN32
#define SOFT false
#else
#define SOFT msT->soft
#endif
#include "win/beside.h"
/// Which picture `t` is, and which contents: another number when something was painted in it.
static uint64_t liveNo(){return marks(ex.liveT).no;}static uint64_t layerNo(int t){return marks(lyT[t]).no;}
static bool liveBox(const DsFrame*f,const DsDraw*d,size_t a,size_t b,D3D11_RECT&o){o={(LONG)tw,(LONG)th,0,0};for(size_t q=a;q<b;q++){const DsDraw&x=d[q];if(!x.count)continue;D3D11_RECT v;if(x.kind==GROUND)continue;/* what is in it has boxes */if(x.kind>6)return false;if(screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v))o={std::min(o.left,v.left-3),std::min(o.top,v.top-3),std::max(o.right,v.right+3),std::max(o.bottom,v.bottom+3)};}
 o={std::max(o.left,(LONG)0),std::max(o.top,(LONG)0),std::min(o.right,(LONG)tw),std::min(o.bottom,(LONG)th)};return o.right>o.left&&o.bottom>o.top;}
static void liveWas(const DsFrame*f,const DsDraw*d,size_t a,size_t b,int t){liveLast.t=-1;liveLast.ranAt=0;if(!ex.liveT||!ex.liveV||!lyT[t]||memcmp(ls[t].m,f->m,24)||!liveBox(f,d,a,b,liveLast.box))return;liveLast.t=t;tip.keep(d,a,b);memcpy(liveLast.m,f->m,24);liveLast.at=ex.liveT;liveLast.live=liveNo();liveLast.layer=layerNo(t);}
static bool liveSpot(const DsFrame*f,const DsDraw*d,size_t a,size_t b,int t){auto&w=liveLast;D3D11_RECT now;if(paintAll||(oldWay&1&&SOFT)||w.t!=t||!msT||!msR||!dsV||!ex.liveV||w.at!=ex.liveT||w.live!=liveNo()||!lyT[t]||w.layer!=layerNo(t)||memcmp(w.m,f->m,24)||memcmp(ls[t].m,f->m,24)||!liveBox(f,d,a,b,now))return false;
 D3D11_RECT r={std::min(now.left,w.box.left),std::min(now.top,w.box.top),std::max(now.right,w.box.right),std::max(now.bottom,w.box.bottom)},end;bool ran=false,few=!(a<b&&d[a].kind==GROUND)/* its sheet is laid down as a whole */&&tip.differs(f->m,d,a,b,end,ran);if(!few)w.ranAt=0;else if(ran)w.ranAt=nowms();else if(w.ranAt&&nowms()-w.ranAt>250){w.ranAt=0;few=false;}if(w.ranAt)pending=true;if(!few&&SOFT&&Since::size(r)*10>(int64_t)tw*th*7)return false;/* all of it: then the picture as a whole changes places with the one that was painted */if(few){r={std::max(r.left,end.left),std::max(r.top,end.top),std::min(r.right,end.right),std::min(r.bottom,end.bottom)};if(r.right<=r.left||r.bottom<=r.top)r={0,0,0,0};liveNew.n++;liveNew.r=r;if(!r.right){w.box=now;tip.keep(d,a,b);return true;}}else liveNew.n=2;
#ifndef _WIN32
 Close close_(r);if(SOFT&&!close_.p)C->toss(msT,dsT);
#endif
 const D3D11_RECT was=C->sc;C->RSSetScissorRects(1,&r);begin(lyV[t],f->m,f->m);C->RSSetScissorRects(1,&was);
 if(few){C->fence.on=msT;C->fence.r=C->fence.from=r;grow(C->fence.from,4);partly=true;part=r;}drawRun(f,d,a,b);if(few){C->fence.on=0;partly=false;}tip.keep(d,a,b);DotsFor dots_(DOT_COPY);
 C->OMSetRenderTargets(0,0,0);CALM const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(ex.liveT,0,x.left,x.top,0,msT,0,&x);w.box=now;w.live=marks(ex.liveT).no;return true;}
static bool mixCan(){return!(paintAll||(oldWay&1&&SOFT)||!msT||!msR||!dsV||!ex.liveV);}
static void mixFirst(){liveNew.n=2;/* not only there is the page another one */}
static bool mixSpot(const D3D11_RECT&r){if(!mixCan())return false;liveNew.n++;liveNew.r=r.right>r.left&&r.bottom>r.top?r:D3D11_RECT{};return true;}
#include "win/printed_live.h"
/// The box of the window that draws [a,c) can have painted in. False: that is not known.
static bool newBox(const DsFrame*f,const DsDraw*d,size_t a,size_t c,D3D11_RECT&o){o={(LONG)tw,(LONG)th,0,0};for(size_t q=a;q<c;q++){const DsDraw&x=d[q];if(!x.count||x.kind==8||x.kind==GROUND)continue;if(x.kind>7)return false;D3D11_RECT v;if(screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v))o={std::min(o.left,v.left-6),std::min(o.top,v.top-6),std::max(o.right,v.right+6),std::max(o.bottom,v.bottom+6)};}
 o={std::max(o.left,(LONG)0),std::max(o.top,(LONG)0),std::min(o.right,(LONG)tw),std::min(o.bottom,(LONG)th)};if(o.right<=o.left||o.bottom<=o.top)o={};return true;}
/// Strokes that come on top of a layer are only painted in the box `r` where they lie: to paint the layer itself once more and bring all of it back was a trip over the whole window after every stroke.
static bool addSpot(const DsFrame*f,const DsDraw*d,size_t a,size_t c,int t,const D3D11_RECT&r){if(paintAll||oldWay&1||!msT||!msR||!dsV||!lyT[t]||!lyV[t]||!Since::size(r)||Since::size(r)*10>(int64_t)tw*th*7)return false;for(size_t q=a;q<c;q++)if(d[q].count&&(d[q].kind>7||d[q].more&2))return false;
#ifndef _WIN32
 Close close_(r);if(SOFT&&!close_.p)return false;
#endif
 const D3D11_RECT was=C->sc;C->RSSetScissorRects(1,&r);begin(lyV[t],f->m,f->m);C->RSSetScissorRects(1,&was);C->fence.on=msT;C->fence.r=C->fence.from=r;grow(C->fence.from,4);partly=true;part=r;drawRun(f,d,a,c);C->fence.on=0;partly=false;
 C->OMSetRenderTargets(0,0,0);CALM const D3D11_BOX x={(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};C->CopySubresourceRegion(lyT[t],0,x.left,x.top,0,msT,0,&x);return true;}
/// What kept it busy, for the log: how often a layer had to be painted anew, was begun, and was done; and what the last one that was not done waits for.
static struct Busy{int n=0,anew=0,begun=0,done=0,owe=0;UINT at=0,of=0,kind=0;char why=' ';}busy;
/// Water on top of a layer is painted apart from it. A smudge under the pen takes up what the layer shows, and only that lies under it: as long as there is one the water belongs to the layer,
/// or all of it was gone from the page until the pen was lifted. [c,b): what is painted apart. Returns where that begins then.
static UINT underSmudge(const DsDraw*d,UINT c,UINT b){bool rubs=false;for(UINT q=c;q<b&&!rubs;q++)rubs=d[q].kind==7&&d[q].src==1;if(rubs)while(c<b&&d[c].src==2)c++;return c;}
static int scene(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,bool force){const float BUDGET=opening&&!inNav&&liveV.empty()?share*4:inNav&&easily?share*.6f:mayDo(d,nd);/* a drawing that is being opened may take more of each frame, as on the iPad */if(!canPaint())return 0;auto finish=[](ID3D11Texture2D*t,auto...more){if(t&&msT)::finish(t,more...);}; // for one of them there may have been no memory
 if(FAILED(D->GetDeviceRemovedReason()))return 0; // the card is gone: no texture can be made, and what is asked of one that is not there ends the app
 ID3D11ShaderResourceView*nul[8]={};C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);C->RSSetState(rs);ID3D11SamplerState*ss[2]={sW,sC};C->PSSetSamplers(0,2,ss);viewport(tw,th);cbuf(cbF,f,false);ID3D11Buffer*cb[2]={cbF,cbC};C->VSSetConstantBuffers(0,2,cb);C->PSSetConstantBuffers(0,2,cb);C->OMSetDepthStencilState(dOff,0);C->PSSetShaderResources(0,8,nul);
 if(toFile||(force&&!inNav))widesGone(); // a file needs the room; and what changed is not looked at below when all is painted anew
 if(!inNav&&!toFile){mixL=l;mixLn=nl;mixNd=nd;}else if(toFile)mixL=0;struct NoMix{bool on;~NoMix(){if(on)mixL=0;}}noMix_{!inNav};
 bool moving=!inNav&&!force&&movingOn(f->m);
 if(!inNav)liveNew.n=0;
#ifndef _WIN32
 if(behind)moving=false;
#endif
 {bool held=!heldV.empty();for(size_t i=0;i<nl;i++)held|=l[i].part!=0;if(held&&!inNav)allWhole();}
 HandIn hand(f,l,nl,d,nd,inNav||force||toFile);const float FIRST=hand.most(moving?BUDGET*.5f:BUDGET)/* every picture of a page that moves is another one: smooth goes before sharp */;float left=FIRST;int liveAt=-1;bool liveMixing=false;Changed changed=force;static int livedAt=-1;static float livedM[6];static UINT had[MAXL];int lifted=inNav?-1:livedAt;if(!inNav)livedAt=-1;if(!force)pending=false;
 if(toFile){for(size_t i=0;i<nl;i++)if(l[i].visible)layerTex(l[i].tex%MAXL);if(scant)return 0;} // not all of it can be there: see ds_export
 // A layer that was half painted and is gone now, with another drawing for one, must not keep the others waiting.
 if(job.t>=0){bool there=false;for(size_t i=0;i<nl;i++)there|=l[i].visible&&(int)(l[i].tex%MAXL)==job.t;if(!there)job.t=-1;}
 for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;if(!l[i].visible){/* hidden: its picture is as good when it is shown again, as on the iPad */if(inNav||force||l[i].dirty)ls[t].ok=false;if(l[i].dirty&&!inNav)items[t].clear();if(!inNav)miniGoes(f,d,0,0,t,false,true,left,changed);continue;}if(layerTex(t))ls[t].ok=false;UINT a=l[i].first,b=(UINT)std::min<size_t>(a+l[i].count,nd),c=b;while(c>a&&(inNav?d[c-1].src==1:d[c-1].src!=0))c--;if(!inNav&&!toCome)c=underSmudge(d,c,b);if(toCome)b=c=(UINT)beforeGround(d,a,c,nd);UINT n=c-a;LState&z=ls[t];const bool put_=t==lifted&&n>had[t];if(!inNav)had[t]=n;layerAt=a;layerEnd=toCome?(UINT)nd:c;
  if(hand.on)HandIn::at(t);
  // Painted in, looked into or moved along: then all of it has to be there.
  if(!inNav&&isPart(t)&&wide_[t].t&&!wide_[t].ok)wide_[t].drop();
  if(!inNav&&isPart(t)&&(c<b||n!=z.n||t==lifted||hand.on||mini.t==t||owing(t)||roughAt(t)||(job.t==t&&job.from)||wide_[t].ok||(memcmp(z.m,f->m,24)&&!memcmp(z.m,f->m,8)&&!memcmp(z.m+3,f->m+3,8))))wholeLayer(t);
  newIn.t=-1;const bool stays_=z.ok&&!inNav&&!force&&!memcmp(z.m,f->m,24);
  if(!lyV[t]&&!inNav){widesGone();SAFE(lyT[t]);layerTex(t);} // what is shown now goes before what was put aside
  if(l[i].dirty&&!inNav)lendBack();
  if(!inNav&&!force)tailIn(f,d,a,c,b,t);
  const bool late_=!inNav&&late[t]&&job.t!=t;if(late_)late[t]=false;const bool dirty_=(!inNav&&miniGoes(f,d,a,c,t,l[i].dirty,force||toFile,left,changed))||l[i].dirty||(!inNav&&stillNow(t))||(late_&&z.ok&&!memcmp(z.m,f->m,24))||(!force&&!toFile&&!toCome&&z.ok&&n>z.n&&!memcmp(z.m,f->m,24)&&crossed(d,a,a+z.n,c)); // the last: see win/printed.h
  const bool back=!force&&!inNav&&seenBefore(f,d,a,c,t,dirty_,left,changed);
  bool same=z.ok&&!memcmp(z.m,f->m,24);if(dirty_&&!back&&!inNav&&!force&&!toFile&&jobGoes(f,d,a,c,t))late[t]=true;/* looked at again when it is done */else if(dirty_&&!back&&(inNav||force||!mendPart(f,d,a,c,t,left,changed))){if(!inNav){items[t].clear();spotGone(t);busy.anew++;}z.ok=false;same=false;if(job.t==t)job.t=-1;}
  if(!same&&!inNav&&spots[t].waits){spots[t].waits=false;z.ok=false;} // the view moved on meanwhile: what it shows is not what its draws are
  if(!same&&!force&&!inNav&&!toFile&&!toCome&&!moving&&shifted(f,d,a,c,t))same=changed=true;
  const bool unknown=!force&&(!same||n>z.n)&&unknownMix(d,same?a+z.n:a,c);
  // Only a box of it is painted, for a smudge that was just finished, and by now another one has come that reaches out of that: it was cut off at the edge of the box. So all of it is painted, once; its last live picture stays until then.
  if(!inNav&&!force&&job.t==t&&job.from&&slow.part.add&&n>job.to){D3D11_RECT r;const D3D11_RECT&o=slow.part.box;if(newBox(f,d,a+job.to,c,r)&&(!Since::size(r)||(r.left>=o.left&&r.top>=o.top&&r.right<=o.right&&r.bottom<=o.bottom)))job.to=n;else{job.t=-1;z.n=0;z.ok=false;}}
  // A piece that goes on where the last one ended.
  if(force&&goOn&&same&&n>=z.n){if(n>z.n){begin(lyV[t],z.m,f->m);drawRun(f,d,a+z.n,c);finish(lyT[t]);z.due=true;z.n=n;}changed=true;}
  else if(!same||n<z.n||force){float est=0;if(!force){for(UINT q=a;q<c;q++)est+=drawCost(d[q],f->m);est+=settleAll(d,a,c)*Fit::share_(f->m,d,a,c);}
#ifndef _WIN32
   if(moving){static uint32_t last;est+=(float)tw*th*.7f*Fit::share_(f->m,d,a,c);if(z.ok&&nowms()-last<150)est=1e12f;else if(est<=left)last=nowms();} // while fingers move the page: the picture of a layer costs a tablet something by itself, however little lies on it: measured on a Tab S9 FE
   if(behind&&!inNav)est+=(float)tw*th*(n?.7f:.15f)*Fit::share_(f->m,d,a,c);const bool light=!behind||inNav; // one after the other: the app stays awake for the fingers
#else
   const bool light=true;
#endif
  
   // Light layers do not queue behind a heavy one: once the page rests they are sharp with the next picture.
   if(force||((est<=left||(!moving&&light&&est<BUDGET*.3f))&&!unknown)||!slow.ready()){left-=est;did.layer++;if(!force)putAside(d,a,c,t,f->m);{Fit fit_(!force&&c==b&&!hand.on,f->m,d,a,c);begin(0,0,0);drawRun(f,d,a,c);if(!fit_.done(lyT[t])){if(isPart(t)){partGoes(t);layerTex(t);}finish(lyT[t]);}}if(stays_&&newIn.t==t)changed.spot(t,newIn.r);else changed=true;z.due=true;z.n=n;memcpy(z.m,f->m,24);z.ok=true;if(!force&&job.t==t)job.t=-1;}
   else{pending=true;
    // The stroke that was just finished takes a while to be painted for good: until then its last live picture stays, or it would blink.
    // Once, when the stroke has become part of the layer: while the pen still draws it would go on the layer again every frame. And the layer is not done with that.
    if(put_&&ex.liveT&&ex.liveV&&!memcmp(livedM,f->m,24)){std::swap(ex.liveT,lyT[t]);std::swap(ex.liveV,lyV[t]);memcpy(z.m,f->m,24);z.ok=false;z.due=true;changed=true;}
    if(job.t>=0&&memcmp(job.m,f->m,24))job.t=-1; // the view moved on: start over, the old picture keeps showing
    if(job.t<0&&left>FIRST*(Fit::share_(f->m,d,a,c)<.6f&&c==b&&!hand.on?.2f:.5f)/* a small one costs little to begin */&&!hand.goes&&!(moving&&z.ok)){slow.aim(c==b&&!hand.on,f->m,d,a,c);busy.begun+=!inNav;job.t=t;job.at=job.inTo=job.from=0;job.draft=opening&&!inNav&&!toFile&&unknown&&!lookUp&&!z.ok&&!z.n&&!(drafts[t].on&&!memcmp(drafts[t].m,f->m,24))&&longMixes(d,a,c);laying.key=0;memcpy(job.m,f->m,24);if(inNav)jobWas.clear();else{jobNotes(d,a,c);late[t]=false;}resolved(ex.backT,ex.backV);slow.swap();begin(0,0,0);slow.swap();}
    if(job.t==t&&left>0){bool on=false;auto up=[&]{if(!on)slow.swap();on=true;again(f);onward();};
     while(a+job.at<c&&(left>0||(on&&holdOn(d,a+job.at,c)))){UINT q=a+job.at,e=q;
      if(job.inTo){const UINT end=a+job.inTo;bool on_=true;
       while(q<end&&(left>0||(on&&holdOn(d,q,end)))&&on_){const DsDraw&x=d[q];const bool two=q+1<end&&d[q+1].kind==5;const DsDraw*y=two&&d[q+1].count?&d[q+1]:0;
        if(x.kind==4&&x.count&&!x.src&&drawCost(x,f->m)>left*.4f){on_=fillAhead(f,x,y,left);if(!on_)break;up();if(loose)settle();fillDone(f,x,y);}
        else if(lines(x)){const UINT z=(UINT)shapeEnd(d,q,end);up();for(UINT i=q;i<z;i++)left-=drawCost(d[i],f->m);plain(f,d,q,z);job.at=(q=z)-a;continue;}
        else{up();left-=drawCost(x,f->m)+(y?drawCost(*y,f->m):0);plain(f,d,q,q+1+two);}
        q+=1+two;job.at=q-a;}
       if(q<end)break;up();if(loose)settle();D3D11_RECT w={0,0,(LONG)tw,(LONG)th};outside(slow.was,d[maskAt(d,a+job.inAt)],w);loose=true;looseHow=-1;job.inTo=0;continue;}
      while(e<c&&d[e].kind==8)e++;
      if(d[q].kind==GROUND){if(on){slow.swap();on=false;}size_t z=sheetRow(f->m,d,q,c);float in_=0;for(size_t i=q+1;i<z&&d[q].ver;i++)in_+=drawCost(d[i],f->m);Growing*g=0;if(d[q].ver&&in_<=std::max(left,BUDGET*.3f)){/* light ones together, in one go */}else{z=pastGround(d,q,c);if(!groupAhead(f,d,q,z,left,g))break;in_=0;}left-=in_;up();if(g){if(loose)settle();if(d[q].ver&&pslm){if(under()){ID3D11ShaderResourceView*no[8]={};C->PSSetShaderResources(0,8,no);again(f);C->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);D3D11_RECT v,all={0,0,(LONG)tw,(LONG)th};if(screenBox(f->m,d[q].x0,d[q].y0,d[q].x1,d[q].y1,v)){C->RSSetScissorRects(1,&v);layMixed(g->v,udV,d[q].ver);C->RSSetScissorRects(1,&all);}}}else lay(g->v);g->key=0;}else ground(f,d,q,z);left-=drawCost(d[q],f->m);/* its sheets, as counted in est: many small groups were all done in one frame */job.at=(UINT)z-a;continue;}
      // Several with one mask, and too much for now: what is there is kept, they come one by one, and are cut once, when the last is there. As on the iPad.
      if(e<c&&e>q&&(d[e].more&2)){UINT to=e;int many=0;bool mix=false;float cost=0;while(to<c&&d[to].kind!=8&&d[to].kind!=GROUND&&(d[to].more&2)){many+=d[to].kind!=5;mix|=d[to].kind==7;cost+=drawCost(d[to],f->m);to++;}
       if(!mix&&many>1&&cost>left){up();if(loose)settle();if(slow.keep()){job.inAt=job.at=e-a;job.inTo=to-a;continue;}up();}}
      if(e<c&&d[e].kind==7&&d[e].count&&job.draft&&!carries.count(keyOf(d,e))){job.at=e+1-a;continue;}
      if(e<c&&d[e].kind==7&&d[e].count){bool known=carryAhead(d,e,left);again(f);if(!known||left<=0){busy.why=known?'l':'c';break;}if(!(d[e].more&2)){up();if(loose)settle();/* lines before it and after it are not one picture, as in plain() */if(!mixAhead(f,d,e,left)){busy.why='m';break;}job.at=e+1-a;continue;}}
      // A heavy stroke of dabs, also one that is alone within an outline: its dabs a few a frame, then it is laid down as run() would.
      if(e<c&&d[e].kind==4&&d[e].count&&!d[e].src&&drawCost(d[e],f->m)>left*.4f){const DsDraw*y=e+1<c&&d[e+1].kind==5&&d[e+1].count?&d[e+1]:0;UINT to=e+(e+1<c&&d[e+1].kind==5?2:1);const bool in=d[e].more&2;if(in?e>q&&(to>=c||d[to].kind==8||d[to].kind==GROUND||!(d[to].more&2)):e==q){
       if(!fillAhead(f,d[e],y,left))break;up();if(loose)settle();Bef*o=in?before():0;fillDone(f,d[e],y);D3D11_RECT r;if(o&&screenBox(f->m,d[e].x0,d[e].y0,d[e].x1,d[e].y1,r)){outside(*o,d[maskAt(d,e)],r);loose=true;looseHow=-1;}job.at=to-a;continue;}}
      up();e=(UINT)portion(d,q,c,f->m,left);drawRun(f,d,q,e);job.at=e-a;}
     if(!inNav){busy.at=job.at;busy.of=n;busy.kind=a+job.at<c?d[a+job.at].kind:0;}
     if(a+job.at>=c){busy.done+=!inNav;did.layer++;up();/* no memory for a spare one: straight into its own, and not away with that */const bool small_=!job.from&&c==b&&!hand.on&&fitLate(f,d,a,c,t),two=!small_&&ex.backT&&ex.backV&&!slow.part.add;if(!small_){if(isPart(t)){if(two)partGoes(t);else wholeLayer(t,false);}if(!slow.done(two?ex.backT:lyT[t]))finish(two?ex.backT:lyT[t]);if(two)putAside(d,a,c,t,f->m);}{D3D11_RECT r;if(job.from&&!inNav&&newBox(f,d,a+job.from,c,r))changed.spot(t,r);else changed=true;}z.due=true;if(two){std::swap(ex.backT,lyT[t]);std::swap(ex.backV,lyV[t]);}z.n=n;memcpy(z.m,f->m,24);z.ok=true;job.t=-1;if(job.draft){/* something to look at; now with the smudges */job.draft=false;drafts[t].on=true;memcpy(drafts[t].m,f->m,24);z.ok=false;z.n=0;pending=true;}if(!inNav&&late[t]&&jobWas.size()==n){items[t]=std::move(jobWas);jobWas.clear();pending=true;}}
     if(on)slow.swap();}}}
  // A smudge that was just finished, or came back: it goes on what is there, a bit every frame, and until then its live picture stays.
  else if(n>z.n&&unknown&&slow.ready()){pending=true;resolved(ex.backT,ex.backV);slow.aim(false,f->m,d,a,c);{D3D11_RECT r;if(!inNav&&!toFile&&!paintAll&&msT&&newBox(f,d,a+z.n,c,r)&&Since::size(r)&&lastLive.k&&(lastLive.t==t||lastLive.r.right<=lastLive.r.left)){const D3D11_RECT&o=lastLive.r;if(o.right>o.left)r={std::min(r.left,o.left-6),std::min(r.top,o.top-6),std::max(r.right,o.right+6),std::max(r.bottom,o.bottom+6)};r={std::max<LONG>(0,r.left)&~15,std::max<LONG>(0,r.top)&~15,std::min((LONG)tw,r.right),std::min((LONG)th,r.bottom)};slow.aimAt(r);slow.part.add=slow.part.on;}}slow.swap();begin(lyV[t],f->m,f->m);slow.swap();job.t=t;job.at=job.from=z.n;job.to=n;job.inTo=0;job.draft=false;jobWas.clear();laying.key=0;memcpy(job.m,f->m,24);z.ok=false;if(t==lifted&&ex.liveT&&ex.liveV&&!memcmp(livedM,f->m,24)){std::swap(ex.liveT,lyT[t]);std::swap(ex.liveV,lyV[t]);z.due=true;changed.spot(t,{});/* the page shows just that already */}}
  else if(n>z.n){if(memcmp(z.m,f->m,24))sharp(t,f->m);D3D11_RECT r;const bool here=!inNav&&!memcmp(z.m,f->m,24)&&newBox(f,d,a+z.n,c,r);if(!here||!addSpot(f,d,a+z.n,c,t,r)){begin(lyV[t],z.m,f->m);drawRun(f,d,a+z.n,c);finish(lyT[t]);}if(here)changed.spot(t,r);else changed=true;z.due=true;z.n=n;}
  if(!inNav&&!force)oweStep(f,d,a,c,t,left,changed);
  if(!inNav&&!force&&z.ok&&z.n==n&&items[t].size()!=n)noteItems(d,a,c,t);
  if(c<b&&memcmp(z.m,f->m,24))sharp(t,f->m);
  bool mixing=false;for(UINT q=c;q<b;q++)mixing|=d[q].kind==7;bool cut=false;for(UINT q=c;q<b;q++)cut|=(d[q].more&2)!=0;bool sheet=false;for(UINT q=c;q<b;q++)sheet|=d[q].kind==GROUND;if(c<b&&!(mixing&&inNav)&&(inNav||force||!tailIn(f,d,a,c,b,t))){Quick quick_(!mixing&&!cut&&!sheet&&!inNav);resolved(ex.liveT,ex.liveV);if(mixing){liveMixing=true;Bef*o=0;if(d[b-1].more&2){begin(lyV[t],z.m,f->m);o=before();}Hold held(o);
   const bool spot=!cut&&!inNav;
   if(!spot)begin(0,0,0);if(liveMixes(f,d,c,b,z.m,lyV[t],z.n,spot,lyT[t])){liveAt=livedAt=t;memcpy(livedM,f->m,24);continue;}if(o){D3D11_RECT w={0,0,(LONG)tw,(LONG)th};outside(*o,d[maskAt(d,b-1)],w);}}else{
   D3D11_RECT fit_;const bool fit=!inNav&&!force&&!cut&&!sheet&&fitsIn(f,d,a,c,b,t,fit_);if(!fit)fitWas.was=false;
   if(!inNav&&!cut&&liveSpot(f,d,c,b,t)){if(fit)fitLive(f,d,a,b,fit_,liveNew.n==1);liveAt=livedAt=t;memcpy(livedM,f->m,24);continue;}
   begin(lyV[t],z.m,f->m);drawRun(f,d,c,b);}finish(ex.liveT);
   if(!inNav){if(!mixing&&!cut)liveWas(f,d,c,b,t);else liveLast.t=-1;if(!mixing&&!cut&&!sheet&&ex.liveT&&ex.liveV){D3D11_RECT q;if(!force&&fitsIn(f,d,a,c,b,t,q))fitLive(f,d,a,b,q,false);}}
   lmWas.at=0;if(mixing&&!cut&&!inNav&&ex.liveT){lmWas.at=ex.liveT;lmWas.live=marks(ex.liveT).no;}
   if(ex.liveV){liveAt=t;if(!inNav){livedAt=t;memcpy(livedM,f->m,24);}}}}
 if(!force&&!pending)job.t=-1; // begun for a view that was left again, and nothing waits for it: later it would go on in a target that is new and empty by then
 busy.n+=!inNav&&left<FIRST;(inNav?navSpent:spent)=FIRST-left;if(job.t<0&&growing[inNav].t)growing[inNav].drop();
 if(!inNav&&job.t<0&&slow.t&&++slow.rest>120){slow.drop();filling.drop();}
 if(!inNav&&job.t<0)basesRest();
 if(!inNav){static int quiet;quiet=job.t<0&&liveAt<0?quiet+1:0;if(quiet==600)basesGone(1);} // nothing to do for a while: only the last of what lies under smudges is kept
 if(!inNav&&!liveMixing&&!lm.empty()){lm.clear();lmA.drop();}
 C->PSSetShaderResources(0,8,nul);
 hand.lay(f,d,nd,changed);
#ifndef _WIN32
 if(behind&&!inNav&&pending){ex.stackK=0;return accI;}
#endif
 DotsFor dots_(DOT_STACK);
 // The paper changes with the view only, and the stack of layers only when something was drawn: a frame that just moves the pointer costs next to nothing.
 float ak[28]={};memcpy(ak,f->m,24);ak[6]=f->paper;ak[7]=f->grid;memcpy(ak+8,f->art,16);memcpy(ak+12,f->bg,16);memcpy(ak+16,f->desk,16);if(phV&&psph&&f->photo_a>0){memcpy(ak+20,f->photo,16);ak[24]=f->photo_a;ak[25]=(float)photoG;}uint64_t artK=hash(ak,sizeof ak)|1,stackK=artK;
 for(size_t i=0;i<nl;i++){DsLayer q=l[i];q.first=q.count=q.dirty=0;stackK=hash(&q,sizeof q,stackK);}float sk[4]={f->sheet[0],sheetV&&pssh&&f->sheet[0]>0?f->sheet[1]:0,f->sheet[2],(float)sheetG};bool paper=sk[1]>0;if(paper)stackK=hash(sk,16,stackK);stackK|=1;
 // While a full drawing gets sharp layer by layer, all layers are laid over each other again some ten times a second and not in every picture: that took as long as the painting. owes: something of it is still to be seen.
 if(!inNav&&!force){if(changed.all&&pending&&liveAt<0&&!handShown&&slowly.k==stackK&&slowly.in==acT[slowly.a]&&(nowms()-slowly.at<(opening?300u:90u)||(opening&&slowly.left<4))/* its last picture lies over it then, or a bar tells how far it is */){slowly.owes=true;slowly.left++;ex.stackK=0;return slowly.a;}if(slowly.owes){slowly.owes=false;changed=true;}}
 if(!changed&&liveAt<0&&ex.stackK==stackK)return ex.stackA;ex.stackK=0;
 // While the pen draws, all that lies under its layer stays as it is: laid once, it is kept in the place of the paper until something changes. Laying every layer again for each
 // picture made a line the slower the more layers there were; the iPad lays only the spot that changed (stack.h). Not with a layer that still shows another view.
 const int act=inNav||force?-1:liveAt>=0?liveAt:changed&&!changed.all?changed.t:-1;const bool only=act>=0&&(!changed||(!changed.all&&changed.t==act)); // all that is new on the page is in layer `act`
 size_t keep=0,from=0;uint64_t underK=artK;if(only){while(keep<nl&&(int)(l[keep].tex%MAXL)!=act&&!(l[keep].visible&&memcmp(ls[l[keep].tex%MAXL].m,f->m,24)))keep++;if(keep>=nl||(int)(l[keep].tex%MAXL)!=act)keep=0;
  if(keep){for(size_t i=0;i<keep;i++){DsLayer q=l[i];q.first=q.count=q.dirty=0;underK=hash(&q,sizeof q,underK);}underK=(underK^(keep*2+(grG.size()>255?grG[255]*256ull:0)))*1099511628211ull|1;}}
 const bool under_=keep&&ex.artT&&ex.artK==underK;if(under_&&underAt.all)from=keep;else if(changed&&ex.artK!=artK&&!under_)ex.artK=0;
 // While an ordinary stroke is drawn, all that is new on the page lies in the box around it, now and one picture ago: the rest is still there from last time. As stack.h of the iPad.
 const D3D11_RECT whole_={0,0,(LONG)tw,(LONG)th};D3D11_RECT dmg=whole_;
 if(force&&!inNav)lastLive.k=0;bool held_=false,plain_=false,squares=false;int begins=0;D3D11_RECT nb={(LONG)tw,(LONG)th,0,0};
 if(!inNav&&!force){D3D11_RECT v;plain_=psly&&only;if(plain_&&changed&&Since::size(changed.r))nb=changed.r;for(size_t q=0;q<nd&&plain_;q++)if(d[q].src/* 2: what was just finished and is still apart from its layer. A wide wet line done within two pictures showed only as far as its first dab */&&d[q].count){const DsDraw&x=d[q];if(x.kind==GROUND)continue;if(x.kind>7||(x.kind==7&&liveNew.n!=1&&memcmp(ls[act].m,f->m,24)))plain_=false;else if(screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v)){nb.left=std::min(nb.left,v.left-3);nb.top=std::min(nb.top,v.top-3);nb.right=std::max(nb.right,v.right+3);nb.bottom=std::max(nb.bottom,v.bottom+3);}}
  uint32_t bg=0;for(size_t i=0;i<nl&&plain_;i++){if(!l[i].clip)bg=l[i].grain;if(i>=from&&l[i].visible&&l[i].visible!=2&&(((int)(l[i].tex%MAXL)!=act&&memcmp(ls[l[i].tex%MAXL].m,f->m,24)&&(l[i].blend||(wide_[l[i].tex%MAXL].ok&&wide_[l[i].tex%MAXL].show)))||l[i].grain||(l[i].clip&&bg)))plain_=false;}
  // A layer that blends goes from one of the two pictures to the other. Outside of the box both still have what the same row of layers left there last time.
  if(plain_&&lastLive.k==stackK&&lastLive.t!=-2&&lastLive.in==acT[0]&&lastLive.in1==acT[1]){dmg={std::max((LONG)0,std::min(nb.left,lastLive.r.left)),std::max((LONG)0,std::min(nb.top,lastLive.r.top)),std::min((LONG)tw,std::max(nb.right,lastLive.r.right)),std::min((LONG)th,std::max(nb.bottom,lastLive.r.bottom))};
   if(liveNew.n==1&&!changed)dmg=liveNew.r;if(dmg.right<=dmg.left||dmg.bottom<=dmg.top)dmg={0,0,1,1};
   // What lies under that layer is laid once, square by square, and kept in the place of the paper.
   if(keep&&!from){squares=true;from=keep;dmg=under_?underAt.with(dmg):Patch::round(dmg);}
   // The page is in the one of the two pictures that it came out in last time: so it begins in the one from which it comes out there again.
   int b_=-1;begins=lastLive.a;for(size_t i=0;i<nl;i++){const int t=l[i].tex%MAXL;if(!l[i].clip)b_=l[i].visible?t:-1;if(i>=from&&l[i].visible&&l[i].visible!=2&&lyV[t]&&!(l[i].clip&&b_<0)&&l[i].blend)begins^=1;}}
  // The same for what is dragged along, see win/hand.h.
  held_=psly&&liveAt<0&&handShown&&ex.artT&&ex.artK==artK;bg=0;for(size_t i=0;i<nl&&held_;i++){if(!l[i].clip)bg=l[i].grain;if(l[i].visible&&l[i].visible!=2&&(l[i].blend||l[i].grain||(l[i].clip&&bg)||(wide_[l[i].tex%MAXL].ok&&wide_[l[i].tex%MAXL].show)))held_=false;}
  if(held_&&handOnly&&lastLive.k==stackK&&lastLive.t==-2&&lastLive.in==acT[0])dmg=handNew;
  if(paintAll||dmg.right<=dmg.left||dmg.bottom<=dmg.top){dmg=whole_;if(squares)from=0;squares=false;begins=0;}}
 auto within=[&](D3D11_RECT q){return D3D11_RECT{std::max(q.left,dmg.left),std::max(q.top,dmg.top),std::min(q.right,dmg.right),std::min(q.bottom,dmg.bottom)};};
 // The grey and white squares of a page one can see through are only a sign for that, and nothing that layers mix with: they are laid on nothing, as in a file, and the squares go behind all of it, see below.
 const bool see=f->bg[3]>1.5f&&bBehind;
 auto paperIn=[&](int to){C->RSSetScissorRects(1,&dmg);if(see){DsFrame none=*f;none.bg[3]=0;cbuf(cbS,&none,false);quad(psa,acR[to]);cbuf(cbS,f,false);C->RSSetScissorRects(1,&whole_);return;}quad(psa,acR[to]);if(ak[24]>0){float k[8]={};memcpy(k,f->photo,16);k[4]=f->photo_a;comC(k,8);C->PSSetShaderResources(0,1,&phV);C->OMSetBlendState(bOver,0,~0u);C->PSSetShader(psph,0,0);C->Draw(3,0);C->PSSetShaderResources(0,1,nul);}C->RSSetScissorRects(1,&whole_);};
 auto artRoom=[&]{C->OMSetRenderTargets(0,0,0);if(!ex.artT){D3D11_TEXTURE2D_DESC q;acT[0]->GetDesc(&q);q.MipLevels=1;q.MiscFlags=0;if(FAILED(D->CreateTexture2D(&q,0,&ex.artT)))ex.artT=0;ex.artK=0;}return ex.artT!=0;};
 auto boxTo=[&](ID3D11Texture2D*to,ID3D11Texture2D*of){C->OMSetRenderTargets(0,0,0);if(!memcmp(&dmg,&whole_,sizeof dmg)){C->CopyResource(to,of);return;}const D3D11_BOX x={(UINT)dmg.left,(UINT)dmg.top,0,(UINT)dmg.right,(UINT)dmg.bottom,1};C->CopySubresourceRegion(to,0,(UINT)dmg.left,(UINT)dmg.top,0,of,0,&x);};
 if(squares&&!artRoom()){squares=false;from=0;begins=0;dmg=whole_;} // no memory for it: all of the page, as ever
 // Lays the layers from `from` to `to` over what is in acT[a], within dmg. Says in which of the two it came out.
 auto row=[&](size_t from,size_t to,int a){int base=-1;uint32_t baseG=0;
#ifndef _WIN32
 for(size_t i=from;i<to;i++){const int t=l[i].tex%MAXL;if(l[i].visible&&l[i].visible!=2&&lyV[t]&&t!=liveAt&&memcmp(ls[t].m,f->m,24))sharp(t,f->m);} // not between two layers: they are laid in one go
#endif
 for(size_t i=0;i<to;i++){int t=l[i].tex%MAXL;if(!l[i].clip){base=l[i].visible?t:-1;baseG=l[i].grain;/* also of one that only clips */}if(i<from)continue;
  if(!l[i].visible||l[i].visible==2||!lyV[t]||(l[i].clip&&base<0))continue;bool lv=t==liveAt,old=!lv&&memcmp(ls[t].m,f->m,24);float k[16]={l[i].opacity,(float)l[i].blend,(float)(l[i].clip?1:0),old?1.f:0.f};if(old){sharp(t,f->m);warp(ls[t].m,f->m,k+4);}
  if(l[i].clip){const bool was=base!=liveAt&&memcmp(ls[base].m,f->m,24);if(was)sharp(base,f->m);if(old&&!was)k[3]=2;else if(was&&!old){k[3]=3;warp(ls[base].m,f->m,k+4);}} // after a zoom one of the two may be painted anew before the other
  k[7]=(float)l[i].grain;k[11]=(float)(l[i].clip?baseG:0);for(int j=0;j<4;j++)k[12+j]=l[i].ink[j]>0xffffff?-1.f:(float)l[i].ink[j];comC(k,16);if((k[7]>0||k[11]>0)&&grV.size()>255&&grV[255])C->PSSetShaderResources(8,1,&grV[255]);C->OMSetRenderTargets(0,0,0);
  // One after the other onto the same picture, without a pass of its own for each: on a tablet every pass over the whole screen costs some milliseconds.
  // Only where it has paint: most layers of a drawing cover a small part of the page.
  D3D11_RECT has={0,0,(LONG)tw,(LONG)th};if(psly&&l[i].blend==0&&!lv){D3D11_RECT v;has={(LONG)tw,(LONG)th,0,0};for(size_t q=l[i].first,z=std::min<size_t>(q+l[i].count,nd);q<z;q++){const DsDraw&x=d[q];if(!x.count||x.kind==8)continue;if(x.kind==GROUND)continue;if(x.kind>7){has={0,0,(LONG)tw,(LONG)th};break;}if(screenBox(f->m,x.x0,x.y0,x.x1,x.y1,v)){has.left=std::min(has.left,v.left);has.top=std::min(has.top,v.top);has.right=std::max(has.right,v.right);has.bottom=std::max(has.bottom,v.bottom);}}
   for(auto&h:heldV)if(h.swapped&&h.of==t){if(h.how!=0||h.laidR.right>h.laidR.left){has.left=std::min(has.left,h.laidR.left);has.top=std::min(has.top,h.laidR.top);has.right=std::max(has.right,h.laidR.right);has.bottom=std::max(has.bottom,h.laidR.bottom);}}
   if(old&&has.right>has.left){has.left=std::max(has.left-4,(LONG)0);has.top=std::max(has.top-4,(LONG)0);has.right=std::min(has.right+4,(LONG)tw);has.bottom=std::min(has.bottom+4,(LONG)th);}}
  if(psly&&l[i].blend==0&&k[7]<=0&&k[11]<=0&&(inNav||!old||!(wide_[t].ok&&wide_[t].show))){if(!inNav)wide_[t].laid=false;ID3D11ShaderResourceView*sv[3]={lv?ex.liveV:lyV[t],0,base<0?0:base==liveAt?ex.liveV:lyV[base]};C->PSSetShaderResources(0,3,sv);C->OMSetRenderTargets(1,&acR[a],0);C->OMSetBlendState(bOver,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(psly,0,0);has=within(has);if(has.right>has.left&&has.bottom>has.top){const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};C->RSSetScissorRects(1,&has);C->Draw(3,0);C->RSSetScissorRects(1,&all);}C->OMSetRenderTargets(0,0,0);C->PSSetShaderResources(0,4,nul);continue;}
  const bool below=l[i].clip&&(base==liveAt||!memcmp(ls[base].m,f->m,24));if(!inNav)wide_[t].laid=old&&layWide(f,t,l[i].clip?base:-1,below?base==liveAt?ex.liveV:lyV[base]:0,k,acV[a],acR[1-a]);
  ID3D11ShaderResourceView*sv[3]={lv?ex.liveV:lyV[t],acV[a],base<0?0:base==liveAt?ex.liveV:lyV[base]};C->PSSetShaderResources(0,3,sv);if(!old)C->RSSetScissorRects(1,&dmg);quad(psc,acR[1-a]);viewport(tw,th);C->PSSetShaderResources(0,4,nul);a=1-a;}
 return a;};
 if(squares){if(ex.artK!=underK){ex.artK=underK;underAt.none();}const D3D11_RECT all_=dmg;const auto fresh_=underAt.take(dmg);for(auto&q:fresh_){dmg=q;paperIn(0);const int k=row(0,keep,0);boxTo(ex.artT,acT[k]);}dmg=all_;boxTo(acT[begins],ex.artT);}
 else if(ex.artT&&(from||ex.artK==artK))boxTo(acT[begins],ex.artT);
 else{paperIn(begins);static uint64_t paperWas;const bool stays=paperWas==artK&&!memcmp(&dmg,&whole_,sizeof dmg);if(!inNav&&!force)paperWas=artK; // while the page moves the next picture needs another one: not worth a copy
  if(!inNav&&!force&&stays&&artRoom()){C->CopyResource(ex.artT,acT[begins]);ex.artK=artK;}}
 int a=begins;if(keep&&!from&&!memcmp(&dmg,&whole_,sizeof dmg)){a=row(0,keep,a);if(ex.artT){boxTo(ex.artT,acT[a]);ex.artK=underK;underAt.none();underAt.full();}a=row(keep,nl,a);}else a=row(from,nl,a);
 if(see){C->OMSetRenderTargets(1,&acR[a],0);C->OMSetBlendState(bBehind,0,~0u);C->VSSetShader(vsq,0,0);C->RSSetScissorRects(1,&dmg);if(ak[24]>0){float k[8]={};memcpy(k,f->photo,16);k[4]=f->photo_a;comC(k,8);C->PSSetShaderResources(0,1,&phV);C->PSSetShader(psph,0,0);C->Draw(3,0);C->PSSetShaderResources(0,1,nul);}C->PSSetShader(psa,0,0);C->Draw(3,0);C->RSSetScissorRects(1,&whole_);C->OMSetRenderTargets(0,0,0);C->OMSetBlendState(bNone,0,~0u);}
 if(!inNav&&!toFile&&psr){C->OMSetRenderTargets(1,&acR[a],0);C->OMSetBlendState(bOver,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(psr,0,0);
  // On the page itself it lays nothing: where that lies straight only what is around it is gone over.
  const D3D11_RECT all={0,0,(LONG)tw,(LONG)th};if(f->m[1]==0&&f->m[3]==0&&f->m[0]>0&&f->m[4]>0){auto at=[](float v,UINT most){return(LONG)std::clamp(v,0.f,(float)most);};const LONG x0=at(ceilf(f->art[0]*f->m[0]+f->m[2])+2,tw),y0=at(ceilf(f->art[1]*f->m[4]+f->m[5])+2,th),x1=std::max(x0,at(floorf((f->art[0]+f->art[2])*f->m[0]+f->m[2])-2,tw)),y1=std::max(y0,at(floorf((f->art[1]+f->art[3])*f->m[4]+f->m[5])-2,th));
   const D3D11_RECT v[4]={{0,0,(LONG)tw,y0},{0,y1,(LONG)tw,(LONG)th},{0,y0,x0,y1},{x1,y0,(LONG)tw,y1}};for(D3D11_RECT q:v){q=within(q);if(q.right>q.left&&q.bottom>q.top){C->RSSetScissorRects(1,&q);C->Draw(3,0);}}C->RSSetScissorRects(1,&all);}else
  {C->RSSetScissorRects(1,&dmg);C->Draw(3,0);C->RSSetScissorRects(1,&whole_);}C->OMSetRenderTargets(0,0,0);C->OMSetBlendState(bNone,0,~0u);} // paint stays on the page, on the screen
 if(paper){comC(sk,4);C->OMSetRenderTargets(1,&acR[a],0);C->PSSetShaderResources(0,1,&sheetV);C->OMSetBlendState(bMul,0,~0u);C->VSSetShader(vsq,0,0);C->PSSetShader(pssh,0,0);C->RSSetScissorRects(1,&dmg);C->Draw(3,0);C->RSSetScissorRects(1,&whole_);C->PSSetShaderResources(0,1,nul);C->OMSetRenderTargets(0,0,0);C->OMSetBlendState(bNone,0,~0u);}
 if(!inNav&&!force){lastLive={plain_||held_||(liveAt<0&&!handShown)?stackK:0,held_?-2:act,a,plain_&&liveAt>=0/* what is done is right, and need not be laid again when the next stroke begins */?nb:D3D11_RECT{(LONG)tw,(LONG)th,0,0},acT[0],acT[1]};slowly.k=liveAt<0?stackK:0;slowly.at=nowms();slowly.left=0;slowly.a=a;slowly.in=acT[a];}
 if(liveAt<0){ex.stackK=stackK;ex.stackA=a;}return a;}
/// The whole canvas in small. As on the iPad it is brought up to date when the screen is finished and no pen is down, what changed only, and a bit every frame:
/// all of it at once, after every stroke, was felt in a heavy drawing.
static float navWide;static void navigator(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){static bool wet[MAXL];static decltype(job)navJob;static Slow navSlow;navSpent=0;for(size_t i=0;i<nl;i++)if(l[i].dirty)dirt[l[i].tex%MAXL]=true;
 if(f->nav>=1&&f->art[2]>0){navOwes=true;navWide=f->nav;
  // Paint that is wet looks another way each time, and once more when it is dry.
  for(size_t i=0;i<nl;i++){const int t=l[i].tex%MAXL;bool w=false;for(size_t q=l[i].first;q<nd&&q<(size_t)l[i].first+l[i].count&&!w;q++)w=d[q].src==2;if(w||wet[t])dirt[t]=true;wet[t]=w;}}
 if(!navOwes||pending||f->art[2]<=0)return;for(size_t i=0;i<nd;i++)if(d[i].src==1)return;
 UINT nw=std::min(2048u,(UINT)navWide),nh=std::max(1u,std::min(2048u,(UINT)(nw*f->art[3]/f->art[2]+.5f)));DsFrame g=*f;float m[6]={nw/f->art[2],0,-f->art[0]*nw/f->art[2],0,nh/f->art[3],-f->art[1]*nh/f->art[3]};memcpy(g.m,m,24);g.w=(float)nw;g.h=(float)nh;g.grid=0;
 std::vector<DsLayer>v(l,l+nl);for(auto&x:v){bool&q=dirt[x.tex%MAXL];x.dirty=q;if(x.visible)q=false;}
 swapset(nv);std::swap(job,navJob);std::swap(slow,navSlow);inNav=true;if(tw!=nw||th!=nh||!canPaint()/* no memory the last time: tried again */){tw=nw;th=nh;texs();}navI=scene(&g,v.data(),nl,d,nd,false);smaller(acV[navI]);navOwes=pending;pending=false;inNav=false;std::swap(slow,navSlow);std::swap(job,navJob);swapset(nv);if(!navOwes)navSlow.drop();again(f);}
#ifndef _WIN32
/// Once, while nobody does anything: whether strokes that blend can read what is under them while they paint, and the shaders for it. Until then they take a copy, which looks the same.
/// The shaders for layers that are only as large as their paint (android/fit.h), one each time nobody does anything: made when they were first needed, the first zoom stood still for it. True: all are there.
static bool partsReady(){static int n=0;ID3D11VertexShader*const v[]={vsq,vsq,vsq,vsq,vsui};ID3D11PixelShader*const p[]={psly,psld,pswp,psc,pst};if(n>4)return true;C->pairPart(v[n],p[n]);n++;return false;}
static void fetchReady(){static bool done=false;if(!partsReady()||done||!pscb[0]||!pscb[1]||!vscv)return;done=true;
#ifndef __ANDROID__
 if(!getenv("DS_FETCH"))return; // see fetches()
#endif
 if(!fetchGood())return;const char*V[2]={"#define ISPS false\n","#define ISPS true\n"};ID3D11PixelShader*o[2]={};for(int i=0;i<2;i++){shade(V[i],"pscovf","ps_5_0",false,[&o,i](ID3DBlob*q){D->CreatePixelShader(q->GetBufferPointer(),q->GetBufferSize(),0,&o[i]);});if(o[i])C->pair(vscv,o[i]);}
 if(o[0]&&o[1]){pscf[0]=o[0];pscf[1]=o[1];}else for(auto*&q:o)SAFE(q);}
#endif
#ifdef _WIN32 // the one below that reads while the app waits; win/previews.h stands in front of it
#define ds_pic picNow
#endif
static void dabSetup(){std::string s=std::string(HLSL_COMMON)+HLSL_BLEND+HLSL_DAB,V[2]={"#define ISPS false\n"+s,"#define ISPS true\n"+s};static D3D11_INPUT_ELEMENT_DESC e[6];static const DXGI_FORMAT F[]={DXGI_FORMAT_R32G32_FLOAT,DXGI_FORMAT_R32G32_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R32_UINT};static const UINT O[]={0,8,16,20,24,28};for(UINT i=0;i<6;i++)e[i]={i?"TEXCOORD":"POSITION",i?i-1:0,F[i],0,O[i],D3D11_INPUT_PER_INSTANCE_DATA,1};
 shade(s,"vsdab","vs_5_0",false,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vsd);D->CreateInputLayout(e,6,b->GetBufferPointer(),b->GetBufferSize(),&ild);});shade(s,"vscov","vs_5_0",false,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vscv);});
 auto P=[&](const std::string&s,const char*n,ID3D11PixelShader**o,bool first=false){shade(s,n,"ps_5_0",first,[o](ID3DBlob*q){D->CreatePixelShader(q->GetBufferPointer(),q->GetBufferSize(),0,o);});};
 for(int i=0;i<2;i++){P(V[i],"psdab",&psd[i]);P(V[i],"pscov",&pscv[i]);P(V[i],"pscovb",&pscb[i]);
  P(V[i],"psmix",&psm[i]);}shade(s,"vsmix","vs_5_0",false,[](ID3DBlob*b){D->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),0,&vsm);});
 // Direct3D's f32tof16 cuts off, Metal's rounds to the nearest: with hundreds of dabs over each other smudged paint lost its colour here.
 static const char NEAREST[]="uint4 nearest16(float4 c){uint4 h=f32tof16(c);float4 a=c-f16tof32(h),b=f16tof32(h+1)-c;return h+uint4(a>b||(a==b&&(h&1)!=0));}\n#define f32tof16 nearest16\n";
 {std::string c=std::string("#define CS\n#define ATW(p,v) atl[p]=v\n")+NEAREST+HLSL_COMMON+HLSL_BLEND+HLSL_SPEC+"RWTexture2D<unorm float4> atl:register(u0);RWStructuredBuffer<uint2> cv:register(u1),under:register(u2);RWStructuredBuffer<uint> seen:register(u3);RWStructuredBuffer<float4> fa:register(u4),fb:register(u5);cbuffer SB:register(b2){float4 sA,sB,sC,sD,sE;};\n"+HLSL_DAB+HLSL_MIX+"[numthreads(8,8,1)]void csbegin(uint3 d:SV_DispatchThreadID){begincell(d.xy);}\n[numthreads(8,8,1)]void csmix(uint3 d:SV_DispatchThreadID){mixcell(d.xy);}\n";
  auto K=[&](const std::string&s,const char*n,ID3D11ComputeShader**o){shade(s,n,"cs_5_0",false,[o](ID3DBlob*q){D->CreateComputeShader(q->GetBufferPointer(),q->GetBufferSize(),0,o);});};K(c,"csbegin",&csB);K(std::string("#define TAKE un[b]=un0[a];seen[b]=seen0[a];\nRWStructuredBuffer<uint2> cv:register(u1),un:register(u2),cv0:register(u3),un0:register(u4);RWStructuredBuffer<uint> seen:register(u5),seen0:register(u6);cbuffer SB:register(b2){float4 sA,sB,sC,sD,sE,sF;};\n")+HLSL_GROW,"csgrow",&csG);for(int i=0;i<2;i++)K((i?"#define ISPS true\n":"#define ISPS false\n")+c,"csmix",&csM[i]);
  cbS=mkbuf(sizeof(float)*28,D3D11_BIND_CONSTANT_BUFFER,true);cbB=mkbuf(96,D3D11_BIND_CONSTANT_BUFFER,true);D3D11_BLEND_DESC m={};m.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC1_COLOR,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC1_ALPHA,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&m,&bMix);}
 std::string cp=std::string(HLSL_COMMON)+HLSL_BLEND+HLSL_COMP;P(cp,"pswarp",&pswp,true);P(cp,"psphoto",&psph,true);P(cp,"pssheet",&pssh,true);P(cp,"psburn",&psbn);P(cp,"pslaid",&pslm);{D3D11_BLEND_DESC m={};m.RenderTarget[0]={TRUE,D3D11_BLEND_ZERO,D3D11_BLEND_SRC_COLOR,D3D11_BLEND_OP_ADD,D3D11_BLEND_ZERO,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&m,&bMul);m.RenderTarget[0]={TRUE,D3D11_BLEND_INV_DEST_ALPHA,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,D3D11_BLEND_INV_DEST_ALPHA,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&m,&bBehind);}P(cp,"psload",&psld,true);P(cp,"pstwo",&pstw);
#ifndef _WIN32
 P(cp,"psstill",&psst,true);
#else
 P("Texture2DMS<float4,4>f:register(t0);float4 psone(float4 p:SV_Position):SV_Target{int2 q=int2(p.xy);return(f.Load(q,0)+f.Load(q,1)+f.Load(q,2)+f.Load(q,3))*.25;}","psone",&C->psOne,true);
#endif

 D3D11_BLEND_DESC d={};d.IndependentBlendEnable=TRUE;d.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,15};d.RenderTarget[1]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_OP_MAX,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_OP_MAX,15};D->CreateBlendState(&d,&bDab);{D3D11_BLEND_DESC q={};q.RenderTarget[0]={TRUE,D3D11_BLEND_DEST_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ZERO,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,15};D->CreateBlendState(&q,&bAtop);}C->QueryInterface(&C1);}
/// Before anything is painted: waits for what every frame needs, with `all` for the brushes too. Says whether those are there; until then the page is shown without paint.
static bool ready(bool all){static bool done=false;if(done)return true;shadeWait(all);if(!shadeDone(1))return false;done=true;bool had=!shadeNew;shadeEnd();for(auto&q:ls)q.ok=false;ex.stackK=0;
 bool ok=vs&&il&&vsf&&ilf&&ps&&psn&&psc&&psa&&pscp&&psu&&pst&&vsq&&vsui&&vsd&&vscv&&vsm&&csB&&bMix&&pswp&&psld;
#ifdef _WIN32
 C->vsAll=vsq;ok=ok&&C->psOne;
 {ID3D11PixelShader**const w[]={&psly,&psc,&pswp,&psld,&pst};C->withParts.clear();C->parted=partPS!=0;for(int i=0;i<5&&partPS;i++){C->withParts.push_back({w[i],partPS[i]});C->parted=C->parted&&partPS[i];}}
#endif
 for(int i=0;i<2;i++)ok=ok&&psd[i]&&pscv[i]&&pscb[i]&&psm[i]&&csM[i];logf(ok?"dabs ready after %.0f ms, %s":"dab setup incomplete after %.0f ms, %s",sinceStart(),had?"shaders from the file":"shaders made");return true;}
API int32_t ds_look(uint32_t x,uint32_t y,uint32_t r,float*o,size_t n){if(n<3||!acT[accI]||r>16)return 0;int x0=std::max(0,(int)x-(int)r),y0=std::max(0,(int)y-(int)r),x1=std::min((int)tw,(int)(x+r+1)),y1=std::min((int)th,(int)(y+r+1)),w=x1-x0,h=y1-y0;if(w<1||h<1)return 0;
 // A page that is still being painted has the wrong colour, or none yet: the app then takes that of the stroke itself, as on the iPad.
#ifndef _WIN32
 if(!glideLook()&&pending)return 0;
#else
 if(pending)return 0;
#endif
 D3D11_TEXTURE2D_DESC d;acT[accI]->GetDesc(&d);d.MipLevels=1;d.Width=w;d.Height=h;d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ID3D11Texture2D*t=0;if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;D3D11_BOX b={(UINT)x0,(UINT)y0,0,(UINT)x1,(UINT)y1,1};C->CopySubresourceRegion(t,0,0,0,0,acT[accI],0,&b);D3D11_MAPPED_SUBRESOURCE m;if(FAILED(C->Map(t,0,D3D11_MAP_READ,0,&m))){SAFE(t);return 0;}
 float s[3]={};for(int j=0;j<h;j++)for(int i=0;i<w;i++)for(int k=0;k<3;k++)s[k]+=((uint8_t*)m.pData)[j*m.RowPitch+i*4+k];C->Unmap(t,0);SAFE(t);for(int k=0;k<3;k++)o[k]=s[k]/(w*h*255.f);return 1;}
API int32_t ds_water(uint32_t sl,uint32_t w,uint32_t h,uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1,const uint8_t*px,size_t n){if(!w||!h||w>8192||h>8192||sl>4095||n<(size_t)w*h*4||x1>w||y1>h)return 0;if(poolT.size()<=sl){poolT.resize(sl+1,0);poolV.resize(sl+1,0);}
 D3D11_TEXTURE2D_DESC d={};if(poolT[sl])poolT[sl]->GetDesc(&d);if(!poolT[sl]||d.Width!=w||d.Height!=h){SAFE(poolV[sl]);SAFE(poolT[sl]);poolV[sl]=0;poolT[sl]=0;d={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};if(FAILED(D->CreateTexture2D(&d,0,&poolT[sl])))return 0;D->CreateShaderResourceView(poolT[sl],0,&poolV[sl]);x0=y0=0;x1=w;y1=h;}
 if(poolG.size()<=sl)poolG.resize(sl+1,0);poolG[sl]++;if(ripples.size()<=sl)ripples.resize(sl+1);{auto&v=ripples[sl];if(v.size()>=64)v.erase(v.begin(),v.begin()+32);v.push_back({poolG[sl],(int)x0,(int)y0,(int)x1,(int)y1});}
 if(x1>x0&&y1>y0){D3D11_BOX b={x0,y0,0,x1,y1,1};C->UpdateSubresource(poolT[sl],0,&b,px+((size_t)y0*w+x0)*4,w*4,0);}return 1;}
/// How much a paper grain differs from place to place, as in host_ios.mm: its smallest copy holds that beside its mean, and close up a pencil needs it (issue 174).
static uint8_t spreadOf(const uint8_t*px,int w,int h,int c){double all=0;int n=0;for(int k=0;k<400;k++){int X=(int)((k*7919ull)%(uint32_t)std::max(w-16,1)),Y=(int)((k*104729ull)%(uint32_t)std::max(h-16,1)),W=std::min(w,16),H=std::min(h,16);double s=0,q=0;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){double v=px[((size_t)(Y+y)*w+X+x)*c]/255.;s+=v;q+=v*v;}s/=W*H;all+=q/(W*H)-s*s;n++;}return(uint8_t)std::clamp(sqrt(std::max(all/n,0.))*8*255+.5,1.,255.);}
API int32_t ds_tile(uint32_t kind,uint32_t sl,uint32_t w,uint32_t h,const uint8_t*px,size_t n){
 if(kind==2){if(sl>255)return 0;if(picV.size()<=sl)picV.resize(sl+1,0);SAFE(picV[sl]);if(!w||!h)return 1;if(w>8192||h>8192||n<(size_t)w*h*4)return 0;D3D11_TEXTURE2D_DESC d={w,h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t=0;if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->UpdateSubresource(t,0,0,px,w*4,0);D->CreateShaderResourceView(t,0,&picV[sl]);SAFE(t);if(!picV[sl])return 0;C->GenerateMips(picV[sl]);return 1;}
 UINT bpp=n<(size_t)w*h*2?1:n<(size_t)w*h*4?2:4;if(!w||!h||w>8192||h>8192||n<(size_t)w*h*bpp||sl>4096)return 0;if(kind&&sl==255)itemsGone();auto&V=kind?grV:tipV;auto&G=kind?grG:tipG;if(V.size()<=sl){V.resize(sl+1,0);G.resize(sl+1,0);}
 D3D11_TEXTURE2D_DESC d={w,h,0,1,bpp==1?DXGI_FORMAT_R8_UNORM:bpp==2?DXGI_FORMAT_R8G8_UNORM:DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t=0;ID3D11ShaderResourceView*v=0;if(FAILED(D->CreateTexture2D(&d,0,&t))){logf("tile %ux%u failed",w,h);return 0;}C->UpdateSubresource(t,0,0,px,w*bpp,0);D->CreateShaderResourceView(t,0,&v);SAFE(t);if(!v)return 0;C->GenerateMips(v);if(const uint8_t sp=kind&&bpp==2?spreadOf(px,(int)w,(int)h,2):0){double m=0;for(size_t i=0;i<(size_t)w*h;i++)m+=px[i*2];const uint8_t last[2]={(uint8_t)(m/w/h+.5),sp};D3D11_TEXTURE2D_DESC e;ID3D11Resource*x=0;v->GetResource(&x);((ID3D11Texture2D*)x)->GetDesc(&e);C->UpdateSubresource(x,e.MipLevels-1,0,last,2,0);SAFE(x);}SAFE(V[sl]);V[sl]=v;G[sl]=++tileGen;return 1;}
#ifdef _WIN32
/// The graphics card went away (driver update, crash, unplugged). Everything drawn is safe in the app: it closes as usual, which saves, and starts again with the drawing open.
static void lost(){static bool once=false;if(once)return;once=true;const bool ends=closing||leaving;/* closed by hand or shutting down already: then it stays closed */logf("graphics card lost, %s",ends?"closing already":"starting again");closing=true;lostHands(256);push(9,0,0,0,0,0,0);
 if(script||ends||!lostAgain())return;
 atexit([]{wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);STARTUPINFOW s={sizeof s};PROCESS_INFORMATION p={};if(CreateProcessW(me,0,0,0,FALSE,0,0,0,&s,&p)){CloseHandle(p.hThread);CloseHandle(p.hProcess);}});}
#else
static void lost();
#endif
/// The dabs of the stroke under the pen as the app hands them over, bit by bit. Here they are put back into one row for every frame.
struct Row:std::vector<DsVtx>{size_t sure=0;void resize(size_t n){std::vector<DsVtx>::resize(n);sure=n;}};static std::vector<Row>runs; // sure: what ds_run() leaves of it when it adds to it never changes any more
#include "win/whole.h"
#ifndef _WIN32
#include "android/sharp_page.h"
#include "android/glide.h"
#endif
/// A frame in which nothing can be painted: what the app says only once, that a layer changed and that the navigator is due, is kept for the next one.
static void unseen(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){for(size_t i=0;i<nl;i++)if(l[i].dirty){const int t=l[i].tex%MAXL;ls[t].ok=false;items[t].clear();dirt[t]=wholeNext.dirt[t]=true;if(job.t==t)job.t=-1;}if(f->nav>=1&&f->art[2]>0){navOwes=true;navWide=f->nav;}lf=*f;ll.assign(l,l+nl);ld.assign(d,d+nd);}
/// Brightness as the eye sees it, on white, the way the iPad turns colour into grey. c: blue, green, red, each times cover, and cover.
static uint8_t greyOf(const uint8_t*c){static const std::vector<float>L=[]{std::vector<float>v(256);for(int i=0;i<256;i++){const float x=i/255.f;v[i]=x<.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f);}return v;}();if(!c[3])return 255;const float a=c[3]/255.f;auto lin=[&](int q){return L[c[3]==255?q:std::min(255,(int)(q/a+.5f))];};
 const float l=.0606f*lin(c[0])+.7169f*lin(c[1])+.2225f*lin(c[2]);return(uint8_t)std::min(255.f,(l<.0031308f?l*12.92f:1.055f*powf(l,1/2.4f)-.055f)*255*a+255*(1-a)+.5f);}
#include "win/shown.h"
#include "win/thumbs.h"
#ifndef _WIN32
#include "android/face.h"
#endif
API void ds_run(uint32_t slot,uint32_t from,const DsVtx*v,size_t n){if(slot>=4096)return;if(runs.size()<=slot)runs.resize(slot+1);auto&r=runs[slot];r.resize(std::min<size_t>(from,r.size()));r.insert(r.end(),v,v+n);}
API void ds_frame(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,const DsVtx*lv,size_t nlv,const DsVtx*u,size_t nu,const DsUi*uc,size_t nuc){spotFrame();
#ifndef _WIN32
 if(glGone)return;
#endif
 follow(f->desk);stamp++;liveV.assign(lv,lv+nlv);
 static std::vector<DsDraw>own;bool any=false;for(size_t i=0;i<nd&&!any;i++)any=d[i].src==1&&d[i].ver&&d[i].kind!=GROUND;/* there ver says how it mixes */if(any){own.assign(d,d+nd);for(auto&x:own)if(x.src==1&&x.ver&&x.kind!=GROUND){size_t k=x.ver-1;x.ver=0;x.start=(uint32_t)liveV.size();if(k<runs.size()&&runs[k].size()>=x.count)liveV.insert(liveV.end(),runs[k].begin(),runs[k].begin()+x.count);else x.count=0;}d=own.data();lv=liveV.data();nlv=liveV.size();}
 // The card is gone: nothing can be made any more, and a window that changes its size at that moment would paint into nothing. Also when the driver says it otherwise than Present does.
 if(FAILED(D->GetDeviceRemovedReason())){lost();return;}
 sureAt.clear();if(any)for(auto&x:own)if(x.src==1&&x.count&&x.kind!=GROUND){DsVtx*v=liveV.data()+x.start;for(auto&r:runs)if(r.size()>=x.count&&!memcmp(&r[0],v,sizeof*v)&&!memcmp(&r[x.count-1],v+x.count-1,sizeof*v)){sureAt.push_back({x.start,r.sure});
  // Of a line that crosses itself what is drawn first stays, and a run comes in the order of the pen: turned round, so the newest part lies on top, as when it is finished.
  if(x.kind==0&&!x.cost)for(size_t i=0,j=x.count;i+6<=j;i+=3){j-=3;std::swap_ranges(v+i,v+i+3,v+j);}break;}}
 if(!S&&!script){dyn(vbL,nL,lv,nlv);unseen(f,l,nl,d,nd);return;}static ID3D11Query*qd,*q0,*q1;static int qs;if(!qd){D3D11_QUERY_DESC a={D3D11_QUERY_TIMESTAMP_DISJOINT,0},b={D3D11_QUERY_TIMESTAMP,0};D->CreateQuery(&a,&qd);D->CreateQuery(&b,&q0);D->CreateQuery(&b,&q1);}
 static double gs;static int gn;if(qs==2){D3D11_QUERY_DATA_TIMESTAMP_DISJOINT j;UINT64 a,b;if(C->GetData(qd,&j,sizeof j,D3D11_ASYNC_GETDATA_DONOTFLUSH)==S_OK&&C->GetData(q0,&a,8,0)==S_OK&&C->GetData(q1,&b,8,0)==S_OK){qs=0;if(!j.Disjoint){gpuNow=(b-a)*1000./j.Frequency;tune((float)gpuNow);gs+=(b-a)*1000./j.Frequency;if(++gn==60){logf("gpu %.2f ms",gs/gn);gs=0;gn=0;}}}}
 bool probe=qs==0&&qd&&q0&&q1;if(probe){C->Begin(qd);C->End(q0);}LARGE_INTEGER t0,t1;QueryPerformanceCounter(&t0);static bool owed;/* all at once was due in a frame that was not painted */bool force=owed;owed=false;
 if(sized||tw!=cw||th!=ch){sized=false;pageGone();const bool was=tw>0;/* not after a file: then the layers are its */tw=cw;th=ch;C->ClearState();C->Flush();if(S)S->ResizeBuffers(0,cw,ch,DXGI_FORMAT_UNKNOWN,DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);else{SAFE(shotT);D3D11_TEXTURE2D_DESC d={cw,ch,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};D->CreateTexture2D(&d,0,&shotT);}if(!was||!refit()){if(!was){texs();hiddenBack();}force=true;}}
 dyn(vbL,nL,lv,nlv);dyn(vbU,nU,u,nu);
 // The brushes or the points of this frame found no room: layers painted now would miss strokes and count as finished. The last picture stays, and the next frame tries again.
 if(torn){static int told;if(told++<20)logf("a frame without its brushes or points is not painted");torn=false;owed=force;unseen(f,l,nl,d,nd);pending=shown=true;if(FAILED(D->GetDeviceRemovedReason()))lost();if(probe){C->End(q1);C->End(qd);qs=2;}return;}
 layersGone(l,nl);const size_t every=nl;const bool paints=[&]{static bool f=true;if(f){f=false;startStep("first frame asked");}return ready(script||nlv>0);}();if(!paints)nl=0;
 lookUp=false;for(size_t i=0;i<nuc;i++)lookUp|=uc[i].kind==20&&uc[i].tex==190;/* LOOK_SLOT in src/last_look.blood */
 wholeAsk(f,l,nl,d,nd);float small_=force?0:wholePaint(f,l,nl,d,nd);
#ifndef _WIN32
 const int still=glideStep(f,l,nl,d,nd,paints&&!force&&(S||shotT));if(still==1){spent=0;pending=true;}behind=still==2;int a=still==1?accI:scene(f,l,nl,d,nd,force);behind=false;const bool shows=still==1||(still==2&&pending);if(!shows){glide.on=false;glide.good=!pending;}
#else
 const bool shows=false;int a=scene(f,l,nl,d,nd,force);
#endif
 wholeTake(f,l,nl,d,nd,a);/* before the one below begins to paint what this one has for nothing */
 if(paints){small_+=wholeBuild(f,l,nl,d,nd);navigator(f,l,nl,d,nd);}
#ifndef _WIN32
 if(paints&&!force&&still==0)small_+=ahead_.step(f,l,nl,d,nd);
#endif
 if(probe){probed=spent+small_+navSpent;didProbed=did;}DID_LAYERS did=Did{};paintedOf(f,l,every);accI=a;lf=*f;ll.assign(l,l+every);ld.assign(d,d+nd);if(!paints)pending=true;if(!every)opening=true;else if(!pending)opening=false;
 wholeMend(f,l,nl,d,nd,a);
#ifndef _WIN32
 if(shows&&glideSame(f,u,nu,uc,nuc)){tally->turn(false,pending);if(S)S->stay();if(probe){C->End(q1);C->End(qd);qs=2;}shown=true;QueryPerformanceCounter(&t1);cpums=(float)((t1.QuadPart-t0.QuadPart)*1000./qf.QuadPart);return;} // all it did is out of sight
#endif
 DotsFor dots_(DOT_FACE);keptDabs.turn(nlv>0);
#ifndef _WIN32
 tally->turn(nlv>0,pending);Fit::turn();
#endif

 u=thumbsWhere(f,u,nu,uc,nuc);
 Quick quick_(S!=0);ID3D11ShaderResourceView*nul[4]={};
#ifndef _WIN32
 const bool kept_=!paintAll&&canPaint()&&faceCan()&&(!shows||!msT->soft); // the interface is a picture of its own. A tablet lays both in one go while the page moves
 if(!kept_){face.page=0;faceNote("all in one, shows %d still %d",shows,still);} // the window's picture is made without it: all of it is another then
#else
 const bool kept_=false;
#endif
 C->OMSetRenderTargets(0,0,0);
#ifndef _WIN32
 if(shows){if(!kept_)glideShow(f,msR);}else
#endif
 if(!kept_){C->PSSetShaderResources(0,1,&acV[a]);quad(pscp,msR);}C->PSSetShaderResources(0,4,nul);
 if(!canPaint()){widesGone();static int told;if(told++<20)logf("no memory for the window, %ux%u",tw,th);torn=false;unseen(f,l,every,d,nd);sized=pending=shown=true;/* shown: the pump waits a moment first */if(FAILED(D->GetDeviceRemovedReason()))lost();if(probe){C->End(q1);C->End(qd);qs=2;}return;} // tried again with the next frame
 if(!kept_&&!shows)wholeUnder(f,l,nl);
 again(f); // while a still is shown nothing was painted since the last frame, and what that left has its size: after the screen was turned all beyond that stayed empty
 cbuf(cbI,f,true);
#ifdef _WIN32
 // The window's own pictures did not get its new size, for want of memory: ours does not fit in them, and nothing more would ever be shown. Asked for again with the next frame.
 if(S){ID3D11Texture2D*b=0;D3D11_TEXTURE2D_DESC q={};if(SUCCEEDED(S->GetBuffer(0,IID_PPV_ARGS(&b)))&&b)b->GetDesc(&q);SAFE(b);if(q.Width!=tw||q.Height!=th){static int told;if(told++<20)logf("the window is still %ux%u, not %ux%u",q.Width,q.Height,tw,th);widesGone();/* room for it */sized=torn=true;}}
#endif
 // A layer without paint has no thumbnail, as on the iPad: a hidden one that was emptied still has its old picture.
 auto bare=[&](int t){for(size_t i=0;i<every;i++)if((int)(l[i].tex%MAXL)==t&&l[i].count)return false;return true;};
 // All of the interface, or what of it lies in the box `only`.
 auto paintUi=[&](ID3D11RenderTargetView*to,const D3D11_RECT*only){
 bindV(vbU);C->OMSetBlendState(bOver,0,~0u);C->OMSetRenderTargets(1,&to,dsV);C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);UINT uref=0;bool uwnd=false;D3D11_RECT uclip={0,0,(LONG)tw,(LONG)th};D3D11_RECT ubox;auto inbox=[&]{ubox=uclip;if(only){ubox={std::max(ubox.left,only->left),std::max(ubox.top,only->top),std::min(ubox.right,only->right),std::min(ubox.bottom,only->bottom)};ubox.right=std::max(ubox.right,ubox.left);ubox.bottom=std::max(ubox.bottom,ubox.top);}C->RSSetScissorRects(1,&ubox);};inbox();
 for(size_t i=0;i<nuc;i++){const DsUi&x=uc[i];if(x.kind==3){D3D11_RECT r={(LONG)x.x,(LONG)x.y,(LONG)(x.x+x.w),(LONG)(x.y+x.h)};if(x.w<=0)r={0,0,(LONG)tw,(LONG)th};uclip=r;inbox();continue;}if(!x.count||x.kind==7)continue;
  if(x.kind==6){float id[6]={1,0,0,0,1,0};D3D11_RECT r;if(!screenBox(id,x.x,x.y,x.x+x.w,x.y+x.h,r))continue;r={std::max(r.left,uclip.left),std::max(r.top,uclip.top),std::min(r.right,uclip.right),std::min(r.bottom,uclip.bottom)};if(r.right<=r.left||r.bottom<=r.top||std::min(r.right,ubox.right)<=std::max(r.left,ubox.left)||std::min(r.bottom,ubox.bottom)<=std::max(r.top,ubox.top))continue;const DsUi*y=i+1<nuc&&uc[i+1].kind==7?&uc[i+1]:0;ID3D11Buffer*cb[2]={cbI,cbC};C->VSSetConstantBuffers(0,2,cb);C->PSSetConstantBuffers(0,2,cb);
   dabStroke(vbU,x.start,x.count,x.tex,vbU,y?y->start:0,y?y->count:0,r,ubox,to);C->PSSetConstantBuffers(0,1,&cbF);C->OMSetRenderTargets(1,&to,dsV);C->OMSetBlendState(bOver,0,~0u);C->RSSetScissorRects(1,&ubox);bindV(vbU);continue;}
  if(x.kind==8){C->VSSetConstantBuffers(0,1,&cbI);if(!uwnd){C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);uref=0;}uwnd=true;outline(vbU,x.start,x.count);continue;}
  bool ins=uwnd&&x.kind==9;uwnd=false;if(ins)C->OMSetDepthStencilState(dIns,0);else if(x.kind==1){if(++uref>126){C->ClearDepthStencilView(dsV,D3D11_CLEAR_STENCIL,0,0);uref=1;}C->OMSetDepthStencilState(dRib,uref);}else C->OMSetDepthStencilState(dOff,0);
  if(x.kind==1||x.kind==4||x.kind==9){C->OMSetBlendState(bOver,0,~0u);ID3D11ShaderResourceView*sv[2]={sbv,grainV};C->PSSetShaderResources(0,2,sv);C->IASetInputLayout(il);C->VSSetShader(vs,0,0);C->PSSetShader(ps,0,0);C->VSSetConstantBuffers(0,1,&cbI);if(x.start<nu)soak(u[x.start].s);/* the grit of an ink, for its sample too */}
  else{C->OMSetBlendState(bOver,0,~0u);C->VSSetConstantBuffers(0,1,&cbF);C->IASetInputLayout(ilui);C->VSSetShader(vsui,0,0);const bool th_=x.kind==2||x.kind==5||x.kind==10||x.kind==20;C->PSSetShader(th_?pst:psu,0,0);if(x.kind==2)sharp(x.tex%MAXL);ID3D11ShaderResourceView*z=x.kind==20?(x.tex<picV.size()?picV[x.tex]:0):x.kind==10?phV:x.kind==2?bare(x.tex%MAXL)?0:lyV[x.tex%MAXL]:x.kind==5?nv.acV[navI]:0;if(th_&&!z)continue;C->PSSetShaderResources(0,1,&z);C->PSSetShaderResources(3,1,&atlasV);}
  C->Draw(x.count,x.start);}};
#ifndef _WIN32
 if(kept_){bool under_=false;if(!shows&&wholeHas())for(size_t i=0;i<nl;i++)under_|=l[i].visible&&l[i].count&&memcmp(ls[l[i].tex%MAXL].m,f->m,24);
  auto show=[&]{faceShow(f,acT[a],acV[a],u,nu,uc,nuc,under_,shows,paintUi,bare,[&](ID3D11RenderTargetView*r){std::swap(r,msR);wholeUnder(f,l,nl);std::swap(r,msR);});};show();if(faceTold()&&!torn&&!shows)faceCheck(show);if(torn)face.ok=false;}else
#endif
 paintUi(msR,0);
 C->OMSetRenderTargets(0,0,0);ID3D11Texture2D*bb=0;if(S)S->GetBuffer(0,IID_PPV_ARGS(&bb));else if((bb=shotT))bb->AddRef();bool full=bb&&msT&&msR&&acV[a]&&!torn;if(torn){/* what was painted in it may miss something */for(int t=0;t<MAXL;t++){ls[t].ok=false;items[t].clear();dirt[t]=true;}widesGone();job.t=-1;ex.stackK=0;wholeGone();navOwes=navOwes||navWide>=1;}torn=false;if(full){
#ifdef _WIN32
 if(probe){C->End(q1);C->End(qd);qs=2;probe=false;}/* before the window's own picture is touched: the chip may have to wait for that, and waiting is no work */
 marks(bb).changed();/* it is always the same one by name, but what is in it is an older picture each time */
#endif
 if(!kept_){CALM LAST C->ResolveSubresource(bb,0,msT,0,DXGI_FORMAT_R8G8B8A8_UNORM);TOSS}
#ifdef _WIN32
 C->forget();
#endif
 }else{logf("a frame was not finished and is not shown");pending=true;if(!bb||!msT||!msR||!acV[a])sized=true;}SAFE(bb);if(probe){C->End(q1);C->End(qd);qs=2;}QueryPerformanceCounter(&t1);{static LARGE_INTEGER lp;static double sc,si,mx;static int nf;double c=(t1.QuadPart-woke.QuadPart)*1000./qf.QuadPart,v=(t1.QuadPart-lp.QuadPart)*1000./qf.QuadPart;lp=t1;static double slowI,slowW,slowC,slowP;static int slowN;if(v>=60&&v<1000){slowI+=v;slowW+=screenWait;slowC+=c;slowP+=handed;if(++slowN==20){logf("20 slow frames: %.0f ms apart, of these %.0f waiting for the screen, %.0f handing the picture over, %.1f work",slowI/20,slowW/20,slowP/20,slowC/20);slowN=0;slowI=slowW=slowC=slowP=0;}}screenWait=0;if(v<60){sc+=c;si+=v;mx=std::max(mx,v);if(++nf==120){logf("120 frames: work %.2f ms, interval %.2f ms, worst %.2f ms",sc/nf,si/nf,mx);underTell();if(busy.n>90)logf("painting in %d of them: layers anew %d, begun %d, done %d, now at %u of %u, a %u, waits %c",busy.n,busy.anew,busy.begun,busy.done,busy.at,busy.of,busy.kind,busy.why);busy=Busy{};nf=0;sc=si=mx=0;}}}QueryPerformanceCounter(&t1);HRESULT pr=S&&full&&!(dark_&&backTest)?S->Present(1,0):D->GetDeviceRemovedReason();{LARGE_INTEGER t2;QueryPerformanceCounter(&t2);handed=(t2.QuadPart-t1.QuadPart)*1000./qf.QuadPart;}{static int told=0;if(told<2&&(told?paints&&!pending&&nd>0:true)){logf(told?"the drawing itself painted after %.0f ms":"first picture after %.0f ms",sinceStart());if(!told)logf("start, ms: %s",startNote.c_str());told++;}}if(!S)C->Flush();shown=true;{static bool was=false;bool now=pr==DXGI_STATUS_OCCLUDED;if(now!=was)logf(now?"nobody sees the window: covered, or the screen is off":"the window is seen again");was=now;}if(FAILED(pr)){logf("present %08x reason %08x",pr,D->GetDeviceRemovedReason());if(pr==DXGI_ERROR_DEVICE_REMOVED||pr==DXGI_ERROR_DEVICE_RESET||pr==DXGI_ERROR_DEVICE_HUNG)lost();}QueryPerformanceCounter(&t1);cpums=(float)((t1.QuadPart-t0.QuadPart)*1000./qf.QuadPart);}
#ifdef _WIN32
static IWICImagingFactory*wic(){static IWICImagingFactory*f=0;if(!f)CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f));return f;}
#include "win/colours.h"
/// The colours of a picture as sRGB, when it carries a colour profile of its own: a photo of an iPhone or iPad does (Display P3), and is paler than it was without this. 0: nothing to do, `from` is right as it is. Android's own reader does the same by itself.
static IWICBitmapSource*trueColour(IWICBitmapFrameDecode*fr,IWICBitmapSource*from){UINT n=0;if(FAILED(fr->GetColorContexts(0,0,&n))||!n||n>16)return 0;std::vector<IWICColorContext*>v(n,(IWICColorContext*)0);bool ok=true;Colours o;for(auto&c:v)ok=SUCCEEDED(wic()->CreateColorContext(&c))&&ok;
 IWICColorContext*its=0,*srgb=0;UINT got=0;if(ok&&SUCCEEDED(fr->GetColorContexts(n,v.data(),&got)))for(UINT i=0;i<got&&i<n&&!its;i++){WICColorContextType t;UINT k=0;if(FAILED(v[i]->GetType(&t))||t!=WICColorContextProfile||FAILED(v[i]->GetProfileBytes(0,0,&k))||k<128||k>1u<<24)continue;
  std::vector<uint8_t>b(k);if(SUCCEEDED(v[i]->GetProfileBytes(k,b.data(),&k))&&!memcmp(&b[16],"RGB ",4)){its=v[i];readProfile(o,b.data(),std::min((size_t)k,b.size()));}} // not one for grey or for ink: the pixels are red, green and blue by then
 // The usual kind is worked out here: Windows' own colour engine leaves some of them as they are. That one is for profiles with tables.
 if(its&&o.known){for(auto&c:v)SAFE(c);if(!o.on)return 0;IWICFormatConverter*c=0;IWICBitmap*q=0;IWICBitmapLock*l=0;UINT w=0,h=0,s=0,m=0;BYTE*p=0;bool did=SUCCEEDED(wic()->CreateFormatConverter(&c))&&SUCCEEDED(c->Initialize(from,GUID_WICPixelFormat32bppPRGBA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(wic()->CreateBitmapFromSource(c,WICBitmapCacheOnLoad,&q))&&SUCCEEDED(q->GetSize(&w,&h));
  if(did){WICRect r={0,0,(INT)w,(INT)h};did=SUCCEEDED(q->Lock(&r,WICBitmapLockRead|WICBitmapLockWrite,&l))&&SUCCEEDED(l->GetStride(&s))&&SUCCEEDED(l->GetDataPointer(&m,&p));if(did)for(UINT y=0;y<h&&(size_t)y*s+w*4<=m;y++)toSrgb(o,p+(size_t)y*s,w*4);SAFE(l);}
  SAFE(c);if(!did)SAFE(q);return q;}
 IWICFormatConverter*cv=0;IWICColorTransform*tr=0;IWICBitmap*was=0,*now=0;const WICPixelFormatGUID F=GUID_WICPixelFormat32bppBGRA;
 ok=its&&SUCCEEDED(wic()->CreateColorContext(&srgb))&&SUCCEEDED(srgb->InitializeFromExifColorSpace(1))&&SUCCEEDED(wic()->CreateFormatConverter(&cv))&&SUCCEEDED(cv->Initialize(from,F,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(wic()->CreateBitmapFromSource(cv,WICBitmapCacheOnLoad,&was))
  &&SUCCEEDED(wic()->CreateColorTransformer(&tr))&&SUCCEEDED(tr->Initialize(was,its,srgb,F))&&SUCCEEDED(wic()->CreateBitmapFromSource(tr,WICBitmapCacheOnLoad,&now));
 // What was see-through stays so, whatever the colour engine does with it.
 if(ok){UINT w=0,h=0;was->GetSize(&w,&h);WICRect r={0,0,(INT)w,(INT)h};IWICBitmapLock*a=0,*b=0;UINT an=0,bn=0,as=0,bs=0;BYTE*ap=0,*bp=0;ok=SUCCEEDED(was->Lock(&r,WICBitmapLockRead,&a))&&SUCCEEDED(now->Lock(&r,WICBitmapLockWrite,&b))&&SUCCEEDED(a->GetStride(&as))&&SUCCEEDED(b->GetStride(&bs))&&SUCCEEDED(a->GetDataPointer(&an,&ap))&&SUCCEEDED(b->GetDataPointer(&bn,&bp));
  if(ok)for(UINT y=0;y<h;y++)for(UINT x=0;x<w;x++)bp[(size_t)y*bs+x*4+3]=ap[(size_t)y*as+x*4+3];SAFE(a);SAFE(b);}
 if(!ok)SAFE(now);SAFE(tr);SAFE(was);SAFE(cv);SAFE(srgb);for(auto&c:v)SAFE(c);return now;}
/// What to make smaller. A picture with cover or a palette first becomes colour times cover, as on the iPad: otherwise the colour hidden in its empty
/// parts bleeds into the edges. Others stay as they are: a large JPG is read faster that way. The caller lets go of it.
static IWICBitmapSource*covered(IWICBitmapFrameDecode*fr){WICPixelFormatGUID g;if(!fr||FAILED(fr->GetPixelFormat(&g)))return 0;for(const GUID*k:{&GUID_WICPixelFormat24bppBGR,&GUID_WICPixelFormat24bppRGB,&GUID_WICPixelFormat32bppBGR,&GUID_WICPixelFormat8bppGray})if(IsEqualGUID(g,*k)){fr->AddRef();return fr;}
 IWICFormatConverter*c=0;if(FAILED(wic()->CreateFormatConverter(&c)))return 0;if(FAILED(c->Initialize(fr,GUID_WICPixelFormat32bppPRGBA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom)))SAFE(c);return c;}
/// Saves a finished picture, straight colour. As a JPG when quality is above 0; dpi 0 leaves the print size unsaid.
static int savePng(const std::wstring&path,ID3D11Texture2D*from,UINT w,UINT h,float dpi=0,float quality=0){
 int ok=0;if(ID3D11Texture2D*t=from?staged(w,h):0){C->CopyResource(t,from);ok=packed(path,t,w,h,dpi,quality);SAFE(t);}
 return ok;}
#else
static int savePng(const std::string&path,ID3D11Texture2D*from,UINT w,UINT h,float dpi=0,float quality=0);
#include "android/large.h"
#endif
API int32_t ds_export(const uint8_t*p,size_t n,uint32_t w,uint32_t h,const float*o,size_t m9){lendBack(true);
#ifndef _WIN32
 if(glGone){fileStop();return 0;} // no graphics: an empty picture would be written, as if all went well
#endif
 if(!w||!h||w>8192||h>8192||m9<9)return 0;if(m9>9&&o[9]>1)return screenTo(wide(p,n),w,h,o,o[7]);ready(true);struct File{File(){toFile=true;}~File(){toFile=false;}}file;auto path=wide(p,n);UINT ow=tw,oh=th,oms=ms;if((uint64_t)w*h>16000000ull)ms=std::min(ms,4u);DsFrame f=lf;float s=w/o[2],t=h/o[3];float m[6]={s,0,-o[0]*s,0,t,-o[1]*t};memcpy(f.m,m,24);f.w=(float)w;f.h=(float)h;f.grid=0;f.photo_a=0;f.bg[3]=1;if(o[4]>0)f.bg[3]=f.paper=0;if(o[8]>0)f.sheet[1]=0;
 std::vector<DsLayer>v(ll);if(o[5]>=0)for(size_t i=0,base=0;i<v.size();i++){if(!v[i].clip)base=i;if(i==(size_t)o[5]){v[i].visible=1;if(v[i].clip&&base<i)v[base].visible=2;}else v[i].visible=0;}if(m9>11&&o[11]>0)for(auto&e:v){e.opacity=1;e.blend=0;if(o[11]<2){e.clip=0;if(e.visible==2)e.visible=0;}}/* a layer for a file with layers: that says itself how strong it is and what it stays within; 2: within the one below it here already */
 // In steps, as on the iPad. The app lays out its panel before it asks for a step and shows it after, so the panel is on the screen only when the first (2) has been answered
 // without painting: painting takes a while in one go. The (2) after that paints, and the file is written while the app goes on.
 const bool steps=m9>10&&o[10]>0;if(steps){static bool said;int at=2;if(o[10]>1){at=fileOn();if(at<0&&!said){said=true;at=2;}}else said=false;if(at>=0){ms=oms;tw=ow;th=oh;return at;}}
 hiddenAside();fileGone();bool ok=false;const bool was=torn;filePaints=true;int32_t going=0; // the answer when the file is still being written
#ifdef _WIN32
 ID3D11Texture2D*all=staged(w,h);UINT band=bandOf(w,h,v);
 // What did not fit is tried again in smaller bands. A picture that misses something is never written.
 while(all&&!ok){const UINT tall=std::min(h,band+2*BAND_RIM);scant=torn=false;tw=w;th=tall;texs();
  for(UINT y=0;y<h&&!scant&&!torn;y+=band){const UINT rows=std::min(band,h-y),top=std::min(y>BAND_RIM?y-BAND_RIM:0,h-tall);DsFrame g=f;g.m[5]-=top;g.h=(float)tall;stamp++;int a=scene(&g,v.data(),v.size(),ld.data(),ld.size(),true);if(scant||torn)break;D3D11_BOX b={0,y-top,0,w,y-top+rows,1};C->CopySubresourceRegion(all,0,0,y,0,acT[a],0,&b);C->Flush();}
  const bool gone=FAILED(D->GetDeviceRemovedReason());ok=!scant&&!torn&&!gone;fileGone();if(ok)break;logf("picture %ux%u in bands of %u failed",w,h,band);carries.clear();basesGone(0);/* a smudge worked out without what lies under it, or that itself with something missing, would be taken for good the next time, also by the screen */if(gone||band<=256)break;band=std::max(256u,std::min(band/2,2048u));}
 if(ok&&steps)ok=(going=fileOut(path,all,w,h,o[6],o[7]))>0;else if(ok)ok=packed(path,all,w,h,o[6],o[7]);if(!going)SAFE(all);
#else
 if(ID3D11Texture2D*all=large(f,v,w,h)){ok=steps?(going=fileOut(path,all,w,h,o[6],o[7]))>0:savePng(path,all,w,h,o[6],o[7]);SAFE(all);}
#endif
 filePaints=scant=false;torn=was;ms=oms;tw=th=0;return going?going:ok;}
// Pieces of the drawing for the vector export. The next ds_frame makes its own pictures again, because tw and th differ from the window or are 0.
API int32_t ds_hands(void){return 3|256|512;} // see native/win/hand.h; 256: only moving, turning and resizing; 512: takes what lies over it as well
#include "win/pieces.h"
/// An export can take minutes without anybody touching the PC: meanwhile it does not go to sleep. A tablet never does while the app is open.
API void ds_exporting(uint32_t on){lendBack(true);if(!on)fileStop();
#ifdef _WIN32
 SetThreadExecutionState(ES_CONTINUOUS|(on?ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED:0));
#else
 // As on the iPad: what only helps the screen makes room when an export begins.
 if(on&&!exporting)widesGone();
 exporting=on!=0;
#endif
}
#ifdef _WIN32
API int32_t ds_texture(const uint8_t*p,size_t n){if(!n){weave();return 1;}std::wstring path=wide(p,n);IWICBitmapDecoder*de=0;if(!wic()||FAILED(wic()->CreateDecoderFromFilename(path.c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&de)))return 0;IWICBitmapFrameDecode*fr=0;IWICBitmapScaler*sc=0;IWICFormatConverter*cv=0;de->GetFrame(0,&fr);wic()->CreateBitmapScaler(&sc);wic()->CreateFormatConverter(&cv);int ok=0;const UINT z=1024;
 IWICBitmapSource*tc=0,*in=covered(fr);if(in&&SUCCEEDED(sc->Initialize(in,z,z,WICBitmapInterpolationModeFant))&&((tc=trueColour(fr,sc)),true)&&SUCCEEDED(cv->Initialize(tc?tc:sc,GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))){std::vector<uint8_t>b(z*z*4);if(SUCCEEDED(cv->CopyPixels(0,z*4,(UINT)b.size(),b.data()))){grain(b.data(),z);ok=1;}}SAFE(in);SAFE(tc);SAFE(cv);SAFE(sc);SAFE(fr);SAFE(de);return ok;}
/// Cameras note which way up they were held.
static WICBitmapTransformOptions upright(IWICBitmapFrameDecode*fr){int way=1;IWICMetadataQueryReader*mq=0;if(fr&&SUCCEEDED(fr->GetMetadataQueryReader(&mq))){for(const wchar_t*k:{L"/app1/ifd/{ushort=274}",L"/ifd/{ushort=274}"}){PROPVARIANT v;PropVariantInit(&v);if(SUCCEEDED(mq->GetMetadataByName(k,&v))&&v.vt==VT_UI2){way=v.uiVal;PropVariantClear(&v);break;}PropVariantClear(&v);}SAFE(mq);}
 static const int T[9]={0,0,8,2,16,17,1,19,3};int turn=way>=1&&way<=8?T[way]:0;if(way==5)turn=WICBitmapTransformRotate270|WICBitmapTransformFlipHorizontal;if(way==7)turn=WICBitmapTransformRotate90|WICBitmapTransformFlipHorizontal;return(WICBitmapTransformOptions)turn;}
#endif
API int32_t ds_sheet(uint32_t w,uint32_t h,const uint8_t*px,size_t n){SAFE(sheetV);sheetG++;if(!w)return 1;if(w>4096||h>4096||n<(size_t)w*h*4)return 0;D3D11_TEXTURE2D_DESC d={w,h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t=0;if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->UpdateSubresource(t,0,0,px,w*4,0);D->CreateShaderResourceView(t,0,&sheetV);SAFE(t);if(!sheetV)return 0;C->GenerateMips(sheetV);return 1;}
#ifdef _WIN32
/// A picture file as a texture, upright, its longer side at most `most` pixels.
static int32_t picture(const uint8_t*p,size_t n,float most,ID3D11ShaderResourceView*&phV,float*o){SAFE(phV);if(!n||!wic())return 0;IWICBitmapDecoder*de=0;if(FAILED(wic()->CreateDecoderFromFilename(wide(p,n).c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&de)))return 0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*cv=0;IWICBitmapScaler*sc=0;IWICBitmapFlipRotator*ro=0;UINT w=0,h=0;int ok=0;de->GetFrame(0,&fr);if(fr)fr->GetSize(&w,&h);
 if(w&&h){float k=std::min(1.f,most/std::max(w,h));w=std::max(1u,(UINT)(w*k+.5f));h=std::max(1u,(UINT)(h*k+.5f));wic()->CreateFormatConverter(&cv);wic()->CreateBitmapScaler(&sc);wic()->CreateBitmapFlipRotator(&ro);IWICBitmap*bm=0;IWICBitmapSource*tc=0,*in=covered(fr);
  if(in&&SUCCEEDED(sc->Initialize(in,w,h,WICBitmapInterpolationModeFant))&&((tc=trueColour(fr,sc)),true)&&SUCCEEDED(cv->Initialize(tc?tc:sc,GUID_WICPixelFormat32bppPRGBA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(wic()->CreateBitmapFromSource(cv,WICBitmapCacheOnLoad,&bm))&&SUCCEEDED(ro->Initialize(bm,upright(fr)))){ro->GetSize(&w,&h);std::vector<uint8_t>b((size_t)w*h*4);
   if(SUCCEEDED(ro->CopyPixels(0,w*4,(UINT)b.size(),b.data()))){D3D11_TEXTURE2D_DESC d={w,h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t=0;if(SUCCEEDED(D->CreateTexture2D(&d,0,&t))){C->UpdateSubresource(t,0,0,b.data(),w*4,0);D->CreateShaderResourceView(t,0,&phV);if(phV){C->GenerateMips(phV);o[0]=(float)w;o[1]=(float)h;ok=1;}SAFE(t);}}}SAFE(bm);SAFE(in);SAFE(tc);}
 SAFE(ro);SAFE(cv);SAFE(sc);SAFE(fr);SAFE(de);return ok;}
#else
static int32_t picture(const uint8_t*p,size_t n,float most,ID3D11ShaderResourceView*&phV,float*o);
#endif
API int32_t ds_photo(const uint8_t*p,size_t n,float*o,size_t m){photoG++;if(m<2){SAFE(phV);return 0;}return picture(p,n,2048,phV,o);}
/// Here a picture is read while the app waits, also when it said nobody does (65536): on Android see android/previews.h.
API int32_t ds_pic(uint32_t sl,const uint8_t*p,size_t n){const float most=sl&131072?4096.f:sl&65536?640.f:1024.f;sl&=65535;if(sl>255)return 0;if(picV.size()<=sl)picV.resize(sl+1,0);float z[2];return picture(p,n,most,picV[sl],z)?(int32_t)z[0]<<16|(int32_t)z[1]:0;}
#ifdef _WIN32
API int32_t ds_put(const uint8_t*p,size_t n,const uint8_t*d,size_t m){(void)p;(void)n;(void)d;(void)m;return -1;} // every file can be written the plain way here
API int32_t ds_grey(const uint8_t*p,size_t n,uint32_t most,uint8_t*o,size_t m,float*z,size_t k){if(k<2||most<8||most>4096||!wic())return 0;IWICBitmapDecoder*de=0;if(FAILED(wic()->CreateDecoderFromFilename(wide(p,n).c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&de)))return 0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*cv=0;IWICBitmapScaler*sc=0;IWICBitmapFlipRotator*ro=0;IWICBitmap*bm=0;UINT w=0,h=0;int ok=0;de->GetFrame(0,&fr);if(fr)fr->GetSize(&w,&h);wic()->CreateFormatConverter(&cv);wic()->CreateBitmapScaler(&sc);wic()->CreateBitmapFlipRotator(&ro);
 if(w&&h&&sc&&cv&&ro){float q=std::min(1.f,(float)most/std::max(w,h));w=std::max(1u,(UINT)(w*q+.5f));h=std::max(1u,(UINT)(h*q+.5f));
  if(SUCCEEDED(cv->Initialize(fr,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(sc->Initialize(cv,w,h,WICBitmapInterpolationModeFant))&&SUCCEEDED(wic()->CreateBitmapFromSource(sc,WICBitmapCacheOnLoad,&bm))&&SUCCEEDED(ro->Initialize(bm,upright(fr)))&&SUCCEEDED(ro->GetSize(&w,&h))&&(size_t)w*h<=m){std::vector<uint8_t>b((size_t)w*h*4);
   if(SUCCEEDED(ro->CopyPixels(0,w*4,(UINT)b.size(),b.data()))){for(size_t i=0;i<(size_t)w*h;i++){const uint8_t*c=&b[i*4];o[i]=greyOf(c);}z[0]=(float)w;z[1]=(float)h;ok=1;}}}
 SAFE(ro);SAFE(bm);SAFE(sc);SAFE(cv);SAFE(fr);SAFE(de);return ok;}
API int32_t ds_image(uint32_t kind,const uint8_t*p,size_t n,uint8_t*o,size_t m){const UINT z=512;if(m<z*z||!wic())return 0;IWICBitmapDecoder*de=0;if(FAILED(wic()->CreateDecoderFromFilename(wide(p,n).c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&de)))return 0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*cv=0;IWICBitmapScaler*sc=0;IWICBitmapFlipRotator*ro=0;IWICBitmap*bm=0;UINT w=0,h=0;int ok=0;de->GetFrame(0,&fr);if(fr)fr->GetSize(&w,&h);wic()->CreateFormatConverter(&cv);wic()->CreateBitmapScaler(&sc);wic()->CreateBitmapFlipRotator(&ro);
 if(w&&h&&sc&&cv&&ro){float k=kind?(float)z/std::min(w,h):(float)z/std::max(w,h);w=std::max(1u,(UINT)(w*k+.5f));h=std::max(1u,(UINT)(h*k+.5f));
  if((uint64_t)w*h<=1u<<26&&SUCCEEDED(cv->Initialize(fr,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(sc->Initialize(cv,w,h,WICBitmapInterpolationModeFant))&&SUCCEEDED(wic()->CreateBitmapFromSource(sc,WICBitmapCacheOnLoad,&bm))&&SUCCEEDED(ro->Initialize(bm,upright(fr)))&&SUCCEEDED(ro->GetSize(&w,&h))){std::vector<uint8_t>b((size_t)w*h*4);
   if(SUCCEEDED(ro->CopyPixels(0,w*4,(UINT)b.size(),b.data()))){int ox=((int)w-(int)z)/2,oy=((int)h-(int)z)/2;
    for(int y=0;y<(int)z;y++)for(int x=0;x<(int)z;x++){int sx=x+ox,sy=y+oy;o[y*z+x]=sx>=0&&sy>=0&&sx<(int)w&&sy<(int)h?greyOf(&b[((size_t)sy*w+sx)*4]):255;}ok=1;}}}
 SAFE(ro);SAFE(bm);SAFE(sc);SAFE(cv);SAFE(fr);SAFE(de);return ok;}
API int64_t ds_shader(const uint8_t*s,size_t n,uint8_t*e,size_t m){std::string err;shadeWait(0);if(brushPS(std::string((char*)s,n),&err)){if(shadeDone(1))shadeWrite();return 0;}size_t k=std::min(m,err.size());memcpy(e,err.data(),k);return(int64_t)k;}
#ifdef _WIN32
#include "win/previews.h"
#endif
/// A folder, for backups or an export. It can be on a drive of the network or of a cloud program.
static int64_t pickFolder(uint8_t*o,size_t n){lostHands();mouseHeld=false;IFileOpenDialog*d=0;IShellItem*i=0;PWSTR p=0;int64_t r=0;DWORD f=0;if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,0,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return 0;
 if(SUCCEEDED(d->GetOptions(&f))&&SUCCEEDED(d->SetOptions(f|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_NOCHANGEDIR))&&SUCCEEDED(d->SetTitle(L"Choose a folder"))&&d->Show(W)==S_OK&&SUCCEEDED(d->GetResult(&i))&&SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH,&p))&&p)r=narrow(spelled(p).c_str(),o,n);
 CoTaskMemFree(p);SAFE(i);SAFE(d);return r;}
API int32_t ds_backup(uint32_t,const uint8_t*,size_t,const uint8_t*,size_t){return -1;} // here a folder is a folder
API int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){if(testCopy()){wchar_t e[MAX_PATH];if(GetEnvironmentVariableW(L"DS_DIALOG",e,MAX_PATH))return narrow(spelled(e).c_str(),o,n);if(script)return 0;}if(k==14)return pickFolder(o,n);wchar_t b[MAX_PATH*2]=L"";static const wchar_t*F[]={L"Drawslop document\0*.slop\0",L"Drawslop document\0*.slop\0",L"SVG\0*.svg\0",L"PNG image\0*.png\0",L"SVG artwork\0*.svg\0",L"Images\0*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.jfif;*.gif;*.webp;*.heic;*.heif;*.avif\0",L"Drawslop brush\0*.slopbrush\0",L"Brushes and artwork\0*.brushset;*.brush;*.brushlibrary;*.abr;*.slopbrush;*.ai;*.svg\0",L"PDF\0*.pdf\0",L"JPG image\0*.jpg\0",L"Illustrator\0*.ai\0",L"Photoshop\0*.psd\0",L"Fonts\0*.ttf;*.otf;*.ttc;*.otc\0",L"Palettes\0*.ase;*.aco;*.act;*.gpl;*.swatches;*.hex;*.pal;*.txt\0"};static const wchar_t*X[]={L"slop",L"slop",L"svg",L"png",L"svg",L"png",L"slopbrush",L"slopbrush",L"pdf",L"jpg",L"ai",L"psd",L"ttf",L"ase"};
 k=std::min(k,13u);bool save=k==0||k==2||k==3||k==6||(k>=8&&k<12);if(save){size_t z=0;while(z<n&&o[z])z++;std::wstring q=z?wide(o,z):L"Untitled";for(auto&c:q)if(wcschr(L"<>:\"/\\|?*",c)||c<32)c=L'-';if(q.size()>200)q.resize(q[199]>=0xD800&&q[199]<0xDC00?199:200);q+=L".";q+=X[k];/* said in full: of "v1.2" Windows takes the 2 for the ending */wcscpy_s(b,q.c_str());}lostHands();mouseHeld=false;/* the window hears nothing while the dialog is up: a finger that lifts then would count as down for good. The iPad takes touches away as well */OPENFILENAMEW f={sizeof f};f.hwndOwner=W;f.lpstrFilter=F[k];f.lpstrDefExt=X[k];f.lpstrFile=b;f.nMaxFile=MAX_PATH*2;f.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);if(!(save?GetSaveFileNameW(&f):GetOpenFileNameW(&f)))return 0;std::wstring q=b;
 // Another ending than what is in it: the right one goes behind it, as on the iPad. Nobody was asked about that name yet.
 if(save){size_t z=q.find_last_of(L".\\/");std::wstring e=z!=std::wstring::npos&&q[z]==L'.'?q.substr(z+1):L"";if(_wcsicmp(e.c_str(),X[k])&&!(k==9&&!_wcsicmp(e.c_str(),L"jpeg"))){q+=L".";q+=X[k];if(GetFileAttributesW(q.c_str())!=INVALID_FILE_ATTRIBUTES&&MessageBoxW(W,(q.substr(q.find_last_of(L"\\/")+1)+L" already exists.\nDo you want to replace it?").c_str(),L"Drawslop",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return 0;}}
 return narrow(spelled(q).c_str(),o,n);}
API void ds_reveal(const uint8_t*p,size_t n){std::wstring a=L"\""+wide(p,n)+L"\"";ShellExecuteW(W,L"open",L"notepad.exe",a.c_str(),0,SW_SHOW);}
API int32_t ds_share(const uint8_t*p,size_t n){if(!n)return 0;std::wstring a=wide(p,n);for(auto&c:a)if(c==L'/')c=L'\\';a=L"/select,\""+a+L"\"";ShellExecuteW(W,L"open",L"explorer.exe",a.c_str(),0,SW_SHOW);return 0;}
/// What a file brings is only painted in the round after something happened, so something does (14), as on Android.
API int64_t ds_opened(uint8_t*o,size_t n){while(!asked.empty()){std::wstring a=asked.front();asked.erase(asked.begin());if(int64_t r=narrow(spelled(a).c_str(),o,n)){if(!script)push(14,0,0,0,0,0,0);return r;}}return 0;}
#include "win/clip.h"
#include "win/crash.h"
#include "win/update.h"
#include "win/left.h"
/// The folder of the app, asked for more than once and decided once: it must not become another one while the app runs.
static std::wstring ownFolder(){auto in=[](const KNOWNFOLDERID&k){PWSTR p=0;std::wstring s;if(SUCCEEDED(SHGetKnownFolderPath(k,KF_FLAG_DONT_VERIFY,0,&p))&&p)s=std::wstring(p)+(testCopy()?L"\\Drawslop-test":L"\\Drawslop");CoTaskMemFree(p);return s;};std::wstring s=in(FOLDERID_Documents);if(testCopy()){wchar_t e[MAX_PATH];if(GetEnvironmentVariableW(L"DS_DATA",e,MAX_PATH))s=e;}
 else{wchar_t me[MAX_PATH]=L"";GetModuleFileNameW(0,me,MAX_PATH);auto is=[](const std::wstring&d){return GetFileAttributesW(d.c_str())!=INVALID_FILE_ATTRIBUTES;};if(wcsstr(me,L"-test")&&!is(s)&&is(s+L"-test"))s+=L"-test";} // "jan-test" drew with an older version, which put everything there: it stays in use, or the drawings would seem gone
 auto place=[](const std::wstring&d){if(d.empty())return false;CreateDirectoryW(d.c_str(),0);DWORD a=GetFileAttributesW(d.c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);};
 // Documents on a drive that is not connected: without a folder nothing could be saved, and nobody would know. On this computer itself there always is one.
 if(!place(s)){std::wstring l=in(FOLDERID_LocalAppData);if(!l.empty())CreateDirectoryW(l.c_str(),0);l+=L"\\Drawings";const bool ok=l.size()>9&&place(l);logf("no way to %ls, now %ls",s.c_str(),ok?l.c_str():L"nowhere");
  if(!script)MessageBoxW(0,((ok?L"Drawslop can't reach your Documents folder. Is a drive or network not connected?\n\nUntil it is back, your drawings are kept here:\n"+l:L"Drawslop can't reach a folder to keep your drawings in. What you draw now can only be kept with Save as.")+(s.empty()?L"":L"\n\nIt could not reach:\n"+s)).c_str(),L"Drawslop",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
  if(!ok)return L"";s=l;}
 for(auto&c:s)if(c=='\\')c='/';return s;}
API int64_t ds_datadir(uint8_t*o,size_t n){static const std::wstring s=ownFolder();if(s.empty())return 0;home=s;boxStart(s);return narrow(s.c_str(),o,n);}
API int64_t ds_files(const uint8_t*p,size_t n,uint8_t*o,size_t m){WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((wide(p,n)+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return 0;std::vector<std::wstring>v;do{if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))v.push_back(f.cFileName);}while(FindNextFileW(h,&f));FindClose(h);std::sort(v.begin(),v.end());std::wstring s;for(auto&q:v){s+=q;s+=L"\n";}return narrow(s.c_str(),o,m);}
API uint64_t ds_mtime(const uint8_t*p,size_t n){WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(wide(p,n).c_str(),GetFileExInfoStandard,&a))return 0;return((uint64_t)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime;}
API void ds_cursor(uint32_t k){static uint32_t l=99;if(k==l)return;l=k;cur=k==1?0:LoadCursor(0,k==2?IDC_SIZEALL:k==3?IDC_HAND:k==4?IDC_CROSS:IDC_ARROW);SetCursor(cur);}
/// Returns 1 where there is such a thing as a window to make full screen; 0 tells the app to hide its interface instead.
API int32_t ds_fullscreen(void){DWORD s=GetWindowLongW(W,GWL_STYLE);if(!full){MONITORINFO mi={sizeof mi};GetWindowPlacement(W,&wp0);GetMonitorInfoW(MonitorFromWindow(W,MONITOR_DEFAULTTOPRIMARY),&mi);SetWindowLongW(W,GWL_STYLE,s&~(WS_OVERLAPPEDWINDOW|WS_MAXIMIZE)); /* one that still counts as filling the screen would not be put back right */ RECT r=mi.rcMonitor;SetWindowPos(W,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_NOOWNERZORDER);full=true;}else{full=false;SetWindowLongW(W,GWL_STYLE,s|WS_OVERLAPPEDWINDOW);SetWindowPlacement(W,&wp0);SetWindowPos(W,0,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}return 1;}
API void ds_typing(uint32_t on){letters(on!=0);static bool up;if(on&&lastDev)glassKeys(up=true);else if(!on&&up)glassKeys(up=false);} // text always comes as events of kind 13
/// One line in the log for every export: what it was, how long it took, how large the file is. Without a name one begins.
API void ds_export_log(const uint8_t*p,size_t n,const uint8_t*path,size_t m){static double from;LARGE_INTEGER q;QueryPerformanceCounter(&q);double now=(double)q.QuadPart/qf.QuadPart;if(!n){from=now;return;}WIN32_FILE_ATTRIBUTE_DATA a={};if(m)GetFileAttributesExW(wide(path,m).c_str(),GetFileExInfoStandard,&a);logf("export %.*s: %.2f s, %.2f MB file",(int)n,(const char*)p,now-from,(a.nFileSizeHigh*4294967296.+a.nFileSizeLow)/1e6);}
API float ds_painted(void){return partPainted;}
API void ds_menu(uint32_t,uint32_t,uint32_t){}
API int64_t ds_key_name(uint32_t k,uint8_t*o,size_t n){const wchar_t s[2]={signOn(k),0};return s[0]>32?narrow(s,o,n):0;}
API void ds_title(const uint8_t*p,size_t n){SetWindowTextW(W,wide(p,n).c_str());}
// ---- Test script, one step per line, as in host_ios.mm: "kind dev id flags x y p [key [tilt x, tilt y[, turned], in degrees]]", "wait MS", "snap FILE", "stat NAME"; and "size W H DPI" for a new window size, "lost" for a graphics card that went away.
#include <psapi.h>
static double left_;static std::vector<double>cpuT,gpuT,wayT;
static double tick(){LARGE_INTEGER q;QueryPerformanceCounter(&q);return q.QuadPart*1000./qf.QuadPart;}
static double inFrame(){static const bool on=getenv("DS_REAL")!=0;return on&&left_>0?std::max(0.,tick()-left_):0;}
/// Work per frame since the last "stat": time in the app, on the GPU, and from leaving the app until the picture is there; and the memory in use now.
static void stat(const char*n){for(auto*v:{&cpuT,&gpuT,&wayT}){std::sort(v->begin(),v->end());double q=0;for(double x:*v)q+=x;size_t k=v->size();logf("%s %s: %zu frames, mean %.2f, 95%% %.2f, worst %.2f ms",n,v==&cpuT?"cpu":v==&gpuT?"gpu":"until shown",k,k?q/k:0,k?(*v)[k*95/100]:0,k?v->back():0);v->clear();}
 PROCESS_MEMORY_COUNTERS_EX m={sizeof m};K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);double vm=0;IDXGIDevice*x=0;if(SUCCEEDED(D->QueryInterface(&x))){IDXGIAdapter*a=0;x->GetAdapter(&a);IDXGIAdapter3*a3=0;if(a&&SUCCEEDED(a->QueryInterface(&a3))){DXGI_QUERY_VIDEO_MEMORY_INFO i={};a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&i);vm=i.CurrentUsage/1048576.;}SAFE(a3);SAFE(a);SAFE(x);}logf("%s memory: %.0f MB, on the GPU %.0f MB",n,m.PrivateUsage/1048576.,vm);int all=0,parts=0,wides=0;double mb=0;for(int t=0;t<MAXL;t++){if(wide_[t].t)wides++;if(!lyT[t])continue;D3D11_TEXTURE2D_DESC d;lyT[t]->GetDesc(&d);all++;parts+=isPart(t);mb+=(double)d.Width*d.Height*16/3/1048576;}logf("%s layers: %d pictures, %.0f MB, %d of them only a part; %d put aside",n,all,mb,parts,wides);}
static bool scripted(DsEv*o,int64_t&got){static double hold;static ID3D11Query*done;struct L{~L(){left_=tick();}}lv;got=0;
 if(shown){shown=false;cpuT.push_back(tick()-left_);if(!done){D3D11_QUERY_DESC q={D3D11_QUERY_EVENT,0};D->CreateQuery(&q,&done);}if(done){C->End(done);while(C->GetData(done,0,0,0)==S_FALSE)YieldProcessor();}wayT.push_back(tick()-left_-cpuT.back());if(gpuNow>0){gpuT.push_back(gpuNow);gpuNow=0;}}
 QueryPerformanceCounter(&woke);clock_+=8;q0.QuadPart=(LONGLONG)((tick()-clock_)/1000*qf.QuadPart);if(hold>clock_)return true;char b[512];
 // The script begins once the drawing is open and painted, as in host_ios.mm: its clock runs ahead of that. DS_EARLY=1 begins at once.
 {static bool go=GetEnvironmentVariableW(L"DS_EARLY",0,0)>0,came=false;static const double from=tick();if(!go){came|=opening;bool late=tick()-from>120000;if((!came||opening)&&!late){Sleep(1);return true;}go=true;logf(late?"SCRIPT begins although the drawing is NOT OPEN":"SCRIPT begins, the drawing is open and painted");}}
 while(fgets(b,sizeof b,script)){DsEv e={};char f[400];float t;UINT w,h;if(sscanf_s(b,"wait %f",&t)==1){hold=clock_+t;return true;}if(sscanf_s(b,"stat %399s",f,(unsigned)sizeof f)==1){stat(f);continue;}
  if(sscanf_s(b,"snap %399[^\r\n]",f,(unsigned)sizeof f)==1){if(!shotT||!savePng(wide((uint8_t*)f,strlen(f)),shotT,cw,ch))logf("snap failed");continue;}
  if(sscanf_s(b,"size %u %u %f",&w,&h,&t)==3){rescale(t);cw=w;ch=h;sized=true;e.kind=8;e.x=(float)w;e.y=(float)h;e.t=(uint32_t)clock_;o[0]=e;got=1;return true;}
  if(!strncmp(b,"lost",4)){lost();got=(int64_t)std::min<size_t>(Q.size(),1);if(got){o[0]=Q[0];Q.clear();}return true;}
  if(sscanf_s(b,"%u %u %u %u %f %f %f %u %f %f %f",&e.kind,&e.dev,&e.id,&e.flags,&e.x,&e.y,&e.p,&e.key,&e.tx,&e.ty,&e.tw)>=7){e.t=(uint32_t)clock_;o[0]=e;got=1;return true;}}
 got=-1;return true;}
#else
#ifdef __ANDROID__
#include "android/app.h"
#include "android/previews.h"
#else
#include "linux/app.h"
#include "linux/previews.h"
#endif
#endif
