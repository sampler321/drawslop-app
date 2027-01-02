// Leaving the app and coming back. As on the iPad the drawing is saved as soon as another app is in front; the app only stops when nothing of it is on the
// screen any more. Behind a share menu or beside another app it goes on.
#pragma once
#include <malloc.h>
static bool talking=true,rested; // talking: Java has the word (before the start, in a dialog, after the end) and the drawing is saved. rested: off the screen, saved, and waiting
/// Off the screen: an app that holds much is the first Android closes. Only what the renderer itself lets go of between two frames, and makes again when it is wanted.
/// As leave() in native/ios/spare.h: the layers stay as they are, and what an export is in the middle of.
static void empty(Sim&s);static bool glassOff;
static void letGo(){if(glGone)return;basesGone(0);spareGone();filling.drop();for(auto&g:growing)g.drop();if(job.t<0){slow.drop();layingGone();SAFE(ex.backV);SAFE(ex.backT);}
 if(downs.empty()){lm.clear();lmA.drop();SAFE(ex.liveV);SAFE(ex.liveT);}if(!exporting)mixNow.drop();if(!mixNow.key)empty(aheadSim);empty(scratch);
 for(int i=0;i<4;i++){SAFE(pt.v[i]);SAFE(pt.r[i]);SAFE(pt.t[i]);}mx.drop();SAFE(udV);SAFE(udT);for(auto&q:idle_)SAFE(q.t);idle_.clear();spareTex.gone();
 size_t sum=0;for(auto&p:carries)sum+=p.second->bytes();while(sum>(144u<<20)&&!carries.empty()){auto k=carries.begin();for(auto i=carries.begin();i!=carries.end();++i)if(i->second->used<k->second->used)k=i;sum-=k->second->bytes();carries.erase(k);}
 // What every picture is painted in holds nothing between two of them, and with its samples it takes more than all of the above.
 if(tw&&canPaint()){C->OMSetRenderTargets(0,0,0);SAFE(msR);SAFE(dsV);SAFE(msT);SAFE(dsT);quickGone();Close::gone();Fit::gone();ahead_.gone();keptDabs.drop();faceGone();glassOff=true;}C->Flush();mallopt(M_PURGE,0);}
/// The tablet saves power, or its battery is under a fifth and it is not plugged in.
static bool powerLow(){static double at=-1e9;static bool low=false;if(tick()-at>15000){at=tick();static jmethodID m=E->GetMethodID(Me,"saving","()Z");const bool was=low;low=m&&E->CallBooleanMethod(me,m);if(threw())low=false;if(low!=was)logf(low?"power is short: nothing is painted ahead":"power enough to paint ahead");}return low;}
/// Before the app goes on, that is there again. Where there is no room for it ds_frame() sees to it.
static void glassAgain(){if(!glassOff)return;glassOff=false;if(glGone||!tw||msT)return;D3D11_TEXTURE2D_DESC d={tw,th,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{ms,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};if(SUCCEEDED(D->CreateTexture2D(&d,0,&msT)))D->CreateRenderTargetView(msT,0,&msR);
 d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(SUCCEEDED(D->CreateTexture2D(&d,0,&dsT)))D->CreateDepthStencilView(dsT,0,&dsV);}
/// 1 in front, 2 not in front, 3 on the screen, 4 off the screen, 5 the tablet is short of memory.
J(void,away)(JNIEnv*,jobject,jint how){
 if(how<3){if(how==2){DsEv e={};e.kind=12;e.t=nowms();post(e);}boxOn(how==1);return;}
 if(how==5){static uint32_t at;static bool once;{std::lock_guard<std::mutex>g(mu);if(asleep||(once&&nowms()-at<30000))return;}once=true;at=nowms();logf("short of memory: saved");DsEv e={};e.kind=12;e.t=at;post(e);return;}
 std::unique_lock<std::mutex>g(mu);asleep=how==4;if(!asleep)rested=false;cv.notify_all();
 // Until this returns Android does not close the app: a large drawing takes a moment to write.
 if(asleep&&!script&&!cv.wait_for(g,std::chrono::seconds(3),[]{return talking||rested;}))logf("left before everything was saved");}
