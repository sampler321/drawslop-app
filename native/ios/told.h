// For plays without a window only: what a script sets before the app begins, and how long a view stays blurred.
#pragma once
#if !TARGET_OS_IPHONE && !defined(DRAWSLOP_MAC)
/// Lines "env DS_NAME=VALUE" in the script, for whoever can send a script but not start the app with them. Comes before everything that looks at those.
__attribute__((constructor(101))) static void toldFirst(){const char*p=getenv("DS_SCRIPT");FILE*f=p?fopen(p,"r"):nullptr;if(!f)return;char b[512],n[64],v[400];while(fgets(b,sizeof b,f))if(sscanf(b,"env DS_%59[A-Z_]=%399s",n,v)==2)setenv((std::string("DS_")+n).c_str(),v,1);fclose(f);}
/// Since the last touch: when the last frame was that left something blurred, all over and where the fingers were, and the same in the time the chip said with DS_SPEED would need (a frame
/// lasts 8.3 ms at least, and has 3 ms of work besides paint). chipT: all the chip did for a frame, in every piece it came in; gpuMs is only the last of them.
static struct{double touch=0,all=0,mid=0,slow=0,slowAll=0,slowMid=0,was=0;}blur;static std::vector<double>chipT;
static void touched(double at){blur.touch=blur.all=blur.mid=at;blur.slow=blur.slowAll=blur.slowMid=0;}
static void blurred(double at,double px){const double c=chipMs;chipT.push_back(c-blur.was);blur.was=c;blur.slow+=std::max(8.3,fixedSpeed>0?px/fixedSpeed+3:0);if(!pending)return;bool any=false;for(auto&l:ll){const int t=l.tex%MAXL;const LState&z=M.ls[t];any|=l.visible&&l.count&&(!z.ok||z.soft||!z.over.empty()||!z.over2.empty()||z.bare||M.dirt[t]||memcmp(z.m,lf.m,24));}if(!any)return;blur.all=at;blur.slowAll=blur.slow;
 for(auto&l:ll){const LState&z=M.ls[l.tex%MAXL];if(l.visible&&l.count&&(!z.ok||memcmp(z.m,lf.m,24)||(z.soft==2&&(z.one||!z.cells)&&!z.half))){blur.mid=at;blur.slowMid=blur.slow;return;}}}
static void blurStat(const char*n){printf("%s sharp: under the fingers after %.0f ms, all of it after %.0f ms; a chip of that speed %.0f and %.0f ms\n",n,blur.mid-blur.touch,blur.all-blur.touch,blur.slowMid,blur.slowAll);}
#endif
