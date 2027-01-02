// Where a layer has paint, for native/win/fit.h and native/android/fit.h.
#pragma once
/// The box of the window that draws [a,c) can reach, on whole squares of 16: a chip works on two by two dots at once, and they have to be the same four as on the page. False: that is not known.
static bool fitBox(const float*m,const DsDraw*d,size_t a,size_t c,D3D11_RECT&o){auto up=[](LONG v,LONG k){return(v+k-1)/k*k;};o={(LONG)tw,(LONG)th,0,0};for(size_t q=a;q<c;q++){const DsDraw&x=d[q];if(!x.count||x.kind==8||x.kind==GROUND)continue;if(x.kind>7)return false;D3D11_RECT v;if(screenBox(m,x.x0,x.y0,x.x1,x.y1,v))o={std::min(o.left,v.left),std::min(o.top,v.top),std::max(o.right,v.right),std::max(o.bottom,v.bottom)};}
 if(o.right<=o.left||o.bottom<=o.top){o={0,0,16,16};return true;}o.left=std::max<LONG>(0,o.left-8)&~15;o.top=std::max<LONG>(0,o.top-8)&~15;o.right=std::min<LONG>((LONG)tw,o.left+up(o.right+8-o.left,128));o.bottom=std::min<LONG>((LONG)th,o.top+up(o.bottom+8-o.top,128));return true;}
