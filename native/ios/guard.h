// Keeps lost work on the graphics chip off the screen. A command buffer can fail: too much geometry for the chip's own memory, too long at
// one go, no memory left, the app just off screen. What it was drawing on is then left as noise. So: a picture is shown only when it was
// finished and nothing before it failed, everything the lost work made is made again (mend()), and what happened goes into a small log.
#pragma once
#include <deque>
#include <cstdarg>
#if TARGET_OS_IPHONE
#include <os/proc.h>
#endif
static bool roomy; // many samples a pixel are kept in main memory: slower to fill and larger, but any number of shapes fits
static std::atomic<int>bad{0};static std::atomic<bool>again{false};static std::atomic<uint64_t>done{0};static std::atomic<int>lost{0};static float work; // bad: how work failed since the last mend(); again: one more frame is wanted; lost: failures since the last good frame; work: rough shaded pixels in the buffer at hand
// ---- the log: graphics.txt next to the drawings, never over 48 KB
static dispatch_queue_t logQ;static NSString*logP;
/// The same trouble is told once a second at most, and there are at most 300 lines a run.
static void trouble(const char*what){static std::mutex m;static std::map<std::string,std::pair<double,int>>last;static int n;std::lock_guard<std::mutex>g(m);double t=CACurrentMediaTime();auto&l=last[what];if(l.second&&t-l.first<1){l.second++;return;}int more=l.second>1?l.second-1:0;l={t,1};if(!logQ||++n>300)return;
 double mb=0;
#if TARGET_OS_IPHONE
 mb=os_proc_available_memory()/1048576.;
#endif
 NSLog(@"%s",what);NSString*s=[NSString stringWithFormat:@"%@ +%.1f s: %s%@ (%.0f MB in use by graphics, %.0f MB left for the app)\n",[NSDateFormatter localizedStringFromDate:NSDate.date dateStyle:NSDateFormatterShortStyle timeStyle:NSDateFormatterMediumStyle],t-t0_,what,more?[NSString stringWithFormat:@", and %d times more before",more]:@"",D.currentAllocatedSize/1048576.,mb];
 dispatch_async(logQ,^{FILE*f=fopen(logP.fileSystemRepresentation,"a");if(f){fputs(s.UTF8String,f);fclose(f);}});}
static void startLog(){
#if TARGET_OS_IPHONE
 NSString*d=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
#else
 NSString*d=getenv("DS_DATA")?@(getenv("DS_DATA")):nil;
#endif
 if(!d)return;logP=[d stringByAppendingPathComponent:@"graphics.txt"];logQ=dispatch_queue_create("log",DISPATCH_QUEUE_SERIAL);
 dispatch_async(logQ,^{NSData*o=[NSData dataWithContentsOfFile:logP];if(o.length>24576)[[o subdataWithRange:NSMakeRange(o.length-16384,16384)]writeToFile:logP atomically:YES];});}
// ---- command buffers
/// How many shaded pixels the chip does in a millisecond, learned from what it did so far. An iPad of 2017 does some 70 thousand with a heavy brush,
/// a new Mac a hundred times that. DS_SPEED says it for tests, which must come out the same every time.
/// A Mac with a chip of Apple learns as well, since 2 January 2027: judged on a real one, the longest picture while a drawing opens went from 119 to 36 ms, and a page that was moved is sharp in 8 ms
/// instead of 88. Not where the chip is only simulated, as on GitHub's Macs, nor on one of Intel: those get the same work every time. DS_LEARN=1, for tests: there too; DS_LEARN=0: nowhere.
static bool learns(){static const bool v=getenv("DS_LEARN")?atoi(getenv("DS_LEARN")):TARGET_OS_IPHONE||([D supportsFamily:MTLGPUFamilyApple7]&&![D.name containsString:@"Paravirtual"]);return v;}
static std::atomic<float>speed{TARGET_OS_IPHONE?1.5e5f:0.f}; // a Mac begins with a million, see gpu()
static const float fixedSpeed=getenv("DS_SPEED")?atof(getenv("DS_SPEED")):0;
static float pace(){return fixedSpeed>0?fixedSpeed:speed.load();} // 0: as fast as can be
/// What a frame costs before any paint: laying the layers over each other, the interface. Counted as paint it made the chip look four times slower than
/// it is, and then it was given a quarter of what it can do.
static std::atomic<float>restMs{4};
/// No chip is taken for faster than its kind can be. Work that is mostly cut away before it is painted takes hardly any time: an iPad of 2017 thought itself ten
/// times as fast after half an hour of that, gave the chip far too much of the next drawing at once, and that hung for five seconds.
static float mostSpeed(){static const float v=!TARGET_OS_IPHONE?2e7f:[D supportsFamily:MTLGPUFamilyApple7]?2e7f:[D supportsFamily:MTLGPUFamilyApple5]?2e6f:4.5e5f;return v;}
/// Something new to paint, or the chip failed: begin with care, it learns again within a second.
static void careful(bool failed){float v=speed;if(v>0)speed=std::min(v,failed?8e4f:2e5f);}
static void learn(float px,double ms){
#if !TARGET_OS_IPHONE
 // DS_WOBBLE=12, for tests: a chip whose speed is told now slow, now fast, as an iPad's was on 27 Dec, turning after so many pieces of work. Not with DS_SPEED.
 static const int turn=getenv("DS_WOBBLE")?std::max(1,atoi(getenv("DS_WOBBLE"))):0;static std::atomic<int>n{0};if(turn&&px>1e6f)speed=(n++/turn)%2?2.1e6f:6.8e5f;
#endif
 if(px<2e5f&&ms>.2){float o=restMs;restMs=std::clamp(o+((float)ms-o)*((float)ms<o?.3f:.03f),.2f,12.f);}if(px<1e6f||ms<=0)return;ms=std::max({ms-restMs*.9,ms*.3,.25}); /* under a millisecond counts as well: a fast chip that was taken for a slow one got so little to do that it never was asked */ if(!learns())return;
 float v=std::clamp((float)(px/ms),2e4f,mostSpeed()),o=speed;speed=v<o&&ms>50?v:o*powf(v/o,v<o?.35f:.2f); // slower at once, faster with care. By how many times, not by how much: one piece of work that was mostly cut away counted for more than ten real ones
 static std::atomic<double>told{-1e9};double t=CACurrentMediaTime();if(t-told>120){told=t;char b[120];snprintf(b,sizeof b,"pace: %.0f thousand brush pixels a millisecond (last: %.1fM in %.0f ms)",speed/1e3,px/1e6,ms);trouble(b);}
}
/// Rough shaded pixels in one command buffer: far more than an ordinary frame, far less than what the system cuts off. Less after each failure in a row.
static float slice(){static const float most=
#if TARGET_OS_IPHONE
 6e7f;
#else
 getenv("DS_SLICE")?atof(getenv("DS_SLICE")):6e7f;
#endif
 float v=TARGET_OS_IPHONE||fixedSpeed>0?pace():0; /* the same on every Mac: where a long stroke is cut in two, a dot can be rounded another way */ return(v>0?std::clamp(v*40,1e6f,most):most)/(float)(1<<std::min(lost.load()*2,6));}
static double workDone,workEver; // all of it since a test asked, and since the app began
static std::atomic<double>chipMs{0},chipPx{0}; // how long the chip was at it and how many brush pixels it did, all together; only for telling
static uint64_t seq=1; // number of the command buffer at hand
#if TARGET_OS_IPHONE
static const double chipPace=0;static void asSlow(id<MTLCommandBuffer>){}static void queued(id<MTLCommandBuffer>,float){}
#else
/// DS_CHIP=100000, for tests: a chip that does so many brush pixels a millisecond, as an iPad's. Whoever waits for work waits as long as that would take.
static const double chipPace=getenv("DS_CHIP")?atof(getenv("DS_CHIP")):0;static double chipFree;static std::map<const void*,double>chipDone;
static void queued(id<MTLCommandBuffer>c,float w){if(!chipPace)return;chipFree=std::max(chipFree,CACurrentMediaTime())+w/chipPace/1000;if(chipDone.size()>4000)chipDone.clear();chipDone[(__bridge const void*)c]=chipFree;}
static void asSlow(id<MTLCommandBuffer>c){if(!chipPace)return;auto i=chipDone.find((__bridge const void*)c);if(i==chipDone.end())return;double s=i->second-CACurrentMediaTime();if(s>0)usleep((useconds_t)(s*1e6));}
#endif
/// Hands the work so far to the chip. `then` hears whether that, and all before it, went well.
static id<MTLCommandBuffer>send(void(^then)(id<MTLCommandBuffer>,bool)){id<MTLCommandBuffer>c=cmd();CB=nil;uint64_t n=seq++;float w=work;work=0;workDone+=w;workEver+=w;bool full=then;
 [c addCompletedHandler:^(id<MTLCommandBuffer>q){bool ok=!q.error;chipMs=chipMs.load()+(q.GPUEndTime-q.GPUStartTime)*1000;chipPx=chipPx.load()+w;if(!ok){int code=(int)q.error.code;if(!bad)bad=code?code:-1;again=true;char b[400];snprintf(b,sizeof b,"lost a frame, error %d, %.0f ms, work %.1fM: %s",code,(q.GPUEndTime-q.GPUStartTime)*1000,w/1e6,q.error.localizedDescription.UTF8String);if(code!=MTLCommandBufferErrorNotPermitted){lost++;careful(true);}trouble(b);}
  else if(!bad){done=n;if(full)lost=0;double ms=(q.GPUEndTime-q.GPUStartTime)*1000;learn(w,ms);if(ms>700){char b[120];snprintf(b,sizeof b,"slow: about %.0f s for one piece of work (%.0fM)",ms/1000,w/1e6);trouble(b);}}
  if(then)then(q,ok&&!bad);}];queued(c,w);[c commit];return c;}
/// Between two passes: what there is so far goes first, so that no single buffer takes too long. The order stays, and so does the picture.
static void breathe(){send(nil);}
/// Sends the work and waits for it. False when it, or something it builds on, failed.
static bool finish(){id<MTLCommandBuffer>c=send(nil);[c waitUntilCompleted];asSlow(c);return !c.error&&!bad;}
// ---- what is copied into the chip's memory can get lost with a failed buffer too, so it is kept until it has arrived
struct Up{uint64_t at;void(^go)(void);size_t bytes;};static std::deque<Up>ups;
static void upload(void(^go)(void),size_t bytes=0){while(!ups.empty()&&ups.front().at<=done)ups.pop_front();ups.push_back({seq,go,bytes});go();}
static void replay(){for(auto&u:ups){u.at=seq;u.go();}}
