// The Android side of the app: window, pen, keyboard, files and pictures. Java (app/drawslop/Main.java) asks the system, this passes it on.
#pragma once
#include <jni.h>
#include <android/font.h>
#include <android/font_matcher.h>
#include <android/native_window_jni.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/system_properties.h>
#include <unistd.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#define J(r,n) extern "C" JNIEXPORT r JNICALL Java_app_drawslop_Main_##n
extern "C" int blood_main(int,char**,char**);extern char**environ;
/// This app is for ARM only, also on a computer that is something else and only plays one (an emulator, a Chromebook with an Intel chip). There uname() tells of the
/// computer, and Blood would wait for its threads with a call of the wrong processor: Android ends the app for that.
extern "C" int __real_uname(struct utsname*);extern "C" int __wrap_uname(struct utsname*u){const int r=__real_uname(u);if(!r)strcpy(u->machine,"aarch64");return r;}
static JavaVM*vm;static jobject me,nextMe;static jclass Me;static JNIEnv*E;/* of the app's own thread */static std::mutex mu;static std::condition_variable cv;static std::vector<DsEv>inbox;static std::string docs;static std::vector<std::string>handedIn; // files from other apps, in the order they came: one that is still opening does not push out the next
static ANativeWindow*win,*nextWin;static bool winDue,winDone,running/* the app thread has its first window */;static bool asleep;static UINT nextW,nextH;static float nextDpi;static EGLSurface eP;static std::atomic<bool>typing_{false};
static void post(const DsEv&e){{std::lock_guard<std::mutex>g(mu);inbox.push_back(e);}cv.notify_all();}
// ---- pictures and letters, made by Android
static std::vector<uint8_t>bytesOf(jbyteArray a){std::vector<uint8_t>v;if(a){v.resize((size_t)E->GetArrayLength(a));E->GetByteArrayRegion(a,0,(jsize)v.size(),(jbyte*)v.data());E->DeleteLocalRef(a);}return v;}
/// A text of Java's as every other file and the app itself write it. Java's own way (GetStringUTFChars) spells an emoji in six bytes that are no UTF-8: a name with one was not taken, and nothing happened.
static std::string plain8(JNIEnv*e,jstring s){std::string r;if(!s)return r;const jsize n=e->GetStringLength(s);const jchar*c=e->GetStringChars(s,0);if(!c)return r;for(jsize i=0;i<n;i++){uint32_t u=c[i];if(u>=0xD800&&u<0xDC00&&i+1<n&&c[i+1]>=0xDC00&&c[i+1]<0xE000)u=0x10000+((u-0xD800)<<10)+(c[++i]-0xDC00u);else if(u>=0xD800&&u<0xE000)u=0xFFFD;
  if(u<0x80)r+=(char)u;else{const int k=u<0x800?1:u<0x10000?2:3;r+=(char)((k==1?0xC0:k==2?0xE0:0xF0)|u>>6*k);for(int j=k-1;j>=0;j--)r+=(char)(0x80|(u>>6*j&63));}}e->ReleaseStringChars(s,c);return r;}
static bool threw(){if(!E->ExceptionCheck())return false;E->ExceptionDescribe();E->ExceptionClear();return true;}
/// A picture file, upright, colour times cover, RGBA. how 0: its longer side at most `most`; 1: exactly most x most; 2: its longer side is `most`; 3: its shorter side is.
static std::vector<uint8_t>decode(const uint8_t*p,size_t n,int most,int how,int&w,int&h){static jmethodID m=E->GetStaticMethodID(Me,"decode","(Ljava/lang/String;II[I)[B");jstring s=E->NewStringUTF(wide(p,n).c_str());jintArray z=E->NewIntArray(2);auto a=(jbyteArray)E->CallStaticObjectMethod(Me,m,s,most,how,z);if(threw())a=0;jint q[2]={};E->GetIntArrayRegion(z,0,2,q);w=q[0];h=q[1];auto v=bytesOf(a);E->DeleteLocalRef(s);E->DeleteLocalRef(z);if(v.size()<(size_t)w*h*4)v.clear();return v;}
static void lettersAgain();
static bool letterOf(uint32_t c,int f,std::vector<uint8_t>&px,int&w,int&h,float&adv){static jmethodID m=E->GetStaticMethodID(Me,"letter","(IIF[F)[B");jfloatArray q=E->NewFloatArray(3);px=bytesOf((jbyteArray)E->CallStaticObjectMethod(Me,m,(jint)c,(jint)f,(jfloat)dpi,q));if(threw()){E->DeleteLocalRef(q);return false;}float z[3]={};E->GetFloatArrayRegion(q,0,3,z);E->DeleteLocalRef(q);w=(int)z[0];h=(int)z[1];adv=z[2];return!px.empty();}
/// Which font of Android has letters that another one lacks: Android knows, for every script and the language of this device.
API int64_t ds_font_for(const uint8_t*,size_t,uint32_t,uint32_t weight,uint32_t slant,const uint8_t*p,size_t n,uint8_t*o,size_t m){std::vector<uint16_t>s;
 for(size_t i=0;i<n;){const uint8_t b=p[i];const int k=b<0x80?1:b<0xE0?2:b<0xF0?3:4;if(i+k>n)break;uint32_t c=k==1?b:b&(0xFF>>(k+1));for(int j=1;j<k;j++)c=c<<6|(p[i+j]&63);i+=k;if(c>0xFFFF){s.push_back((uint16_t)(0xD800+((c-0x10000)>>10)));s.push_back((uint16_t)(0xDC00+((c-0x10000)&1023)));}else s.push_back((uint16_t)c);}
 if(s.empty())return 0;AFontMatcher*q=AFontMatcher_create();AFontMatcher_setStyle(q,(uint16_t)std::clamp(weight,1u,999u),slant!=0);uint32_t len=0;AFont*f=AFontMatcher_match(q,"sans-serif",s.data(),(uint32_t)s.size(),&len);int64_t r=0;
 if(f){if(const char*t=AFont_getFontFilePath(f))r=out(std::to_string(AFont_getCollectionIndex(f))+"\n"+t,o,m);AFont_close(f);}AFontMatcher_destroy(q);return r;}
static void fonts(){SAFE(atlasV);static jmethodID m=E->GetStaticMethodID(Me,"letters","(IF[F)[B");jfloatArray q=E->NewFloatArray(FONTS*95*7);auto v=bytesOf((jbyteArray)E->CallStaticObjectMethod(Me,m,(jint)AT,(jfloat)dpi,q));if(threw()||v.size()<AT*AT)return;std::vector<float>g(FONTS*95*7);E->GetFloatArrayRegion(q,0,(jsize)g.size(),g.data());E->DeleteLocalRef(q);
 for(int i=0;i<FONTS*95;i++){const float*z=&g[(size_t)i*7];glyphs[i]={z[0],z[1]*AT/ATH,z[2],z[3]*AT/ATH,z[4],z[5],-2,0,z[6]};}v.resize((size_t)AT*ATH);D3D11_TEXTURE2D_DESC d={AT,ATH,1,1,DXGI_FORMAT_R8_UNORM,{1,0},0,D3D11_BIND_SHADER_RESOURCE,0,0};D3D11_SUBRESOURCE_DATA sd={v.data(),AT};ID3D11Texture2D*t=0;D->CreateTexture2D(&d,&sd,&t);D->CreateShaderResourceView(t,0,&atlasV);SAFE(t);lettersAgain();}
/// soon: only what the picture holds is taken over here, and it is packed and written while the app goes on, see fileOut.
static int toJava(const std::string&path,ID3D11Texture2D*from,UINT w,UINT h,float res,float quality,bool soon){D3D11_TEXTURE2D_DESC d={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ,0};ID3D11Texture2D*t=0;if(from&&from->d.Usage==D3D11_USAGE_STAGING){t=from;t->AddRef();}else{D->CreateTexture2D(&d,0,&t);if(!t)return 0;C->CopyResource(t,from);}D3D11_MAPPED_SUBRESOURCE mp;if(FAILED(C->Map(t,0,D3D11_MAP_READ,0,&mp))){SAFE(t);return 0;}static const char*T="(Ljava/lang/String;Ljava/nio/ByteBuffer;IIFF)Z";static jmethodID now=E->GetStaticMethodID(Me,"encode",T),later=E->GetStaticMethodID(Me,"encodeSoon",T);jstring s=E->NewStringUTF(path.c_str());jobject b=E->NewDirectByteBuffer(mp.pData,(jlong)mp.RowPitch*h);bool ok=E->CallStaticBooleanMethod(Me,soon?later:now,s,b,(jint)w,(jint)h,(jfloat)res,(jfloat)quality);if(threw())ok=false;E->DeleteLocalRef(s);E->DeleteLocalRef(b);C->Unmap(t,0);SAFE(t);return ok;}
static int savePng(const std::string&path,ID3D11Texture2D*from,UINT w,UINT h,float res,float quality){return toJava(path,from,w,h,res,quality,false);}
/// As on Windows, see win/to_file.h: 101 under way, 1 the file is there, 0 it failed, -1 nothing is being written.
static int32_t encoded(bool stop){static jmethodID m=E->GetStaticMethodID(Me,"encoded","(Z)I");const int32_t r=E->CallStaticIntMethod(Me,m,(jboolean)stop);return threw()?0:r;}
static int32_t fileOut(const std::string&path,ID3D11Texture2D*from,UINT w,UINT h,float dpi,float quality){fileStop();return toJava(path,from,w,h,dpi,quality,true)?101:0;}
static int32_t fileOn(){return encoded(false);}static void fileStop(){encoded(true);}
static int32_t picture(const uint8_t*p,size_t n,float most,ID3D11ShaderResourceView*&v,float*o){SAFE(v);if(!n)return 0;int w,h;auto b=decode(p,n,(int)most,0,w,h);if(b.empty())return 0;D3D11_TEXTURE2D_DESC d={(UINT)w,(UINT)h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},0,D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};ID3D11Texture2D*t=0;if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->UpdateSubresource(t,0,0,b.data(),(UINT)w*4,0);D->CreateShaderResourceView(t,0,&v);SAFE(t);C->GenerateMips(v);o[0]=(float)w;o[1]=(float)h;return 1;}
API int32_t ds_texture(const uint8_t*p,size_t n){if(!n){weave();return 1;}int w,h;auto b=decode(p,n,1024,1,w,h);if(b.empty())return 0;
 for(size_t k=0;k<b.size();k+=4){const int a=b[k+3];if(a&&a<255)for(size_t j=0;j<3;j++)b[k+j]=(uint8_t)std::min(255,b[k+j]*255/a);} // the material wants its own colour, not colour times cover, as on the iPad
 grain(b.data(),1024);return 1;}
API int32_t ds_grey(const uint8_t*p,size_t n,uint32_t most,uint8_t*o,size_t m,float*z,size_t k){if(k<2||most<8||most>4096)return 0;int w,h;auto b=decode(p,n,(int)most,0,w,h);if(b.empty()||(size_t)w*h>m)return 0;for(size_t i=0;i<(size_t)w*h;i++){const uint8_t*c=&b[i*4],q[4]={c[2],c[1],c[0],c[3]};o[i]=greyOf(q);}/* here red comes first */z[0]=(float)w;z[1]=(float)h;return 1;}
API int32_t ds_image(uint32_t kind,const uint8_t*p,size_t n,uint8_t*o,size_t m){const int z=512;if(m<(size_t)z*z)return 0;int w,h;auto b=decode(p,n,z,kind?3:2,w,h);if(b.empty())return 0;auto lin=[](float c){return c<.04045f?c/12.92f:powf((c+.055f)/1.055f,2.4f);};int ox=(w-z)/2,oy=(h-z)/2;
 for(int y=0;y<z;y++)for(int x=0;x<z;x++){int sx=x+ox,sy=y+oy;float v=255;if(sx>=0&&sy>=0&&sx<w&&sy<h){const uint8_t*q=&b[((size_t)sy*w+sx)*4];if(q[3]){float a=q[3]/255.f,i=1/(255*a),l=.0606f*lin(std::min(1.f,q[2]*i))+.7169f*lin(std::min(1.f,q[1]*i))+.2225f*lin(std::min(1.f,q[0]*i));v=(l<.0031308f?l*12.92f:1.055f*powf(l,1/2.4f)-.055f)*255*a+255*(1-a);}}o[y*z+x]=(uint8_t)std::min(255.f,v+.5f);}return 1;}
API int64_t ds_shader(const uint8_t*s,size_t n,uint8_t*e,size_t m){auto bare=[](const std::string&a){std::string r;for(char c:a)if((unsigned char)c>32)r+=c;return r;};std::string a=bare(wide(s,n));if(a.find(bare("float n=fbm(p*.02*s.scale+s.seed);"))!=std::string::npos||a.empty())return 0;return out("Brush shaders of your own don't work on Android yet",e,m);}
#include "crash.h"
#include "lost.h"
#include "leave.h"
static void lost(){lost("a test");}
// ---- window
static bool fixed; // a test asks for the pixels of another tablet: DS_SIZE=2224x1668x2
static void takeMe(){std::lock_guard<std::mutex>g(mu);if(nextMe){E->DeleteGlobalRef(me);me=nextMe;nextMe=0;}} // on the app's thread: another screen took over
/// Another size of the interface, only between two frames: the app asks for the new letters right after.
static void newScale(){float z;{std::lock_guard<std::mutex>g(mu);z=nextDpi;nextDpi=0;}if(z>0&&!fixed&&!script)rescale(z);}
/// Makes the window of the screen the one that is shown in. w, h: its size. The last picture comes at once: a dialog or an export may hold the next one up.
static double winTry;static bool winMissing(){return win&&!eS&&!glGone;}
static void onWindow(UINT w,UINT h){winTry=tick();eS=eglCreateWindowSurface(eD,eF,win,0);const bool ok=eS&&eglMakeCurrent(eD,eS,eS,eC);lostCheck(ok);if(!ok){if(eS)eglDestroySurface(eD,eS);eS=0;return;}eglSwapInterval(eD,script?0:1);if(S&&S->t&&S->t->d.Width==w&&S->t->d.Height==h)S->Present(0,0);}
static void takeWindow(){takeMe(); // on the app's thread
 std::unique_lock<std::mutex>g(mu);if(!winDue){g.unlock();if(winMissing()&&tick()-winTry>=250)onWindow(cw,ch);/* it could not be shown in just now: Android sends no other one by itself */return;}winDue=false;ANativeWindow*w=nextWin;nextWin=0;UINT a=nextW,b=nextH;g.unlock();eglMakeCurrent(eD,eP,eP,eC);if(eS){eglDestroySurface(eD,eS);eS=0;}if(win){ANativeWindow_release(win);win=0;}
 if(w){win=w;onWindow(a,b);if(!fixed&&(a!=cw||b!=ch)){cw=a;ch=b;sized=true;}DsEv e={};e.kind=8;e.x=(float)cw;e.y=(float)ch;e.t=nowms();post(e);}
 g.lock();winDone=!winDue;/* another change may have come in meanwhile, and Java waits for that one */g.unlock();cv.notify_all();}
API int64_t ds_datadir(uint8_t*,size_t);
static bool openWindow(){{uint8_t b[1024];ds_datadir(b,sizeof b);} /* the note about a crash begins here */eD=eglGetDisplay(EGL_DEFAULT_DISPLAY);eglInitialize(eD,0,0);const EGLint a[]={EGL_RENDERABLE_TYPE,0x40,EGL_SURFACE_TYPE,EGL_WINDOW_BIT|EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE},k[]={0x3098,3,0x30FB,2,checking()?0x31B0:EGL_NONE,EGL_TRUE,EGL_NONE}/* 0x31B0: the driver says all it has to say */,s[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};EGLint n=0;if(!eglChooseConfig(eD,a,&eF,1,&n)||!n)return false;eC=eglCreateContext(eD,eF,0,k);if(!eC){logf("OpenGL ES 3.2 is missing: %x",eglGetError());return false;}eP=eglCreatePbufferSurface(eD,eF,s);eglMakeCurrent(eD,eP,eP,eC);checks.begin();
 dualSrc=has("GL_EXT_blend_func_extended");fetchKind=has("GL_EXT_shader_framebuffer_fetch")?1:has("GL_ARM_shader_framebuffer_fetch")?2:0;if(const char*f=getenv("DS_SCRIPT"))if(strstr(f,"halves")){dualSrc=false;fetchKind=0;}/* a test with that in its name plays a chip without either */if(fetchKind==2)glEnable(0x8F65);/* FETCH_PER_SAMPLE_ARM: straight onto the page every sample keeps its own paint */logf("graphics %s, %s; mixing %s",glGetString(GL_RENDERER),glGetString(GL_VERSION),dualSrc?"blend":fetchKind?"fetch":"in two halves");
 if(const char*f=getenv("DS_SCRIPT"))script=fopen((docs+"/"+f).c_str(),"r");pass.on=getenv("DS_SCRIPT")&&strstr(getenv("DS_SCRIPT"),"pass");newScale();/* before there is a device: no letters are made twice */D=new ID3D11Device;C=new ID3D11DeviceContext;S=new IDXGISwapChain2;S->D=D;takeWindow();if(const char*z=getenv("DS_SIZE"))if(sscanf(z,"%ux%ux%f",&cw,&ch,&dpi)==3)fixed=true;S->ResizeBuffers(0,cw,ch,0,0);tw=th=0;std::lock_guard<std::mutex>g(mu);if(fixed)inbox.clear();return true;}
/// Without graphics there is no interface either: Android says so, as the iPad does, and leaves closing to the user. Windows of the screen are still handed back at once.
static void noGraphics(){logf("no graphics");boxOn(false);jmethodID m=E->GetMethodID(Me,"noGraphics","()V");E->CallVoidMethod(me,m);threw();for(;;){{std::unique_lock<std::mutex>g(mu);cv.wait(g,[]{return winDue;});winDue=false;if(nextWin){ANativeWindow_release(nextWin);nextWin=0;}winDone=true;}cv.notify_all();}}
static double inFrame(){return 0;} // only the Windows script counts time within a frame
// ---- events. A test script has the lines the other hosts take: "kind dev id flags x y p [key [tilt x, tilt y[, turned], in degrees]]", "wait MS", "snap FILE", "stat NAME", "size W H SCALE"; made for a view 2224 wide.
static double left_;static std::vector<double>cpuT,wayT,gapT;
#include "tiles.h"
static void stat(const char*n){pass.tell(n);tally->tell(n);checks.tell(n);static const char*N[]={"app","until shown","interval"};int i=0;for(auto*v:{&cpuT,&wayT,&gapT}){std::sort(v->begin(),v->end());double q=0;for(double x:*v)q+=x;size_t k=v->size();logf("BENCH %s %s: %zu frames, mean %.2f, 95%% %.2f, worst %.2f ms",n,N[i++],k,k?q/(double)k:0,k?(*v)[k*95/100]:0,k?v->back():0);v->clear();}}
/// Pen points come four at a time, as from a pen that tells its place 240 times a second.
static bool scripted(DsEv*o,size_t room,int64_t&got){static double hold,last;got=0;QueryPerformanceCounter(&woke);if(shown){shown=false;double a=tick();cpuT.push_back(a-left_-cpums);static int nth;if(++nth%16==0){glFinish();wayT.push_back(tick()-left_);}if(last&&a-last<200)gapT.push_back(a-last);last=a;}char b[512],f[400];
 // It begins once the drawing is open and painted, as on the Mac.
 {static bool go,came;static const double from=tick();if(!go){came|=ll.empty();bool late=tick()-from>90000;if((!came||ll.empty()||pending)&&!late){left_=tick();return true;}go=true;logf(late?"BENCH begins although the drawing is NOT OPEN":"BENCH begins, open and painted after %.1f s",(tick()-from)/1000);}}
 if(hold>tick()){left_=tick();return true;}
 for(long at;at=ftell(script),fgets(b,sizeof b,script);){DsEv e={};float t;if(got&&!strchr("0123456789",b[0])){fseek(script,at,SEEK_SET);left_=tick();return true;}if(sscanf(b,"wait %f",&t)==1){hold=tick()+t;left_=tick();return true;}if(!strncmp(b,"take",4)){lostTake();continue;}if(!strncmp(b,"tiles",5)){tiles();continue;}if(sscanf(b,"way %d",&oldWay)==1)continue;if(sscanf(b,"stat %399s",f)==1){stat(f);continue;}if(sscanf(b,"snap %399[^\r\n]",f)==1){const char*q=strrchr(f,'/');if(S&&S->t)savePng(docs+"/bench/"+(q?q+1:f),S->t,cw,ch);if(!script)return true; /* gone meanwhile: lost() closed it */ continue;}
  UINT w,h;if(sscanf(b,"size %u %u %f",&w,&h,&t)==3){rescale(t);cw=w;ch=h;sized=true;e.kind=8;e.x=(float)w;e.y=(float)h;e.t=nowms();o[0]=e;got=1;return true;}
  if(sscanf(b,"%u %u %u %u %f %f %f %u %f %f %f",&e.kind,&e.dev,&e.id,&e.flags,&e.x,&e.y,&e.p,&e.key,&e.tx,&e.ty,&e.tw)>=7){e.x*=(float)cw/2224;e.y*=(float)cw/2224;{static uint32_t was;/* four in one go came one after the other */e.t=std::max(nowms()-6+2*(uint32_t)got,was+1);was=e.t;}o[got++]=e;if(e.kind==2&&got<4&&(size_t)got<room)continue;left_=tick();return true;}}
 if(got)return true;fclose(script);script=0;checks.end();logf("BENCH done");return true;}
#include "beat.h"
/// While nobody does anything the brushes are made ready, one pair of shaders at a time: left to the first stroke with each, that stroke began with a halt.
static void warm(){static size_t at;if(glGone||pending||ll.empty()||!downs.empty())return;ID3D11VertexShader*V[]={vs,vsf,vsd,vsd,vscv,vscv,vscv,vscv,vsm,vsm,vsq,vsq,vsq};ID3D11PixelShader*P[]={ps,psn,psd[0],psd[1],pscv[0],pscv[1],pscb[0],pscb[1],psm[0],psm[1],psld,pswp,psbn};
 while(at<sizeof V/sizeof*V){{std::lock_guard<std::mutex>g(mu);if(!inbox.empty()||winDue||asleep)return;}C->pair(V[at],P[at]);at++;}fetchReady();}
API int64_t ds_pump(DsEv*o,size_t n,uint32_t wait){takeWindow();newScale();if(wait||script)warm();{int64_t g;if(script&&scripted(o,n,g)){told(o,g);lostLook();return g;}}lostLook();if(shown){shown=false;if(!asleep)inStep();}
 std::unique_lock<std::mutex>g(mu);talking=false;auto due=[]{return !inbox.empty()||winDue||asleep;};if(winMissing()||!handedIn.empty())wait=std::min(wait,250u);/* see takeWindow; and a file that waits its turn is asked for again */if(inbox.empty()&&wait)cv.wait_for(g,std::chrono::milliseconds(wait),due);
 // Off the screen with a pen or finger still down: the line ends here as far as it came, and the drawing is saved once more. It was saved when the app went to the background, before the line was in it,
 // and when Android ended the app after that the line was gone.
 {static bool last;if(!asleep)last=false;else if(!last&&!script){last=true;for(DsEv e:downs){e.kind=11;e.flags|=256;e.t=nowms();inbox.push_back(e);}DsEv e={};e.kind=12;e.t=nowms();inbox.push_back(e);}}
 while(asleep&&inbox.empty()){if(winDue){g.unlock();takeWindow();g.lock();continue;}if(!rested){g.unlock();letGo();g.lock();rested=asleep;cv.notify_all();continue;}cv.wait(g);} // put away: nothing to draw, nothing to do
 if(glassOff){g.unlock();glassAgain();g.lock();}
 size_t k=std::min(n,inbox.size());memcpy(o,inbox.data(),k*sizeof(DsEv));inbox.erase(inbox.begin(),inbox.begin()+(long)k);g.unlock();takeWindow();QueryPerformanceCounter(&woke);return told(o,(int64_t)k);}
/// What has happened by now, without ever waiting: for work that holds the app up, see listens() in exports.blood. The window may be taken away meanwhile, and Android waits for that.
API int64_t ds_peek(DsEv*o,size_t n){takeWindow();if(script)return 0;std::lock_guard<std::mutex>g(mu);size_t k=0;for(auto i=inbox.begin();k<n&&i!=inbox.end();)if(i->kind==12)++i;else{o[k++]=*i;i=inbox.erase(i);}/* leaving stays for ds_pump: taken here it would only be saved after coming back */return told(o,(int64_t)k);}
/// One line in the log for every export: what it was, how long it took, how large the file is. Without a name one begins.
API void ds_export_log(const uint8_t*p,size_t n,const uint8_t*path,size_t m){static double from;if(!n){from=tick();return;}struct stat a={};if(m)::stat(wide(path,m).c_str(),&a);logf("export %.*s: %.2f s, %.2f MB file",(int)n,(const char*)p,(tick()-from)/1000,(double)a.st_size/1048576);}
#include "left.h"
#include "tight.h"
// ---- files
static std::string answer;static bool answered;
API int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){size_t z=0;while(z<n&&o[z])z++;{std::lock_guard<std::mutex>g(mu);answered=false;}static jmethodID m=E->GetMethodID(Me,"ask","(ILjava/lang/String;)V");jstring s=E->NewStringUTF(wide(o,z).c_str());E->CallVoidMethod(me,m,(jint)std::min(k,14u),s);E->DeleteLocalRef(s);if(threw())return 0;
 std::unique_lock<std::mutex>g(mu);talking=true;cv.notify_all();while(!answered){if(winDue){g.unlock();takeWindow();g.lock();continue;}cv.wait(g);}std::string r=answer;talking=false;g.unlock();takeMe();return out(r,o,n);}
static void tell(const char*what,const std::string&s){jmethodID m=E->GetMethodID(Me,what,"(Ljava/lang/String;)V");jstring j=E->NewStringUTF(s.c_str());E->CallVoidMethod(me,m,j);E->DeleteLocalRef(j);threw();}
/// How much of the picture is painted, for a bar while a drawing opens.
API float ds_painted(void){return partPainted;}
/// The other hosts open the file of the brush shader here. It can not be compiled on a tablet (see ds_shader), so the button says so instead of doing nothing.
API void ds_reveal(const uint8_t*p,size_t n){(void)p;(void)n;tell("say","Brush shaders of your own don't work on Android yet");}
#include "update.h"
API int32_t ds_share(const uint8_t*p,size_t n){if(!n)return 1;tell("share",wide(p,n));return 1;} // an exported file may be in Download only by now: Java knows, and says so when it is nowhere
/// Writes a drawing back to where it was picked, see Files.java. -1: a file of the app itself. Without data the copy here becomes what the file is now.
API int32_t ds_put(const uint8_t*p,size_t n,const uint8_t*d,size_t m){std::string f=wide(p,n);if(!f.compare(0,docs.size()+1,docs+"/"))return -1;static jmethodID j=E->GetMethodID(Me,"put","(Ljava/lang/String;Ljava/nio/ByteBuffer;)I");jstring s=E->NewStringUTF(f.c_str());jobject b=m?E->NewDirectByteBuffer((void*)d,(jlong)m):0;jint r=E->CallIntMethod(me,j,s,b);if(threw())r=0;E->DeleteLocalRef(s);if(b)E->DeleteLocalRef(b);return r;}
/// The folder for backups, see ds_backup in host.h and Vault.java. This comes from a thread of the app that Java knows nothing of: it is introduced for as long as this takes.
API int32_t ds_backup(uint32_t what,const uint8_t*p,size_t n,const uint8_t*q,size_t m){JNIEnv*e=0;const bool known=vm->GetEnv((void**)&e,JNI_VERSION_1_6)==JNI_OK;if(!known&&vm->AttachCurrentThread(&e,0)!=JNI_OK)return 0;
 auto bytes=[&](const uint8_t*d,size_t k){jbyteArray a=e->NewByteArray((jsize)k);if(a&&k)e->SetByteArrayRegion(a,0,(jsize)k,(const jbyte*)d);return a;};jbyteArray a=bytes(p,n),b=a?bytes(q,m):0;jint r=0;
 if(jmethodID j=a&&b?e->GetStaticMethodID(Me,"backup","(I[B[B)I"):0)r=e->CallStaticIntMethod(Me,j,(jint)what,a,b);if(e->ExceptionCheck()){e->ExceptionDescribe();e->ExceptionClear();r=0;}if(a)e->DeleteLocalRef(a);if(b)e->DeleteLocalRef(b);if(!known)vm->DetachCurrentThread();return r;}
/// The clipboard, see ds_clip in host.h and clip() in Main.java.
API int64_t ds_clip(uint32_t how,const uint8_t*p,size_t n,uint8_t*o,size_t m){if(getenv("DS_SCRIPT")&&!getenv("DS_CLIP"))return 0;static jmethodID j=E->GetMethodID(Me,"clip","(ILjava/lang/String;)Ljava/lang/String;");jstring s=E->NewStringUTF(wide(p,n).c_str());jstring r=(jstring)E->CallObjectMethod(me,j,(jint)how,s);if(threw())r=0;E->DeleteLocalRef(s);if(!r)return 0;const char*c=E->GetStringUTFChars(r,0);std::string q=c?c:"";if(c)E->ReleaseStringUTFChars(r,c);E->DeleteLocalRef(r);return how==2?(int64_t)!q.empty():out(q,o,m);}
API int64_t ds_opened(uint8_t*o,size_t n){std::lock_guard<std::mutex>g(mu);if(handedIn.empty())return 0;std::string s=handedIn.front();handedIn.erase(handedIn.begin());return out(s,o,n);}
API int64_t ds_datadir(uint8_t*o,size_t n){if(!getenv("DS_SCRIPT")){boxStart(docs,!asleep);return out(docs,o,n);}std::string t=docs+"/bench";mkdir(t.c_str(),0700);if(!getenv("DS_KEEP"))unlink((t+"/autosave.slop").c_str());boxStart(t,!asleep);return out(t,o,n);}
API int64_t ds_files(const uint8_t*p,size_t n,uint8_t*o,size_t m){std::string d=wide(p,n),r;std::vector<std::string>v;if(DIR*h=opendir(d.c_str())){while(dirent*e=readdir(h)){struct stat s;std::string f=e->d_name;if(f[0]!='.'&&!::stat((d+"/"+f).c_str(),&s)&&S_ISREG(s.st_mode))v.push_back(f);}closedir(h);}std::sort(v.begin(),v.end());for(auto&f:v)r+=f+"\n";return out(r,o,m);}
API uint64_t ds_mtime(const uint8_t*p,size_t n){struct stat s;if(::stat(wide(p,n).c_str(),&s))return 0;return(uint64_t)s.st_mtim.tv_sec*1000000000ull+(uint64_t)s.st_mtim.tv_nsec;}
API void ds_cursor(uint32_t k){(void)k;}API void ds_leave(void){static jmethodID m=E->GetMethodID(Me,"leave","()V");E->CallVoidMethod(me,m);threw();}API int32_t ds_fullscreen(void){return 0;}API void ds_menu(uint32_t,uint32_t,uint32_t){}API int64_t ds_key_name(uint32_t,uint8_t*,size_t){return 0;} // its keys go by what is printed on them
API void ds_title(const uint8_t*p,size_t n){(void)p;(void)n;}
API void ds_typing(uint32_t on){typing_=on!=0;static jmethodID m=E->GetMethodID(Me,"typing","(I)V");E->CallVoidMethod(me,m,(jint)on);threw();}
// ---- called by Java, on its own thread
J(void,start)(JNIEnv*e,jobject o,jstring dir,jfloat scale,jstring play,jboolean keep){boxSystem();if(keep){setenv("DS_KEEP","1",1);setenv("DS_SIZE","2224x1668x2",1);}e->GetJavaVM(&vm);const char*c=e->GetStringUTFChars(dir,0);docs=c;e->ReleaseStringUTFChars(dir,c);if(play){c=e->GetStringUTFChars(play,0);setenv("DS_SCRIPT",c,1);e->ReleaseStringUTFChars(play,c);}dpi=scale;me=e->NewGlobalRef(o);Me=(jclass)e->NewGlobalRef(e->GetObjectClass(o));
 pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,16u<<20);pthread_t t;pthread_create(&t,&a,[](void*)->void*{vm->AttachCurrentThread(&E,0);{std::unique_lock<std::mutex>g(mu);cv.wait(g,[]{return winDue&&nextWin;});running=true;}static char n[]="drawslop";char*v[]={n,0};int r=blood_main(1,v,environ);fileStop();logf("app loop ended %d",r);{std::lock_guard<std::mutex>g(mu);talking=true;}cv.notify_all();boxOn(false);lostStart();_exit(0);return 0;},0);}
J(void,takeOver)(JNIEnv*e,jobject o){std::lock_guard<std::mutex>g(mu);if(nextMe)e->DeleteGlobalRef(nextMe);nextMe=e->NewGlobalRef(o);}
J(void,window)(JNIEnv*e,jobject,jobject s,jint w,jint h,jfloat scale){std::unique_lock<std::mutex>g(mu);if(nextWin)ANativeWindow_release(nextWin);nextWin=s?ANativeWindow_fromSurface(e,s):0;if(s){nextW=(UINT)w;nextH=(UINT)h;nextDpi=scale;}winDue=true;winDone=false;cv.notify_all();if(!s&&running)cv.wait_for(g,std::chrono::seconds(3),[]{return winDone||!running;});}
/// v: x, y, pressure, tilt x, tilt y in turn per point; t: when, in the milliseconds of uptime.
J(void,points)(JNIEnv*e,jobject,jint kind,jint dev,jint id,jint flags,jfloatArray v,jlongArray t,jint n){jfloat f[5*256];jlong q[256];n=std::min(n,256);e->GetFloatArrayRegion(v,0,n*5,f);e->GetLongArrayRegion(t,0,n,q);{std::lock_guard<std::mutex>g(mu);for(int i=0;i<n;i++){DsEv o={};o.kind=(uint32_t)(kind==3&&i<n-1?2:kind);o.dev=(uint32_t)dev;o.id=(uint32_t)id;o.flags=(uint32_t)flags;o.x=f[i*5];o.y=f[i*5+1];o.p=f[i*5+2];o.tx=f[i*5+3];o.ty=f[i*5+4];o.t=(uint32_t)std::max(0.,(double)q[i]-t0_);inbox.push_back(o);}}touched=nowms();cv.notify_all();}
J(void,key)(JNIEnv*,jobject,jint kind,jint k,jint flags){DsEv e={};e.kind=(uint32_t)kind;e.key=(uint32_t)k;e.flags=(uint32_t)flags;e.t=nowms();post(e);}
J(void,answer)(JNIEnv*e,jobject,jstring s){std::string r=plain8(e,s);{std::lock_guard<std::mutex>g(mu);answer=r;answered=true;}cv.notify_all();}
J(void,settle)(JNIEnv*,jclass){sync();}
J(void,hand)(JNIEnv*e,jobject,jstring s){std::string r=plain8(e,s);{std::lock_guard<std::mutex>g(mu);handedIn.push_back(r);}push(14,0,0,0,0,0,0);}
