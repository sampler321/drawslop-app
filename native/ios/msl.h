// Turns the shared HLSL (native/shaders.hlsl.h) into Metal source at start-up, so both platforms use one set of materials.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include "../shaders.hlsl.h"
static const char*MSL_PRE=R"X(
#include <metal_stdlib>
using namespace metal;
template<class A,class B,class T> inline auto lerp(A a,B b,T t)->decltype(a+(b-a)*t){return a+(b-a)*t;}
template<class A,class B> inline auto hmax(A a,B b)->decltype(a+b){typedef decltype(a+b) R;return metal::max(R(a),R(b));}
template<class A,class B> inline auto hmin(A a,B b)->decltype(a+b){typedef decltype(a+b) R;return metal::min(R(a),R(b));}
template<class A,class B,class C> inline auto hsmooth(A a,B b,C x)->decltype(a+b+x){typedef decltype(a+b+x) R;return metal::smoothstep(R(a),R(b),R(x));}
template<class A,class B,class C> inline auto hclamp(A x,B a,C b)->decltype(a+b+x){typedef decltype(a+b+x) R;return metal::clamp(R(x),R(a),R(b));}
template<class A,class B> inline auto hstep(A a,B b)->decltype(a+b){typedef decltype(a+b) R;return metal::step(R(a),R(b));}
template<class A> inline A hpow(A a,float b){return metal::pow(a,A(b));}
template<class A,class B> inline float hdot(A a,B b){typedef decltype(a+b) R;return metal::dot(R(a),R(b));}
template<class A> inline A hfmod(A a,float b){return metal::fmod(a,A(b));}
inline float2 mul(float2 p,float2x2 m){return m*p;} inline float2 mul(float2x2 m,float2 p){return p*m;}
#define max hmax
#define min hmin
#define smoothstep hsmooth
#define clamp hclamp
#define step hstep
#define pow hpow
#define dot hdot
#define fmod hfmod
#define frac fract
#define ddx dfdx
#define ddy dfdy
#define discard discard_fragment()
constexpr sampler wrapS(address::repeat,filter::linear,mip_filter::linear);
constexpr sampler clampS(address::clamp_to_edge,filter::linear,mip_filter::linear);
struct Tex{texture2d<float> t;float4 Load(int3 p)const{return t.read(uint2(p.xy),0);}float4 Sample(sampler s,float2 u)const{return t.sample(s,u);}float4 SampleBias(sampler s,float2 u,float b)const{return t.sample(s,u,bias(b));}float4 GatherGreen(sampler s,float2 u)const{return t.gather(s,u,int2(0),component::y);}float4 SampleLevel(sampler s,float2 u,float l)const{return t.sample(s,u,level(l));}};
struct Fb{float4 v;float4 Load(int3)const{return v;}};
struct TexA{texture2d_array<float> t;float4 Sample(sampler s,float3 u)const{return t.sample(s,u.xy,uint(u.z));}float4 SampleLevel(sampler s,float3 u,float l)const{return t.sample(s,u.xy,uint(u.z),level(l));}};
inline uint4 f32tof16(float4 c){return uint4(as_type<ushort4>(half4(c)));}
inline float4 f16tof32(uint4 c){return float4(as_type<half4>(ushort4(c)));}
#define Texture2D Tex
#define SamplerState sampler
#define FR float4 m0=F.m0,m1=F.m1,vp=F.vp,art=F.art,bg=F.bg,desk=F.desk,misc=F.misc;(void)m0;(void)m1;(void)vp;(void)art;(void)bg;(void)desk;(void)misc;
)X";
// Each material gets its own pipeline: older chips pay for every branch of one big shader.
static const char*MSL_MAT="constant int MAT [[function_constant(0)]];\n";
#define T2(n,i) "texture2d<float> n##_[[texture(" #i ")]]"
static const char*MSL_MAP[][2]={
 {"cbuffer Frame:register(b0){","struct Frame{"},
 {"StructuredBuffer<Shape> shapes:register(t0);",""},
 {"Texture2DArray grains:register(t1); Texture2D water:register(t8); SamplerState wrapS:register(s0); SamplerState clampS:register(s1);",""},
 {"struct V{float2 pos:POSITION;float2 uv:TEXCOORD0;float a:TEXCOORD1;float w:TEXCOORD2;float t:TEXCOORD3;uint s:TEXCOORD4;};",
  "struct V{float2 pos[[attribute(0)]];float2 uv[[attribute(1)]];float a[[attribute(2)]];float w[[attribute(3)]];float t[[attribute(4)]];uint s[[attribute(5)]];};"},
 {"struct P{float4 sv:SV_Position;float2 wp:TEXCOORD0;float2 uv:TEXCOORD1;float a:TEXCOORD2;float w:TEXCOORD3;float t:TEXCOORD4;nointerpolation uint s:TEXCOORD5;};",
  "struct P{float4 sv[[position]];float2 wp;float2 uv;float a;float w;float t;uint s[[flat]];};"},
 {"float4 soaked(float2 u,float2 n){","float4 soaked(float2 u,float2 n,Tex water){"},{"soaked((i.wp","soaked((i.wp"},{",s.c1.rg); float n=",",s.c1.rg,water); float n="},
 {"P vs(V v){","vertex P vs(V v[[stage_in]],constant Frame&F[[buffer(1)]]){FR "},
 {"return float4(saturate(c)*A,A);}","return PO{float4(saturate(c)*A,A),cov};}"},{"float4 ps(P i,out uint cov:SV_Coverage):SV_Target{","struct PO{float4 c[[color(0)]];uint m[[sample_mask]];};\nfragment PO ps(P i[[stage_in]],constant Shape*shapes[[buffer(2)]],texture2d_array<float> grains_[[texture(1)]],texture2d<float> water_[[texture(4)]]){TexA grains{grains_};Tex water{water_};uint cov;"},
 {"float4 psnull(P i):SV_Target{","fragment float4 psnull(P i[[stage_in]]){"},
 {"Texture2D src:register(t0);Texture2D dst:register(t1);Texture2D basE:register(t2);",""},
 {"Texture2D atlas:register(t3);",""},
 {"struct Q{float4 sv:SV_Position;float2 uv:TEXCOORD0;};","struct Q{float4 sv[[position]];float2 uv;};"},
 {"Q vsq(uint i:SV_VertexID){","vertex Q vsq(uint i[[vertex_id]]){"},
 {"float4 psart(Q i):SV_Target{","fragment float4 psart(Q i[[stage_in]],constant Frame&F[[buffer(1)]]){FR "},
 {"float4 psrim(Q i):SV_Target{","fragment float4 psrim(Q i[[stage_in]],constant Frame&F[[buffer(1)]]){FR "},
 {"float4 pscopy(Q i):SV_Target{","fragment float4 pscopy(Q i[[stage_in]],texture2d<float> s_[[texture(0)]]){Tex src{s_};"},
 {"struct U{float4 sv:SV_Position;float2 uv:TEXCOORD0;float2 h:TEXCOORD1;float k:TEXCOORD2;float4 c:COLOR0;};","struct U{float4 sv[[position]];float2 uv;float2 h;float k;float4 c;};"},
 {"U vsui(V v){","vertex U vsui(V v[[stage_in]],constant Frame&F[[buffer(1)]]){FR "},
 {"float4 psui(U i):SV_Target{","fragment float4 psui(U i[[stage_in]],texture2d<float> a_[[texture(3)]]){Tex atlas{a_};"},
 {"float4 psthumb(U i):SV_Target{","fragment float4 psthumb(U i[[stage_in]],texture2d<float> s_[[texture(0)]]){Tex src{s_};"},
};
static const char*MSL_COMP=R"X(
struct CC{float4 k,k2,k3,l;}; // k opacity blend clip warp; k2 k3 this view -> the view the layer was drawn in; l: this layer, its base, carry the live stroke
static float4 pick(texture2d<float> t,float2 q,constant CC&c){if(c.k.w<.5)return t.read(uint2(q));float2 u=float2(dot(c.k2.xyz,float3(q,1)),dot(c.k3.xyz,float3(q,1)))/float2(t.get_width(),t.get_height());
 if(c.k.w>1.5)return any(u<0)||any(u>1)?float4(0):t.sample(clampS,u,level(0)); // its smaller copies are not made
 return any(u<0)||any(u>1)?float4(0):t.sample(clampS,u,level(max(0.,.5*log2(abs(c.k2.x*c.k3.y-c.k2.y*c.k3.x)))));}
#ifdef NO_FETCH // the iPad Simulator can't read the pixel being drawn over, its host hands over a copy
#define UNDER(n) texture2d<float> n##_[[texture(3)]]
#define UNDER_AT(n,p) float4 n=n##_.read(uint2(p));
#else
#define UNDER(n) float4 n[[color(0)]]
#define UNDER_AT(n,p)
#endif
fragment float4 pscomp(Q i[[stage_in]],UNDER(d),constant Frame&F[[buffer(1)]],constant CC&c[[buffer(2)]],constant float4&pal[[buffer(3)]],texture2d<float> src[[texture(0)]],texture2d<float> live[[texture(1)]],texture2d<float> bas[[texture(2)]],texture2d<float> tile[[texture(4)]]){FR UNDER_AT(d,i.sv.xy)
 float2 q=i.sv.xy;float4 s=pick(src,q,c),v=c.l.x+c.l.y>.5?live.read(uint2(q)):float4(0);if(c.l.x>.5)s=c.l.x>1.5?v:v+s*(1-v.a);
 float det=m0.x*m1.y-m0.y*m1.x;float2 z=q-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,wx=float2(m1.y,-m1.x)/det,wy=float2(-m0.y,m0.x)/det;float ea=fwidth(s.a);if(c.k2.w>.5)s=grained(Tex{tile},s,ea,w,wx,wy,c.k2.w,pal);s*=c.k.x;
 if(c.k.z>.5){float a=pick(bas,q,c).a;if(c.l.y>.5)a=c.l.y>1.5?v.a:v.a+a*(1-v.a);if(c.k3.w>.5)a=grained(Tex{tile},float4(a),fwidth(a),w,wx,wy,c.k3.w,float4(-1)).a;s*=a;}
 float3 sc=s.a>0?s.rgb/s.a:float3(0),dc=d.a>0?d.rgb/d.a:float3(0),r=lerp(sc,blendf(dc,sc,int(c.k.y+.5)),d.a);return float4(r*s.a+d.rgb*(1-s.a),s.a+d.a*(1-s.a));}
// A layer that sleeps: only its tiles of 32 x 32 that have paint, side by side. m: which one lies where, 0 for none.
static float4 tiled(texture2d<float> t,texture2d<ushort> m,int2 p){uint s=m.read(uint2(p)/32).r;if(s==0)return float4(0);s--;uint n=t.get_width()/32;return t.read(uint2(s%n,s/n)*32+uint2(p)%32);}
static float4 lies(texture2d<float> t,texture2d<ushort> m,float2 q,constant CC&c,float asleep,float2 size){if(asleep<.5)return pick(t,q,c);if(c.k.w<.5)return tiled(t,m,int2(q));
 float2 u=float2(dot(c.k2.xyz,float3(q,1)),dot(c.k3.xyz,float3(q,1)));if(any(u<0)||any(u>size))return float4(0);u=u-.5;int2 a=int2(floor(u)),z=int2(size)-1,o=int2(0),b=clamp(a+1,o,z);float2 f=u-floor(u);a=clamp(a,o,z);
 return (tiled(t,m,a)*(1-f.x)+tiled(t,m,int2(b.x,a.y))*f.x)*(1-f.y)+(tiled(t,m,int2(a.x,b.y))*(1-f.x)+tiled(t,m,b)*f.x)*f.y;}
fragment float4 pstile(Q i[[stage_in]],UNDER(d),constant Frame&F[[buffer(1)]],constant CC&c[[buffer(2)]],constant float4&pal[[buffer(3)]],texture2d<float> src[[texture(0)]],texture2d<float> live[[texture(1)]],texture2d<float> bas[[texture(2)]],texture2d<float> tile[[texture(4)]],texture2d<ushort> sm[[texture(5)]],texture2d<ushort> bm[[texture(6)]]){FR UNDER_AT(d,i.sv.xy)
 float2 q=i.sv.xy;float4 s=lies(src,sm,q,c,c.l.z,F.vp.xy),v=c.l.x+c.l.y>.5?live.read(uint2(q)):float4(0);if(c.l.x>.5)s=c.l.x>1.5?v:v+s*(1-v.a);
 float det=m0.x*m1.y-m0.y*m1.x;float2 z=q-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,wx=float2(m1.y,-m1.x)/det,wy=float2(-m0.y,m0.x)/det;float ea=fwidth(s.a);if(c.k2.w>.5)s=grained(Tex{tile},s,ea,w,wx,wy,c.k2.w,pal);s*=c.k.x;
 if(c.k.z>.5){float a=lies(bas,bm,q,c,c.l.w,F.vp.xy).a;if(c.l.y>.5)a=c.l.y>1.5?v.a:v.a+a*(1-v.a);if(c.k3.w>.5)a=grained(Tex{tile},float4(a),fwidth(a),w,wx,wy,c.k3.w,float4(-1)).a;s*=a;}
 float3 sc=s.a>0?s.rgb/s.a:float3(0),dc=d.a>0?d.rgb/d.a:float3(0),r=lerp(sc,blendf(dc,sc,int(c.k.y+.5)),d.a);return float4(r*s.a+d.rgb*(1-s.a),s.a+d.a*(1-s.a));}
// Which tiles of a layer have any paint.
kernel void tilemask(uint2 id[[thread_position_in_grid]],texture2d<float,access::read> t[[texture(0)]],device atomic_uint*o[[buffer(0)]],constant uint&w[[buffer(1)]]){if(id.x<t.get_width()&&id.y<t.get_height()&&any(t.read(id)!=0))atomic_store_explicit(&o[id.y/32*w+id.x/32],1u,memory_order_relaxed);}
// The layer itself, in the present view.
// The small picture, only where a larger one that lies over it has nothing to show.
fragment float4 psout(Q i[[stage_in]],constant CC&c[[buffer(2)]],constant CC&o[[buffer(3)]],texture2d<float> src[[texture(0)]],texture2d<float> big[[texture(1)]]){float2 u=float2(dot(o.k2.xyz,float3(i.sv.xy,1)),dot(o.k3.xyz,float3(i.sv.xy,1)))/float2(big.get_width(),big.get_height());return any(u<0)||any(u>1)?pick(src,i.sv.xy,c):float4(0);}
// The large picture of a layer, shown at another size: four looks per pixel, so lines stay crisp when it is shown smaller.
fragment float4 psfine(Q i[[stage_in]],constant CC&c[[buffer(2)]],texture2d<float> src[[texture(0)]]){float2 z=float2(src.get_width(),src.get_height()),q=i.sv.xy,u=float2(dot(c.k2.xyz,float3(q,1)),dot(c.k3.xyz,float3(q,1))),a=float2(c.k2.x,c.k3.x)*.25,b=float2(c.k2.y,c.k3.y)*.25;
 if(any(u<0)||any(u>z))return float4(0);float l=max(0.,.5*log2(abs(c.k2.x*c.k3.y-c.k2.y*c.k3.x))-1.);if(l<=0.&&abs(c.k2.x*c.k3.y-c.k2.y*c.k3.x)<1.02)return src.sample(clampS,u/z,level(0));
 return(src.sample(clampS,(u+a+b)/z,level(l))+src.sample(clampS,(u+a-b)/z,level(l))+src.sample(clampS,(u-a+b)/z,level(l))+src.sample(clampS,(u-a-b)/z,level(l)))*.25;}
// The same for a piece that is laid over another picture: past its edges that stays.
fragment float4 psfin2(Q i[[stage_in]],constant CC&c[[buffer(2)]],texture2d<float> src[[texture(0)]]){float2 z=float2(src.get_width(),src.get_height()),q=i.sv.xy,u=float2(dot(c.k2.xyz,float3(q,1)),dot(c.k3.xyz,float3(q,1))),a=float2(c.k2.x,c.k3.x)*.25,b=float2(c.k2.y,c.k3.y)*.25;
 if(any(u<0)||any(u>z))discard_fragment();float l=max(0.,.5*log2(abs(c.k2.x*c.k3.y-c.k2.y*c.k3.x))-1.);if(l<=0.&&abs(c.k2.x*c.k3.y-c.k2.y*c.k3.x)<1.02)return src.sample(clampS,u/z,level(0));
 return(src.sample(clampS,(u+a+b)/z,level(l))+src.sample(clampS,(u+a-b)/z,level(l))+src.sample(clampS,(u-a+b)/z,level(l))+src.sample(clampS,(u-a-b)/z,level(l)))*.25;}
fragment float4 pswm(Q i[[stage_in]],constant CC&c[[buffer(2)]],texture2d<float> src[[texture(0)]]){return pick(src,i.sv.xy,c);}
// What is picked while its colour or its strength changes: k is the colour, w > 0 when all of it has that one, k2.x how strong it is now.
fragment float4 pslook(Q i[[stage_in]],constant CC&c[[buffer(2)]],constant CC&o[[buffer(3)]],texture2d<float> src[[texture(0)]]){float4 s=pick(src,i.sv.xy,c);if(o.k.w>.5)s.rgb=o.k.rgb*s.a;return min(s*o.k2.x,float4(1));}
// A picture seen from an angle: k2, k3 and l take a dot of the screen to one of it. o as in pslook.
fragment float4 psbend(Q i[[stage_in]],constant CC&c[[buffer(2)]],constant CC&o[[buffer(3)]],texture2d<float> src[[texture(0)]]){float3 q=float3(i.sv.xy,1);float z=dot(c.l.xyz,q);float2 n=float2(src.get_width(),src.get_height()),u=float2(dot(c.k2.xyz,q),dot(c.k3.xyz,q))/z;float2 px=dfdx(u),py=dfdy(u);if(z<=0||any(u<0)||any(u>n))return float4(0);float4 s=src.sample(clampS,u/n,level(max(0.,.5*log2(max(dot(px,px),dot(py,py))))));if(o.k.w>.5)s.rgb=o.k.rgb*s.a;return min(s*o.k2.x,float4(1));}
// Erasers by themselves: what they leave of a full sheet. Past its edge nothing is taken away.
fragment float4 pssmear(Q i[[stage_in]],constant CC&c[[buffer(2)]],constant CC&o[[buffer(3)]],texture2d<float> src[[texture(0)]],texture2d<float> ly[[texture(1)]]){float2 u=float2(dot(o.k2.xyz,float3(i.sv.xy,1)),dot(o.k3.xyz,float3(i.sv.xy,1)))/float2(ly.get_width(),ly.get_height());return any(u<0)||any(u>1)?float4(0):pick(ly,i.sv.xy,o)*pick(src,i.sv.xy,c).a;} // a smudge in the hand: the paint of the layer from where it was, as far as its brush went
fragment float4 psleft(Q i[[stage_in]],constant CC&c[[buffer(2)]],texture2d<float> src[[texture(0)]]){float2 u=float2(dot(c.k2.xyz,float3(i.sv.xy,1)),dot(c.k3.xyz,float3(i.sv.xy,1)))/float2(src.get_width(),src.get_height());return any(u<0)||any(u>1)?float4(1):pick(src,i.sv.xy,c);}
fragment float4 psoff(Q i[[stage_in]],constant int2&o[[buffer(2)]],texture2d<float> s[[texture(0)]]){return s.read(uint2(int2(i.sv.xy)+o));}
// A stroke that was painted by itself, laid on what is there in the way k.y: pslaid in shaders.hlsl.h.
fragment float4 pslaidb(Q i[[stage_in]],UNDER(d),constant CC&c[[buffer(2)]],texture2d<float> src[[texture(0)]]){UNDER_AT(d,i.sv.xy)float4 s=src.read(uint2(i.sv.xy));if(s.a<.004)return d;return mixed(d,s.rgb/s.a,s.a,int(c.k.y+.5));}
// What was there before comes back outside an outline (its cover is in msk).
fragment float4 psback(Q i[[stage_in]],UNDER(n),texture2d<float> bef[[texture(0)]],texture2d<float> msk[[texture(1)]]){UNDER_AT(n,i.sv.xy)uint2 p=uint2(i.sv.xy);return mix(bef.read(p),n,msk.read(p).a);}
fragment float4 psone(){return 1;}
fragment float4 psburn(Q i[[stage_in]],constant Frame&F[[buffer(1)]],constant CC&c[[buffer(2)]],texture2d<float> t[[texture(0)]],texture2d<float> tile[[texture(4)]]){FR float4 s=t.read(uint2(i.sv.xy));float ea=fwidth(s.a),det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,x=float2(m1.y,-m1.x)/det,y=float2(-m0.y,m0.x)/det;
 return grained(Tex{tile},s,ea,float2(dot(c.k.xy,w)+c.k.z,dot(c.k2.xy,w)+c.k2.z),float2(dot(c.k.xy,x),dot(c.k2.xy,x)),float2(dot(c.k.xy,y),dot(c.k2.xy,y)),c.k.w,c.l);}
fragment float4 psraw(Q i[[stage_in]],texture2d<float> s[[texture(0)]]){return s.read(uint2(i.sv.xy));}
fragment float4 pszero(){return 0;}
fragment float4 pssheet(Q i[[stage_in]],constant Frame&F[[buffer(1)]],constant float4&k[[buffer(2)]],texture2d<float> t[[texture(0)]]){FR float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det;float s=sqrt(abs(det));float2 hs=art.zw*.5,d=abs(w-art.xy-hs)-hs;float3 c=t.sample(wrapS,w/k.x,level(max(0.,log2(t.get_width()/max(k.x*s,1e-3))))).rgb;if(k.z>.5)c=float3(min(1.,lum(c)*1.03));return float4(lerp(float3(1),c,saturate(.5-max(d.x,d.y)*s)*k.y),1);}
fragment float4 psphoto(Q i[[stage_in]],constant Frame&F[[buffer(1)]],constant CC&c[[buffer(2)]],texture2d<float> s[[texture(0)]]){FR float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,u=(w-c.k.xy)/c.k.zw;
 if(any(u<0)||any(u>1)||any(w<art.xy)||any(w>art.xy+art.zw))return float4(0);return s.sample(clampS,u,level(max(0.,log2(s.get_width()/max(c.k.z*sqrt(abs(det)),1e-3)))))*c.k2.x;}
)X";
// The shared dab functions become members of one struct, so its textures and tables read like HLSL globals.
static const char*MSL_DAB_PRE=R"X(
struct VX{float2 pos,uv;float a,w,t;uint s;};
struct DI{float2 pos,uv;float a,w,t;uint s;uint vid;};
struct DP{float4 sv[[position]];float2 uv;float2 wp;float2 lp;float4 k[[flat]];float4 c[[flat]];uint s[[flat]];};
struct DO{float4 a[[color(0)]];float4 m[[color(1)]];};
struct CP{float4 sv[[position]];};
struct MO{float4 c[[color(0),index(0)]];float4 k[[color(0),index(1)]];};
constant bool PSB [[function_constant(1)]];
constant bool LAID [[function_constant(2)]];
#define TIGHT(D) snug(D.scale)
constant bool laid_on=is_function_constant_defined(LAID)&&LAID;
#define PAPERED(i,t,ly,D,zm,pr) (laid_on?reuse(i.sv.xy,t,D,zm,pr):papered(t,placed(i.wp,ly),D,D.c1.x,zm,pr,1+ly.c1.z))
#define ISPS PSB
#define DIMS(q,n) n=float2(q.t.get_width(),q.t.get_height())
// A paint buffer in screen pixels: the part of a stroke that is settled, with the fresh end laid over it.
struct Src{texture2d<float> a,b;float4 A,B;bool mx;float4 T=1; // T: the colour of settled paint that is kept without one
 float4 join(float4 r,float4 t)const{return mx?max(r,t):t+r*(1-t.a);}
 float4 one(texture2d<float> t,float4 R,int2 p)const{int2 q=p-int2(R.xy);return all(q>=0)&&all(q<int2(R.zw))?t.read(uint2(q)):float4(0);}
 float4 Load(int3 p)const{float4 r=one(a,A,p.xy)*T;return B.z>0?join(r,one(b,B,p.xy)):r;}
 float4 lod(texture2d<float> t,float4 R,float2 u,float l)const{float2 q=u-R.xy;return any(q<0)||any(q>R.zw)?float4(0):t.sample(clampS,q/float2(t.get_width(),t.get_height()),level(l));}
 float4 SampleLevel(sampler,float2 u,float l)const{float4 r=lod(a,A,u,l);return B.z>0?join(r,lod(b,B,u,l)):r;}};
struct DAB{float4 m0,m1,vp,misc,k2;constant Shape*shapes;Tex tipT,grT,dsT;Fb udT;Src pa,pm,qa,qm;
#ifdef CS
device uint2*cv,*under;device uint*seen;device float4*fa,*fb;texture2d<float,access::write> atl;float4 sA,sB,sC,sD,sE;
#define ATW(p,v) atl.write(v,p)
#endif
texture2d<float> air;float2 snug(float K){float2 z=float2(air.get_width(),air.get_height())/K;float b=max(z.x,z.y)-4;return min(float2(1),(z*.5-2)/(.512*b)+.004);}
texture2d<float> pap; // the paper, worked out for every pixel of the buffer
float reuse(float2 px,float a,Shape D,float zm,float d){int M=(int)(fmod(D.c1.x,16)+.5);float4 v=pap.read(uint2(px));float m=grT.t.get_width()*abs(D.c0.z)/zm;if(m<1.15)return texmode(a,v.r,d,M);return .25*(texmode(a,v.r,d,M)+texmode(a,v.g,d,M)+texmode(a,v.b,d,M)+texmode(a,v.a,d,M));}
)X";
static const char*MSL_DAB_POST=R"X(};
#define NIL Src{e_,e_,float4(0),float4(0),false}
vertex DP vdab(uint vid[[vertex_id]],uint n[[instance_id]],constant VX*v[[buffer(0)]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],texture2d<float> air[[texture(5)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{e_},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};d.air=air;constant VX&q=v[n];return d.vsdab(DI{q.pos,q.uv,q.a,q.w,q.t,q.s&0xfff00000u,vid}); /* the rows are bound from this stroke on; the number of the dab goes along, or its colour went by where it lies */}
vertex DP vmix(uint vid[[vertex_id]],uint n[[instance_id]],constant VX*v[[buffer(0)]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],texture2d<float> air[[texture(5)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{e_},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};d.air=air;constant VX&q=v[n];return d.vsmix(DI{q.pos,q.uv,q.a,q.w,q.t,q.s,vid});}
fragment MO fmix(DP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant float4&k[[buffer(3)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6)]],texture2d<float> at[[texture(7)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,k,sh,Tex{tip},Tex{gr},Tex{at},Fb{0},NIL,NIL,NIL,NIL};return d.psmix(i);}
fragment DO fdab(DP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6)]],texture2d<float> pap[[texture(7),function_constant(laid_on)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{tip},Tex{gr},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};if(laid_on)d.pap=pap;i.s=0;return d.psdab(i);}
// The same buffers at half the size: every dot is four of the old ones. o: where the old one begins for the new.
fragment DO fhalf(CP i[[stage_in]],constant int2&o[[buffer(2)]],texture2d<float> c[[texture(0)]],texture2d<float> m[[texture(1)]]){int2 p=int2(i.sv.xy)*2+o,z=int2(c.get_width(),c.get_height());float4 a=0,b=0;for(int k=0;k<4;k++){int2 q=p+int2(k&1,k>>1);if(any(q<0)||any(q>=z))continue;a+=c.read(uint2(q));b=max(b,m.read(uint2(q)));}return DO{a*.25,b};}
// For settled paint of one colour: only how much there is.
fragment DO flean(CP i[[stage_in]],constant int2&o[[buffer(2)]],texture2d<float> c[[texture(0)]],texture2d<float> m[[texture(1)]]){uint2 p=uint2(int2(i.sv.xy)+o);return DO{float4(c.read(p).a),m.read(p)};}
fragment DO fjoin(CP i[[stage_in]],constant int2&o[[buffer(2)]],texture2d<float> c[[texture(0)]],texture2d<float> m[[texture(1)]]){uint2 p=uint2(int2(i.sv.xy)+o);return DO{c.read(p),m.read(p)};}
fragment float4 flaid(CP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant uint&row[[buffer(3)]],texture2d<float> gr[[texture(6)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{gr},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};return d.laid(i.sv.xy,row);}
struct CK{float4 k,A,B,C,D;}; // row, dual on; where the settled and fresh buffers of both tips sit on screen
vertex CP vcov(uint i[[vertex_id]],uint n[[instance_id]],constant float4*r[[buffer(0)]],constant Frame&F[[buffer(1)]]){float4 k=r[n];float2 q=float2(i&1?k.z:k.x,i>>1?k.w:k.y);CP o;o.sv=float4(q.x*F.vp.z*2-1,1-q.y*F.vp.w*2,0,1);return o;}
#define FCOV(NAME,FN,MORE,DST) fragment float4 NAME(CP i[[stage_in]] MORE,constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant CK&c[[buffer(3)]],texture2d<float> gr[[texture(6)]], \
 texture2d<float> a0[[texture(8)]],texture2d<float> a1[[texture(9)]],texture2d<float> b0[[texture(10)]],texture2d<float> b1[[texture(11)]],texture2d<float> c0[[texture(12)]],texture2d<float> c1[[texture(13)]],texture2d<float> d0[[texture(14)]],texture2d<float> d1[[texture(15)]]){ \
 DAB d{F.m0,F.m1,float4(F.vp.xy,1,1),F.misc,c.k,sh,Tex{gr},Tex{gr},Tex{gr},Fb{DST},Src{a0,b0,c.A,c.B,false,c.k.z>.5?float4(sh[(uint)(c.k.x+.5)].c0.rgb,1):float4(1)},Src{a1,b1,c.A,c.B,true},Src{c0,d0,c.C,c.D,false},Src{c1,d1,c.C,c.D,true}};return d.FN(i);}
#define NOTHING
#define COMMA ,
FCOV(fcov,pscov,NOTHING,0)
#ifdef NO_FETCH
FCOV(fcovb,pscovb,COMMA texture2d<float> under[[texture(3)]],under.read(uint2(i.sv.xy)))
#else
FCOV(fcovb,pscovb,COMMA float4 under[[color(0)]],under)
#endif
)X";
static const char*MSL_MIX_POST=R"X(};
#define NIL Src{e_,e_,float4(0),float4(0),false}
struct SB{float4 A,B,C,D,E;};
#define KER(NAME,CALL) kernel void NAME(uint2 id[[thread_position_in_grid]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant SB&s[[buffer(3)]],device uint2*cv[[buffer(4)]],device uint2*un[[buffer(5)]],device uint*seen[[buffer(6)]],device float4*fa[[buffer(7)]],device float4*fb[[buffer(8)]],texture2d<float,access::write> atl[[texture(0)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6)]],texture2d<float> base[[texture(7)]]){texture2d<float> e_; \
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{tip},Tex{gr},Tex{base},Fb{0},NIL,NIL,NIL,NIL,cv,un,seen,fa,fb,atl,s.A,s.B,s.C,s.D,s.E};d.CALL(id);}
KER(kbegin,begincell)
KER(kmix,mixcell)
// More canvas around a stroke under way: what was worked out so far moves along. o: corner of the old piece in the new one, width and height of the old, width of the new.
kernel void kgrow(uint2 id[[thread_position_in_grid]],constant uint*o[[buffer(3)]],device uint2*cv[[buffer(4)]],device uint2*un[[buffer(5)]],device uint*seen[[buffer(6)]],const device uint2*cv0[[buffer(7)]],const device uint2*un0[[buffer(8)]],const device uint*seen0[[buffer(9)]]){if(id.x>=o[2]||id.y>=o[3])return;uint a=id.y*o[2]+id.x,b=(id.y+o[1])*o[4]+id.x+o[0];cv[b]=cv0[a];un[b]=un0[a];seen[b]=seen0[a];}
)X";
static const char*MSL_FAN=R"X(
struct FX{float2 pos,uv;float a,w,t;uint s;};
struct FO{float4 sv[[position]];};
vertex FO vfan(uint vid[[vertex_id]],uint n[[instance_id]],constant FX*v[[buffer(0)]],constant Frame&F[[buffer(1)]]){float2 p=vid==0||v[n].w<.5?v[n].uv:vid==1?v[n].pos:v[n+1].pos;FO o;o.sv=float4(dot(F.m0.xyz,float3(p,1))*F.vp.z*2-1,1-dot(F.m1.xyz,float3(p,1))*F.vp.w*2,0,1);return o;}
fragment float4 ffan(){return 0;}
)X";
/// Removes the line that starts with `head`; false when there is none.
static bool cut(std::string&s,const char*head,int*missing,int lines=1){size_t a=s.find(std::string("\n")+head);if(a==std::string::npos){if(missing)++*missing;fprintf(stderr,"msl: not found: %s\n",head);return false;}size_t b=a;for(int i=0;i<lines;i++)b=s.find('\n',b+1);s.erase(a,b-a);return true;}
static void every(std::string&s,const char*a,const char*b){size_t p=0,n=strlen(a),m=strlen(b);while((p=s.find(a,p))!=std::string::npos){s.replace(p,n,b);p+=m;}}
static void plain(std::string&s){every(s,"[unroll]","");every(s,"[loop]","");every(s,"[branch]","");every(s,"int3(i.sv.xy,0)","int3(int2(i.sv.xy),0)");every(s,"static const ","constant ");}
/// `missing` gets the count of known declarations that were absent: non-zero means the HLSL changed and this file must follow.
static std::string msl(std::string s,int part,const std::string&user,int*missing){ // part 0 materials, 1 compositing and interface, 2 dabs, 3 mixing
 std::string src=HLSL_COMMON;bool comp=part==1;
 if(part==0)src+=user+HLSL_MAIN;
 if(comp){std::string c=std::string(HLSL_BLEND)+HLSL_COMP;cut(c,"cbuffer C",missing);cut(c,"float4 old(",missing);cut(c,"float4 pswarp",missing);cut(c,"float4 psload",missing);cut(c,"float4 psphoto",missing);cut(c,"float4 pssheet",missing);cut(c,"float4 psburn",missing);cut(c,"float4 pscomp",missing,5);cut(c,"float4 psstill",missing,2);cut(c,"float4 pslaid",missing);cut(c,"float4 pslay",missing);cut(c,"struct TWO",missing);/* only for the other hosts */src+=c;}
 if(part==0){cut(src,"struct FI{",missing);cut(src,"P vsfan(",missing);}
 const int common=5,main_=12;for(int i=0;i<(int)(sizeof MSL_MAP/sizeof*MSL_MAP);i++){bool want=i<common||(part==0?i<main_:comp&&i>=main_);if(!want)continue;if(src.find(MSL_MAP[i][0])==std::string::npos){if(missing)++*missing;fprintf(stderr,"msl: not found: %s\n",MSL_MAP[i][0]);}every(src,MSL_MAP[i][0],MSL_MAP[i][1]);}
 if(part>=2){std::string d=HLSL_DAB;for(const char*h:{"cbuffer C","Texture2D tipT","Texture2D pa","struct DI{","struct DP{","struct DO{","struct CP{","CP vscov(","struct MO{"})cut(d,h,missing);every(d,":SV_Target{","{");src+=std::string(part==3?"\n#define CS\n":"\n")+HLSL_BLEND+HLSL_SPEC+MSL_DAB_PRE+d+(part==3?std::string(HLSL_MIX)+MSL_MIX_POST:std::string(MSL_DAB_POST));}
 if(part==0){const char*h="int m=(int)(s.mat+.5);";if(src.find(h)==std::string::npos){if(missing)++*missing;fprintf(stderr,"msl: not found: %s\n",h);}every(src,h,"const int m=MAT;");src=MSL_MAT+src+MSL_FAN;}if(comp)src+=MSL_COMP;
 plain(src);return s+src;}
