// How many dots the chip has to paint for a picture, and for what: a tablet has few to spend, and what takes them can not be seen from how long a picture took. Counted by box: what
// a line leaves empty in its box counts as well. For the log, and for tests that compare the work and not the computer.
#pragma once
enum{DOT_OTHER,DOT_UNDER,DOT_LINE,DOT_DAB,DOT_COPY,DOT_LAY,DOT_STACK,DOT_FACE,DOT_SHOW,DOT_KINDS};
struct Tally{double now[DOT_KINDS]={},sum[DOT_KINDS]={},most[DOT_KINDS]={},every[DOT_KINDS]={};/* all there was since a test last asked, with the pen or without: changes of picture, layers painted */UINT everyPass=0,layers=0;UINT passes=0,passSum=0,n=0,shown=0,waits=0;/* pictures since then, and how many of them were not finished yet */int kind=DOT_OTHER;const void*last=0;bool apart=false;/* the dots were counted already */
 /// `k` dots are painted in picture `t`, or copied to it. Going from one picture to another is what costs such a chip most beside them.
 void to(const void*t,double k,bool copy=false){if(!apart)now[kind]+=k;if(copy||t!=last)passes++;last=copy?0:t;}
 /// A picture is done. One that the pen had no part in is not counted.
 void turn(bool drawn,bool waits_=false){shown++;waits+=waits_;if(drawn){n++;passSum+=passes;for(int i=0;i<DOT_KINDS;i++){sum[i]+=now[i];most[i]=std::max(most[i],now[i]);}}for(int i=0;i<DOT_KINDS;i++)every[i]+=now[i];everyPass+=passes;for(double&v:now)v=0;passes=0;last=0;}
 void tell(const char*w){if(*w){double k=0;std::string s;char b[60];for(int i=0;i<DOT_KINDS;i++){k+=every[i];snprintf(b,sizeof b,"%s%.0f",i?" ":"",every[i]/1e6);s+=b;}logf("WORK %s: %.0fM dots (%s), %u changes of picture, %u layers; %u pictures, %u not finished; held %.0f MB, most %.0f",w,k/1e6,s.c_str(),everyPass,layers,shown,waits,heldPics.now/1048576,heldPics.most/1048576);heldPics.most=heldPics.now;for(double&v:every)v=0;everyPass=layers=shown=waits=0;}if(!n)return;static const char*N[]={"other","under the stroke","lines","dabs","copies","laying down","layers","interface","window"};std::string s;char b[90];double all=0;for(int i=0;i<DOT_KINDS;i++){all+=sum[i];if(sum[i]>0){snprintf(b,sizeof b,", %s %.0f (%.0f)",N[i],sum[i]/n/1e3,most[i]/1e3);s+=b;}}
  logf("dots while drawing%s%s, K a picture (most): all %.0f%s; %.1f changes of picture, %u pictures",*w?" ":"",w,all/n/1e3,s.c_str(),(double)passSum/n,n);for(int i=0;i<DOT_KINDS;i++)sum[i]=most[i]=0;passSum=n=0;}};
static Tally tallyAll;static Tally*const tally=&tallyAll;
/// As long as it is there, dots count for `k`.
struct DotsFor{int was;DotsFor(int k):was(tallyAll.kind){tallyAll.kind=k;}~DotsFor(){tallyAll.kind=was;}DotsFor(const DotsFor&)=delete;};
