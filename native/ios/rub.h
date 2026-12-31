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
static const float*rubbing(LState&z,int t,bool dirty,bool late,const float*m,bool force){static const bool off=getenv("DS_NORUB");if(off)return nullptr;/* to compare */ Rub&r=rubs[t];if(!late)r.any=r.bad=false;if(dirty){if(rubNow.on){rubJoin(r.any,r.b,rubNow.b);r.any=true;}else{r.bad=true;if(!lent.empty()){lent.clear();laying[0]={};/* it may hold on to what was lent */}}}
 const bool here=!memcmp(z.m,m,24),on=r.any&&!r.bad&&z.ok&&!z.soft&&here&&!force;if(r.rough()&&((dirty&&!on)||!here)){z.over=join(z.over,r.owe);r.owe={0,0,0,0};}return on?r.b:nullptr;}
static float apart(const DsVtx&a,const DsVtx&b){return hypotf(a.x-b.x,a.y-b.y);}
/// How far the dabs of `v` are off those at the same place of `was`, each in steps: a stroke that is cut keeps count of its steps (t), so a piece finds its own. Less than 0: no piece.
static float pieceOf(const DsVtx*v,size_t n,const std::vector<DsVtx>&was){float sum=0;size_t j=0;const size_t m=was.size();if(!m)return -1;for(size_t i=0;i<n;i++){while(j+1<m&&fabsf(was[j+1].t-v[i].t)<=fabsf(was[j].t-v[i].t))j++;if(fabsf(was[j].t-v[i].t)>1)return -1;
  const float e=apart(was[j],v[i])/(std::max(j?apart(was[j],was[j-1]):0.f,j+1<m?apart(was[j],was[j+1]):0.f)+.05f);if(e>1.5f)return -1;sum+=e;}return sum;}
/// A smudge picks up something else with every line under it that is cut, and with every cut of its own: to work that out for each picture took so long that nothing of the eraser was
/// seen. While the hand is down it goes on with what it carried before, or what the stroke did that it is a piece of. False when that is not there for one of them. As in win/lend.h.
static bool lend(const DsDraw*d,size_t a,size_t k){for(size_t q=a;q<k;q++){const DsDraw&x=d[q];if(x.kind==GROUND){const size_t z=std::min(k,q+1+(size_t)x.count),at=layerAt;layerAt=q+1;const bool ok=lend(d,q+1,z);layerAt=at;if(!ok)return false;q=z-1;continue;}if(x.kind!=7||!x.count||x.src)continue;const uint64_t key=keyOf(d,q);if(carries.count(key)||lent.count(key))continue;
  if(x.start+(size_t)x.count>nS)return false;const DsVtx*v=pointsAt(x.start,x.count);Carried got;float least=1e9f;const int N=(int)rows()[(x.row&0x3fffffff)+4].c1[2];
  for(auto&p:carries){const Carried&c=p.second;if((int)lroundf(c->N/c->f)!=N)continue;const float e=pieceOf(v,x.count,c->way);if(e>=0&&(e<least-.01f||(e<least+.01f&&c->used>got->used))){got=c;least=std::min(e,least);}}
  if(!got)return false;got->used=stamp;lent[key]=got;}return true;}
