// What hands do on Windows besides pen, finger and mouse on the page: one Drawslop at a time, files that are double-clicked or dropped, what happens
// when Windows takes something away, the title bar, a keyboard on the glass. Comes in after push() and before the window procedure of host_win.cpp.
#pragma once
#include "place.h"
#include <imm.h>
#pragma comment(lib,"imm32.lib")

// ---- one at a time
// Two of them would write the same autosave, and the last one to close would win. A second start hands its files to the first, brings that up, and ends.
static const ULONG_PTR ASK=0x504f4c53; // "SLOP": the kind of message that carries a file
static std::vector<std::wstring>asked; // files to open, in the order they came
static std::wstring home; // the folder of the app, as ds_datadir spells it
/// A path the way the app knows it. Files in its own folder begin with exactly what ds_datadir said, or a drawing of its own is taken for one from elsewhere and copied. A file has one spelling, however it came in.
static std::wstring spelled(std::wstring p){for(auto&c:p)if(c==L'\\')c=L'/';size_t k=home.size();if(k&&p.size()>k&&p[k]==L'/'&&CompareStringOrdinal(p.c_str(),(int)k,home.c_str(),(int)k,TRUE)==CSTR_EQUAL)return home+p.substr(k);
 if(p.compare(0,2,L"//")==0)for(auto&c:p)if(c==L'/')c=L'\\'; /* a folder on the network keeps the two backslashes it begins with */ return p;}
static bool known(const std::wstring&p){size_t d=p.find_last_of(L'.');if(d==std::wstring::npos)return false;std::wstring e=p.substr(d+1);static const wchar_t*K[]={L"slop",L"svg",L"ai",L"abr",L"slopbrush",L"brush",L"brushset",L"brushlibrary",L"png",L"jpg",L"jpeg",L"bmp",L"tif",L"tiff",L"jfif",L"gif",L"webp",L"heic",L"heif",L"avif"};for(auto k:K)if(!_wcsicmp(e.c_str(),k))return true;return false;}
static void ask(std::wstring p){if(p.empty()||p.size()>1000||!known(p)||asked.size()>63)return;DWORD a=GetFileAttributesW(p.c_str());if(a==INVALID_FILE_ATTRIBUTES||(a&FILE_ATTRIBUTE_DIRECTORY))return;asked.push_back(spelled(p));}
/// The files this program was started with, with their whole path: the one that is running has another folder at hand.
static std::vector<std::wstring>given(){std::vector<std::wstring>o;int c=0;LPWSTR*v=CommandLineToArgvW(GetCommandLineW(),&c);if(!v)return o;for(int i=1;i<c;i++){wchar_t b[1024];DWORD k=GetFullPathNameW(v[i],1024,b,0);if(k&&k<1024&&known(b))o.push_back(b);}LocalFree(v);return o;}
/// Which Drawslop this is: the real one, or a test copy with the folder it works in. Only the same one counts as the same.
static std::wstring self(){wchar_t b[MAX_PATH]=L"";GetModuleFileNameW(0,b,MAX_PATH);std::wstring s=b;size_t a=s.find_last_of(L"\\/");s=s.substr(a==std::wstring::npos?0:a+1);a=s.find_last_of(L'.');if(a!=std::wstring::npos)s.resize(a);for(auto&c:s)c=(wchar_t)towlower(c);
 if(testCopy()){wchar_t d[MAX_PATH];if(GetEnvironmentVariableW(L"DS_DATA",d,MAX_PATH)){uint32_t h=2166136261u;for(wchar_t*q=d;*q;q++)h=(h^towlower(*q))*16777619u;s+=std::to_wstring(h);}}return s;}
static const wchar_t*className(){static std::wstring n=self()==L"drawslop"?L"Drawslop":L"Drawslop "+self();return n.c_str();}
static int lostBefore(){wchar_t e[8]=L"";DWORD k=GetEnvironmentVariableW(L"DS_LOST",e,8);return k&&k<8?_wtoi(e):0;}
/// The graphics card went away: whether to start again, see lost(). A new driver takes the card away twice, the second time soon after the start; four times in a row is no use.
static bool lostAgain(){int n=nowms()<20000?lostBefore()+1:1;if(n>3){logf("four times in a row: not started again");return false;}wchar_t e[8];swprintf_s(e,8,L"%d",n);SetEnvironmentVariableW(L"DS_LOST",e);return true;}
/// Started again by one that lost its card: a driver that goes away again and again gets a moment.
static void lostPause(){int n=lostBefore();if(n>1)Sleep((n-1)*2000);}
static void lost();
/// No graphics at the start: always 0, the answer of ds_open. The card may have gone away just now, as it does twice for a new driver: then once more. Else somebody is told, or the window would only flash up and be gone.
static int32_t noStart(){if(script||GetEnvironmentVariableW(L"DS_SHADERS",0,0)>0)return 0;const int k=lostBefore();if(k<3&&(k||(D&&FAILED(D->GetDeviceRemovedReason())))){lost();return 0;}
 if(!testCopy()){if(W){DestroyWindow(W);W=0;}/* empty, and its messages count on a card */MessageBoxW(0,L"Drawslop could not start: Windows gives it no graphics to draw with. Restart the PC, or install the newest driver of the graphics card, and try again. Your drawings are safe.",L"Drawslop",MB_ICONWARNING|MB_SETFOREGROUND);}return 0;}
/// False when another one runs already: that has the files now, and this one is to end without a window.
/// The first holds the mutex until it is gone. One that is closing still has its window for a while but hears nothing any more: then this one waits and takes its
/// place. So it goes when somebody opens Drawslop right after closing it, and when it starts itself again because the graphics card went away, see lost().
static bool firstOne(){if(script||GetEnvironmentVariableW(L"DS_SHADERS",0,0)>0)return true;auto first=[]{for(auto&p:given())ask(p);return true;};
 HANDLE m=CreateMutexW(0,TRUE,(L"Local\\Drawslop-"+self()).c_str());DWORD had=GetLastError(); // the handle stays open as long as this runs
 if(!m&&had==ERROR_ACCESS_DENIED)m=OpenMutexW(SYNCHRONIZE,FALSE,(L"Local\\Drawslop-"+self()).c_str());/* the other one was started as administrator: this one may not have all of its mutex, but it is there */else if(!m||had!=ERROR_ALREADY_EXISTS)return first();
 for(int i=0;i<300;i++){ // it may still be starting
  // The window first, only then the mutex: a version from before this one does not hold it.
  if(HWND o=FindWindowW(className(),0)){DWORD id=0;GetWindowThreadProcessId(o,&id);AllowSetForegroundWindow(id);auto v=given();v.push_back(L"");/* nothing to open: only come up */
   bool heard=true;DWORD why=0;for(auto&p:v){COPYDATASTRUCT c={ASK,(DWORD)((p.size()+1)*2),(void*)p.c_str()};DWORD_PTR r=0;SetLastError(0);/* a large drawing that opens can keep it busy: a minute, not the five seconds Windows allows */if(!SendMessageTimeoutW(o,WM_COPYDATA,0,(LPARAM)&c,SMTO_NORMAL,60000,&r)){why=GetLastError();heard=false;break;}if(!r){heard=false;break;}/* it closes, see closing */}
   if(heard)return false;if(why==ERROR_TIMEOUT||why==ERROR_ACCESS_DENIED)break;}
  if(!m){m=CreateMutexW(0,TRUE,(L"Local\\Drawslop-"+self()).c_str());had=GetLastError();if(m&&had!=ERROR_ALREADY_EXISTS)return first();/* the other one ended just now */}
  DWORD w=m?WaitForSingleObject(m,100):WAIT_FAILED;if(w==WAIT_FAILED)Sleep(100);if(w==WAIT_OBJECT_0||w==WAIT_ABANDONED)return first();}
 MessageBoxW(0,L"Drawslop is already open, but it does not answer. Wait a moment, or close it in Task Manager and start it again.",L"Drawslop",MB_ICONWARNING|MB_SETFOREGROUND);return false;}

// ---- the title bar goes with the interface
static void barColour(bool light){static int was=-1;if(was==(int)light)return;was=light;BOOL dark=!light;DwmSetWindowAttribute(W,20,&dark,4);COLORREF bar=light?RGB(0xf6,0xf6,0xf7):RGB(0x1c,0x1c,0x1f),ink=light?RGB(0x26,0x26,0x2a):RGB(0xec,0xec,0xee);DwmSetWindowAttribute(W,35,&bar,4);DwmSetWindowAttribute(W,36,&ink,4);}
/// The colour around the page tells which of the two interfaces is on.
static void follow(const float*desk){barColour(desk[0]+desk[1]+desk[2]>1.5f);}

static HMONITOR hzOf; // the screen whose pictures a second are known
#include "pace.h"

// ---- a keyboard on the glass
// Shown when the app wants text and nothing but a finger or pen is at hand. Windows shows its own for the fields of other programs, but these are drawn.
static uint32_t lastDev; // what touched the window last: 0 mouse, 1 pen, 2 finger
// The few things of WinRT it takes; its own headers are not in the build.
struct Inspect:IUnknown{virtual HRESULT STDMETHODCALLTYPE a(ULONG*,IID**)=0;virtual HRESULT STDMETHODCALLTYPE b(void**)=0;virtual HRESULT STDMETHODCALLTYPE c(int*)=0;};typedef struct WinText_*WinText;struct WinTextRoom{void*p[3];};
struct PaneInterop:Inspect{virtual HRESULT STDMETHODCALLTYPE GetForWindow(HWND,REFIID,void**)=0;};
struct Pane2:Inspect{virtual HRESULT STDMETHODCALLTYPE TryShow(unsigned char*)=0;virtual HRESULT STDMETHODCALLTYPE TryHide(unsigned char*)=0;};
static void glassKeys(bool on){typedef HRESULT(WINAPI*Make)(PCWSTR,UINT32,void*,WinText*);typedef HRESULT(WINAPI*Get)(WinText,REFIID,void**);static const IID INTEROP={0x75CF2C57,0x9195,0x4931,{0x83,0x32,0xF0,0xB4,0x09,0xE9,0x16,0xAF}},PANE2={0x8A6B3F26,0x7090,0x4793,{0x94,0x4C,0xC3,0xF2,0xCD,0xE2,0x62,0x76}};
 static bool tried;static Pane2*p;if(!tried){tried=true;HMODULE c=LoadLibraryW(L"combase.dll");Make mk=c?(Make)GetProcAddress(c,"WindowsCreateStringReference"):0;Get gt=c?(Get)GetProcAddress(c,"RoGetActivationFactory"):0;if(mk&&gt){static const wchar_t N[]=L"Windows.UI.ViewManagement.InputPane";WinTextRoom h;WinText s=0;PaneInterop*f=0;if(SUCCEEDED(mk(N,(UINT32)wcslen(N),&h,&s))&&SUCCEEDED(gt(s,INTEROP,(void**)&f))&&f){f->GetForWindow(W,PANE2,(void**)&p);f->Release();}}if(!p)logf("no keyboard on the glass");}
 unsigned char did=0;if(p){if(on)p->TryShow(&did);else p->TryHide(&did);}}

/// Pens, fingers and buttons that are down. When the graphics card goes away they are taken away first: a line then stays as far as it came.
static std::vector<std::pair<uint32_t,uint32_t>>downs;static void lifted(uint32_t id){downs.erase(std::remove_if(downs.begin(),downs.end(),[&](auto&d){return d.second==id;}),downs.end());}
/// how 256: the app itself has to stop, a line of a finger stays too.
static void lostHands(uint32_t how=0){auto v=downs;downs.clear();for(auto&d:v)push(11,d.first,d.second,how,0,0,0);}
// ---- keys
/// The number the app knows a key by, 0 for one it has no use for: that is left to Windows. The same keys as on the iPad, with Home and End for names.
/// The two that make a brush smaller and larger are [ and ]. Where a keyboard has other letters there, it is still the two keys right of P: by their names they would be apart, or the wrong way round.
static uint32_t keyOf(WPARAM w,LPARAM l){uint32_t k=(uint32_t)w,at=l>>16&0x1ff;HKL b=GetKeyboardLayout(0);auto letter=[&](UINT place){UINT v=MapVirtualKeyExW(place,MAPVK_VSC_TO_VK,b);return v>='A'&&v<='Z';};
 if(at&&k!=VK_PACKET&&k!=VK_PROCESSKEY&&MapVirtualKeyExW(VK_OEM_4,MAPVK_VK_TO_CHAR,b)!=L'['&&!letter(0x1a)&&!letter(0x1b)){if(at==0x1a)k=VK_OEM_4;else if(at==0x1b)k=VK_OEM_6;else if(k==VK_OEM_4||k==VK_OEM_6)k=0;}
 if((k>='A'&&k<='Z')||(k>='0'&&k<='9')||(k>=VK_F1&&k<=VK_F12)||(k>=VK_PRIOR&&k<=VK_DOWN)||(k>=VK_NUMPAD0&&k<=VK_NUMPAD9))return k;switch(k){case VK_BACK:case VK_TAB:case VK_RETURN:case VK_SHIFT:case VK_CONTROL:case VK_MENU:case VK_ESCAPE:case VK_SPACE:case VK_DELETE:case VK_OEM_PLUS:case VK_OEM_COMMA:case VK_OEM_MINUS:case VK_OEM_PERIOD:case VK_OEM_4:case VK_OEM_6:case VK_OEM_1:case VK_OEM_2:case VK_OEM_3:case VK_OEM_5:case VK_OEM_7:case VK_ADD:case VK_SUBTRACT:return k;}return 0;}
/// What is printed on a key with a sign. The two right of P are asked for by their place, as above.
static wchar_t signOn(uint32_t k){HKL b=GetKeyboardLayout(0);if((k==VK_OEM_4||k==VK_OEM_6)&&MapVirtualKeyExW(VK_OEM_4,MAPVK_VK_TO_CHAR,b)!=L'['){UINT v=MapVirtualKeyExW(k==VK_OEM_4?0x1a:0x1b,MAPVK_VSC_TO_VK,b);if(v&&!(v>='A'&&v<='Z'))k=v;}return(wchar_t)(MapVirtualKeyExW(k,MAPVK_VK_TO_CHAR,b)&0x7fff);}
/// Chinese, Japanese and Korean are written through a window that puts letters together, and it takes every key. It is there only while the app wants text; else B is the brush.
static void letters(bool on){if(on)ImmAssociateContextEx(W,0,IACE_DEFAULT);else ImmAssociateContext(W,0);}

/// The pens and fingers on the glass. While there is one, a mouse that is nudged on the desk doesn't tell where it is: a slider under the pen would jump to it.
static std::vector<UINT>onGlass;static void offGlass(UINT id){onGlass.erase(std::remove(onGlass.begin(),onGlass.end(),id),onGlass.end());}
/// Asked of Windows as well: were a lift ever missed, the mouse would be passed over for good.
static bool glassHeld(){onGlass.erase(std::remove_if(onGlass.begin(),onGlass.end(),[](UINT id){POINTER_INFO i={};return !GetPointerInfo(id,&i)||!(i.pointerFlags&POINTER_FLAG_INCONTACT);}),onGlass.end());return !onGlass.empty();}
/// What the window hears besides drawing. True when it was dealt with here; `r` is the answer.
static bool hands(HWND h,UINT m,WPARAM w,LPARAM l,LRESULT&r){r=0;switch(m){
 // Windows took a touch back: the side of a hand, or a finger where the pen is. It is not a finger that lifts: that would be a tap.
 // It does so when the pen comes near, before it is down: 128 tells the app, which then still puts back what the hand moved.
 case WM_POINTERUP:lifted(GET_POINTERID_WPARAM(w));offGlass(GET_POINTERID_WPARAM(w));if(!IS_POINTER_CANCELED_WPARAM(w))return false;/* fall through */
 case WM_POINTERCAPTURECHANGED:{POINTER_INPUT_TYPE t=PT_POINTER;UINT id=GET_POINTERID_WPARAM(w);lifted(id);offGlass(id);if(!GetPointerType(id,&t))t=lastDev==1?PT_PEN:lastDev==2?PT_TOUCH:PT_MOUSE;if(t!=PT_PEN&&t!=PT_TOUCH)mouseHeld=false;push(11,t==PT_PEN?1:t==PT_TOUCH?2:0,id,128,0,0,0);return true;}
 case WM_POINTERDOWN:{POINTER_INPUT_TYPE t;if(GetPointerType(GET_POINTERID_WPARAM(w),&t))lastDev=t==PT_PEN?1:t==PT_TOUCH?2:0;UINT id=GET_POINTERID_WPARAM(w);lifted(id);downs.push_back({lastDev,id});offGlass(id);if(lastDev)onGlass.push_back(id);return false;}
 case WM_POINTERLEAVE:if(!IS_POINTER_INCONTACT_WPARAM(w))offGlass(GET_POINTERID_WPARAM(w));return false;
 // Plain moves are only posted ones: the mouse itself comes as a pointer (EnableMouseInPointer), see pointer().
 case WM_MOUSEMOVE:return !(w&(MK_LBUTTON|MK_RBUTTON|MK_MBUTTON))&&glassHeld();
 // The keyboard went to another window: nobody will tell that the space bar, or a key that borrows a tool, was let go. Key 0 is all of them.
 case WM_KILLFOCUS:push(6,0,0,0,0,0,0);return false;
 // Put away: saved, as a tablet does when the app goes to the background. Shutting down is in host_win.cpp.
 case WM_DISPLAYCHANGE:hzOf=0;fill(h);return false; // it may show more or fewer pictures a second now, see pace.h
 // What is being drawn ends here, as far as it came: a window that is put away lies far outside the screen, and the line ran off to there.
 case WM_SIZE:if(w==SIZE_MINIMIZED){lostHands(256);mouseHeld=false;push(12,0,0,0,0,0,0);}return false;
 case WM_WINDOWPOSCHANGED:if(!full)return false;r=DefWindowProcW(h,m,w,l);fill(h);return true;
 case WM_ENDSESSION:if(w)keepPlace();return false; // nothing runs after this, see atexit in ds_open
 // The PC goes to sleep, and its battery may not last: saved, as an iPad does when it is locked.
 case WM_POWERBROADCAST:if(w==PBT_APMSUSPEND)push(12,0,0,0,0,0,0);return false;
 case WM_COPYDATA:{const COPYDATASTRUCT*c=(const COPYDATASTRUCT*)l;if(!c||c->dwData!=ASK||!c->lpData||c->cbData<2||c->cbData>2100||(c->cbData&1))return false;const wchar_t*p=(const wchar_t*)c->lpData;if(p[c->cbData/2-1])return false;if(closing)return true;/* told to close: still busy with an export perhaps, but it opens nothing any more; the file is for the next one */ask(p);if(IsIconic(h))ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);r=TRUE;return true;}
 case WM_DROPFILES:{HDROP d=(HDROP)w;UINT n=DragQueryFileW(d,0xffffffff,0,0);for(UINT i=0;i<n;i++){wchar_t b[1024];if(DragQueryFileW(d,i,b,1024))ask(b);}DragFinish(d);SetForegroundWindow(h);return true;}
 }return false;}
#include "put.h"
