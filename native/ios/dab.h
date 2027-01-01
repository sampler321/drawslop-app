// The short way to paint the dabs of Photoshop brushes, the ones that lie on each other a hundred deep. Same paint as tone(), sampled() and
// papered() in native/shaders.hlsl.h, with everything that is the same for a whole dab worked out once in the vertex stage, everything that is the
// same for a whole stroke fixed when the pipeline is made, and no pixel thrown away (one of nothing blends to nothing, and keeps the chip going).
// FAST_OF must follow when those three change: until then dabs take the long way, and the start of the log says so.
#pragma once
static const char*MSL_FAST=R"X(
constant int fMODE [[function_constant(3)]]; // Photoshop's texture mode, -1 without paper
constant int fPAP [[function_constant(4)]];  // paper read back: 1 its lightness, 2 4 bits of it, 3 9 bits, 4 16 bits; 0 looked up here
constant bool fBIG [[function_constant(5)]]; // the tip was drawn larger than it is and is smooth by itself
constant bool fFAR [[function_constant(6)]]; // every dab is smaller than its tip: one look at the tip each
constant bool fROUND [[function_constant(7)]]; // Photoshop's own round tip, kept with the distance to its outline
constant bool fNEAR4=!fFAR&&!fROUND;
constant bool fP3=fPAP>2,fP4=fPAP>3,fP1=fPAP>0,fLIVE=fMODE>=0&&fPAP==0,fGAIN=fMODE>6;
constant bool fMIX [[function_constant(9)]]; // it lays down what it carries: see psmix()
struct FP{float4 sv[[position]];float2 uv;float2 wp[[function_constant(fLIVE)]]; // the place in the tip is worked out in the very steps sampled() takes: a look at a picture goes by 256ths of a dot, and close up one such step shows
 float4 e[[flat]];   // units of the tip per pixel; for round ones, how fast the outline fades and how large they are
 float2 way[[flat]]; // to the next dab, in units of p, 0 when it has no say
 float4 g[[flat]];   // level, ramp, how much of the plain picture, step of the looks across a flat dab
 float3 c[[flat]];float3 k[[flat]];half n[[flat]];
 float2 cw[[function_constant(fMIX)]];float3 at[[flat,function_constant(fMIX)]];}; // the place on the canvas; that of the dab's middle, and which state it carries
// How far the border of a dab gives way towards the next one, which lies along lp, in dots of the tip.
static float2 wayTo(float2 lp,float rl,float R,float zm,float mat,float big){float gap=max(mat,min(zm/(2*R),.125));float2 way=rl>1.5||zm<=1?float2(0):lp*(.5*gap*big/rl*(1-smoothstep(2,5,gap*2*R/zm)));float l=length(way);return l*l>1e-4?way*min(1,.7/l):float2(0);}
// How many looks across a flat dab, so that its short side is seen whole; 0: it is not flat enough to matter.
static float looks(float m,float my,float rn,float g){return g>=.5&&!(my<=1||rn>.69999)?clamp(ceil(1.4*min(1/rn,my)-.5),1.f,6.f):0;}
static FP one(DP i,constant VX&q,constant Frame&F,constant Shape*sh,texture2d<float> air,thread DAB&d){
 constant Shape&D=sh[1];constant Shape&ly=sh[D.seed<-5?3:5];float2 size=float2(air.get_width(),air.get_height())/D.scale;float big=max(size.x,size.y)-4,z0=d.zoomf();
 if(fMODE>6&&!fROUND&&sh[2].c1.y>0&&F.m0.w<.5f&&z0>1&&.512*big>i.k.w)z0=1; // a pencil keeps the tip it has at 100%: see tone()
 float R=i.k.w*z0,zm=z0*(1+ly.c1.y),pr=i.k.z,K=D.scale;FP o;o.sv=i.sv;float rl=length(i.lp),rn=rl>1.5?rl-2:rl,m=.512*big/R,my=m/rn,g=sqrt(m*my),l0=log2(K);
 o.uv=i.uv;o.e=float4(m,my,0,0);if(fMIX){o.cw=i.wp;o.at=float3(q.pos,q.t);}if(fLIVE)o.wp=placed(i.wp,ly);
 float k=looks(m,my,rn,g);o.n=max(k,1.f);o.g=float4(l0+max(log2(k>0?max(m,my/k):g),0.),.8*g,saturate(g*2-1),k>0?my/size.y/k:0);
 if(fROUND){float nt=air.get_width(),lv=max(log2(nt/(2*R)),0.);o.e=float4(0,0,.25*R,R);o.way=0;o.n=K>1.5e5&&R<4?1:0;o.g=float4(max(lv-.8,0.),0,lv>0,0);o.c=i.c.rgb;o.k=i.k.xyz;return o;}
 o.way=wayTo(i.lp,rl,R,zm,D.mat,big)/size;
 o.c=i.c.rgb;o.k=i.k.xyz;return o;}
vertex FP vfast(uint vid[[vertex_id]],uint n[[instance_id]],constant VX*v[[buffer(0)]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],texture2d<float> air[[texture(5)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{e_},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};d.air=air;constant VX&q=v[n];return one(d.vsdab(DI{q.pos,q.uv,q.a,q.w,q.t,0,vid}),q,F,sh,air,d);}
template<class T> inline T fmode(T a,T p,float x){T d=T(x),e=1-d+d*p;if(fMODE==0)return a*e;if(fMODE==1)return saturate(a-d*p);if(fMODE==2)return min(a,e);
 if(fMODE==3)return mix(a,saturate(select(1-2*(1-a)*(1-p),2*a*p,a<T(.5))),d);if(fMODE==4)return saturate(a/(1-T(.972)*p*d));if(fMODE==5)return saturate(1-(1-a)/(1-T(.972)*d*(1-p)));if(fMODE==6)return saturate(a-d*(1-p));
 if(fMODE==7)return saturate(4*a-3*(1-p*d));T q=12*d;if(fMODE==8)return saturate(max(q*a*(1-p),q*a-p));return saturate(q*a-p);}
// cub()
static float4 fcub(texture2d<float> t,float2 p){float2 n=float2(t.get_width(),t.get_height()),q=p*n-.5,f=fract(q);q-=f;float2 f2=f*f,f3=f2*f,w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f2+3*f3)/6,w3=f3/6,w2=1-w0-w1-w3,g0=w0+w1,g1=w2+w3,a=(q+w1/g0-.5)/n,b=(q+w3/g1+1.5)/n;
 float4 A=t.sample(clampS,a,level(0)),B=t.sample(clampS,float2(b.x,a.y),level(0)),C=t.sample(clampS,float2(a.x,b.y),level(0)),D=t.sample(clampS,b,level(0));return(A*g0.x+B*g1.x)*g0.y+(C*g0.x+D*g1.x)*g1.y;}
// How much of a dab lands on this spot: tone() for Photoshop's brushes.
static float ftone(FP i,constant Frame&F,constant Shape*sh,float2 z,texture2d<float> tip,texture2d<float> gr,float4 v1,float4 v2,float4 v3,float4 v4){
 float t=0;float2 o=1,p=i.uv*.5+.5;if(!fROUND){float2 size=float2(tip.get_width(),tip.get_height())/sh[1].scale,d=i.uv*.512*(max(size.x,size.y)-4);p=d/size+.5;o=saturate((size*.5-2-abs(d))/i.e.xy+.5);}
 if(fROUND){if(i.n>0){float q=i.e.w/1.72;t=(saturate(q+.25-length(i.uv)*i.e.w));}else{float2 u=i.g.z>0?tip.sample(clampS,p,level(i.g.x)).rg:fcub(tip,p).rg;t=(u.r*saturate((u.g-.502)*i.e.z+.5));}}else{
 if(fFAR||i.g.z>0){if(i.n<=1)t=tip.sample(clampS,p,level(i.g.x)).r;else{half k=i.n;for(half j=.5h-.5h*k;j<.5h*k;j+=1)t+=tip.sample(clampS,p+float2(0,float(j)*i.g.w),level(i.g.x)).r;t/=k;}}
 if(!fFAR&&i.g.z<1){float4 c;if(fBIG)c=tip.sample(clampS,p,level(0));else{c=fcub(tip,p);c.a=.5*(c.a+tip.sample(clampS,p,level(0)).r);}
  float w=c.b-c.g,ramp=i.g.y*w;if(w>.01&&any(i.way!=0)){float a=tip.sample(clampS,p+i.way,level(0)).a-c.a,b=tip.sample(clampS,p-i.way,level(0)).a-c.a;ramp=max(ramp,2*max(abs(a),abs(b)));}
  float d=max(w,1e-5),s=mix(c.a,c.g+d*saturate((c.a-c.g-.5*d)/max(ramp,1e-6)+.5),smoothstep(.1,.35,fGAIN?d*12*float(i.k.z):d)*z.x);t=mix(s,t,i.g.z);}
 t*=o.x*o.y;}
 if(fMODE>=0){float pr=i.k.z;if(fPAP==1)t=fmode(t,v1.r,pr);if(fPAP==2)t=dot(fmode(float4(t),v1,pr),float4(.25));
  if(fPAP==3)t=(dot(fmode(float4(t),v1,pr)+fmode(float4(t),v2,pr),float4(1))+fmode(t,v3.r,pr))/9;
  if(fPAP==4)t=dot(fmode(float4(t),v1,pr)+fmode(float4(t),v2,pr)+fmode(float4(t),v3,pr)+fmode(float4(t),v4,pr),float4(1./16));
  if(fLIVE&&t>0){texture2d<float> e_;DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{tip},Tex{gr},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};Shape D=sh[1];t=(d.papered(t,i.wp,D,D.c1.x,z.y,pr,1+sh[D.seed<-5?3:5].c1.z));}}
 return t;}
fragment DO ffast(FP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant float2&z[[buffer(3)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6),function_constant(fLIVE)]],
 texture2d<float> p1[[texture(7),function_constant(fP1)]],texture2d<float> p2[[texture(8),function_constant(fP3)]],texture2d<float> p3[[texture(9),function_constant(fP3)]],texture2d<float> p4[[texture(10),function_constant(fP4)]]){
 uint2 at=uint2(i.sv.xy);float4 v1=0,v2=0,v3=0,v4=0;if(fP1)v1=p1.read(at);if(fP3){v2=p2.read(at);v3=p3.read(at);}if(fP4)v4=p4.read(at);
 float t=ftone(i,F,sh,z,tip,gr,v1,v2,v3,v4);bool on=t>=.002;float r=saturate(t*i.k.x);return on?DO{float4(i.c*r,r),float4(i.k.y,r,t,1)}:DO{0,0};}
// Four dabs of one colour and about one size that lie nearly on each other, as one: a square around all four, and every dot looks at each of them where it really
// lies, turned and mirrored as it is and as strong as it is, and lays them over one another. The same sum as one by one, but the picture is read and
// written once. Little is done here per corner, that is where the time went. At most 60 numbers may go from here to a dot on the A10X: these are 53.
struct QP{float4 sv[[position]];float4 ua,ub;float2 wp[[function_constant(fLIVE)]];float3 c[[flat]];float4 e0[[flat]],e1[[flat]],e2[[flat]],e3[[flat]];float4 many[[flat]];float4 wa[[flat,function_constant(fNEAR4)]],wb[[flat,function_constant(fNEAR4)]]; // of each: units of the tip per pixel both ways, level, how coarse; how many looks; the way to the next dab
 float4 ka[[flat]],kb[[flat]],kc[[flat]];}; // how strong, how much it counts, how deep: of all four
vertex QP vfour(uint vid[[vertex_id]],uint n[[instance_id]],constant VX*v[[buffer(0)]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant uint4&run[[buffer(3)]],texture2d<float> air[[texture(5)]]){texture2d<float> e_;
 DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{e_},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};d.air=air;int g=int(run.x)+int(n*4)-int(run.z),last=int(run.w)-1;constant VX*q=v+max(g,0);QP o;
 // run: the first dab to be painted, how many, how many of its four lie before it, and how many there are in the buffer. All four that are there make the
 // square, also those that are not to be painted now: so it is the very same square whatever part of a stroke is painted, and rounding falls the same.
#define FOURTH(J) q[clamp(g+int(J),0,last)-max(g,0)]
#define THERE(J) (g+int(J)>=0&&g+int(J)<=last)
#define SHOWN(J) (g+int(J)>=int(run.x)&&g+int(J)<int(run.x+run.y))
DP i=d.vsdab(DI{q[0].pos,q[0].uv,q[0].a,q[0].w,q[0].t,0,0});FP f=one(i,q[0],F,sh,air,d);
 float zd=d.zoomf();if(fMODE>6&&!fROUND&&sh[2].c1.y>0&&F.m0.w<-.5f&&zd>1)zd=1;float one_=1/zd,lim=.8*one_;float2 p0=q[0].pos,edge=abs(i.uv)-float2(one_)/(i.k.w*float2(1,max(abs(q[0].uv.y),.02)));float4 at_[4];float2 rr[4];float2x2 turn0;float2 lo=0,hi=0; // how much of its square a dab fills is the same for all four; around that a pixel of room
 for(uint j=0;j<4;j++){constant VX&b=FOURTH(j);float s=sin(b.uv.x),c=cos(b.uv.x);float2 r=max(abs(b.w),lim)*float2(1,max(abs(b.uv.y),.02));at_[j]=float4(b.pos-p0,c,s);rr[j]=float2(b.w<0?-1:1,b.uv.y<0?-1:1)/r;if(j==0)turn0=float2x2(float2(c,-s),float2(s,c));
  float2 h=edge*r+one_,g=turn0*at_[j].xy;float cc=abs(c*at_[0].z+s*at_[0].w),ss=abs(s*at_[0].z-c*at_[0].w);float2 z=float2(h.x*cc+h.y*ss,h.x*ss+h.y*cc);lo=j?min(lo,g-z):g-z;hi=j?max(hi,g+z):g+z;}
 float2 w=float2(vid&1?hi.x:lo.x,vid>>1?hi.y:lo.y),u[4];w=float2(w.x*at_[0].z-w.y*at_[0].w,w.x*at_[0].w+w.y*at_[0].z);
 for(uint j=0;j<4;j++){float2 g=w-at_[j].xy;u[j]=float2(g.x*at_[j].z+g.y*at_[j].w,g.y*at_[j].z-g.x*at_[j].w)*rr[j];}
 w+=p0;float2 z=float2(dot(F.m0.xyz,float3(w,1)),dot(F.m1.xyz,float3(w,1)));o.sv=float4(z.x*F.vp.z*2-1,1-z.y*F.vp.w*2,0,1);o.ua=float4(u[0],u[1]);o.ub=float4(u[2],u[3]);if(fLIVE)o.wp=placed(w,sh[sh[1].seed<-5?3:5]);
 float3 k[4];for(uint j=0;j<4;j++){constant VX&b=FOURTH(j);k[j]=SHOWN(j)?d.unpack(b.a):float3(0);k[j].x*=min(1.f,abs(b.w)/lim);}
 o.c=f.c;float4 e[4];constant Shape&D=sh[1];float2 size=float2(air.get_width(),air.get_height())/D.scale;float big=max(size.x,size.y)-4,l0=log2(D.scale),zr=f.e.x>0?.512*big/f.e.x/i.k.w:d.zoomf(); // zr: dots to a unit, as one() took it
 for(uint j=0;j<4;j++){constant VX&b=FOURTH(j);float R=max(abs(b.w),lim)*zr;o.many[j]=1;if(fROUND){float lv=max(log2(air.get_width()/(2*R)),0.f);e[j]=float4(R,max(lv-.8f,0.f),lv>0,0);o.many[j]=f.n;continue;}
  float rn=max(abs(b.uv.y),.02f),m=.512*big/R,my=m/rn,g=sqrt(m*my),k=looks(m,my,rn,g);o.many[j]=max(k,1.f);e[j]=float4(m,my,l0+max(log2(k>0?max(m,my/k):g),0.f),.8*g);}
 o.e0=e[0];o.e1=e[1];o.e2=e[2];o.e3=e[3];o.ka=float4(k[0],k[1].x);o.kb=float4(k[1].yz,k[2].xy);o.kc=float4(k[2].z,k[3]);if(fNEAR4){float2 y[4];float zq=sh[2].c1.y>0&&F.m0.w<.5f&&d.zoomf()>1?zr:d.zoomf(),zm=zq*(1+sh[D.seed<-5?3:5].c1.y); // a pencil that keeps the tip of 100% has no border to give way
  for(uint j=0;j<4;j++){constant VX&b=FOURTH(j);float rn=max(abs(b.uv.y),.02f),turns=floor(b.uv.x/6.2831853f),h=(turns-1)*.0490874f-b.uv.x;float2 lp=turns<1?float2(rn+2,0):normalize(float2(cos(h)*(b.w<0?-1:1),sin(h)/rn*(b.uv.y<0?-1:1)))*rn;y[j]=wayTo(lp,length(lp),max(abs(b.w),lim)*zq,zm,D.mat,big)/size;}
  o.wa=float4(y[0],y[1]);o.wb=float4(y[2],y[3]);}return o;}
fragment DO ffour(QP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant float2&z[[buffer(3)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6),function_constant(fLIVE)]],
 texture2d<float> p1[[texture(7),function_constant(fP1)]],texture2d<float> p2[[texture(8),function_constant(fP3)]],texture2d<float> p3[[texture(9),function_constant(fP3)]],texture2d<float> p4[[texture(10),function_constant(fP4)]]){
 uint2 at=uint2(i.sv.xy);float4 v1=0,v2=0,v3=0,v4=0;if(fP1)v1=p1.read(at);if(fP3){v2=p2.read(at);v3=p3.read(at);}if(fP4)v4=p4.read(at);
 float2 u[4]={i.ua.xy,i.ua.zw,i.ub.xy,i.ub.zw};float3 k[4]={i.ka.xyz,float3(i.ka.w,i.kb.xy),float3(i.kb.zw,i.kc.x),i.kc.yzw};float4 e[4]={i.e0,i.e1,i.e2,i.e3};float left=1,hi=0,top=0,far=0;FP b;b.sv=i.sv;if(fLIVE)b.wp=i.wp;b.c=i.c;b.way=0;float sy=1/(tip.get_height()/sh[1].scale);

 for(int j=0;j<4;j++){b.uv=u[j];b.k=k[j];b.n=half(i.many[j]);if(fROUND){b.e=float4(0,0,.25*e[j].x,e[j].x);b.g=float4(e[j].y,0,e[j].z,0);}else{b.e=float4(e[j].xy,0,0);b.g=float4(e[j].z,e[j].w,saturate(e[j].w*2.5-1),e[j].y*sy/i.many[j]);}if(fNEAR4)b.way=j==0?i.wa.xy:j==1?i.wa.zw:j==2?i.wb.xy:i.wb.zw;
  float t=ftone(b,F,sh,z,tip,gr,v1,v2,v3,v4),on=step(.002,t),r=saturate(t*k[j].x)*on;left*=1-r;hi=max(hi,k[j].y*on);top=max(top,r);far=max(far,t*on);}
 float r=1-left;return DO{float4(i.c*r,r),float4(hi,top,far,far>0)};}
struct MF{float4 c[[color(0),index(0)]];float4 k[[color(0),index(1)]];};
// thinly() of native/shaders.hlsl.h.
static float thinner(float q,float a,constant Shape&X){float n=lerp(1.f,max(X.c0.w,1.f),saturate(max(X.follow,X.seed)*5));return 1-pow(max(1-a+a*pow(max(1-q,1e-30f),n),1e-30f),1/n);}
fragment MF fmixf(FP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant float4&k2[[buffer(3)]],constant float2&z[[buffer(4)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6),function_constant(fLIVE)]],texture2d<float> held[[texture(7)]]){
 float t=ftone(i,F,sh,z,tip,gr,0,0,0,0)*i.k.x;if(t<.002)return MF{0,0};constant Shape&X=sh[4];float N=X.c1.z*k2.w;float2 n=float2(held.get_width(),held.get_height()),l=clamp((i.cw-i.at.xy)*X.c1.w*k2.w+N*.5,.5,N-.5);float st=min(i.at.z,k2.z),s0=floor(st),s1=min(s0+1,k2.z),per=floor(n.x/N+.01);
 float4 a=held.sample(clampS,(float2(fmod(s0,per),floor(s0/per))*N+l)/n,level(0)),b=held.sample(clampS,(float2(fmod(s1,per),floor(s1/per))*N+l)/n,level(0));a=lerp(a,b,st-s0);
 if(X.follow+X.seed>0){t=thinner(t,a.a,X);return MF{float4(a.rgb/max(a.a,1e-4f),1)*t,float4(t)};}return MF{a*t,X.c1.y<1.5?float4(t):float4(t*a.a)};}
// The app's own brushes: tone(), cut down to what one kind of grain asks for, in the same steps. fPAP: 0 no grain, 1 and 2 a grain as it is, 3 and 4
// one that is mixed with itself; 2 and 4 seen from nearer than its own dots.
constant bool fGR=fPAP>0,fNEAR=fPAP==2||fPAP==4,fWARP=fPAP>2;
struct OP{float4 sv[[position]];float2 uv;float2 wp[[function_constant(fGR)]];float2 lp;float3 c[[flat]];float t[[flat]];float4 k[[flat]];};
vertex OP vown(uint vid[[vertex_id]],uint n[[instance_id]],constant VX*v[[buffer(0)]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]]){texture2d<float> e_;DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{e_},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};constant VX&q=v[n];DP i=d.vsdab(DI{q.pos,q.uv,q.a,q.w,q.t,q.s&0xfff00000u,vid});OP o;o.sv=i.sv;o.uv=i.uv;if(fGR)o.wp=i.wp;o.lp=i.lp;o.c=i.c.rgb;o.t=i.c.w;o.k=i.k;return o;}
static float ownTap(texture2d<float> g,float2 p,float m){if(!fNEAR)return g.sample(wrapS,p,level(max(log2(m),0.))).r;float2 n=float2(g.get_width(),g.get_height()),q=p*n-.5,f=fract(q);q-=f;float2 f2=f*f,f3=f2*f,w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f2+3*f3)/6,w3=f3/6,w2=1-w0-w1-w3,g0=w0+w1,g1=w2+w3,a=(q+w1/g0-.5)/n,b=(q+w3/g1+1.5)/n;
 float c=(g.sample(wrapS,a,level(0)).r*g0.x+g.sample(wrapS,float2(b.x,a.y),level(0)).r*g1.x)*g0.y+(g.sample(wrapS,float2(a.x,b.y),level(0)).r*g0.x+g.sample(wrapS,b,level(0)).r*g1.x)*g1.y;float2 t=p*n;return c+(noise(t*1.7)*.6+noise(t*4.3)*.4-.5)*.22*saturate(.75-m);}
static float3 ownSides(float2 p){return max(1+float3(dot(p,float2(.9553,.2955)),dot(p,float2(-.7336,.6796)),dot(p,float2(-.2217,-.9751))),0)/3;} // sides()
fragment DO fown(OP i[[stage_in]],constant Shape*sh[[buffer(2)]],constant float2&z[[buffer(3)]],texture2d<float> tip[[texture(5)]],texture2d<float> gr[[texture(6),function_constant(fGR)]]){constant Shape&D=sh[1];constant Shape&ly=sh[D.seed<-5?3:5];float2 tg=tip.sample(clampS,i.uv*.5+.5,bias(D.angle<0?-1.:0.)).rg;float pr=i.k.z,t=saturate(tg.r*saturate((tg.g-.502)*.125*2*i.k.w*z.y*(D.angle<0?max(1,5/(i.k.w*z.y)):1)+.5)*(1+(D.angle<0?0:D.scale*pr*3))),h=.6;
 if(fGR){float gm=D.c0.z/z.y;float2 p=D.c1.w>.995?placed(i.wp,ly):i.lp+float2(i.t*D.c1.w,0);p=rot(p,D.mat)*D.c0.z/512+fract(D.amount*float2(7.13,3.71));float v=ownTap(gr,p,gm);if(fWARP){float w=smoothstep(.42,.58,noise(p*3.1+9));if(w>0)v=lerp(v,ownTap(gr,rot(p,.61)*1.09+.37,gm),w);}h=saturate((v-.5)*(1+D.c1.y)+.5+D.c1.z);
  float dep=D.c0.w,th=dep*(1-(D.c1.x>5?D.c1.x-10:D.c1.x)*pr)+(1-t)*dep*.45,q=max(lerp(.28,.035,D.c1.y)*(ly.soft>.5?lerp(1,.3,smoothstep(.4,.1,gm)):1),.14*min(sh[2].c1.x==4?max(gm,D.c0.z):gm,1.5));t*=lerp(1,smoothstep(th-q,th+q,h+q*.4),saturate(dep*5));}
 bool on=t>=.002;float r=saturate(t*i.k.x);if(!fGR&&D.angle<0)return on?DO{float4(i.c*r,r),float4(i.k.y,r*ownSides(i.lp))}:DO{0,0};return on?DO{float4(i.c*r,r),float4(i.k.y,r,t*h,1)}:DO{0,0};}
// Paper for a view so far out that every pixel meets 9 or 16 bits of it: those of papered(), four to a picture.
struct F4{float4 a[[color(0)]];float4 b[[color(1)]];float4 c[[color(2)]];float4 d[[color(3)]];};
fragment F4 flaid4(CP i[[stage_in]],constant Frame&F[[buffer(1)]],constant Shape*sh[[buffer(2)]],constant uint&row[[buffer(3)]],texture2d<float> gr[[texture(6)]]){texture2d<float> e_;DAB d{F.m0,F.m1,F.vp,F.misc,float4(0),sh,Tex{e_},Tex{gr},Tex{e_},Fb{0},NIL,NIL,NIL,NIL};
 Shape D=sh[row+1],ly=sh[row+(D.seed<-5?3:5)];float4 m0=F.m0,m1=F.m1;float zm=d.zoomf(),det=m0.x*m1.y-m0.y*m1.x;float2 q=i.sv.xy-float2(m0.z,m1.z),w=placed(float2(m1.y*q.x-m0.y*q.y,-m1.x*q.x+m0.x*q.y)/det,ly),n=float2(gr.get_width(),gr.get_height());
 float m=n.x*abs(D.c0.z)/zm,k=m<3.4?3:4,lv=max(log2(m/k),0.);float2 p=w*D.c0.zw+max(.5-.5*n*D.c0.zw,0)/n,o=D.c0.zw/zm;float r[16]={0};
 for(int j=0;j<int(k*k);j++){float y=floor((j+.5)/k),x=j-y*k,v=gr.sample(wrapS,p+(float2(x,y)+.5-.5*k)/k*o,level(lv)).r;v=saturate((v+D.c1.z-.498)*D.c1.y+.498);r[j]=D.c1.x>15.5?1-v:v;}
 return F4{float4(r[0],r[1],r[2],r[3]),float4(r[4],r[5],r[6],r[7]),float4(r[8],r[9],r[10],r[11]),float4(r[12],r[13],r[14],r[15])};}
)X";
/// The app's own brushes in the tables below.
static const int OWN=10;
static uint32_t textHash(const std::string&s,const char*from,const char*to){size_t a=s.find(from),b=s.find(to);uint32_t h=2166136261u;if(a==std::string::npos||b==std::string::npos)return 0;for(;a<b;a++)h=(h^(uint8_t)s[a])*16777619u;return h;}
static const uint32_t FAST_OF=3643419047u; // native/ios/fast_check.py says when it does not fit any more
static bool fastTrue(){static const bool ok=[]{uint32_t h=textHash(HLSL_DAB,"DP vsdab(","struct CP{");if(h!=FAST_OF)fprintf(stderr,"dab.h: the shared dab shader changed (%uu), dabs take the long way\n",h);return h==FAST_OF;}();return ok;}
static const uint32_t MIX_OF=2869054454u; // the same for vsmix() and psmix()
static bool mixTrue(){static const bool ok=[]{uint32_t h=textHash(std::string(HLSL_DAB)+"$","DP vsmix(","$");if(h!=MIX_OF)fprintf(stderr,"dab.h: psmix() changed (%uu), mixing brushes take the long way\n",h);return h==MIX_OF;}();return ok;}
/// The pipeline for one kind of brush. Made in the background when it is first asked for; nil until then, and the long way does.
static id<MTLLibrary>dabLib;static id<MTLRenderPipelineState>fastP[12][5][4];static bool fastAsked[12][5][4];static std::mutex fastM;static const bool noFast=getenv("DS_NOFAST"),fastEver=getenv("DS_FASTNOW")
#if defined(__x86_64__)&&!TARGET_OS_IPHONE
 ||true // on an Intel Mac the long way gives markers a grey rim, and what is painted while a drawing opens stayed like that: there the screen waits as well
#endif
;
/// An export waits for these: the long way rounds a little differently, so the same drawing gave another file whenever they were ready a moment sooner or
/// later. exporting: from when an export begins until it is told; fastNow: a piece of it is being painted. The screen never waits. fastMs: how long it took.
static std::atomic<bool>exporting{false};static bool fastNow=fastEver;static double fastMs;
/// What smudges pick up is worked out from paint and kept, and an export goes on with it. So the work behind the scenes waits for these, see baseOf(). Where nothing
/// could wait what is kept is marked as rough: when these were not made yet while it was painted. An export works that out anew. fastUnder: how many are being made.
static bool rough=false;static std::atomic<int>fastUnder{0};static void roughAnew();
struct FastWait{bool was=fastNow;FastWait(){if(exporting){fastNow=true;roughAnew();}}~FastWait(){fastNow=was;}};
static void dabTargets(MTLRenderPipelineDescriptor*d){for(int i=0;i<2;i++){auto c=d.colorAttachments[i];c.pixelFormat=i?MTLPixelFormatRGBA8Unorm:MTLPixelFormatRGBA16Float;c.blendingEnabled=YES;c.sourceRGBBlendFactor=c.sourceAlphaBlendFactor=MTLBlendFactorOne;c.destinationRGBBlendFactor=c.destinationAlphaBlendFactor=i?MTLBlendFactorOne:MTLBlendFactorOneMinusSourceAlpha;if(i)c.rgbBlendOperation=c.alphaBlendOperation=MTLBlendOperationMax;}}
static id<MTLRenderPipelineState>makeFast(int mode,int pap,int tip,int mix=-1,bool four=false){bool big=tip==1,far=tip==2,round=tip==3,own=mode==10,on=!own,off=false;MTLFunctionConstantValues*k=[MTLFunctionConstantValues new];[k setConstantValue:&on type:MTLDataTypeBool atIndex:1];[k setConstantValue:&off type:MTLDataTypeBool atIndex:2];[k setConstantValue:&mode type:MTLDataTypeInt atIndex:3];[k setConstantValue:&pap type:MTLDataTypeInt atIndex:4];[k setConstantValue:&big type:MTLDataTypeBool atIndex:5];[k setConstantValue:&far type:MTLDataTypeBool atIndex:6];[k setConstantValue:&round type:MTLDataTypeBool atIndex:7];bool mixes=mix>=0;[k setConstantValue:&mixes type:MTLDataTypeBool atIndex:9];
 NSError*e=nil;MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];d.vertexFunction=[dabLib newFunctionWithName:own?@"vown":four?@"vfour":@"vfast" constantValues:k error:&e];if(d.vertexFunction)d.fragmentFunction=[dabLib newFunctionWithName:own?@"fown":mixes?@"fmixf":four?@"ffour":@"ffast" constantValues:k error:&e];dabTargets(d);if(mixes){auto c=d.colorAttachments[0];c.pixelFormat=mix?MTLPixelFormatRGBA16Float:MTLPixelFormatBGRA8Unorm;c.destinationRGBBlendFactor=MTLBlendFactorOneMinusSource1Color;c.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSource1Alpha;d.colorAttachments[1]=nil;}id<MTLRenderPipelineState>p=d.fragmentFunction?[D newRenderPipelineStateWithDescriptor:d error:&e]:nil;if(!p)NSLog(@"fast dabs %d %d %d: %@",mode,pap,tip,e);return p;}
static id<MTLRenderPipelineState>waitFast(int mode,int pap,int tip,int mix=-1,bool four=false){double t=CACurrentMediaTime();id<MTLRenderPipelineState>p=makeFast(mode,pap,tip,mix,four);fastMs+=(CACurrentMediaTime()-t)*1000;return p;}
/// `dr` is the row of the brush's tip.
static bool fastKind(const DsShape&dr){return dr.c1[3]<-.5f&&dr.c1[3]>-1.5f&&dr.scale>0;}
static void askFast(int mode,int pap,int tip,bool soon){{std::lock_guard<std::mutex>g(fastM);bool&a=fastAsked[mode+1][pap][tip];if(a)return;a=true;}
 fastUnder++;dispatch_async(dispatch_get_global_queue(soon?QOS_CLASS_USER_INITIATED:QOS_CLASS_UTILITY,0),^{id<MTLRenderPipelineState>q=makeFast(mode,pap,tip);std::lock_guard<std::mutex>g(fastM);fastP[mode+1][pap][tip]=q;fastUnder--;});}
static id<MTLRenderPipelineState>fast(const DsShape&dr,int pap,bool far,float zm){if(noFast||!fastTrue())return nil;if(dr.c1[3]>=-.5f){pap=dr.c0[1]<0?0:(dr.c1[0]>5?1:3)+!(dr.c0[2]/zm>.75f);std::lock_guard<std::mutex>g(fastM);auto __strong&p=fastP[OWN+1][pap][0];if(p)return p;if(fastNow)return p=waitFast(OWN,pap,0);rough=true;bool&a=fastAsked[OWN+1][pap][0];if(!a){a=true;fastUnder++;dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{id<MTLRenderPipelineState>q=makeFast(OWN,pap,0);std::lock_guard<std::mutex>g(fastM);fastP[OWN+1][pap][0]=q;fastUnder--;});}return nil;}
 if(!fastKind(dr))return nil;int mode=dr.c0[1]<0?-1:std::clamp((int)(fmodf(dr.c1[0],16)+.5f),0,9);int near=dr.scale>9e4f?3:dr.scale>1.5f,tip=dr.scale>9e4f?3:far?2:near;if(mode<0)pap=0;
 {std::lock_guard<std::mutex>g(fastM);auto __strong&p=fastP[mode+1][pap][tip];if(p)return p;if(fastNow)return p=waitFast(mode,pap,tip);}
 rough=true;askFast(mode,pap,tip,true);
 // The same brush is soon seen from nearer or further off: what it needs then is made ready too.
 for(int p=mode<0?0:1;p<(mode<0?1:5);p++){askFast(mode,p,near,false);if(near<3)askFast(mode,p,2,false);}return nil;}
/// The same for a brush that mixes or smudges, painting on a picture of kind `fmt`.
static id<MTLRenderPipelineState>fastMix(const DsShape&dr,int fmt){if(noFast||!fastKind(dr)||!fastTrue()||!mixTrue())return nil;int mode=dr.c0[1]<0?-1:std::clamp((int)(fmodf(dr.c1[0],16)+.5f),0,9),tip=dr.scale>9e4f?3:dr.scale>1.5f;static id<MTLRenderPipelineState>made[2][11][4];static bool asked[2][11][4];
 std::lock_guard<std::mutex>g(fastM);if(made[fmt][mode+1][tip])return made[fmt][mode+1][tip];if(fastNow)return made[fmt][mode+1][tip]=waitFast(mode,0,tip,fmt);rough=true;bool&a=asked[fmt][mode+1][tip];if(!a){a=true;fastUnder++;dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{id<MTLRenderPipelineState>p=makeFast(mode,0,tip,fmt);std::lock_guard<std::mutex>g(fastM);made[fmt][mode+1][tip]=p;fastUnder--;});}return nil;}
static void trouble(const char*);
/// The same for four dabs at a time.
static id<MTLRenderPipelineState>fastFour(const DsShape&dr,int pap,bool far){static id<MTLRenderPipelineState>made[11][5][4];static bool asked[11][5][4],never[11][5][4];if(noFast||!fastTrue()||!fastKind(dr))return nil;int mode=dr.c0[1]<0?-1:std::clamp((int)(fmodf(dr.c1[0],16)+.5f),0,9),tip=dr.scale>9e4f?3:far?2:dr.scale>1.5f;if(mode<0)pap=0;
 std::lock_guard<std::mutex>g(fastM);if(made[mode+1][pap][tip])return made[mode+1][pap][tip];if(never[mode+1][pap][tip])return nil;if(fastNow){id<MTLRenderPipelineState>p=waitFast(mode,pap,tip,-1,true);if(!p){never[mode+1][pap][tip]=true;trouble("four dabs at a time: this chip can not make the shader, one by one instead");}return made[mode+1][pap][tip]=p;}rough=true;bool&a=asked[mode+1][pap][tip];if(!a){a=true;fastUnder++;dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{id<MTLRenderPipelineState>p=makeFast(mode,pap,tip,-1,true);std::lock_guard<std::mutex>g(fastM);if(p)made[mode+1][pap][tip]=p;else if(!never[mode+1][pap][tip]){never[mode+1][pap][tip]=true;trouble("four dabs at a time: this chip can not make the shader, one by one instead");}fastUnder--;});}return nil;}
