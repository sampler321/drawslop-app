// The clipboard of Windows, see ds_clip in host.h.
#pragma once
static DWORD clipMine;static bool clipKnown; // the number the clipboard had when something was last copied in the app
static bool clipOpen(){for(int i=0;i<20;i++){if(OpenClipboard(W))return true;Sleep(15);}return false;} // another program may just be looking at it
static std::string clipData(UINT f){std::string r;if(HANDLE h=f?GetClipboardData(f):0)if(const void*p=GlobalLock(h)){r.assign((const char*)p,GlobalSize(h));GlobalUnlock(h);}return r;}
static bool clipFile(const std::wstring&p,const void*d,size_t n,const void*d2=0,size_t n2=0){HANDLE f=CreateFileW(p.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);if(f==INVALID_HANDLE_VALUE)return false;DWORD k=0,q=0;const bool ok=WriteFile(f,d,(DWORD)n,&k,0)&&k==n&&(!n2||(WriteFile(f,d2,(DWORD)n2,&q,0)&&q==n2));CloseHandle(f);if(!ok)DeleteFileW(p.c_str());return ok;}
/// Whether words are an SVG: that tag comes before anything else but what may stand in front of it.
static bool clipSvg(const std::string&s){const size_t i=s.find("<svg");return i!=std::string::npos&&i<4000&&s.find_first_not_of(" \t\r\n\xEF\xBB\xBF")<=i&&s[s.find_first_not_of(" \t\r\n\xEF\xBB\xBF")]=='<';}
static HGLOBAL clipMem(const void*d,size_t n){HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,n);if(h)if(void*p=GlobalLock(h)){memcpy(p,d,n);GlobalUnlock(h);}return h;}
API int64_t ds_clip(uint32_t how,const uint8_t*p,size_t n,uint8_t*o,size_t m){if(script&&!GetEnvironmentVariableW(L"DS_CLIP",0,0))return 0;/* a test takes nothing that somebody copied meanwhile */const DWORD now=GetClipboardSequenceNumber();if(!how){clipMine=now;clipKnown=true;return 0;}
 if(how==1){if(clipKnown&&now==clipMine)return 0;const std::wstring dir=wide(p,n)+L"\\pasted";std::wstring r;if(!clipOpen())return 0;
  std::string s=clipData(RegisterClipboardFormatW(L"image/svg+xml"));while(!s.empty()&&!s.back())s.pop_back();
  // Words come in two bytes a letter, and that is also how some programs hand over their SVG.
  if(!clipSvg(s)){std::string u=clipData(CF_UNICODETEXT);const wchar_t*w=(const wchar_t*)u.data();const size_t k=wcsnlen(w,u.size()/2);s.assign(k*3+4,0);s.resize((size_t)WideCharToMultiByte(CP_UTF8,0,w,(int)k,&s[0],(int)s.size(),0,0));}
  if(clipSvg(s)){if(clipFile(dir+L".svg",s.data(),s.size()))r=dir+L".svg";}
  else if(HDROP h=(HDROP)GetClipboardData(CF_HDROP)){wchar_t b[MAX_PATH*2];if(DragQueryFileW(h,0,b,MAX_PATH*2)){std::wstring e=b;const size_t z=e.find_last_of(L'.');e=z==std::wstring::npos?L"":e.substr(z);for(const wchar_t*x:{L".svg",L".png",L".jpg",L".jpeg",L".bmp",L".tif",L".tiff",L".jfif",L".gif",L".webp",L".heic",L".heif",L".avif"})if(!_wcsicmp(e.c_str(),x))r=b;}}
  else{s=clipData(RegisterClipboardFormatW(L"PNG"));if(s.size()>60&&!memcmp(s.data(),"\x89PNG",4)){if(clipFile(dir+L".png",s.data(),s.size()))r=dir+L".png";}
   else{s=clipData(CF_DIB);if(s.size()>sizeof(BITMAPINFOHEADER)){BITMAPINFOHEADER b;memcpy(&b,s.data(),sizeof b);const size_t pal=b.biBitCount<=8?(b.biClrUsed?b.biClrUsed:(size_t)1<<b.biBitCount)*4:b.biClrUsed*4,at=b.biSize+pal+(b.biCompression==BI_BITFIELDS&&b.biSize==sizeof b?12:0);
     if(at<s.size()){BITMAPFILEHEADER f={};f.bfType=0x4D42;f.bfSize=(DWORD)(sizeof f+s.size());f.bfOffBits=(DWORD)(sizeof f+at);if(clipFile(dir+L".bmp",&f,sizeof f,s.data(),s.size()))r=dir+L".bmp";}}}}
  CloseClipboard();return r.empty()?0:narrow(spelled(r).c_str(),o,m);}
 // A picture: as it is for programs that know PNG, and on white for all others.
 std::string png;if(HANDLE f=CreateFileW(wide(p,n).c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);f!=INVALID_HANDLE_VALUE){DWORD k=GetFileSize(f,0),q=0;png.resize(k);if(!ReadFile(f,&png[0],k,&q,0)||q!=k)png.clear();CloseHandle(f);}if(png.empty()||!wic())return 0;
 std::vector<uint8_t>dib;IWICBitmapDecoder*de=0;IWICBitmapFrameDecode*fr=0;IWICFormatConverter*fc=0;UINT w=0,h=0;if(SUCCEEDED(wic()->CreateDecoderFromFilename(wide(p,n).c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&de))&&SUCCEEDED(de->GetFrame(0,&fr))&&SUCCEEDED(wic()->CreateFormatConverter(&fc))&&SUCCEEDED(fc->Initialize(fr,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(fc->GetSize(&w,&h))&&w&&h&&w<=8192&&h<=8192){
  std::vector<uint8_t>px((size_t)w*h*4);if(SUCCEEDED(fc->CopyPixels(0,w*4,(UINT)px.size(),px.data()))){const size_t row=((size_t)w*3+3)&~(size_t)3;BITMAPINFOHEADER b={sizeof b};b.biWidth=(LONG)w;b.biHeight=(LONG)h;b.biPlanes=1;b.biBitCount=24;b.biSizeImage=(DWORD)(row*h);dib.assign(sizeof b+row*h,0);memcpy(dib.data(),&b,sizeof b);
   for(UINT y=0;y<h;y++){const uint8_t*s=&px[(size_t)(h-1-y)*w*4];uint8_t*t=&dib[sizeof b+row*y];for(UINT x=0;x<w;x++,s+=4,t+=3)for(int c=0;c<3;c++)t[c]=(uint8_t)((s[c]*s[3]+255*(255-s[3])+127)/255);}}}
 SAFE(fc);SAFE(fr);SAFE(de);if(!clipOpen())return 0;EmptyClipboard();bool ok=false;
 auto give=[&](UINT f,const void*d,size_t k){HGLOBAL g=clipMem(d,k);if(g&&SetClipboardData(f,g))ok=true;else if(g)GlobalFree(g);};give(RegisterClipboardFormatW(L"PNG"),png.data(),png.size());if(!dib.empty())give(CF_DIB,dib.data(),dib.size());CloseClipboard();clipMine=GetClipboardSequenceNumber();clipKnown=true;return ok;}
