// The app is in front and memory runs out: what only helps goes back in steps, as watchMem() in native/ios/spare.h does, before Android closes the app. Android 14 and newer no longer warn.
#pragma once
#include <malloc.h>
static void empty(Sim&s){s.cv.drop();s.un.drop();s.seen.drop();for(auto&q:s.f)q.drop();s.cells=0;}
/// Looks four times a second. What painting takes goes only between strokes when nothing is half painted: then all of this is made again when it is asked for, and the picture stays as it is.
/// What nobody uses this moment goes at any time: a full drawing is painted for seconds on end, and that is when memory runs out.
/// What smudges carried keeps a quarter of what is left, as on the iPad. Under 500 MB left what painting takes goes too, under 300 also all that lay under
/// smudges and the pictures of hidden layers, and the drawing is saved. A step is taken back once there is 150 MB more, so nothing goes and comes all the time.
static void roomLook(){static double at=-1e9,saved=-1e9;static int done;static uint32_t letAt;int&step=roomStep;const double t=tick();static int held;if(glGone||t-at<250)return;at=t;const bool busy=job.t>=0||!downs.empty();
 if(busy||(!mixNow.key&&besides.empty())||exporting)held=0;else if(++held>=8){mixesGone();held=0;} // a smudge half worked out waits for its layer; after two seconds without one nobody comes for it any more (it was undone, or the drawing closed). An export does come back for it, however long it takes
 const uint32_t l=ds_left();if(!l)return;
 static const uint32_t edge[3]={~0u,500,300};const int was=step;int s=0;while(s<2&&l<edge[s+1])s++;while(s<was&&l<edge[s+1]+150)s++;step=s;
 const size_t most=s>1?(size_t)144<<20:carryMax();size_t sum=0;for(auto&p:carries)sum+=p.second->bytes();bool less=false;
 while(sum>most&&!carries.empty()){auto k=carries.begin();for(auto i=carries.begin();i!=carries.end();++i)if(i->second->used<k->second->used)k=i;sum-=k->second->bytes();carries.erase(k);less=true;}
 if(s>0){basesGone(1);spareTex.gone();Fit::gone();ahead_.gone();}done=std::min(done,s);if(s>was){less=true;if(s>1)basesGone(0);/* once: what is being worked out would never be done */logf("%u MB left: step %d of letting go of what only helps%s",l,s,busy?", in the middle of painting":"");}
 if(s>1&&downs.empty()&&t-saved>60000){saved=t;DsEv e={};e.kind=12;e.t=nowms();post(e);}
 // Painting asked for it again: as long as memory is short it goes whenever the hand has rested for a moment.
 const bool again_=s>0&&letAt<touched&&nowms()-touched>2000;
 if((s>done||again_)&&!busy&&(!mixNow.key||exporting)){done=s;letAt=nowms();less=true;if(s>1)basesGone(0);slow.drop();filling.drop();empty(scratch);if(!mixNow.key)empty(aheadSim);for(int i=0;i<4;i++){SAFE(pt.v[i]);SAFE(pt.r[i]);SAFE(pt.t[i]);}mx.drop();SAFE(udV);SAFE(udT);
#ifdef M_PURGE
  if(s>1)mallopt(M_PURGE,0);
#endif
 }
 // A hidden layer keeps its picture for when it is shown again: as much as a visible one, and painted anew it is the same. Its small one in the list is empty meanwhile.
 if(s>1&&!exporting)for(auto&q:ll){const int t=(int)(q.tex%MAXL);if(q.visible||!lyT[t]||t==job.t)continue;SAFE(lyV[t]);SAFE(lyT[t]);ls[t]=LState{};dirt[t]=true;less=true;}
 if(less)glFlush();}
