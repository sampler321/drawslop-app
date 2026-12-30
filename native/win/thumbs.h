// The little pictures in the list of layers. Included by host_win.cpp before ds_frame().
#pragma once
/// One reads its layer where that lay when it was painted: hidden layers, and those not painted yet after a zoom, a turn or a shift, still show an earlier view,
/// and the app only knows the one of now. As in ds_frame() in native/ios/host_ios.mm.
static const DsVtx*thumbsWhere(const DsFrame*f,const DsVtx*u,size_t nu,const DsUi*uc,size_t nuc){static std::vector<DsVtx>o;bool any=false;
 for(size_t i=0;i<nuc;i++){if(uc[i].kind!=2||(size_t)uc[i].start+uc[i].count>nu)continue;const int t=uc[i].tex%MAXL;if(!lyV[t]||!memcmp(ls[t].m,f->m,24))continue;if(!any){any=true;o.assign(u,u+nu);}
  float w[8];warp(ls[t].m,f->m,w);for(uint32_t j=0;j<uc[i].count;j++){DsVtx&v=o[uc[i].start+j];const float x=v.u*tw,y=v.v*th;v.u=(w[0]*x+w[1]*y+w[2])/tw;v.v=(w[4]*x+w[5]*y+w[6])/th;}}
 if(any)dyn(vbU,nU,o.data(),nu);return any?o.data():u;}
