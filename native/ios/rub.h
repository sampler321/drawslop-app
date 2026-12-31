// While something is rubbed out the app says where: all that changed lies in that box of the drawing. A line that is cut is another line then, and its whole box was painted again for
// every picture, with all that lies in it: in a full layer that was the page. As in win/part.h.
#pragma once
/// any, b: where, since the picture of the layer was last up to date; bad: something else changed as well. owe: what of the screen was only painted in part so far. It is painted as
/// a whole once the hand is up, so nothing depends on this in the end.
struct Rub{bool any=false,bad=false;float b[4]={0,0,0,0};Box owe={0,0,0,0};bool rough()const{return !owe.empty();}};static Rub rubs[MAXL];
static struct{bool on=false,up=false;float b[4]={0,0,0,0};}rubNext,rubNow;
static void rubJoin(bool had,float*o,const float*b){for(int k=0;k<2;k++){o[k]=had?std::min(o[k],b[k]):b[k];o[k+2]=had?std::max(o[k+2],b[k+2]):b[k+2];}}
/// Nothing: the hand is up. Said, for the last move may come with the same frame.
API void ds_spot(const float*b,size_t n){if(n<4){rubNext.up=true;return;}rubJoin(rubNext.on,rubNext.b,b);rubNext.on=true;}
static void rubFrame(){rubNow=rubNext;rubNow.on&=!rubNow.up;rubNext.on=rubNext.up=false;}
/// Every frame, before layer t is looked at: the box that all changes lie in, or nothing when that is not known. Then, and when the view moves on, what is owed counts as not right yet.
/// late: the last changes are not in its picture yet, so they count as well.
static const float*rubbing(LState&z,int t,bool dirty,bool late,const float*m,bool force){static const bool off=getenv("DS_NORUB");if(off)return nullptr;/* to compare */ Rub&r=rubs[t];if(!late)r.any=r.bad=false;if(dirty){if(rubNow.on){rubJoin(r.any,r.b,rubNow.b);r.any=true;}else r.bad=true;}
 const bool here=!memcmp(z.m,m,24),on=r.any&&!r.bad&&z.ok&&!z.soft&&here&&!force;if(r.rough()&&((dirty&&!on)||!here)){z.over=join(z.over,r.owe);r.owe={0,0,0,0};}return on?r.b:nullptr;}
