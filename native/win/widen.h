// A smudge under the pen that outgrows its canvas. All of it was worked out once more then, step by step from where it began: the longer the stroke, the longer the app stood still, and that
// several times in one stroke. Now the canvas gets more room around it and keeps what is on it, as on the iPad (widen() in native/ios/host_ios.mm).
#pragma once
static ID3D11ComputeShader*csG;
/// The canvas `s` with the corners `u`, over what lies under the stroke there. False: nothing happened, and the stroke is to be worked out anew.
static bool widen(Sim&s,Carry&c,uint32_t row,float sg,ID3D11ShaderResourceView*base,int bx,int by,const int*u){if(!csG||copyAll()||!s.cv.u||u[0]>s.x||u[1]>s.y||u[2]<s.x+s.w||u[3]<s.y+s.h)return false;Sim n;if(!n.prep(u[0],u[1],u[2]-u[0],u[3]-u[1]))return false;
 const int flip=s.flip;simulate(n,c,{},row,sg,base,bx,by,true);float b[24]={(float)(s.x-n.x),(float)(s.y-n.y),(float)s.w,(float)s.h,(float)n.w};put(cbB,b,96);ID3D11Buffer*cb[3]={cbS,cbC,cbB};C->CSSetConstantBuffers(0,3,cb);
#ifdef _WIN32
 ID3D11UnorderedAccessView*v[7]={0,n.cv.u,n.un.u,s.cv.u,s.un.u,n.seen.u,s.seen.u};
#else
 ID3D11UnorderedAccessView*v[7]={0,n.cv.u,n.un.u,s.cv.u,s.un.u};
#endif
 C->CSSetUnorderedAccessViews(0,7,v,0);C->CSSetShader(csG,0,0);C->Dispatch((s.w+7)/8,(s.h+7)/8,1);ID3D11UnorderedAccessView*no[7]={};C->CSSetUnorderedAccessViews(0,7,no,0);
 std::swap(n.cv,s.cv);std::swap(n.un,s.un);std::swap(n.seen,s.seen);s.x=n.x;s.y=n.y;s.w=n.w;s.h=n.h;s.cells=n.cells;s.flip=flip;return true;}
