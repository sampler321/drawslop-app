// In step with the screen, as the iPad (vsync) and Windows (waitObj) are: after a picture was handed over the app waits for the next one to be due BEFORE it asks
// where the pen is. Without that several finished pictures stood in line for the screen while a line was drawn, and it came two or three pictures behind the pen.
#pragma once
#include <android/choreographer.h>
#include <android/looper.h>
static std::mutex beatM;static std::condition_variable beatC;static AChoreographer*beat;static bool beatDue=true,beatAsked; // due: the screen began a new picture since the last wait
static void onBeat(int64_t,void*){{std::lock_guard<std::mutex>g(beatM);beatDue=true;beatAsked=false;}beatC.notify_all();}
/// How long the screen shows one picture, in ms. Android says so at once and whenever it changes.
static std::atomic<int64_t>beatNs{0};static void onRate(int64_t ns,void*){if(ns>0)beatNs=ns;}
static double screenMs(){const int64_t n=beatNs;static int64_t said=0;if(n!=said){said=n;logf("screen %.1f Hz",n?1e9/n:0.);}return n>0&&n<42000000?n/1e6:1000./60;}
/// On the app's own thread, after a picture was shown. A picture that took longer than the screen's own time waits for nothing here; with the screen off it gives up after 60 ms.
static void inStep(){const double t=tick();static GLsync was;
 // A chip that is behind is waited for here too: one picture may be under way, not more.
 if(!glGone){GLsync now=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);if(was){glClientWaitSync(was,GL_SYNC_FLUSH_COMMANDS_BIT,60000000);glDeleteSync(was);}was=now;}
 static bool up;if(!up){up=true;std::thread([]{ALooper_prepare(0);AChoreographer*b=AChoreographer_getInstance();AChoreographer_registerRefreshRateCallback(b,onRate,0);{std::lock_guard<std::mutex>g(beatM);beat=b;}for(;;)ALooper_pollOnce(-1,0,0,0);}).detach();}
 // After a slow picture, or the first after a rest, the next one begins at once and then stands in line behind it. The first quick one after that lets the
 // line run empty (two beats, in which the screen still has something new to show), or everything drawn from then on would come a beat late.
 static bool line;std::unique_lock<std::mutex>g(beatM);if(!beat)return;auto next=[&]{beatDue=false;if(!beatAsked){beatAsked=true;g.unlock();AChoreographer_postFrameCallback64(beat,onBeat,0);g.lock();}};
 const bool late=beatDue;for(int k=late?0:line?2:1;k>0&&beatC.wait_for(g,std::chrono::milliseconds(60),[]{return beatDue;});k--)if(k>1)next();
 line=late;next();screenWait+=tick()-t;}
