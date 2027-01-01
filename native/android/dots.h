// How many dots the chip has to paint for a picture, and for what: a tablet has few to spend, and what takes them can not be seen from how long a picture took. Counted by box: what
// a line leaves empty in its box counts as well. For the log, and for tests that compare the work and not the computer.
#pragma once
enum{DOT_OTHER,DOT_UNDER,DOT_LINE,DOT_DAB,DOT_COPY,DOT_LAY,DOT_STACK,DOT_FACE,DOT_SHOW,DOT_KINDS};
struct Tally{double now[DOT_KINDS]={},sum[DOT_KINDS]={},most[DOT_KINDS]={};UINT passes=0,passSum=0,n=0;int kind=DOT_OTHER;const void*last=0;bool apart=false;/* the dots were counted already */
 /// `k` dots are painted in picture `t`, or copied to it. Going from one picture to another is what costs such a chip most beside them.
 void to(const void*t,double k,bool copy=false){if(!apart)now[kind]+=k;if(copy||t!=last)passes++;last=copy?0:t;}
 /// A picture is done. One that the pen had no part in is not counted.
 void turn(bool drawn){if(drawn){n++;passSum+=passes;for(int i=0;i<DOT_KINDS;i++){sum[i]+=now[i];most[i]=std::max(most[i],now[i]);}}for(double&v:now)v=0;passes=0;last=0;}
 void tell(const char*w){if(!n)return;static const char*N[]={"other","under the stroke","lines","dabs","copies","laying down","layers","interface","window"};std::string s;char b[90];double all=0;for(int i=0;i<DOT_KINDS;i++){all+=sum[i];if(sum[i]>0){snprintf(b,sizeof b,", %s %.0f (%.0f)",N[i],sum[i]/n/1e3,most[i]/1e3);s+=b;}}
  logf("dots while drawing%s%s, K a picture (most): all %.0f%s; %.1f changes of picture, %u pictures",*w?" ":"",w,all/n/1e3,s.c_str(),(double)passSum/n,n);*this=Tally{};}};
static Tally tallyAll;static Tally*const tally=&tallyAll;
/// As long as it is there, dots count for `k`.
struct DotsFor{int was;DotsFor(int k):was(tallyAll.kind){tallyAll.kind=k;}~DotsFor(){tallyAll.kind=was;}DotsFor(const DotsFor&)=delete;};
