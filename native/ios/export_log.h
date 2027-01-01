// One line in graphics.txt for every export: how long it took, how much was painted for it, the most memory the app used meanwhile, and how large
// the file is. That way an iPad says itself what an export costs there. The name of the drawing is not in it.
#include <mach/mach.h>
static dispatch_source_t outTimer;static double outFrom,outWork;static size_t outEver;static std::atomic<size_t>outPeak{0};
static void outMem(size_t*ever){task_vm_info_data_t v;mach_msg_type_number_t c=TASK_VM_INFO_COUNT;if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&c))return;
 size_t m=v.phys_footprint,o=outPeak;while(m>o&&!outPeak.compare_exchange_weak(o,m)){}if(ever)*ever=(size_t)v.ledger_phys_footprint_peak;}
/// Without words an export begins. With words it is over: what it was, and how it ended; `path` is its file, if there is one.
API void ds_export_log(const uint8_t*p,size_t n,const uint8_t*path,size_t m){@autoreleasepool{
 if(!n){if(outTimer)dispatch_source_cancel(outTimer);outPeak=0;outFrom=CACurrentMediaTime();outWork=workEver;outMem(&outEver);
  outTimer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_global_queue(QOS_CLASS_UTILITY,0));dispatch_source_set_timer(outTimer,DISPATCH_TIME_NOW,20*NSEC_PER_MSEC,5*NSEC_PER_MSEC);
  dispatch_source_set_event_handler(outTimer,^{outMem(nullptr);});dispatch_resume(outTimer);return;}
 if(!outTimer)return;dispatch_source_cancel(outTimer);outTimer=nil;
 // When the app never used as much before, the system knows the peak exactly; else it is the highest that was seen.
 size_t ever=0;outMem(&ever);size_t most=ever>outEver?ever:outPeak.load();
 double mb=0;if(m)mb=[[NSFileManager.defaultManager attributesOfItemAtPath:str(path,m) error:nil] fileSize]/1e6;
 NSString*s=[NSString stringWithFormat:@"export %@: %.1f s, %.0fM brush pixels, peak %.0f MB",str(p,n),CACurrentMediaTime()-outFrom,(workEver-outWork)/1e6,most/1048576.];
 if(mb>0)s=[s stringByAppendingFormat:@", %.1f MB file",mb];trouble(s.UTF8String);}}
/// A line of the app itself.
API void ds_note(const uint8_t*p,size_t n){@autoreleasepool{trouble(str(p,n).UTF8String);}}
