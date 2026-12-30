// Small pictures of drawings, read on background threads without blocking the UI.
// Included at the end of host_win.cpp; overrides ds_pic (port.h renamed the synchronous one to picNow).
#pragma once
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#undef ds_pic
struct Pixels{UINT w=0,h=0;std::vector<uint8_t>b;};
/// A picture file as premultiplied RGBA, upright, its longer side at most `most`.
static Pixels pixels(const std::string&path,int most){
 Pixels o;int w=0,h=0;
 std::vector<uint8_t>b=linuxDecode(path,most,0,w,h);
 if(w>0&&h>0&&b.size()>=(size_t)w*h*4){o.w=(UINT)w;o.h=(UINT)h;o.b=std::move(b);}
 return o;
}
/// Never torn down: worker threads may still be decoding when the process exits.
struct Coming{std::string path;uint32_t no=0;bool done=false;Pixels p;};
static auto&coming=*new std::map<uint32_t,Coming>;
static auto&comingM=*new std::mutex;
static auto&comingC=*new std::condition_variable;
static auto&comingQ=*new std::deque<std::pair<uint32_t,uint32_t>>;
static void readAlong(){
 std::unique_lock<std::mutex>g(comingM);
 for(;;){
  comingC.wait(g,[]{return !comingQ.empty();});
  auto q=comingQ.front();comingQ.pop_front();
  auto mine=[&]{auto i=coming.find(q.first);return i!=coming.end()&&i->second.no==q.second?&i->second:nullptr;};
  Coming*c=mine();if(!c)continue;
  std::string path=c->path;
  g.unlock();
  Pixels p=pixels(path,640);
  g.lock();
  if((c=mine())){c->p=std::move(p);c->done=true;}
 }
}
/// -1 until decoded; ask again with the same path. Then uploads and returns w<<16|h as ds_pic.
static int32_t picSoon(uint32_t sl,const std::string&path){
 static uint32_t no;Pixels p;
 {
  std::lock_guard<std::mutex>g(comingM);
  auto i=coming.find(sl);
  if(i!=coming.end()&&i->second.path==path){
   if(!i->second.done)return -1;
   p=std::move(i->second.p);coming.erase(i);
  }else{
   if(!no)for(int k=0;k<2;k++)std::thread(readAlong).detach();
   Coming c;c.path=path;c.no=++no;coming[sl]=std::move(c);
   SAFE(picV[sl]);
   comingQ.push_back({sl,no});comingC.notify_one();
   return -1;
  }
 }
 SAFE(picV[sl]);
 if(!p.w||!p.h)return 0;
 D3D11_TEXTURE2D_DESC d={p.w,p.h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},0,D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};
 ID3D11Texture2D*t=0;
 if(FAILED(D->CreateTexture2D(&d,0,&t)))return 0;
 C->UpdateSubresource(t,0,0,p.b.data(),p.w*4,0);
 D->CreateShaderResourceView(t,0,&picV[sl]);SAFE(t);
 if(!picV[sl])return 0;
 C->GenerateMips(picV[sl]);
 return (int32_t)(p.w<<16|p.h);
}
API int32_t ds_pic(uint32_t sl,const uint8_t*p,size_t n){
 const uint32_t at=sl&65535;
 if(at>255)return 0;
 if(picV.size()<=at)picV.resize(at+1,0);
 if((sl&65536)&&n)return picSoon(at,wide(p,n));
 {std::lock_guard<std::mutex>g(comingM);coming.erase(at);}
 return picNow(sl,p,n);
}
