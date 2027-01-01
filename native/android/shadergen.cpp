// Runs on the Mac while building: writes every shader of native/shaders.hlsl.h as its own HLSL file, for shaders.sh to turn into GLSL.
#include <cstdio>
#include <string>
#include <regex>
#include "../shaders.hlsl.h"
static std::string dir;
/// The tables of strokes become a texture: many tablets can't read a buffer in a vertex shader.
static std::string fit(std::string s){auto rep=[&](const std::string&a,const std::string&b){for(size_t i=0;(i=s.find(a,i))!=std::string::npos;i+=b.size())s.replace(i,a.size(),b);};
 rep("StructuredBuffer<Shape> shapes:register(t0);","Texture2D shapesT:register(t0);\nShape shapeAt(uint i){int x=int(i%256u)*4,y=int(i/256u);float4 p=shapesT.Load(int3(x+2,y,0)),q=shapesT.Load(int3(x+3,y,0));Shape s;s.c0=shapesT.Load(int3(x,y,0));s.c1=shapesT.Load(int3(x+1,y,0));s.mat=p.x;s.scale=p.y;s.amount=p.z;s.angle=p.w;s.soft=q.x;s.rough=q.y;s.follow=q.z;s.seed=q.w;return s;}");
 s=std::regex_replace(s,std::regex("shapes\\[([^\\]]*)\\]"),"shapeAt($1)");
 // Where in its picture a state of a mixing brush lies. A tablet may divide a hair too low, 85/85 as .9999999, and floor() then gives the row before: half more leaves the answer
 // as it is and takes that away. fmod() is worked out by dividing too. The iPad's is exact.
 for(std::string n:{"s0","s1"}){rep("fmod("+n+",per)",n+"-per*floor(("+n+"+.5)/per)");rep("floor("+n+"/per)","floor(("+n+"+.5)/per)");}rep("y=floor(j/k)","y=floor((j+.5)/k)");
 rep("Texture2DArray grains","Texture2D grains");rep("float3(gp*.008,s.seed*0)","gp*.008");return s;}
static void out(const char*name,const char*entry,const char*stage,const std::string&s){std::string f=dir+"/"+name+"."+entry+"."+stage+".hlsl";FILE*h=fopen(f.c_str(),"w");std::string t=fit(s);fwrite(t.data(),1,t.size(),h);fclose(h);}
int main(int,char**v){dir=v[1];std::string cm=HLSL_COMMON,mn=cm+HLSL_CUSTOM_DEFAULT+HLSL_MAIN,cp=cm+HLSL_BLEND+HLSL_COMP,s=cm+HLSL_BLEND+HLSL_DAB;
 for(auto e:{"vs","vsfan"})out("x",e,"vert",mn);for(auto e:{"ps","psnull"})out("x",e,"frag",mn);
 for(auto e:{"vsq","vsui"})out("x",e,"vert",cp);for(auto e:{"pscomp","pslay","psart","psrim","pscopy","psui","psthumb","pswarp","psphoto","pssheet","psburn","pslaid","psload","psstill","pstwo"})out("x",e,"frag",cp);
 for(auto e:{"vscov","vsmix"})out("x",e,"vert",s);
 // All dabs of a stroke have the same rows: a tablet gets them as constants (ownRows() in host_win.cpp) instead of reading them from the table for every dot of every dab. own[6] is
 // where the stroke lies in its paper, `snug` how much of its square the tip fills (see TIGHT), with the half dot its rim takes at any zoom.
 std::string w=s;auto own=[&](const std::string&a,const std::string&b){for(size_t i=0;(i=w.find(a,i))!=std::string::npos;i+=b.size())w.replace(i,a.size(),b);};
 own("shapes[i.s+(D.seed<-5?3:5)]","own[6]");for(const char*q:{"shapes[i.s+","shapes[v.s+","shapes[id+"})own(q,"own[");own("shapes[v.s]","own[0]");own("shapes[id]","own[0]");own("shapes[(uint)(k2.x+.5)+4]","own[4]");
 for(const char*q:{"pa.Load(p)","pm.Load(p)","qa.Load(p)","qm.Load(p)"})own(q,std::string(q,8)+"p+int3(k3.xy,0))"); // it may lie elsewhere in the paint buffers, see bunch.h
 w="#define TIGHT(D) min(1,snug.xy+.6/float2(R,R*rn))\ncbuffer Own:register(b2){Shape own[7];float4 snug;};\n"+w;{const size_t i=w.find("cbuffer Own"),j=w.find("struct Shape"),k=j==std::string::npos?j:w.find("};",j);if(k==std::string::npos)return 1;const std::string c=w.substr(i,w.find('\n',i)+1-i);w.insert(k+2,"\n"+c);w.erase(i,c.size());}
 out("x","vsdab","vert",w);for(int i=0;i<2;i++){const std::string d=std::string("#define ISPS ")+(i?"true\n":"false\n");for(auto e:{"psdab","pscov","pscovb"})out(i?"1":"0",e,"frag",d+w);out(i?"1":"0","psmix","frag",d+s);}
 // The same as in dabSetup() of host_win.cpp, whose own text never gets here: a tablet may cut half numbers off, and smudged paint would lose its colour.
 static const char NEAREST[]="uint4 nearest16(float4 c){uint4 h=f32tof16(c);float4 a=c-f16tof32(h),b=f16tof32(h+1)-c;return h+uint4(a>b||(a==b&&(h&1)!=0));}\n#define f32tof16 nearest16\n";
 // OpenGL ES 3.2 promises four storage buffers for one shader, and four together with the pictures it writes: with five no mixing brush and no smudge laid any paint on such a tablet.
 // So `under` and `seen` share one, and what the brush carries before and after a step another; sF.x is 0 or 4096. Sim in host_win.cpp makes them.
 std::string mix=HLSL_MIX;for(auto&r:{std::pair<const char*,const char*>{"\\bunder\\[(\\w+)\\]","un[2*($1)]"},{"\\bseen\\[(\\w+)\\]","un[2*($1)+1].x"},{"\\bfa\\[([^\\]]+)\\]","fa[(uint)sF.x+($1)]"},{"\\bfb\\[([^\\]]+)\\]","fa[4096-(uint)sF.x+($1)]"}})mix=std::regex_replace(mix,std::regex(r.first),r.second);
 std::string c=std::string("#define CS\n#define ATW(p,v) atl[p]=v\n")+NEAREST+HLSL_COMMON+HLSL_BLEND+HLSL_SPEC+"[[vk::image_format(\"rgba8\")]] RWTexture2D<float4> atl:register(u0);RWStructuredBuffer<uint2> cv:register(u1);RWStructuredBuffer<uint2> un:register(u2);RWStructuredBuffer<float4> fa:register(u3);cbuffer SB:register(b2){float4 sA,sB,sC,sD,sE,sF;};\n"+HLSL_DAB+mix+"[numthreads(8,8,1)]void csbegin(uint3 d:SV_DispatchThreadID){begincell(d.xy);}\n[numthreads(8,8,1)]void csmix(uint3 d:SV_DispatchThreadID){mixcell(d.xy);}\n";
 out("x","csgrow","comp",std::string("#define TAKE un[2*b]=un0[2*a];un[2*b+1]=un0[2*a+1];\nRWStructuredBuffer<uint2> cv:register(u1);RWStructuredBuffer<uint2> un:register(u2);RWStructuredBuffer<uint2> cv0:register(u3);RWStructuredBuffer<uint2> un0:register(u4);cbuffer SB:register(b2){float4 sA,sB,sC,sD,sE,sF;};\n")+HLSL_GROW);
 out("x","csbegin","comp",c);for(int i=0;i<2;i++)out(i?"1":"0","csmix","comp",std::string("#define ISPS ")+(i?"true\n":"false\n")+c);}
