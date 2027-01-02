// What can be let go, and when. Everything here is made again when it is wanted; the order is: what costs least to make again goes first.
#pragma once
static const uint32_t noSpare=getenv("DS_NOSPARE")?(uint32_t)atoi(getenv("DS_NOSPARE")):0; // to measure what each part is worth: 1 off screen, 2 small pictures, 4 when memory is short, 8 everything is painted anew when the app comes back
/// The app is off screen, and an app that holds much is the first the system closes. What stays is
/// what it needs to go on where it was: the layers as they are, the small picture put together, the large pictures that are cut to their paint, and
/// what the slowest strokes carry, as far as it is little. Nothing here may ask work of the chip: it is off limits by now.
static std::atomic<bool>back_{false}; // comes back on the screen with the next frame
static void keepCuts(size_t most){K.job=-1;K.tmp=K.back=K.bef=K.jobBef=K.msk=nil;cutSpare=nil;size_t sum=0;for(auto&c:cutK)sum+=c.t.allocatedSize;if(noSpare&8||sum>most){K=Set();uncutK();return;}for(int t=0;t<MAXL;t++)if(K.ly[t]){K.ly[t]=nil;K.mip[t]=Mip{};K.ls[t]=LState{};}}
static void leave(){back_=true;if(noSpare&1)return;ease();pool.clear();lm.clear();lmAcc=nil;past.clear();olds.clear();aheadOff();mixNow={};kept.clear();uiP.clear();bases.clear();for(auto&h:half)h=Half{};keepCuts(128u<<20);H=Set();R=Set();uncutN();for(int i=0;i<MAXL;i++){N.ly[i]=nil;N.mip[i]=Mip{};N.ls[i]=LState{};}N.job=-1;for(Set*s:{&M,&N}){s->job=-1;s->back=s->bef=s->jobBef=s->msk=s->tmp=s->live=nil;s->lvAt=-1;}cutSpareM=nil;lighten(144u<<20);trimP();}
/// Back on the screen. What was painted before is still there, unless some work was refused or failed, and mend() sees to that. So only what was not
/// finished is painted anew. What changed meanwhile was noted, see ds_frame().
static void goOn(){H=Set();for(Set*s:{&M,&N,&K}){for(int t=0;t<MAXL;t++){LState&z=s->ls[t];bool held=false;if(s==&M)for(auto*v:{&splits,&leaving})for(auto&q:*v)held|=q.of==t;if(held||t==s->job||z.soft||!z.over.empty()||!z.over2.empty()||z.bare||(!s->ly[t]&&!(s==&K&&hasK(t))&&!(s==&M&&hasM(t))&&!(s==&N&&packN[t].on))){z.ok=false;z.it.clear();}}s->job=-1;s->drawn=false;}}
/// Memory as the system sees it: how much more the app may take, 0 when that is not known. DS_LEFT says it for tests.
static size_t leftMem(){
#if TARGET_OS_IPHONE
 return os_proc_available_memory();
#else
 static const size_t most=getenv("DS_LEFT")?(size_t)atoi(getenv("DS_LEFT"))<<20:0;if(!most)return 0;task_vm_info_data_t v;mach_msg_type_number_t c=TASK_VM_INFO_COUNT;if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&c))return 0;return v.phys_footprint<most?most-v.phys_footprint:1;
#endif
}
/// The system warns late, and one large step can go past what is left at once. So the app looks for itself, four times a second, and lets go in steps:
/// under 700 MB left the pictures painted ahead (nobody has seen them yet), under 500 the views seen before and the pictures for undo, under 300 all
/// that only helps, as after a warning of the system. A step is taken back once there is clearly more again (300 MB for the first,
/// for what is painted ahead takes up to 200, 150 for the others), so nothing goes and comes all the time.
static void watchMem(){if(noSpare&4)return;static uint32_t at;uint32_t t=nowms();if(t-at<250)return;at=t;size_t l=leftMem();if(!l){memStep=0;return;}static const size_t edge[4]={(size_t)-1,700u<<20,500u<<20,300u<<20};int was=memStep,now=0;while(now<3&&l<edge[now+1])now++;while(now<was&&l<edge[now+1]+((now?150u:300u)<<20))now++;memStep=now;
 if(now>0){std::erase_if(olds,[](const OldView&o){return o.early;});if(A.w)aheadOff();}if(now>1){olds.clear();past.clear();}if(now>2&&was<3)lean=true;
 if(now>was){char b[100];snprintf(b,sizeof b,"%zu MB left: step %d of letting go of spare pictures",l>>20,now);trouble(b);}}
/// Whether there is room for pictures that only help: every layer once more, large.
static bool roomFor(size_t bytes){size_t l=leftMem();return !l||(noSpare&4)||l>bytes+(400u<<20);}
/// How many MB the app may still take, 0 when that is not known: an export takes fewer pictures at once when that is little.
/// Small blocks the app let go of, the allocator keeps for a while, and the system counts them as used. When it gets tight it is asked to hand them back first.
/// (Large ones the iPad gives back at once. The Mac keeps up to a gigabyte of them, which no request changes: measure with MallocLargeCache=0.)
#include <malloc/malloc.h>
API uint32_t ds_left(void){size_t l=leftMem();static uint32_t at;uint32_t t=nowms();if(l&&l<(1800u<<20)&&exporting&&t-at>250){at=t;malloc_zone_pressure_relief(nullptr,0);l=leftMem();}return l?(uint32_t)std::max<size_t>(l>>20,1):0;}
