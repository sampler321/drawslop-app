// The graphics can be taken away while the app runs: the driver was started again, or Android needed the chip for something else. Everything drawn is safe in
// the app itself: it closes as usual, which finishes the stroke and saves, and starts again with the drawing open. The note says that it happened.
#pragma once
static bool lostAgain;static int lostN; // lostN: how often in a row, each soon after the start; from the screen that was started again
static const EGLint GONE=0x300E; // EGL_CONTEXT_LOST
/// Pens and fingers that are down as far as the app knows. When everything stops they are taken away first: a line then stays as far as it came.
static std::vector<DsEv>downs;static int64_t told(const DsEv*o,int64_t k){for(int64_t i=0;i<k;i++){const DsEv&e=o[i];if(e.dev==1&&(e.kind==10||(e.kind>0&&e.kind<4))){penWas=true;penAt=nowms();}if(e.kind!=1&&e.kind!=2&&e.kind!=3&&e.kind!=11)continue;auto d=std::find_if(downs.begin(),downs.end(),[&](const DsEv&x){return x.id==e.id&&x.dev==e.dev;});if(e.kind==1&&d==downs.end())downs.push_back(e);else if(e.kind==2&&d!=downs.end())*d=e;else if((e.kind==3||e.kind==11)&&d!=downs.end())downs.erase(d);}return k;}
static void lost(const char*why){if(glGone)return;glGone=true;char b[200];snprintf(b,200,"the graphics were lost (%s); saved and started again",why);logf("%s",b);boxNote(b);lostN=nowms()<20000?lostN+1:1;lostAgain=lostN<4;if(!lostAgain)logf("four times in a row: not started again");
 {std::lock_guard<std::mutex>g(mu);asleep=false;}for(DsEv e:downs){e.kind=11;e.flags|=256;/* not the hand: the line stays */e.t=nowms();post(e);}push(9,0,0,0,0,0,0);if(script){fclose(script);script=0;}}
/// After showing a picture or taking a window: is the chip still ours? A window that is gone is something else, a new one comes by itself.
static void lostCheck(bool ok){if(ok)return;EGLint e=eglGetError();if(e==GONE)lost("taken away");else if(e==EGL_BAD_CONTEXT||e==EGL_BAD_DISPLAY||e==EGL_NOT_INITIALIZED)lost("its driver failed");else{static int n;if(++n<20)logf("picture not shown: %x",e);}}
/// Before the app does anything: are they still there?
static void roomLook(); // whether memory runs out, see tight.h
static void lostLook(){if(!glGone&&eglGetCurrentContext()==EGL_NO_CONTEXT)lost("no longer there");roomLook();}
/// For a test: the graphics go away for good.
static void lostTake(){eglMakeCurrent(eD,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);eglDestroyContext(eD,eC);logf("graphics taken away");}
/// The app has ended and saved. Java starts it afresh, in a process of its own.
static void lostStart(){if(!lostAgain)return;{std::lock_guard<std::mutex>g(mu);running=false;}cv.notify_all(); /* nobody draws in the window any more: Java need not wait before it takes it away */ jmethodID m=E->GetMethodID(Me,"again","(I)V");E->CallVoidMethod(me,m,(jint)lostN);if(!threw())sleep(8);}
J(void,lostBefore)(JNIEnv*,jobject,jint n){lostN=n;}
