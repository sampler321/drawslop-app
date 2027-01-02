// A file of what the screen shows already: nothing is painted for it. As screenTo() in native/ios/previews.h. The app shows such a picture while a drawing opens,
// and on the home screen. Included by host_win.cpp before ds_frame().
#pragma once
#ifdef _WIN32
#include <condition_variable>
#include <mutex>
#include <thread>
/// Packs and writes pixels on another thread, made smaller when they are to be; the file is there whole or not at all. Never taken down: one may still be at it when the app closes, which waits for it.
static auto&packM=*new std::mutex;static auto&packC=*new std::condition_variable;static int packN;
static void packLater(std::wstring path,std::vector<uint8_t>px,UINT w,UINT h,UINT tw_,UINT th_,float quality){static bool once=false;if(!once){once=true;atexit([]{std::unique_lock<std::mutex>g(packM);packC.wait_for(g,std::chrono::seconds(5),[]{return!packN;});});}
 {std::lock_guard<std::mutex>g(packM);packN++;}std::thread([=,px=std::move(px)]()mutable{static auto&one=*new std::mutex;{std::lock_guard<std::mutex>turn(one);const bool com=SUCCEEDED(CoInitializeEx(0,COINIT_MULTITHREADED));const std::wstring part=path+L".shown";/* not .new: written() may be at the same picture */bool ok=false;IWICImagingFactory*F=0;IWICBitmap*bm=0;IWICBitmapScaler*sc=0;IWICFormatConverter*cv=0;IWICStream*st=0;IWICBitmapEncoder*en=0;IWICBitmapFrameEncode*fr=0;IPropertyBag2*pb=0;
  if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&F)))&&SUCCEEDED(F->CreateBitmapFromMemory(w,h,GUID_WICPixelFormat32bppBGR,w*4,(UINT)px.size(),px.data(),&bm))&&SUCCEEDED(F->CreateBitmapScaler(&sc))&&SUCCEEDED(sc->Initialize(bm,tw_,th_,WICBitmapInterpolationModeFant))&&SUCCEEDED(F->CreateFormatConverter(&cv))&&SUCCEEDED(cv->Initialize(sc,GUID_WICPixelFormat24bppBGR,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))
   &&SUCCEEDED(F->CreateStream(&st))&&SUCCEEDED(st->InitializeFromFilename(part.c_str(),GENERIC_WRITE))&&SUCCEEDED(F->CreateEncoder(quality>0?GUID_ContainerFormatJpeg:GUID_ContainerFormatPng,0,&en))&&SUCCEEDED(en->Initialize(st,WICBitmapEncoderNoCache))&&SUCCEEDED(en->CreateNewFrame(&fr,&pb))){
   if(quality>0&&pb){PROPBAG2 k={};wchar_t kn[]=L"ImageQuality";k.pstrName=kn;VARIANT v;VariantInit(&v);v.vt=VT_R4;v.fltVal=quality;pb->Write(1,&k,&v);}WICPixelFormatGUID g=GUID_WICPixelFormat24bppBGR;
   ok=SUCCEEDED(fr->Initialize(quality>0?pb:0))&&SUCCEEDED(fr->SetSize(tw_,th_))&&SUCCEEDED(fr->SetPixelFormat(&g))&&SUCCEEDED(fr->WriteSource(cv,0))&&SUCCEEDED(fr->Commit())&&SUCCEEDED(en->Commit());}
  SAFE(pb);SAFE(fr);SAFE(en);SAFE(st);SAFE(cv);SAFE(sc);SAFE(bm);SAFE(F);if(ok){ok=false;for(int i=0;i<5&&!ok;i++){if(i)Sleep(60);ok=MoveFileExW(part.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);}} /* the old one may be read just now, or be held for a moment by a virus scanner */if(!ok)DeleteFileW(part.c_str());if(com)CoUninitialize();}
  {std::lock_guard<std::mutex>g(packM);packN--;}packC.notify_all();}).detach();}
#else
static int savePng(const std::string&,ID3D11Texture2D*,UINT,UINT,float,float);
#endif
static int pieceTo(const decltype(wide(0,0))&path,ID3D11Texture2D*from,int x0,int y0,int x1,int y1,UINT w,UINT h,float quality);
/// The whole page in small, see whole.h, when it is of this very drawing: zoomed in, turned or with the grid on the screen itself is no picture of it, and painting one makes everybody wait.
static int smallTo(const decltype(wide(0,0))&path,UINT w,UINT h,const float*o,float quality){if(opening||!whole.still||!whole.key||whole.key!=whole.now||!wv.acT[wholeI]||lf.photo_a>0||whole.lined)return 0;for(int i=0;i<4;i++)if(o[i]!=lf.art[i])return 0;return pieceTo(path,wv.acT[wholeI],0,0,(int)wv.tw,(int)wv.th,w,h,quality);}
/// False when neither the screen shows all of this piece of the canvas, upright, finished and without anything over it, nor the small one does. Made smaller when it is larger than w x h.
static int screenTo(const decltype(wide(0,0))&path,UINT w,UINT h,const float*o,float quality){const float*m=lf.m;for(auto&q:ld)if(q.src==1)return 0;if(!acT[accI]||pending||opening||job.t>=0||tw!=cw||th!=ch||!lf.art[2]||m[1]!=0||m[3]!=0||m[0]<=0||m[4]<=0||lf.grid>0||lf.photo_a>0)return smallTo(path,w,h,o,quality);
 const int x0=(int)lroundf(m[0]*o[0]+m[2]),y0=(int)lroundf(m[4]*o[1]+m[5]),x1=(int)lroundf(m[0]*(o[0]+o[2])+m[2]),y1=(int)lroundf(m[4]*(o[1]+o[3])+m[5]);if(x0<0||y0<0||x1>(int)tw||y1>(int)th||x1-x0<8||y1-y0<8)return smallTo(path,w,h,o,quality);
 return pieceTo(path,acT[accI],x0,y0,x1,y1,w,h,quality);}
static int pieceTo(const decltype(wide(0,0))&path,ID3D11Texture2D*from,int x0,int y0,int x1,int y1,UINT w,UINT h,float quality){
 const UINT a=(UINT)(x1-x0),b=(UINT)(y1-y0);const float k=std::min({1.f,(float)w/a,(float)h/b});D3D11_BOX x={(UINT)x0,(UINT)y0,0,(UINT)x1,(UINT)y1,1};D3D11_TEXTURE2D_DESC d;from->GetDesc(&d);d.MipLevels=1;d.Width=a;d.Height=b;ID3D11Texture2D*t=0;
#ifdef _WIN32
 d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->CopySubresourceRegion(t,0,0,0,0,from,0,&x);D3D11_MAPPED_SUBRESOURCE p;if(FAILED(C->Map(t,0,D3D11_MAP_READ,0,&p))){SAFE(t);return 0;}
 std::vector<uint8_t>px((size_t)a*b*4);for(UINT j=0;j<b;j++){const uint8_t*q=(const uint8_t*)p.pData+(size_t)j*p.RowPitch;uint8_t*z=&px[(size_t)j*a*4];for(UINT i=0;i<a;i++,q+=4,z+=4){z[0]=q[2];z[1]=q[1];z[2]=q[0];z[3]=255;}}C->Unmap(t,0);SAFE(t);
 packLater(path,std::move(px),a,b,std::max(1u,(UINT)(a*k+.5f)),std::max(1u,(UINT)(b*k+.5f)),quality);return 1;
#else // written at once here, and only as large as it is on the screen
 if(k<1||FAILED(D->CreateTexture2D(&d,0,&t)))return 0;C->CopySubresourceRegion(t,0,0,0,0,from,0,&x);const auto part=path+".new";const bool ok=savePng(part,t,a,b,0,quality)&&!rename(part.c_str(),path.c_str());SAFE(t);if(!ok)remove(part.c_str());return ok;
#endif
}
