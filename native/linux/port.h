// What the shared part of host_win.cpp needs before it can draw on Linux: log, clock, test script and the shaders made by shaders.sh.
#pragma once
#include <time.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "glsl.h"
#define ds_pic picNow // the one of the shared part that keeps the app waiting; previews.h stands in front of it
static void logf(const char*f,...){
 va_list a;va_start(a,f);char b[2048];vsnprintf(b,sizeof b,f,a);va_end(a);
 fprintf(stderr,"[drawslop] %s\n",b);
 if(const char*p=getenv("DS_LOG")){if(FILE*h=fopen(p,"a")){fputs(b,h);fputc('\n',h);fclose(h);}}
}
static double tick(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (double)t.tv_sec*1000+(double)t.tv_nsec/1e6;}
static double t0_=tick();
static uint32_t nowms(){return(uint32_t)(tick()-t0_);}
static void QueryPerformanceCounter(LARGE_INTEGER*q){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);q->QuadPart=(LONGLONG)t.tv_sec*1000000000+t.tv_nsec;qf.QuadPart=1000000000;}
static std::string wide(const uint8_t*p,size_t n){return std::string((const char*)p,n);}
static int64_t out(const std::string&s,uint8_t*o,size_t n){if(s.size()>n)return 0;memcpy(o,s.data(),s.size());return(int64_t)s.size();}
static void post(const DsEv&e);
static void push(uint32_t k,uint32_t dev,uint32_t id,uint32_t fl,float x,float y,float p){DsEv e={};e.kind=k;e.dev=dev;e.id=id;e.flags=fl;e.x=x;e.y=y;e.p=p;e.t=nowms();post(e);}
static FILE*script;static ID3D11Texture2D*shotT;static double gpuNow;
static bool openWindow();static void noGraphics();
static bool has(const char*x){GLint n=0;glGetIntegerv(GL_NUM_EXTENSIONS,&n);for(GLint i=0;i<n;i++)if(!strcmp((const char*)glGetStringi(GL_EXTENSIONS,(GLuint)i),x))return true;return false;}
static void swapIn(std::string&s,const std::string&a,const std::string&b){size_t i=s.find(a);if(i!=std::string::npos)s.replace(i,a.size(),b);}
#include "../android/fetch.h"
/// Finds a shader by the name it has on Windows. The sources are HLSL there and were turned into GLSL while building.
static ID3DBlob*comp(const std::string&s,const char*e,const char*t,std::string*err){(void)err;std::string v=!s.compare(0,17,"#define ISPS true")?"1":!s.compare(0,18,"#define ISPS false")?"0":"x",n=v+"."+(strcmp(e,"pscovf")?e:"pscovb")+(t[0]=='v'?".vert":t[0]=='p'?".frag":".comp");for(auto&g:GLSL)if(n==g.name){auto*b=new ID3DBlob;std::string&q=b->s;q=g.src;if(!strcmp(e,"pscovf")&&!fetchIn(q)){b->Release();return 0;}
  if(!strcmp(e,"psmix")){const std::string a="layout(location = 0) out highp vec4 _entryPointOutput_c;",k="layout(location = 1) out highp vec4 _entryPointOutput_k;",top="#version 320 es\n";
   if(dualSrc){swapIn(q,top,top+"#extension GL_EXT_blend_func_extended : require\n");swapIn(q,a,"layout(location = 0, index = 0) out highp vec4 _entryPointOutput_c;");swapIn(q,k,"layout(location = 0, index = 1) out highp vec4 _entryPointOutput_k;");}
   else if(!fetchKind){ // neither: DrawInstanced lays every dab in two halves
    swapIn(q,a,"layout(location = 0) out highp vec4 paint_;uniform highp int half_;highp vec4 _entryPointOutput_c;");swapIn(q,k,"highp vec4 _entryPointOutput_k;");swapIn(q,"void main()","void main_()");q+="\nvoid main(){main_();paint_=half_==0?vec4(_entryPointOutput_c.rgb,_entryPointOutput_k.a):vec4(0.0,0.0,0.0,_entryPointOutput_c.a);}\n";}
   else{ // the same sum worked out here, from the paint that is already there
    bool x=fetchKind==1;swapIn(q,top,top+(x?"#extension GL_EXT_shader_framebuffer_fetch : require\n":"#extension GL_ARM_shader_framebuffer_fetch : require\n"));swapIn(q,a,std::string("layout(location = 0) ")+(x?"inout":"out")+" highp vec4 paint_;highp vec4 _entryPointOutput_c;");swapIn(q,k,"highp vec4 _entryPointOutput_k;");swapIn(q,"void main()","void main_()");q+=std::string("\nvoid main(){highp vec4 was=")+(x?"paint_":"gl_LastFragColorARM")+";main_();paint_=_entryPointOutput_c+was*(vec4(1.0)-_entryPointOutput_k);}\n";}}
  return b;}
 logf("no shader %s",n.c_str());return 0;}
#include "../android/shade.h"
