// A newer version, see native/update.h. The installer is the same one the website has; with /UPDATE it waits until the app is closed, asks nothing, and starts it again.
#pragma once
#include <atomic>
static std::atomic<int>updPart{0};
#define near // these headers still use the two words, see the top of host_win.cpp
#define far
#include <winhttp.h>
#include <bcrypt.h>
#undef near
#undef far
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"bcrypt.lib")
static bool updTest(){return testCopy();}
static std::string updOwn(){static std::string s=[]{HMODULE m=GetModuleHandleW(0);HRSRC r=FindResourceW(m,MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(16));HGLOBAL g=r?LoadResource(m,r):0;const uint8_t*p=g?(const uint8_t*)LockResource(g):0;const DWORD n=r?SizeofResource(m,r):0;for(DWORD i=0;p&&i+16<=n;i+=4)if(*(const uint32_t*)(p+i)==0xFEEF04BD){const uint32_t a=*(const uint32_t*)(p+i+8),b=*(const uint32_t*)(p+i+12);char t[64];snprintf(t,64,"%u.%u.%u",a>>16,a&0xffff,b>>16);return std::string(t);}return std::string();}();return s;}
/// Only what the installer put there: a copy in another folder would not be the one that is replaced.
static std::string updKind(){static std::string s=[]{wchar_t me[MAX_PATH]=L"",at[MAX_PATH]=L"";GetModuleFileNameW(0,me,MAX_PATH);DWORD n=sizeof at;const std::wstring key=std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\")+(testCopy()?L"Drawslop-test":L"Drawslop");if(RegGetValueW(HKEY_CURRENT_USER,key.c_str(),L"InstallLocation",RRF_RT_REG_SZ,0,at,&n))return std::string();std::wstring w=at;w+=testCopy()?L"\\Drawslop-test.exe":L"\\Drawslop.exe";return std::string(_wcsicmp(w.c_str(),me)?"":"win");}();return s;}
static std::string updRoom(){wchar_t t[MAX_PATH]=L"";GetTempPathW(MAX_PATH,t);std::wstring w=std::wstring(t)+L"Drawslop-update";CreateDirectoryW(w.c_str(),0);char b[MAX_PATH*4];return std::string(b,(size_t)narrow(w.c_str(),(uint8_t*)b,sizeof b));}
static FILE*updFile(const std::string&p,const wchar_t*how){FILE*f=0;_wfopen_s(&f,wide((const uint8_t*)p.data(),p.size()).c_str(),how);return f;}
static bool updGet(const std::string&url,const std::string&file,std::string*text){const std::wstring u=wide((const uint8_t*)url.data(),url.size());URL_COMPONENTS c={sizeof c};wchar_t h[256],p[1024];c.lpszHostName=h;c.dwHostNameLength=256;c.lpszUrlPath=p;c.dwUrlPathLength=1024;if(!WinHttpCrackUrl(u.c_str(),0,0,&c))return false;bool ok=false;const bool safe=c.nScheme==INTERNET_SCHEME_HTTPS;if(!safe&&!updTest())return false;
 HINTERNET s=WinHttpOpen(L"Drawslop",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,0,0,0),k=s?WinHttpConnect(s,h,c.nPort,0):0,r=k?WinHttpOpenRequest(k,L"GET",p,0,0,0,safe?WINHTTP_FLAG_SECURE:0):0;if(s)WinHttpSetTimeouts(s,10000,10000,20000,30000);
 if(r&&WinHttpSendRequest(r,0,0,0,0,0,0)&&WinHttpReceiveResponse(r,0)){DWORD code=0,all=0,n=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&code,&n,0);n=4;WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,0,&all,&n,0);
  if(code==200){FILE*f=file.empty()?0:updFile(file,L"wb");ok=file.empty()||f;std::vector<char>b(1<<16);uint64_t got=0;for(DWORD m=0;ok;){if(!WinHttpReadData(r,b.data(),(DWORD)b.size(),&m)){ok=false;break;}if(!m)break;got+=m;if(f)ok=fwrite(b.data(),1,m,f)==m;else{text->append(b.data(),m);ok=text->size()<1u<<20;}if(f&&all)updPart=(int)(got*100/all);}if(f&&fclose(f))ok=false;if(all&&got!=all)ok=false;}}
 if(r)WinHttpCloseHandle(r);if(k)WinHttpCloseHandle(k);if(s)WinHttpCloseHandle(s);return ok;}
static std::string updSum(const std::string&file){FILE*f=updFile(file,L"rb");if(!f)return"";BCRYPT_ALG_HANDLE a=0;BCRYPT_HASH_HANDLE h=0;std::string o;if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0)>=0&&BCryptCreateHash(a,&h,0,0,0,0,0)>=0){std::vector<uint8_t>b(1<<16);for(size_t n;(n=fread(b.data(),1,b.size(),f))>0;)BCryptHashData(h,b.data(),(ULONG)n,0);uint8_t d[32];if(BCryptFinishHash(h,d,32,0)>=0)for(uint8_t x:d){char t[3];snprintf(t,3,"%02x",x);o+=t;}}if(h)BCryptDestroyHash(h);if(a)BCryptCloseAlgorithmProvider(a,0);fclose(f);return o;}
static bool updStart(const std::string&file){std::wstring c=L"\""+wide((const uint8_t*)file.data(),file.size())+L"\" /S /UPDATE";STARTUPINFOW s={sizeof s};PROCESS_INFORMATION p={};if(!CreateProcessW(0,&c[0],0,0,FALSE,0,0,0,&s,&p)){logf("the update did not start, %lu",GetLastError());return false;}CloseHandle(p.hThread);CloseHandle(p.hProcess);return true;}
static void updPage(const std::string&u){ShellExecuteW(0,L"open",wide((const uint8_t*)u.data(),u.size()).c_str(),0,0,SW_SHOW);}
static void updClose(){closing=true;push(9,0,0,0,0,0,0);}
#include "../update.h"
