// Brush materials and compositing. Compiled at start-up so user shaders can be swapped in live.
static const char *HLSL_COMMON = R"X(
cbuffer Frame:register(b0){float4 m0;float4 m1;float4 vp;float4 art;float4 bg;float4 desk;float4 misc;};
struct Shape{float4 c0;float4 c1;float mat,scale,amount,angle,soft,rough,follow,seed;};
StructuredBuffer<Shape> shapes:register(t0);
Texture2DArray grains:register(t1); Texture2D water:register(t8); SamplerState wrapS:register(s0); SamplerState clampS:register(s1);
struct V{float2 pos:POSITION;float2 uv:TEXCOORD0;float a:TEXCOORD1;float w:TEXCOORD2;float t:TEXCOORD3;uint s:TEXCOORD4;};
struct P{float4 sv:SV_Position;float2 wp:TEXCOORD0;float2 uv:TEXCOORD1;float a:TEXCOORD2;float w:TEXCOORD3;float t:TEXCOORD4;nointerpolation uint s:TEXCOORD5;};
float hash(float2 p){float3 q=frac(float3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return frac((q.x+q.y)*q.z);}
float noise(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);}
float fbm(float2 p){float s=0,a=.5;[unroll]for(int i=0;i<4;i++){s+=a*noise(p);p=mul(p,float2x2(1.6,1.2,-1.2,1.6));a*=.5;}return s/.9375;}
float2 rot(float2 p,float a){float s=sin(a),c=cos(a);return float2(p.x*c-p.y*s,p.x*s+p.y*c);}
// A stroke's own place in the grain, from its last row (lie_row() in src/scale.blood). ly.c1.y and ly.c1.z: how many times its home size the brush is, and how many times enlarged the grain, both less one.
float2 placed(float2 w,Shape ly){return float2(ly.c0.a*w.x+ly.c1.r*w.y+ly.c0.r,ly.c0.b*w.x+ly.c1.a*w.y+ly.c0.g);}
)X";
static const char *HLSL_CUSTOM_DEFAULT = R"X(
float4 custom(float2 p,float2 uv,float t,float pressure,Shape s){
 float n=fbm(p*.02*s.scale+s.seed); float b=.5+.5*sin(18*n+uv.y*2+t*6);
 return float4(lerp(s.c0.rgb,s.c1.rgb,b),1);}
)X";
static const char *HLSL_MAIN = R"X(
// A pool of wet paint, smoothed over its cells (cubic, in four samples) so that no grid shows at any zoom.
float4 soaked(float2 u,float2 n){float2 p=u*n-.5,i=floor(p),f=p-i,g=1-f;float2 w0=g*g*g/6,w1=(4-6*f*f+3*f*f*f)/6,w2=(4-6*g*g+3*g*g*g)/6,w3=f*f*f/6,a=w0+w1,b=w2+w3,x=(i-.5+w1/a)/n,y=(i+1.5+w3/b)/n;
 return (water.SampleLevel(clampS,float2(x.x,x.y),0)*a.x+water.SampleLevel(clampS,float2(y.x,x.y),0)*b.x)*a.y+(water.SampleLevel(clampS,float2(x.x,y.y),0)*a.x+water.SampleLevel(clampS,float2(y.x,y.y),0)*b.x)*b.y;}
// Live oil. How high paint stands across the brush (v -1..1) and along it (l, brush widths): the furrows of the bristles, and a bead pushed to the edges.
// f is how many bristles one pixel spans: detail finer than that fades instead of flickering.
float oilh(float v,float l,Shape s,float f){float q=(v*.5+.5)*34*s.scale+s.seed*37,e=(abs(v)-.87)/.085;
 return (noise(float2(q,l*.3))-.5)*saturate(1.5-f)+(noise(float2(q*2.3+9,l*.7))-.5)*.5*saturate(1.5-f*2.3)+(noise(float2(q*7.1+2,l*1.6))-.5)*.16*saturate(1.5-f*7.1)+(noise(float2(q*.23+4,l*1.1))-.5)*1.4+.6*exp(-e*e);}
// The head of a live brush, from the stroke's last row k: follow its kind, scale how many bundles of hair, rough how far they part, angle its slant, seed how far it reaches, amount how
// much canvas stays bare. The same sums as in src/head.blood, which says what the brush picks up. sd: the stroke's own seed.
float bundle(Shape k,float v,float l,float sd){float q=(v*.5+.5)*k.scale;
 if(k.follow>5.5){float w=k.follow>6.5?.1:.55;q+=w*(.5*sin(v*5.3+sd*40)+.24*sin(v*13.7+sd*91))+.05*(1+w)*sin(l*1.3+v*3+sd*17);return .5-.5*cos(6.2831853*q);}
 q=q*6.2831853+.5*sin(l*.8+v*5+sd*17);return .5+.24*sin(q+sd*40)+.16*sin(q*.437+sd*91)+.1*sin(q*1.71+sd*23);}
float parted(Shape k,float v,float l,float full,float sd){float y=1-full;
 if(k.follow>6.5)return k.rough*(.7+.3*y)+.08*sin(v*17+sd*50);
 if(k.follow>5.5)return k.rough*(.3+1.05*y+.3*v*v+.2*sin(v*7.1+sd*60));
 return k.rough*(.35+.9*y+.3*(sin(l*1.1+v*9+sd*33)+sin(l*.47-v*14+sd*71)));}
// How far the paint reaches past the end of the line, in half widths; side 1 at the end, -1 at the start.
float headed(Shape k,float v,float side,float sd){float m=k.follow;
 if(m<2.5)return k.seed*sqrt(max(1-v*v,0));if(m<3.5)return .33;if(m<4.5)return .26+.06*sin(v*11+sd*40);if(m<5.5)return .1+abs(k.angle)+v*side*k.angle;
 if(m<6.5)return .2+1.1*sqrt(max(1-.75*v*v,0))+.16*sin(v*19+sd*70);return .3+.16*sin(v*15+sd*70);}
// What a head adds to how high the paint stands, in place of the bead at both edges. lip: 1 where paint was pushed up at an end.
float headh(Shape k,float v,float l,float lip,Shape s){float m=k.follow,sd=s.seed,q=(v*.5+.5)*34*s.scale+sd*37,e=(abs(v)-.87)/.085,b=.6*exp(-e*e);
 if(m<1.5)return .5*(1-v*v)-b;if(m<2.5)return 2.6*(1-v*v)*(.6+.4*v*v)+.25*lip-b;if(m<3.5)return .5*lip;
 if(m<4.5)return .3*b+(noise(float2(q*.45+1,l*.25))-.5)*2.6+1.3*lip;
 if(m<5.5){float g=k.angle<0?-v:v,z=(g-.72)/.13;return 1.1*exp(-z*z)+.8*g+.4*lip-b;}
 return bundle(k,v,l,sd)*(m<6.5?.7:1.6)-b;}
// Whether a spot takes ink at coverage C. v: the tones of the print tile there, ch: which of them counts; from pattern 8 on, rows of dots, lines or squares, p in cells.
bool inked(float4 v,float4 ch,float2 p,float kd,float C){if(C>.998)return true;if(C<.002)return false;if(kd<7.5){float t=dot(v,ch);return ((kd>3.5?1-t:t)-.5)*dot(ch,float4(1.025,1.05,1.015,1.07))<C-.5;} // reading between the tile's texels loses some of its extremes
 float2 g=abs(frac(p)-.5);if(kd<8.5)return length(g)<(C<.7854?sqrt(C/3.14159):.7071-.2071*sqrt((1-C)/.2146));return kd<9.5?g.y<C*.5:max(g.x,g.y)<sqrt(C)*.5;}
P vs(V v){P o;float2 q=float2(dot(m0.xyz,float3(v.pos,1)),dot(m1.xyz,float3(v.pos,1)));
 o.sv=float4(q.x*vp.z*2-1,1-q.y*vp.w*2,0,1);o.wp=v.pos;o.uv=v.uv;o.a=v.a;o.w=v.w;o.t=v.t;o.s=v.s;return o;}
// A coordinate squeezed so that its steps never get finer than about two pixels: `o` tells how far, in halvings, and the rest is the blend to the next one.
float2 octave(float f){float l=max(0,log2(max(f,1e-6)*2.6));return float2(exp2(-floor(l)),frac(l));}
float bristle(float q,float l,float2 o){return lerp(noise(float2(q*o.x,l)),noise(float2(q*o.x*.5+7.7,l)),o.y);}
float4 ps(P i,out uint cov:SV_Coverage):SV_Target{cov=15;
 Shape s=shapes[i.s],ly=shapes[i.s+(i.w==0?6:5)]; int m=(int)(s.mat+.5); float2 lp=i.w!=0||ly.mat>.5?placed(i.wp,ly):i.wp; float bu=i.w!=0?1+ly.c1.y:1,gu=i.w!=0?1+ly.c1.z:1;
 // rows of dots and lines (m 9 and 10) stay in line with those of other strokes
 float3 own=-1; if(i.w<-2.5){own=float3(i.uv,i.t);i.uv=.5;i.w=0;i.t=0;} float av=abs(i.uv.y); bool ribbon=i.w>0;
 float2 su=float2(i.uv.x,i.uv.y*max(i.w,.01));
 float2 gp=rot(lerp(m==9||m==10?i.wp:lp,su,s.follow),s.angle)*.5*s.scale+s.seed*17.3;
 float3 c=s.c0.rgb; if(i.w<-1&&m!=18)c=lerp(c,s.c1.rgb,i.t); if(own.r>=0)c=own; float al=1; float amt=s.amount; float pr=saturate(i.a);
 float e=1;
 float fu=length(float2(ddx(i.uv.x),ddy(i.uv.x)))*s.scale,fine=saturate(1.6-fu*1.3*2.2),mid=saturate(1.6-fu*.35*2.2); // roughness finer than a pixel settles to its mean, or edges turn into saw teeth
 if(ribbon){ float rg=s.rough*(.55*lerp(.5,noise(float2(i.uv.x*.35*s.scale,i.uv.y>0?3.1:9.7)+s.seed),mid)+.45*lerp(.5,noise(float2(i.uv.x*1.3*s.scale,i.uv.y>0?1.7:6.1)+s.seed),fine));
  float lim=1-rg; float aa=max(fwidth(i.uv.y),1e-4);
  if(s.soft>.001) e=1-smoothstep(max(lim-s.soft,0),lim,av); else if(s.rough>.001) { // a ragged rim leaves out samples instead of fading: a faded rim would hide what the same stroke painted below it
   float k=floor(saturate((lim-av)/aa+.5)*4+.5); if(k<.5)discard; cov=k<1.5?1:k<2.5?9:k<3.5?13:15; } }
 if(m==1){ float n=fbm(gp*.12); al=1-amt*.35*n; c*=1-amt*.25*smoothstep(.55,1,av); }
 else if(m==2||m==3){ float n=m==2?noise(gp*1.4)*.6+noise(gp*3.1)*.4:fbm(gp*.55)*.7+noise(gp*2.2)*.3;
  float th=lerp(0,.78,amt)*(1-.75*(s.c1.a>1.5&&!ribbon?0:pr)); float k=m==2?.16:.09;
  float f=length(float2(ddx(gp.x),ddy(gp.x)));[branch]if(ly.soft>.5&&i.w!=0){float z=smoothstep(.2,.05,f);n+=z*((noise(gp*7.3+3)-.5)*.2+(noise(gp*17+5)-.5)*.1*smoothstep(.08,.02,f));k=lerp(k,min(k,max(f*.8,.015)),z);} // magnified, specks get a crisp, ragged border instead of a blurred one
  al=smoothstep(th-k,th+k,n)*lerp(1,.9,amt); if(ribbon||s.c1.a<1.5)al*=lerp(1,1-.45*av*av,amt); }
 else if(m==4){ float b=noise(float2(i.uv.y*max(i.w,2*bu)*.9*s.scale+s.seed*7,i.uv.x*.012*s.scale)); float b2=noise(float2(i.uv.y*max(i.w,2*bu)*2.3*s.scale,i.uv.x*.03*s.scale+5));
  float dry=amt*(.25+.75*i.t)*(1.15-pr); float th=dry*.95; al=smoothstep(th-.1,th+.1,b*.65+b2*.35+.08); }
 else if(m==5){ float n=fbm(gp*.05); float n2=fbm(gp*.35); float edge=ribbon?smoothstep(.62,.97,av+.18*(n-.5)):0;
  al=lerp(.62,.34+.42*n+.16*n2,amt)+edge*.3*amt; al*=.85; c=lerp(c,s.c1.rgb,saturate((n-.5)*1.4)*amt*.6); }
 else if(m==6){ float q=i.uv.y*max(i.w,2*bu)*.55*s.scale+s.seed*3; float d=.15; float l=i.uv.x*.02*s.scale; float2 o1=octave(length(float2(ddx(q),ddy(q)))),o2=octave(length(float2(ddx(q),ddy(q)))*2.7); d/=o1.x; // bristles never get thinner than the screen can show
  float h=bristle(q,l,o1)*.7+bristle(q*2.7,l*2,o2)*.3; float h2=bristle(q+d,l,o1)*.7+bristle((q+d)*2.7,l*2,o2)*.3;
  float g=(h2-h)/.15*.8; float li=1+amt*(.55*g+.12*(h-.5)); float in_=ribbon?1-smoothstep(.55,.92,av):1; li=lerp(min(li,1),li,in_); float sp=pow(saturate(.5+g*.5),7)*amt*.22*in_; c=lerp(c,s.c1.rgb,saturate(h*1.6-.9)*amt*.18); c=saturate(c*li+sp*lerp(c,1,.35)); } // light catches the ridges, never the rim
 else if(m==7){ float k=ribbon?i.t:i.uv.x; c=lerp(c,s.c1.rgb,smoothstep(0,1,saturate(k))); }
 else if(m==8){ float k=ribbon?i.uv.y*.5+.5:i.uv.y; c=lerp(c,s.c1.rgb,smoothstep(0,1,saturate(k))); }
 else if(m==9){ float2 g=frac(gp*.22)-.5; float r=length(g); float lv=ribbon?lerp(.62,.18,saturate(i.t*amt+(1-pr)*.4)):lerp(.62,.12,saturate(i.uv.y*amt)); float aa=fwidth(gp.x)*.22+1e-4; al=smoothstep(lv+aa,lv-aa,r); }
 else if(m==10){ float x=gp.y*.28+.12*noise(gp*.1); float g=abs(frac(x)-.5)*2; float th=lerp(.9,.35,amt)*(.55+.6*pr); float aa=fwidth(x)*2+1e-4; al=smoothstep(th+aa,th-aa,g); }
 else if(m==11){ float d=ribbon?av:0; float core=smoothstep(.34,.14,d); float gl=pow(saturate(1-d),2.2); c=lerp(c,1,core*.85); al=saturate(core+gl*.8*lerp(.6,1,amt)); }
 else if(m==12){ float k=(ribbon?i.uv.y*1.4+i.uv.x*.004/gu:dot(gp,float2(.012,.02))); float r=.5+.5*sin(k*5+2.5*fbm(gp*.04)); float br=noise(float2(gp.x*.05,gp.y*3)); c=lerp(c*.35,lerp(c,s.c1.rgb,.5)*1.35,pow(r,1.6)); c=saturate(c+pow(r,14)*.75+(br-.5)*.12*amt); }
 else if(m==13){ float2 q=gp*.035; float n=fbm(q+2.2*float2(fbm(q),fbm(q+5.2))); c=lerp(c,s.c1.rgb,smoothstep(.35,.68,n+.12*sin(q.x*6+n*9)*amt)); }
 else if(m==14){ float4 g=grains.Sample(wrapS,float3(gp*.008,s.seed*0)); c=lerp(c,c*g.rgb*1.15,amt); al=lerp(1,g.a*saturate(dot(g.rgb,.3334)*1.4),amt*.6); }
 else if(m==16){ float4 q=soaked((i.wp/s.c0.b-s.c0.rg)/s.c1.rg,s.c1.rg); float n=fbm(i.wp*.09)-.5; c=q.rgb; al=saturate(q.a*(1+n*.1*(1.15-q.a))); }
 else if(m==17){ pr=1; e=1; // c1: corner of this stroke's colours, how many, brush size. t: along the colours, below 0 before the start, 4 to 5 past the end.
  float v=i.uv.y,o=i.t<0?-i.t:i.t>2?i.t-4:0,l=i.uv.x/s.c1.w,q=(v*.5+.5)*34*s.scale+s.seed*37,f=fwidth(q),paint=i.a;
  float hair=noise(float2(q*1.4+3,l*1.3)),fine=noise(float2(q*3.1+7,l*2.6)),weave=noise(lp/bu*.55)*.55+noise(lp/bu*1.4)*.45;
  [branch]if(s.c1.z>.5){ // colours met on the way; bristles waver between tracks, which keeps streaks apart
   float b=(v*.5+.5)*24+(noise(float2(q*.9+21,l*.4))-.5)*2.6+(noise(float2(q*2.7,l*.6))-.5)*1.2;
   float4 g=water.SampleLevel(clampS,float2(s.c1.x+.5+(i.t<0?0:i.t>2?1:saturate(i.t))*(s.c1.z-1),s.c1.y+clamp(b,.5,23.5))/float2(1024,s.angle),0);c=g.rgb;paint=max(paint,g.a); }
  float r=lerp(max(abs(v),o*3),length(float2(v,o)),s.soft),rag=.95,bare=0,g=1,th=0,dense=0,end=1,side=i.t<0?-1:1; // straight or round ends
  [branch]if(ly.follow>.5){ // a head of its own
   end=max(headed(ly,v,side,s.seed),.02);r=ly.follow<2.5?length(float2(v,o/ly.seed)):max(abs(v),.97*o/end);rag=.57;bare=ly.amount;
   if(ly.rough>.001){float w=(ly.follow>6.5?.1:ly.follow>5.5?.55:1)*saturate(ly.rough*3);th=parted(ly,v,l,i.a,s.seed);g=bundle(ly,v,l,s.seed)-th+(hair-.5)*.5*w+(fine-.5)*.25*saturate(ly.rough*3);dense=smoothstep(.35,.8,f*ly.scale/(34*s.scale));} }
  float open=lerp(saturate(g/max(fwidth(g),1e-4)+.5),saturate(.5+(.5-th)*1.5),dense); // gaps finer than the screen can show become an even, thinner tone
  float d=r+s.rough*((hair-.5)*.16+(fine-.5)*.1+(weave-.5)*.12+saturate(o*4)*(noise(float2(q*.8+5,2))-.3)*rag);
  float gap=paint*1.2-(hair*(.4-.15*bare)+fine*.2+weave*(.4+.35*bare)); // thin paint stays on the high threads and in the full bristles
  al=saturate((.97-d)/max(fwidth(d),1e-4)+.5)*saturate(gap/max(fwidth(gap),1e-4)+.5)*open;
  float2 px=ddx(i.wp),py=ddy(i.wp);float k=px.x*py.y-px.y*py.x;k=abs(k)<1e-12?1:1/k;
  // Seen closer than life size the ridges get larger and sharper, but no new ones appear: paint looks the same at every zoom, and in an export.
  float near=max(max(length(px),length(py)),1e-6),fo=max(f,f/(near*1.25));
  float h=oilh(v,l,s,fo),hv=(oilh(v+.012/s.scale,l,s,fo)-h)*s.scale/.012,hl=(oilh(v,l+.02,s,fo)-h)/.02;
  [branch]if(ly.follow>.5){float z=(o/end-.72)*5,y=((o+side*.04)/end-.72)*5,lip=o>0?exp(-z*z):0,a0=headh(ly,v,l,lip,s);hv+=(headh(ly,v+.01,l,lip,s)-a0)*100;hl+=(headh(ly,v,l+.02,o>0?exp(-y*y):0,s)-a0)*50;h+=a0;}
  float2 gx=float2(ddx(i.uv.y),ddx(i.uv.x)),gy=float2(ddy(i.uv.y),ddy(i.uv.x));float a=dot(gx,float2(hv,hl/s.c1.w)),b2=dot(gy,float2(hv,hl/s.c1.w));
  float2 slope=float2(a*py.y-b2*px.y,b2*px.x-a*py.x)*k*amt*s.c1.w*.022; // on the canvas, so the light stays put when the view turns
  float3 n=normalize(float3(-slope,1));float li=dot(n,float3(-.42,-.62,.663))/.663;
  c*=lerp(1,li,.55)+(h-.3)*.07*amt; c+=saturate(li-1.25)*.22*amt; }
 else if(m==18){ // print ink: a spot is ink or paper, never in between. Every sample of the pixel is judged at its own place and left out where paper shows, so the same ink laid twice fits its own holes. c1: patchiness, thinning by pressure, pattern + fade direction, fade + where it ends
  float kd=floor(s.c1.z),fd=floor(s.c1.w),C=s.amount,grit=s.c1.y; bool dots=kd>7.5;
  if(fd>.5){float g=frac(s.c1.z)*6.2831853+(fd>1.5?1.5707963:0);float2 dr=float2(cos(g),sin(g));C=lerp(C,frac(s.c1.w)/.99,saturate(ribbon?(fd>1.5?i.uv.y*.5+.5:i.t):.5+dot(i.uv-.5,dr)/(abs(dr.x)+abs(dr.y))));}
  C=saturate(C*lerp(1,pr,grit)*e); e=1; if(grit>0)pr=1;
  float2 u=rot(lerp(dots?i.wp:lp,su,s.follow),s.angle)*s.scale,q=u*(dots?.11:.0047),qx=ddx(q),qy=ddy(q);
  float2 off=dots?float2(0,0):float2(frac(s.seed*157.1),frac(s.seed*311.7));
  float b=water.SampleLevel(wrapS,u*.0002+off.yx,0).r; C+=s.c1.x*(2*b-1)*min(C,1-C); if(!dots&&b>.5&&kd!=2&&kd!=6)off+=float2(.37,.61); // two places of the tile take turns, which hides that it repeats; streaks would show the cut
  float fp=max(length(qx),length(qy))*(dots?5:512); int n=0; float4 ch=float4(kd==0||kd==4,kd==1||kd==5,kd==2||kd==6,kd==3||kd==7);
  if(fp<3.5){ n=(inked(water.SampleLevel(wrapS,q+off-.125*qx-.375*qy,0),ch,q-.125*qx-.375*qy,kd,C)?1:0)+(inked(water.SampleLevel(wrapS,q+off+.375*qx-.125*qy,0),ch,q+.375*qx-.125*qy,kd,C)?2:0)
    +(inked(water.SampleLevel(wrapS,q+off-.375*qx+.125*qy,0),ch,q-.375*qx+.125*qy,kd,C)?4:0)+(inked(water.SampleLevel(wrapS,q+off+.125*qx+.375*qy,0),ch,q+.125*qx+.375*qy,kd,C)?8:0); }
  else { // specks finer than the screen: count sixteen spots, and further out trust the share itself. Then so many samples get ink.
    float a=C; if(fp<16){ a=0; [loop]for(int j=0;j<16;j++){float2 o=(float2(j%4,j/4)-1.5)*.25;float2 z=q+o.x*qx+o.y*qy;a+=inked(water.SampleLevel(wrapS,z+off,0),ch,z,kd,C)?.0625:0;} a=lerp(a,C,smoothstep(9,16,fp)); }
    float px=exp2(floor(log2(max(length(ddx(i.wp)),1e-6))+.5)); float k=floor(a*4+hash(floor(i.wp/px))*.998); n=k<.5?0:k<1.5?1:k<2.5?9:k<3.5?13:15; }
  cov=cov&(uint)n; if(cov==0)discard; }
 else if(m==15){ float4 q=custom(i.wp,i.uv,i.t,pr,s); c=q.rgb; al=q.a; }
 float A=saturate(al)*e*s.c0.a*((m==2||m==3||m==4)&&ribbon?lerp(1,pr,.35):pr); // dry media also use pressure as grain depth
 if(i.w<-1){ float d=length(i.uv); float f=max(fwidth(d),1e-4); A*=s.soft>.001?1-smoothstep(1-s.soft,1,d):saturate((1-d)/f+.5); }
 // A dot of a fill that shows nothing is still painted, with nothing: what is left out keeps its mark in the stencil, and the next fill there was turned inside out by it.
 if(A<.012){if(i.w!=0)discard;A=0;} return float4(saturate(c)*A,A);}
struct FI{float2 pos:POSITION;float2 uv:TEXCOORD0;float w:TEXCOORD2;float2 nx:TEXCOORD5;uint vid:SV_VertexID;}; // an outline edge and its pivot
P vsfan(FI v){P o=(P)0;float2 p=v.vid==0||v.w<.5?v.uv:v.vid==1?v.pos:v.nx;o.sv=float4(dot(m0.xyz,float3(p,1))*vp.z*2-1,1-dot(m1.xyz,float3(p,1))*vp.w*2,0,1);return o;}
float4 psnull(P i):SV_Target{return 0;}
)X";
static const char *HLSL_BLEND = R"X(
float lum(float3 c){return dot(c,float3(.3,.59,.11));}
float3 clipc(float3 c){float l=lum(c),n=min(c.r,min(c.g,c.b)),x=max(c.r,max(c.g,c.b));if(n<0)c=l+(c-l)*l/(l-n);if(x>1)c=l+(c-l)*(1-l)/(x-l);return c;}
float3 setl(float3 c,float l){return clipc(c+l-lum(c));}
float satu(float3 c){return max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));}
float3 sets(float3 c,float s){float n=min(c.r,min(c.g,c.b)),x=max(c.r,max(c.g,c.b));return(c-n)*(x>n?s/(x-n):0);}
float3 blendf(float3 b,float3 s,int m){
 if(m==1)return b*s; if(m==2)return b+s-b*s; if(m==3)return lerp(2*b*s,1-2*(1-b)*(1-s),step(.5,b));
 if(m==4)return min(b,s); if(m==5)return max(b,s); if(m==6)return saturate(b/max(1-s,1e-3)); if(m==7)return 1-saturate((1-b)/max(s,1e-3));
 if(m==8)return lerp(2*b*s+b*b*(1-2*s),sqrt(b)*(2*s-1)+2*b*(1-s),step(.5,s)); if(m==9)return abs(b-s); if(m==10)return setl(s,lum(b)); if(m==11)return setl(b,lum(s));
 if(m==12)return lerp(2*b*s,1-2*(1-b)*(1-s),step(.5,s)); if(m==13)return saturate(b+s-1); if(m==14)return saturate(b+s);
 if(m==18)return lum(s)<lum(b)?s:b; if(m==19)return lum(s)>lum(b)?s:b; // the one colour or the other, whole
 if(m==20)return lerp(1-saturate((1-b)/max(2*s,1e-3)),saturate(b/max(2-2*s,1e-3)),step(.5,s)); if(m==21)return saturate(b+2*s-1); if(m==22)return lerp(min(b,2*s),max(b,2*s-1),step(.5,s));
 if(m==23)return step(.999,b+s); if(m==24)return b+s-2*b*s; if(m==25)return saturate(b-s); if(m==26)return saturate(b/max(s,1e-3));
 if(m==27)return setl(sets(s,satu(b)),lum(b)); if(m==28)return setl(sets(b,satu(s)),lum(b));
 if(m==29)return b+(2*s-1)*lerp(b*(1-b),lerp(((16*b-12)*b+4)*b,sqrt(b),step(.25,b))-b,step(.5,s)); return s;}
// Paint of colour c that covers by A, on d, in way m. 32 more: only where the layer has paint. 16: only where it has none.
float4 mixed(float4 d,float3 c,float A,int m){if(m>31){m-=32;if(d.a<=0)return float4(0,0,0,0);if(m==16)return d;float3 q=m!=15?blendf(d.rgb/d.a,c,m):c;return float4(q*A*d.a+d.rgb*(1-A),d.a);}
 if(m==17)return d*(1-A);if(m==16)return d+float4(c*A,A)*(1-d.a);float3 dc=d.a>0?d.rgb/d.a:float3(0,0,0),r=lerp(c,blendf(dc,c,m),d.a);return float4(r*A+d.rgb*(1-A),A+d.a*(1-A));}
)X";
static const char *HLSL_COMP = R"X(
cbuffer C:register(b1){float4 k;float4 k2;float4 k3;float4 k4;}; // k opacity blend clip warp (1 the layer and what clips it, 2 the layer only, 3 what clips it only); k2 k3 this view -> the view that was drawn in
Texture2D src:register(t0);Texture2D dst:register(t1);Texture2D basE:register(t2);
struct Q{float4 sv:SV_Position;float2 uv:TEXCOORD0;};
Q vsq(uint i:SV_VertexID){Q o;o.uv=float2((i<<1)&2,i&2);o.sv=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;}
float4 old(Texture2D t,float2 q){float2 z;t.GetDimensions(z.x,z.y);float2 u=float2(dot(k2.xyz,float3(q,1)),dot(k3.xyz,float3(q,1)))/z;return any(u<0)||any(u>1)?0:t.SampleLevel(clampS,u,max(0,.5*log2(abs(k2.x*k3.y-k2.y*k3.x))));}
float4 pswarp(Q i):SV_Target{return old(src,i.sv.xy);}
float4 psload(Q i):SV_Target{return src.Load(int3(i.sv.xy,0));}
struct TWO{float4 a:SV_Target0;float4 b:SV_Target1;};TWO pstwo(Q i){TWO o;o.a=src.Load(int3(i.sv.xy,0));o.b=dst.Load(int3(i.sv.xy,0));return o;} // both pictures of the paint of a stroke, see win/kept.h
// A finished picture of the page as it lies now, see android/glide.h. The edge of the page is that of now, and what lay beside the page in the old picture does not come along.
float4 psstill(Q i):SV_Target{float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,hs=art.zw*.5,d=abs(w-art.xy-hs)-hs;float px=1/sqrt(abs(det)),e=px/sqrt(max(abs(k2.x*k3.y-k2.y*k3.x),1e-9));
 float2 q=clamp(w,art.xy+e,art.xy+art.zw-e)-w;return old(src,i.sv.xy+float2(m0.x*q.x+m0.y*q.y,m1.x*q.x+m1.y*q.y))*saturate(.5-max(d.x,d.y)/px);}
float3 ink24(float v){return float3(floor(fmod(v,256)),floor(fmod(v/256,256)),floor(v/65536))/255;}
// A layer as a print plate: how strong its paint is becomes how much of the paper specks of solid ink cover, and a mixture of two of its colours becomes specks of both.
// q: this pixel on the canvas, qx and qy one pixel further; edge: how fast paint starts here, crisp borders stay smooth; code: see grain_code() in src/layer_grain.blood; pal: the layer's colours.
float4 grained(Texture2D T,float4 s,float edge,float2 q,float2 qx,float2 qy,float code,float4 pal){int g=(int)code;if(s.a<.004)return s*0;
 float kd=(g&15)-1,size=exp2(((g>>4&127)-64)/8.),sd=g>>11&15,un=(g>>22&3)/3.,ed=saturate(edge*4-.8),C=lerp(saturate(s.a),1,ed)*(g>>17&31)/31.,t=0;int an=g>>15&3; // a crisp border: grain as inside the shape, cut off smoothly where it ends
 bool dots=kd>7.5;
 float3 c=s.rgb/s.a,A=c,B=c;float best=.012+.0001/(s.a*s.a); // thin paint has lost most of its colour to rounding
 for(int m=0;m<4;m++){if(pal[m]<0)break;float3 u=ink24(pal[m]);if(dot(c-u,c-u)<best){best=dot(c-u,c-u);A=B=u;}}
 if(best>.00003+.0001/(s.a*s.a)){for(int m=0;m<4;m++){if(pal[m]<0)break;float3 u=ink24(pal[m]);for(int n=m+1;n<4;n++){if(pal[n]<0)break;float3 v=ink24(pal[n])-u;float x=saturate(dot(c-u,v)/max(dot(v,v),1e-5));float3 r=c-u-v*x;if(dot(r,r)<best){best=dot(r,r);A=u;B=u+v;t=x;}}}}
 float f=dots?(an==0?.2618:an==1?1.309:an==2?0:.7854):0,z=size*(dots?.11:.0047);q=rot(q,f);float2 bq=q*size*.0002;q*=z;qx=rot(qx,f)*z;qy=rot(qy,f)*z;
 float2 off=dots?float2(0,0):float2(frac(sd*.618034+.13),frac(sd*.754878+.29));float b=T.SampleLevel(wrapS,bq+off.yx,0).r;C+=un*(2*b-1)*min(C,1-C);if(!dots&&b>.5&&kd!=2&&kd!=6)off+=float2(.37,.61);
 float4 ch=float4(kd==0||kd==4,kd==1||kd==5,kd==2||kd==6,kd==3||kd==7);float fp=max(length(qx),length(qy))*(dots?5:512),all=0,part=0;int N=fp<2?4:16;
 [loop]for(int j=0;j<N;j++){float2 o=N==4?float2(j==1?.375:j==2?-.375:j==0?-.125:.125,j==0?-.375:j==3?.375:j==1?-.125:.125):(float2(j%4,j/4)-1.5)*.25;float2 p=q+o.x*qx+o.y*qy;float v;
  if(dots){float2 e=abs(frac(p)-.5);float r=length(e);v=kd<8.5?(r<.5?3.14159*r*r:1-(.7071-r)*(.7071-r)*5.):kd<9.5?2*e.y:4*max(e.x,e.y)*max(e.x,e.y);}
  else{v=dot(T.SampleLevel(wrapS,p+off,0),ch);v=((kd>3.5?1-v:v)-.5)*dot(ch,float4(1.025,1.05,1.015,1.07))+.5;}
  all+=v<C||C>.998?1:0;part+=v<C*t?1:0;}
 float k=smoothstep(9,16,fp),cut=lerp(1,saturate(s.a),ed);all=lerp(all/N,C,k)*cut;part=lerp(part/N,C*t,k)*cut;return float4(A*(all-part)+B*part,all);}
float4 pscomp(Q i):SV_Target{int3 p=int3(i.sv.xy,0);float4 s=k.w>.5&&k.w<2.5?old(src,i.sv.xy):src.Load(p);float4 d=dst.Load(p),b=0;if(k.z>.5)b=(k.w>.5&&k.w<1.5)||k.w>2.5?old(basE,i.sv.xy):basE.Load(p);
 float ea=fwidth(s.a),eb=fwidth(b.a);[branch]if(k2.w+k3.w>.5){float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,wx=float2(m1.y,-m1.x)/det,wy=float2(-m0.y,m0.x)/det;
  if(k2.w>.5)s=grained(water,s,ea,w,wx,wy,k2.w,k4);if(k3.w>.5)b=grained(water,b,eb,w,wx,wy,k3.w,-1);}
 s*=k.x;if(k.z>.5)s*=b.a;
 float3 sc=s.a>0?s.rgb/s.a:0;float3 dc=d.a>0?d.rgb/d.a:0;float3 r=lerp(sc,blendf(dc,sc,(int)(k.y+.5)),d.a);return float4(r*s.a+d.rgb*(1-s.a),s.a+d.a*(1-s.a));}
// A stroke that was painted by itself (src), laid on what was there (dst) in the way k.y, see mixed(). Paint so thin that its colour is mostly rounding leaves that as it is.
float4 pslaid(Q i):SV_Target{int3 p=int3(i.sv.xy,0);float4 s=src.Load(p),d=dst.Load(p);if(s.a<.004)return d;return mixed(d,s.rgb/s.a,s.a,(int)(k.y+.5));}
// An ordinary layer without grain: what pscomp works out for it is the same as laying it on top, and that a chip does without reading what lies below.
float4 pslay(Q i):SV_Target{int3 p=int3(i.sv.xy,0);float4 s=k.w>.5&&k.w<2.5?old(src,i.sv.xy):src.Load(p);s*=k.x;if(k.z>.5)s*=((k.w>.5&&k.w<1.5)||k.w>2.5?old(basE,i.sv.xy):basE.Load(p)).a;return s;}
float4 psburn(Q i):SV_Target{float4 s=src.Load(int3(i.sv.xy,0));float ea=fwidth(s.a),det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,x=float2(m1.y,-m1.x)/det,y=float2(-m0.y,m0.x)/det;return grained(water,s,ea,float2(dot(k.xy,w)+k.z,dot(k2.xy,w)+k2.z),float2(dot(k.xy,x),dot(k2.xy,x)),float2(dot(k.xy,y),dot(k2.xy,y)),k.w,k4);} // the layer so far as grain: k k2 from the canvas to where the grain was made, k.w its code, k4 the colours
float4 psart(Q i):SV_Target{float2 q=i.sv.xy; // paper: screen -> world through inverse stored in m2-like misc
 float det=m0.x*m1.y-m0.y*m1.x;float2 z=q-float2(m0.z,m1.z);float2 w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det;
 float2 hs=art.zw*.5;float2 d=abs(w-art.xy-hs)-hs;float px=1/sqrt(abs(det));float inside=saturate(.5-max(d.x,d.y)/px);
 float3 p=bg.rgb;if(misc.x>0){float n=fbm(w*.35)*.6+noise(w*1.7)*.4;p*=1-misc.x*.16*(n-.35);}
 // No paper at all: squares, as every drawing app shows it. They keep their size on the screen.
 if(bg.a>1.5){float2 q=floor(w/px/18);p=fmod(abs(q.x+q.y),2)<.5?.93:.80;}
 if(misc.z>0){float2 g=abs(frac(w/misc.z+.5)-.5)*misc.z/px;float l=1-saturate(min(g.x,g.y));p=lerp(p,float3(.35,.55,.9),l*.28);}
 float sh=exp(-max(max(d.x,d.y),0)/px*.045)*(desk.g>.5?0:.32);float a=lerp(1,min(bg.a,1),inside);return float4(lerp(desk.rgb*(1-sh),p,inside)*a,a);}
// What lies around the page, laid over paint that sticks out of it.
float4 psrim(Q i):SV_Target{float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,hs=art.zw*.5,d=abs(w-art.xy-hs)-hs;float px=1/sqrt(abs(det)),out_=1-saturate(.5-max(d.x,d.y)/px);
 return float4(desk.rgb*(1-exp(-max(max(d.x,d.y),0)/px*.045)*(desk.g>.5?0:.32)),1)*out_;}
float4 psphoto(Q i):SV_Target{float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,u=(w-k.xy)/k.zw,n;src.GetDimensions(n.x,n.y);if(any(u<0)||any(u>1)||any(w<art.xy)||any(w>art.xy+art.zw))return 0;return src.SampleLevel(clampS,u,max(0,log2(n.x/max(k.z*sqrt(abs(det)),1e-3))))*k2.x;} // k where it lies, k2.x how strong
// Paper over everything, to be multiplied with what is there. k.x size of a sheet on the canvas, k.y how strong, k.z without its colour.
float4 pssheet(Q i):SV_Target{float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z),w=float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,n;src.GetDimensions(n.x,n.y);float s=sqrt(abs(det));float2 hs=art.zw*.5,d=abs(w-art.xy-hs)-hs;float3 c=src.SampleLevel(wrapS,w/k.x,max(0,log2(n.x/max(k.x*s,1e-3)))).rgb;if(k.z>.5)c=min(1,lum(c)*1.03);return float4(lerp(1,c,saturate(.5-max(d.x,d.y)*s)*k.y),1);}
float4 pscopy(Q i):SV_Target{return float4(src.Load(int3(i.sv.xy,0)).rgb,1);}
struct U{float4 sv:SV_Position;float2 uv:TEXCOORD0;float2 h:TEXCOORD1;float k:TEXCOORD2;float4 c:COLOR0;};
U vsui(V v){U o;o.sv=float4(v.pos.x*vp.z*2-1,1-v.pos.y*vp.w*2,0,1);o.uv=v.uv;o.h=float2(v.a,v.w);o.k=v.t;
 o.c=float4(v.s&255,(v.s>>8)&255,(v.s>>16)&255,v.s>>24)/255.;return o;}
float3 hsv(float h,float s,float v){float3 q=saturate(abs(frac(h+float3(0,2./3,1./3))*6-3)-1);return v*lerp(1,q,s);}
Texture2D atlas:register(t3);
float4 psui(U i):SV_Target{int kind=(int)(i.k/1000);float r=i.k-kind*1000.;float4 c=i.c; if(r>999.4)r=min(i.h.x,i.h.y); // a circle too large for its radius to fit in the code

 if(kind==1)c.a*=atlas.Sample(clampS,i.uv).r;
 else if(kind>=2&&kind<=4){float2 q=abs(i.uv)-i.h+r;float d=length(max(q,0))+min(max(q.x,q.y),0)-r;
  if(kind==2)c.a*=saturate(.5-d);else if(kind==3)c.a*=pow(saturate(1-(d+10)/38),2.2);else c.a*=saturate(1-abs(d+.6));}
 else if(kind==5)c.rgb=hsv(i.h.x,saturate(i.uv.x),1-saturate(i.uv.y));
 else if(kind==6)c.rgb=hsv(i.uv.x,1,1);
 else if(kind==7){float ck=fmod(floor(i.sv.x/6)+floor(i.sv.y/6),2);c.rgb=lerp(lerp(.75,.95,ck),c.rgb,saturate(i.uv.x));}
 else if(kind==10){float R=i.h.y;float3 w;w.x=(i.uv.x/R+.5)/1.5;w.y=(1-w.x-i.uv.y/(R*.8660254))*.5;w.z=1-w.x-w.y;c.rgb=hsv(i.h.x,1,1)*saturate(w.x)+saturate(w.y);c.a*=saturate(min(w.x,min(w.y,w.z))*1.5*R+.5);} // the shades of one hue in a triangle: the hue itself on the right, white at the top, black at the bottom
 else if(kind==9){float d=length(i.uv);c.rgb=hsv(atan2(-i.uv.y,i.uv.x)/6.2831853,1,1);c.a*=saturate(i.h.x-d+.5)*saturate(d-i.h.y+.5);} // ring of hues: outer and inner radius
 else if(kind==8){float2 q=abs(i.uv)*i.h; float d=length(i.uv*i.h)-i.h.x; c.a*=saturate(.5-abs(d+r)+r*.5);}
 return float4(c.rgb*c.a,c.a);}
float4 psthumb(U i):SV_Target{float ck=fmod(floor(i.sv.x/6)+floor(i.sv.y/6),2);float4 s=src.SampleBias(clampS,i.uv,-.5);
 if(any(i.uv<0)||any(i.uv>1))s=0;if(i.k>.5)return s*i.h.x;s*=2-s.a;/* a layer of thin lines looked empty this small */return float4(lerp(.86,1,ck)*(1-s.a)+s.rgb,1);}
)X";

// Textured dabs. A stroke is painted into its own buffer (colour + build-up, and the strongest single dab), then laid on the layer once.
// Rows of a dab stroke: s colours, s+1 main tip, s+2 stroke finish, s+3 dual tip, s+4 extras, s+5 where it lies in its grain. See dab_rows() in src/dab.blood for the packing.
// Tips that follow Photoshop's model have c1.w = -1 in their row, or -2 for the pencil tool.
static const char *HLSL_DAB = R"X(
cbuffer C:register(b1){float4 k;float4 k2;float4 k3;float4 k4;}; // k rect in pixels, k2.x row, k2.y dual on, k2.z last state of a mixing stroke
Texture2D tipT:register(t5);Texture2D grT:register(t6);
Texture2D pa:register(t2);Texture2D pm:register(t3);Texture2D qa:register(t4);Texture2D qm:register(t7);Texture2D dsT:register(t1);Texture2D udT:register(t1);
struct DI{float2 pos:POSITION;float2 uv:TEXCOORD0;float a:TEXCOORD1;float w:TEXCOORD2;float t:TEXCOORD3;uint s:TEXCOORD4;uint vid:SV_VertexID;};
struct DP{float4 sv:SV_Position;float2 uv:TEXCOORD0;float2 wp:TEXCOORD1;float2 lp:TEXCOORD2;nointerpolation float4 k:TEXCOORD3;nointerpolation float4 c:COLOR0;nointerpolation uint s:TEXCOORD4;};
#ifndef ISPS
#define ISPS (D.c1.w<-.5)
#endif
#ifndef DIMS
#define DIMS(t,n) t.GetDimensions(n.x,n.y)
#endif
#ifdef CS
#define TAP(t,s,u,lv,b) t.SampleLevel(s,u,max(lv+b,0))
#define FW(x) 1
#else
#define TAP(t,s,u,lv,b) t.SampleBias(s,u,b)
#define FW(x) fwidth(x)
#endif
float zoomf(){return sqrt(abs(m0.x*m1.y-m0.y*m1.x));}
float3 hue(float3 c,float a){float s=sin(a),q=cos(a);float3 u=.57735;return c*q+cross(u,c)*s+u*dot(u,c)*(1-q);}
float3 tohsv(float3 c){float v=max(c.r,max(c.g,c.b)),d=v-min(c.r,min(c.g,c.b));float h=d<1e-5?0:v==c.r?(c.g-c.b)/d:v==c.g?2+(c.b-c.r)/d:4+(c.r-c.g)/d;return float3(frac(h/6+1),v>0?d/v:0,v);}
float3 unhsv(float3 c){float3 q=saturate(abs(frac(c.x+float3(0,2./3,1./3))*6-3)-1);return c.z*lerp(1,q,c.y);}
float3 unpack(float a){return float3(fmod(floor(a/65536),256),fmod(floor(a/256),256),fmod(a,256))/255;}
// How much of its square a sampled tip fills: a flat brush is mostly air, and air costs time too. Only for hosts that show the tip to this stage.
#ifndef TIGHT
#define TIGHT(D) 1
#endif
DP vsdab(DI v){uint nr=v.s>>20;v.s&=0xfffff;float am=0;DP o;float2 q=float2(v.vid&1,v.vid>>1)*2-1;Shape S=shapes[v.s],D=shapes[v.s+1];float R=abs(v.w),rn=max(abs(v.uv.y),.02);
 // On the page no dab is thinner than .8 of a dot, and it has a rim of one: what is traced for an export has both of a pencil too, or thin lines were gone.
 float zd=zoomf();if(ISPS&&m0.w<-.5&&zd>1&&shapes[v.s+2].c1.y>0)zd=1;
 float3 pk=unpack(v.a);float mr=.8/zd;if(R<mr){pk.x*=R/mr;R=mr;}
 [branch]if(ISPS&&D.scale<9e4)q*=TIGHT(D)+float2(1,1/rn)/(R*zd); // one pixel of room, so a tip cut tight fades out instead of ending in a stair
 float2 l=q*float2(R,R*rn);float2 wp=v.pos+rot(l,v.uv.x);float2 z=float2(dot(m0.xyz,float3(wp,1)),dot(m1.xyz,float3(wp,1)));
 o.sv=float4(z.x*vp.z*2-1,1-z.y*vp.w*2,0,1);o.uv=q*float2(v.w<0?-1:1,v.uv.y<0?-1:1);o.wp=wp;o.lp=l;o.k=float4(pk,R);o.s=v.s;
 if(ISPS){float k=floor(v.uv.x/6.2831853),h=(k-1)*.0490874-v.uv.x;o.lp=k<1?float2(rn+2,0):normalize(float2(cos(h)*(v.w<0?-1:1),sin(h)/rn*(v.uv.y<0?-1:1)))*rn;float g=floor(v.t)+.5;float3 c=lerp(S.c0.rgb,S.c1.rgb,frac(v.t));
  if(D.soft+D.rough+D.follow>0){c=tohsv(c);c.x=frac(c.x+1+(hash(float2(g,1.7))-.5)*2*D.soft);c.y=saturate(c.y+(hash(float2(g,5.3))-.5)*2*D.rough);c.z=saturate(c.z+(hash(float2(g,9.1))-.5)*2*D.follow);c=unhsv(c);}
  o.c=float4(c,v.t);return o;}
 // A colour that follows the pen: half of the number says how far, the other half is still the chance. How far each part goes is behind the finish.
 Shape F=shapes[v.s+2];bool tinge=D.seed>-5&&(F.soft!=0||F.rough!=0||F.follow!=0||F.seed!=0);if(tinge){am=float(nr/64)/63.;nr%=64;}
 float2 h=nr>0?float2(nr%64,nr/64)*.137+S.seed:frac(v.pos*.37)+v.t*.013+S.seed;float3 c=lerp(S.c0.rgb,S.c1.rgb,D.seed*hash(h*71.3));
 if(D.soft>0)c=hue(c,(hash(h*53.1+3)-.5)*6.2832*D.soft);if(D.rough>0)c=lerp(dot(c,float3(.3,.59,.11)),c,1+(hash(h*37.7+7)-.5)*2*D.rough);if(D.follow>0){float g=((hash(h*91.9+11)-.5)*2+shapes[v.s+4].c0.w)*D.follow;c=g<0?c*max(1+g,0):lerp(c,1,min(g*.75,1));}
 [branch]if(tinge){c=lerp(c,S.c1.rgb,saturate(am*F.seed));if(F.soft!=0)c=hue(c,am*3.1416*F.soft);if(F.rough!=0)c=lerp(dot(c,float3(.3,.59,.11)),c,1+am*F.rough);float g=am*F.follow;c=g<0?c*(1+g):lerp(c,1,g*.75);}
 if(D.angle<0)o.lp=rot(q*float2(1,rn),v.uv.x); // solid ink: which way from the middle of the dab, 1 at its edge
 c*=1-shapes[v.s+2].c1.y*pk.z;o.c=float4(saturate(c),v.t);return o;}
// Smooth enlargement: a magnified tile shows round shapes instead of squares.
float4 cub(Texture2D t,SamplerState sm,float2 p,float2 n){float2 q=p*n-.5,f=frac(q);q-=f;float2 f2=f*f,f3=f2*f;float2 w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f2+3*f3)/6,w3=f3/6,w2=1-w0-w1-w3;float2 g0=w0+w1,g1=w2+w3;float2 a=(q+w1/g0-.5)/n,b=(q+w3/g1+1.5)/n;
 return (t.SampleLevel(sm,a,0)*g0.x+t.SampleLevel(sm,float2(b.x,a.y),0)*g1.x)*g0.y+(t.SampleLevel(sm,float2(a.x,b.y),0)*g0.x+t.SampleLevel(sm,b,0)*g1.x)*g1.y;}
// m = grain texels per screen pixel.
float gtap(float2 p,float m){float2 n;DIMS(grT,n);if(m>.75)return grT.SampleLevel(wrapS,p,max(log2(m),0)).r;
 // Zoomed past the grain's own detail: finer teeth keep edges lively instead of soft.
 float2 t=p*n;float ex=saturate(.75-m);return cub(grT,wrapS,p,n).r+(noise(t*1.7)*.6+noise(t*4.3)*.4-.5)*.22*ex;}
float grainv(float2 p,bool plain,float m){float a=gtap(p,m);if(plain)return a;float w=smoothstep(.42,.58,noise(p*3.1+9));return w<=0?a:lerp(a,gtap(rot(p,.61)*1.09+.37,m),w);}
// A picture enlarged past its own pixels, as shapes: a = the smooth curve through the picture, lo and hi = the dark and the light tone around this
// spot (see guided() in src/tips.blood). The curve says which side of the border between the two it is on; ramp = how much the curve changes over
// one screen pixel, so the border is that wide at any zoom. Where tones only run evenly from one to the other (a soft brush) lo and hi are the same
// and the run stays smooth. gain = how much the texture mode will magnify the tone. At 100% a picture is only enlarged smoothly, as Photoshop does.
float shape(float a,float lo,float hi,float ramp,float gain,float z){float d=max(hi-lo,1e-5);return lerp(a,lo+d*saturate((a-lo-.5*d)/max(ramp,1e-6)+.5),smoothstep(.1,.35,d*gain)*saturate(z-1));}
// Paper m picture pixels per screen pixel, b = the plain picture here. The dark tones lie in even columns, the light ones in odd.
float papershape(float2 p,float2 n,float b,float m,float z,float gain){float2 q=p*n-.5,c=floor(q),f=q-c,f2=f*f,f3=f2*f;
 float2 w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f2+3*f3)/6,w3=f3/6,g0=w0+w1,g1=1-g0;float2 u=(c+w1/g0-.5)/n,v=(c+w3/g1+1.5)/n;
 float4 s=float4(grT.SampleLevel(wrapS,u,0).r,grT.SampleLevel(wrapS,float2(v.x,u.y),0).r,grT.SampleLevel(wrapS,float2(u.x,v.y),0).r,grT.SampleLevel(wrapS,v,0).r);
 // Photoshop blends straight between the pixels of a paper scaled up; zoomed in, a rounder curve takes over.
 float a=lerp(b,dot(s,float4(g0.x,g1.x,g0.x,g1.x)*float4(g0.y,g0.y,g1.y,g1.y)),.5*saturate(z-1));[branch]if(max(max(s.x,s.y),max(s.z,s.w))-min(min(s.x,s.y),min(s.z,s.w))<.004)return a;
 float4 h=grT.GatherGreen(wrapS,c/n+float2(0,1)/n),k=grT.GatherGreen(wrapS,c/n+float2(2,1)/n);float2 y=float2(1-f.y,f.y);float4 r=float4(dot(h.wx,y),dot(h.zy,y),dot(k.wx,y),dot(k.zy,y));
 float e0=r.x*(.5-.5*f.x)+r.z*(.5+.5*f.x),e1=r.y*(1-.5*f.x)+r.w*.5*f.x,lo=min(e0,e1),hi=max(e0,e1);return shape(a,lo,hi,.8*m*(hi-lo),gain,z);}
// Photoshop's texture modes: a coverage, p paper lightness, d depth.
float texmode(float a,float p,float d,int m){float q=12*d;if(m==0)return a*(1-d*(1-p));if(m==1)return saturate(a-d*p);if(m==2)return min(a,1-d*(1-p));
 if(m==3)return lerp(a,saturate(a<.5?2*a*p:1-2*(1-a)*(1-p)),d);if(m==4)return saturate(a/(1-.972*p*d));if(m==5)return saturate(1-(1-a)/(1-.972*d*(1-p)));if(m==6)return saturate(a-d*(1-p));
 if(m==7)return saturate(4*a-3*(1-p*d));if(m==8)return saturate(max(q*a*(1-p),q*a-p));return saturate(q*a-p);}
float paper(float2 w,Shape D,float mode,float zm,float z){float2 n;DIMS(grT,n);float2 p=w*D.c0.zw+max(.5-.5*n*D.c0.zw,0)/n;float m=n.x*D.c0.z/zm; // the corner Photoshop starts from
 float v=grT.SampleLevel(wrapS,p,max(log2(m),0)).r;[branch]if(m<1&&z>1.01)v=lerp(papershape(p,n,v,m,z,max(D.c1.y,1)*(fmod(mode,16)>6.5?4:1)),v,saturate(m*2-1));
 v=saturate((v+D.c1.z-.498)*D.c1.y+.498);return mode>15.5?1-v:v;}
// Paint on paper. Shown smaller than the paper's own grain, each spot of a pixel meets its own bit of paper first and the paint is averaged after:
// averaging the paper first turns it into even grey, and light strokes would sink below it and vanish as you zoom out.
float papered(float a,float2 w,Shape D,float mode,float zm,float d,float g){int M=(int)(fmod(mode,16)+.5);float2 n;DIMS(grT,n);float m=n.x*abs(D.c0.z)/zm;
 [branch]if(m<1.15)return texmode(a,paper(w,D,mode,zm,zm*g),d,M);
 float k=m<2.2?2:m<3.4?3:4,lv=max(log2(m/k),0),s=0;float2 p=w*D.c0.zw+max(.5-.5*n*D.c0.zw,0)/n,o=D.c0.zw/zm;
 [loop]for(int j=0;j<(int)(k*k);j++){float y=floor(j/k),x=j-y*k;float v=grT.SampleLevel(wrapS,p+(float2(x,y)+.5-.5*k)/k*o,lv).r;v=saturate((v+D.c1.z-.498)*D.c1.y+.498);s+=texmode(a,mode>15.5?1-v:v,d,M);}
 return s/(k*k);}
// A sampled Photoshop tip: its own pixels with two empty ones around them, the longer side over 500/512 of the dab, each drawn K by K times. Red is
// the picture as it is; green, blue and alpha are lo, hi and the curve for shape(), already smooth where K > 1. lp points to the next dab and is as
// long as the dab is flat, plus 2 when dabs lie anywhere; gap = spacing.
float sampled(float2 uv,float R,float2 lp,float zm,float gap,float gain,float K){float rl=length(lp),rn=rl>1.5?rl-2:rl;float2 n;DIMS(tipT,n);float2 size=n/K;float big=max(size.x,size.y)-4,m=.512*big/R,my=m/rn;float2 d=uv*.512*big,p=d/size+.5;float t=0,g=sqrt(m*my),l0=log2(K);
 float2 o=(size*.5-2-abs(d))/float2(m,my)+.5;float in1=saturate(o.x)*saturate(o.y);if(in1<=0)return 0;
 [branch]if(g>=.5){if(my<=1||rn>.69999)t=tipT.SampleLevel(clampS,p,l0+max(log2(g),0)).r;else{float k=clamp(ceil(1.4*min(1/rn,my)-.5),1,6),lv=l0+max(log2(max(m,my/k)),0);[loop]for(int j=0;j<(int)k;j++)t+=tipT.SampleLevel(clampS,p+float2(0,((j+.5)/k-.5)*my/size.y),lv).r;t/=k;}}
 [branch]if(g<1){float4 c;if(K>1.5)c=tipT.SampleLevel(clampS,p,0);else{c=cub(tipT,clampS,p,n);c.a=.5*(c.a+tipT.SampleLevel(clampS,p,0).r);}
)X" R"X(  gap=max(gap,min(zm/(2*R),.125));float ramp=.8*g*(c.b-c.g);float2 way=rl>1.5?0:lp*(.5*gap*big/rl*(1-smoothstep(2,5,gap*2*R/zm)));
  // Borders that face the next dab change over as softly as the way to it is long, so a row of dabs keeps one smooth outline instead of a comb.
  [branch]if(zm>1&&c.b-c.g>.01&&dot(way,way)>1e-4){way*=min(1,.7/length(way));way/=size;float a=tipT.SampleLevel(clampS,p+way,0).a-c.a,b=tipT.SampleLevel(clampS,p-way,0).a-c.a;ramp=max(ramp,2*max(abs(a),abs(b)));}
  t=lerp(shape(c.a,c.g,c.b,ramp,gain,zm),t,saturate(g*2-1));}
 return t*in1;}
// The paper under a stroke is the same for every dab that lands on a spot. A host may work it out once, with laid(), and have PAPERED read it back:
// seen close its lightness, seen a little smaller the four bits of paper a pixel meets. Further out than that papered() does it all.
float4 laid(float2 px,uint row){Shape D=shapes[row+1],ly=shapes[row+(D.seed<-5?3:5)];float zm=zoomf(),det=m0.x*m1.y-m0.y*m1.x,mode=D.c1.x;float2 q=px-float2(m0.z,m1.z),w=placed(float2(m1.y*q.x-m0.y*q.y,-m1.x*q.x+m0.x*q.y)/det,ly);
 float2 n;DIMS(grT,n);float m=n.x*abs(D.c0.z)/zm;[branch]if(m<1.15)return paper(w,D,mode,zm,zm*(1+ly.c1.z));
 float lv=max(log2(m/2),0);float2 p=w*D.c0.zw+max(.5-.5*n*D.c0.zw,0)/n,o=D.c0.zw/zm;float4 r;for(int j=0;j<4;j++){float y=floor(j/2.),x=j-y*2;float v=grT.SampleLevel(wrapS,p+(float2(x,y)-.5)/2*o,lv).r;v=saturate((v+D.c1.z-.498)*D.c1.y+.498);r[j]=mode>15.5?1-v:v;}
 return r;}
#ifndef PAPERED
#define PAPERED(i,t,ly,D,zm,pr) papered(t,placed(i.wp,ly),D,D.c1.x,zm,pr,1+ly.c1.z)
#endif
// How much of a dab lands on this spot, and how high it stands.
float2 tone(DP i,Shape D){float R=i.k.w,pr=i.k.z,zm=zoomf();Shape ly=shapes[i.s+(D.seed<-5?3:5)];float2 u=i.uv*.5+.5,nt;DIMS(tipT,nt);float lv=max(log2(nt.x/(2*R*zm)),0);
 if(ISPS){float t;[branch]if(D.scale<9e4){
   // m0.w is 1 where a pencil stays as it always was: for what a smudge stands on, or a finished one would pick up other paint than when it was made.
   // It is -1 for what is traced for an export: that is painted eight times as large, and has to be as strong as the page at 100%, but without the
   // specks of covv(), or every one of them would become an outline.
   // The hard texture modes put a step on the tip. Photoshop does that at 100%, on a tip averaged down to the size of the dab; a finer tip lets more
   // paint past the step, and a pencil would grow darker as one zooms in. So the tip stays as it is at 100%, and only the paper gets finer.
   bool hard=D.c0.y>=0&&fmod(D.c1.x,16)>6.5;float zt=hard&&shapes[i.s+2].c1.y>0&&m0.w<.5&&zm>1&&.512*(max(nt.x,nt.y)/D.scale-4)>R?1:zm;
   t=sampled(i.uv,R*zt,i.lp,zt*(1+ly.c1.y),D.mat,hard?12*pr:1,D.scale);}
  else{float2 tg=lv<=0?cub(tipT,clampS,u,nt).rg:tipT.SampleLevel(clampS,u,max(lv-.8,0)).rg;t=tg.r*saturate((tg.g-.502)*.125*2*R*zm+.5);
   if(D.scale>1.5e5&&R*zm<4){float q=R*zm/1.72;t=saturate(q+.25-length(i.uv)*R*zm);}} // hard points up to four pixels, as wide as Photoshop's
  [branch]if(D.c0.y>=0&&t>0)t=PAPERED(i,t,ly,D,zm,pr);
 if(D.c1.w<-1.5)t=saturate((t-.5)/max(FW(t),.02)+.5); // the pencil tool
  return float2(t,1);}
 float2 tg=TAP(tipT,clampS,u,lv,(D.angle<0?-1:0)).rg;
 // Solid ink (D.angle<0) takes its best dab, so each has to be full inside by itself: the distance in a tip reaches a sixteenth of its size, and that is
 // less than half a dot in a small one. Read one size sharper, too, or thin lines are grey.
 float e=saturate((tg.g-.502)*.125*2*R*zm*(D.angle<0?max(1,5/(R*zm)):1)+.5);float t=tg.r*e,gm=D.c0.z/zm;
 t=saturate(t*(1+(D.angle<0?0:D.scale*pr*3)));float h=.6; // bleeding only moves the edge of solid ink, by a part of a dot at any zoom

 [branch]if(D.c0.y>=0){float2 p=D.c1.w>.995?placed(i.wp,ly):i.lp+float2(i.c.w*D.c1.w,0);p=rot(p,D.mat)*D.c0.z/512+frac(D.amount*float2(7.13,3.71));
  h=saturate((grainv(p,D.c1.x>5,gm)-.5)*(1+D.c1.y)+.5+D.c1.z);
  float dep=D.c0.w,th=dep*(1-(D.c1.x>5?D.c1.x-10:D.c1.x)*pr)+(1-t)*dep*.45,q=max(lerp(.28,.035,D.c1.y)*(ly.soft>.5?lerp(1,.3,smoothstep(.4,.1,gm)):1),.14*min(shapes[i.s+2].c1.x==4?max(gm,D.c0.z):gm,1.5)); // 4: its two tips meet in a step (dmix), so closer up it keeps the soft grain of 100%, or its faint specks were gone
  t*=lerp(1,smoothstep(th-q,th+q,h+q*.4),saturate(dep*5));}
 return float2(t,h);}
struct DO{float4 a:SV_Target0;float4 m:SV_Target1;};
// Where dabs of solid ink end in the same dot, the best of them counts, or a line grows fat. But where a stroke runs back beside itself the edges of the
// two passes fill the dot together, and the best alone leaves a pale slit. So the best is kept for each of three sides a dab can come from, a dab's share
// going by how it lies: dabs from the same side come to the best one, dabs from opposite sides add up.
float3 sides(float2 p){return max(1+float3(dot(p,float2(.9553,.2955)),dot(p,float2(-.7336,.6796)),dot(p,float2(-.2217,-.9751))),0)/3;}
DO psdab(DP i){float2 t=tone(i,shapes[i.s+1]);if(t.x<.002)discard;float r=saturate(t.x*i.k.x);DO o;o.a=float4(i.c.rgb*r,r);o.m=shapes[i.s+1].angle<0?float4(i.k.y,r*sides(i.lp)):float4(i.k.y,r,t.x*t.y,1);return o;}
struct CP{float4 sv:SV_Position;};
CP vscov(uint i:SV_VertexID){CP o;float2 q=float2(i&1?k.z:k.x,i>>1?k.w:k.y);o.sv=float4(q.x*vp.z*2-1,1-q.y*vp.w*2,0,1);return o;}
float dmix(float a,float b,int m){if(m==1)return a*b;if(m==2)return saturate(a+b-1);if(m==3)return a*(1-b);if(m==4)return saturate(3.5*a-2.5*(1-b));if(m==5)return saturate(1-(1-a)/max(b,.05));
 if(m==7)return saturate(a<.5?2*a*b:1-2*(1-a)*(1-b));if(m==8)return saturate(a/max(1-b,.05));if(m==9)return saturate(max(12*a*b,12*a-(1-b)));if(m==10)return saturate(12*a-(1-b));return min(a,b);}
// Photoshop combines the two tips with the same formulas as a paper at full depth: the second tip's paint takes the place of the paper's light parts.
// All eight measured in Photoshop 2026 with single dabs. Linear height is overlay with the second tip turned inside out: it darkens where that tip leaves no paint.
float dualmode(float a,float b,int m){if(m==9){b=1-b;m=7;}return texmode(a,b,1,m==2||m==10?6:m==3?1:m==4?7:m==5?5:m==6?2:m==7?3:m==8?4:0);}
// Photoshop's noise is one value per pixel of the picture. Zoomed in, those pixels turn from squares into irregular grains with crisp borders:
// c the grain here and its neighbour, k how much of the neighbour shows at the border.
struct SK{float4 c;float k;};
SK speck(float2 w,float z){SK r;float2 c=floor(w);r.c=float4(c,c);r.k=0;if(z<1.05)return r;float j=.8*saturate(z-1),a=99,b=99;float2 o=0,q=0,oa=0,ob=0;
 [unroll]for(int i=0;i<9;i++){float2 e=c+float2(i%3-1,i/3-1),d=e+.5+(float2(hash(e+7.1),hash(e+31.7))-.5)*j-w;float l=dot(d,d);if(l<a){b=a;q=o;ob=oa;a=l;o=e;oa=d;}else if(l<b){b=l;q=e;ob=d;}}
 r.c=float4(o,q);r.k=saturate(.5-(b-a)*.5/max(length(ob-oa),1e-3)*z);return r;}
// The finished stroke at one pixel: its colour, and how much it covers.
// A pencil seen closer than at 100%: its dabs come to the smooth look of 100%, which says how much paint a place has, and here that is broken into fine
// specks with crisp edges, which lie still in the paper. A spot is painted where the paint is more than a noise: the brush's own paper, read 5 and 10 times
// finer, less its mean around, for its larger patches are in the paint already. How strongly a paper varies is kept in its smallest mip; made even with
// that, all strengths n are equally frequent, and the bar b is set so that the mean over them is A again: a parabola at both ends of the ramp r, straight in
// between. So no zoom changes the ink. Where the paper is still too fine to show there are none. much: weaker for a brush of little flow, whose strokes are an even grey.
float specked(float A,float2 w,Shape D,float z,float much){if(A<=0||A>=1)return A;float s=saturate((z-1)/3),r=min(.9/max(s,.01),1),x=0,v=1e-6;float2 n;DIMS(grT,n);
 float dev=max(grT.SampleLevel(wrapS,.5,16).g/8,.004);[unroll]for(int j=0;j<2;j++){float q=j<1?5:10.5,m=q*n.x*abs(D.c0.z)/z,l=clamp(log2(max(m,1e-4)),0,3),a=(j<1?.75:.45)*saturate(1.6-.5*m)*(1-l/3);float2 p=rot(w,.4+1.3*j)*q*D.c0.zw;
  x+=a*(grT.SampleLevel(wrapS,p,l).r-grT.SampleLevel(wrapS,p,4).r)/(dev*max(1-.34*l,.05));v+=a*a;}
 float e=1/(1+exp(-1.75*x/sqrt(v))),b=A<r*.5?sqrt(2*r*A)-.5*r:A>1-r*.5?1+.5*r-sqrt(2*r*(1-A)):A;return lerp(A,saturate((b-e)/r+.5),min(1,s*1.5)*saturate(v*50)*much);}
// What the marks of a heavy glaze come to, from the strongest and from all of them added up: heavy() in src/rendering.blood.
float heavy(float most,float all){if(all>=.9999)return 1;float n=-log(1-saturate(all));return max(most,lerp(n/(1+n),1,smoothstep(.97,1,all)));}
struct CV{float4 c;float burn;}; // burn: how strongly the rim burns the paint under it
CV cvof(float4 c,float b){CV o;o.c=c;o.burn=b;return o;}
// X is the stroke's row of extras. From an angle of 2 on it holds the settings of src/rendering.blood (lays_row): angle 2, +1 marks add less the more is
// there, +2 colours mix as light; scale 1 + the blend mode of the rim, amount where the hard edge lies.
CV covv(CP i){int3 p=int3(i.sv.xy,0);uint id=(uint)(k2.x+.5);Shape S=shapes[id],D=shapes[id+1],B=shapes[id+2],ly=shapes[id+5];
 float4 a4=pa.Load(p),m=pm.Load(p);Shape X=shapes[id+4];bool my=X.angle>1.5;float cut=my?X.amount:0;
 float A=D.angle<0?saturate((m.g+m.b+m.a)*1.008):lerp(m.g,a4.a,D.angle);[branch]if(my&&D.angle>=0&&fmod(X.angle+.25,2)>.75)A=heavy(m.g,a4.a);if(A*m.r<.002&&cut<=0)discard;
 if(k2.y>.5){float4 e4=qa.Load(p),n=qm.Load(p);float q=lerp(n.g,e4.a,shapes[id+3].angle)*n.r;A=ISPS?dualmode(A,q,(int)(B.c1.x+.5)):dmix(A,q,(int)(B.c1.x+.5));}
 float3 c=a4.rgb/max(a4.a,1e-4);float zm=zoomf();
 float det=m0.x*m1.y-m0.y*m1.x;float2 z=i.sv.xy-float2(m0.z,m1.z);float2 w=placed(float2(m1.y*z.x-m0.y*z.y,-m1.x*z.x+m0.x*z.y)/det,ly);float gu=1+ly.c1.z;
 float edge=0;
 [branch]if(B.c0.x+B.c0.y>0){float r=max(B.c1.w*zm,1.);float2 iv=vp.zw;float lv=max(log2(r)-.5,0);float s=0;[unroll]for(int j=0;j<8;j++){float g=j*.7854+.3;s+=pa.SampleLevel(clampS,(i.sv.xy+float2(cos(g),sin(g))*r)*iv,lv).a;}
  edge=saturate((1-s/8/max(a4.a,.05))*2.6);edge*=edge*(3-2*edge);}
 float burn=my&&X.scale>.5?B.c0.y*edge:0;
 if(ISPS){[branch]if(X.c0.x>=0)A=papered(A,w,D,X.c0.x,zm,X.c0.y,gu);
  SK sp;sp.c=0;sp.k=0;[branch]if(X.c0.z>0||abs(fmod(X.c1.x,32)-15)<.5)sp=speck(w/gu,zm*gu);
  if(X.c0.z>0)A=saturate(A+(lerp(hash(sp.c.xy+.5),hash(sp.c.zw+.5),sp.k)-.5)*1.8*min(zm*gu,1)*A*(1-A));if(X.c0.w>0)A*=2.6-2*A; // wet edges, measured: 60% inside, 84% at the rim
  [branch]if(B.c1.y>0&&abs(m0.w)<.5&&zm>1)A=specked(A,w,D,zm,B.c1.y); // a stroke made larger has its larger grain in D already
  A*=m.r;if(abs(fmod(X.c1.x,32)-15)<.5)A=lerp(step(hash(sp.c.xy+3.7),A),step(hash(sp.c.zw+3.7),A),sp.k);if(cut>0)A=saturate((A-cut)/max(FW(A),.02)+.5);A*=S.c0.a;if(A<.002)discard;return cvof(float4(saturate(c),saturate(A)),burn);}
 if(B.c0.x>0)A=saturate(A*lerp(1,.38+.95*edge,B.c0.x));
 [branch]if(B.c0.z>0){float g=grainv(w*B.c1.z/512,false,B.c1.z/zm);float f=fbm(w*.012*B.c1.z+S.seed*9);A=saturate(A*(1+B.c0.z*((.5-g)*.9+(f-.55)*1.3)));}
 if(burn<=0)c*=1-B.c0.y*edge*.55;
 if(X.c0.y>0)A*=m.r; // a brush of ours whose strokes grow pale along their way, or are held back by the pen (src/rendering.blood): once for all that asks for it
 if(cut>0){A=saturate((A-cut)/max(FW(A),.02)+.5);if(A<.002)discard;}
 [branch]if(B.c0.w>0){float r=max(B.c1.w*zm*.16,.7);float2 iv=vp.zw,u=i.sv.xy*iv;float2 g=float2(pm.SampleLevel(clampS,u+float2(r*iv.x,0),0).b-pm.SampleLevel(clampS,u-float2(r*iv.x,0),0).b,pm.SampleLevel(clampS,u+float2(0,r*iv.y),0).b-pm.SampleLevel(clampS,u-float2(0,r*iv.y),0).b);
  float l=dot(g,float2(.55,.83))*B.c0.w;c=saturate(c*(1+clamp(l*1.5,-.55,.8))+pow(saturate(l*1.2),2)*.5);}
 return cvof(float4(saturate(c),A*S.c0.a),burn);}
float4 pscov(CP i):SV_Target{float4 c=covv(i).c;return float4(c.rgb*c.a,c.a);}
// Strokes with a blend mode of their own see what lies under them.
float4 pscovb(CP i):SV_Target{CV v=covv(i);float4 c=v.c,d=udT.Load(int3(i.sv.xy,0));Shape X=shapes[(uint)(k2.x+.5)+4];int m=(int)(X.c1.x+.5);float A=c.a;
 float4 o=mixed(d,c.rgb,A,m);bool on=m>31;if(on)m-=32;[branch]if(X.angle<1.5||o.a<.001||m==16||m==17)return o;
 float3 q=o.rgb/o.a,dc=d.a>0?d.rgb/d.a:float3(0,0,0);
 // As light: squared, which is close to how strong the light of a colour is. So red thinning out over green turns yellow, not brown. r: what it is where the stroke covers all.
 if(X.angle>3.5){float3 r=m!=15?blendf(dc,c.rgb,m):c.rgb;if(!on)r=lerp(c.rgb,r,d.a);r=saturate(r);q=sqrt(lerp(dc*dc,r*r,on?A:A/o.a));}
 // The rim: what came of it mixes once more with what was there. The thinnest paint does less, or it would end in a line.
 if(v.burn>0)q=lerp(q,saturate(blendf(dc,q,(int)(X.scale+.5)-1)),d.a*v.burn*smoothstep(0,.35,A));
 return float4(q*o.a,o.a);}
// ---- Mixing and smudging. What the brush carries is worked out once along the stroke (see below) and kept as a row of small squares, one per
// state; the dabs lay it down through the tip at whatever zoom is asked for.
struct MO{float4 c:SV_Target0;float4 k:SV_Target1;};
DP vsmix(DI v){v.s&=0xfffff;DP o=vsdab(v);o.c=float4(v.pos,0,v.t);return o;}
// Thinned paint stays thin. Dabs lie over each other, and together they would cover whatever one of them lets through; so each is made that much weaker that all of
// them (X.c0.w says how many) come to what the paint may cover, a. q is the tip. Without water or softening it is q*a, as it always was.
float thinly(float q,float a,Shape X){float n=lerp(1,max(X.c0.w,1),saturate(max(X.follow,X.seed)*5));return 1-pow(max(1-a+a*pow(max(1-q,1e-30),n),1e-30),1/n);}
MO psmix(DP i){Shape D=shapes[i.s+1],X=shapes[i.s+4];float t=tone(i,D).x*i.k.x;if(t<.002)discard;float N=X.c1.z*k2.w;float2 n;DIMS(dsT,n);
 float2 l=clamp((i.wp-i.c.xy)*X.c1.w*k2.w+N*.5,.5,N-.5);float st=min(i.c.w,k2.z),s0=floor(st),s1=min(s0+1,k2.z),per=floor(n.x/N+.01);
 float4 a=dsT.SampleLevel(clampS,(float2(fmod(s0,per),floor(s0/per))*N+l)/n,0),b=dsT.SampleLevel(clampS,(float2(fmod(s1,per),floor(s1/per))*N+l)/n,0);a=lerp(a,b,st-s0);
 float q=t;MO o;[branch]if(X.follow+X.seed>0){q=thinly(t,a.a,X);o.c=float4(a.rgb/max(a.a,1e-4),1)*q;o.k=q;return o;}o.c=a*q;o.k=X.c1.y<1.5?q:q*a.a;return o;}
)X";
static const char *HLSL_SPEC = R"X(
static const int BANDS=10;
static const float SPB[70]={1.00097,0.98092,0.97747,0.04399,0.02011,0.02307,0.95683,1.00050,0.99249,0.81739,0.23913,0.00762,0.18604,0.76315,1.00031,0.99415,0.43247,0.53480,0.00590,0.57058,0.46592,1.00012,0.99518,0.13845,0.79781,0.00482,0.86147,0.20126,0.99982,0.99574,0.03233,0.95000,0.00423,0.96735,0.04952,0.99979,0.98454,0.04086,0.98387,0.01528,0.95864,0.01607,1.00002,0.89129,0.20538,0.98674,0.10786,0.79343,0.01336,1.00014,0.53620,0.54127,0.98662,0.46381,0.45927,0.01355,1.00026,0.15411,0.81584,0.98628,0.84706,0.18557,0.01396,1.00044,0.03384,0.94450,0.98538,0.96657,0.05620,0.01500};
static const float3 SPX[10]={float3(0.16577,0.02452,0.89094),float3(0.01049,0.01525,0.08917),float3(0.00330,0.02142,0.04790),float3(0.00051,0.03342,0.02815),float3(0.02409,0.20955,0.02819),float3(0.19709,0.37314,0.00343),float3(0.08305,0.07886,0.00015),float3(0.08613,0.06353,0.00009),float3(0.09047,0.05374,0.00007),float3(0.28928,0.12658,0.00005)};

float lin1(float c){return c<.04045?c/12.92:pow((c+.055)/1.055,2.4);}
float com1(float c){return c<.0031308?c*12.92:1.055*pow(c,1/2.4)-.055;}
// Real paint mixing (Kubelka-Munk over the spectrum, after spectral.js by Ronald van Wijnen, MIT): blue and yellow make green.
float3 km(float3 p,float3 q,float f){if(f<=.002)return p;if(f>=.998)return q;float3 c[2];c[0]=p;c[1]=q;float R[2*BANDS];float L[2];
 for(int j=0;j<2;j++){float3 l=float3(lin1(c[j].r),lin1(c[j].g),lin1(c[j].b));float w=min(l.r,min(l.g,l.b));l-=w;float cy=min(l.g,l.b),mg=min(l.r,l.b),ye=min(l.r,l.g),r=min(max(0,l.r-l.b),max(0,l.r-l.g)),g=min(max(0,l.g-l.b),max(0,l.g-l.r)),b=min(max(0,l.b-l.g),max(0,l.b-l.r));L[j]=0;
  for(int i=0;i<BANDS;i++){int o=i*7;float v=max(w*SPB[o]+cy*SPB[o+1]+mg*SPB[o+2]+ye*SPB[o+3]+r*SPB[o+4]+g*SPB[o+5]+b*SPB[o+6],1e-4);R[j*BANDS+i]=v;L[j]+=v*SPX[i].y;}}
 float a=(1-f)*(1-f)*L[0],b=f*f*L[1];a/=max(a+b,1e-9);float3 x=0;for(int i=0;i<BANDS;i++){float u=R[i],v=R[BANDS+i],s=(1-u)*(1-u)/(2*u)*a+(1-v)*(1-v)/(2*v)*(1-a);x+=SPX[i]*(1+s-sqrt(s*s+2*s));}
 float3 o=saturate(float3(dot(float3(3.24097,-1.53738,-.49861),x),dot(float3(-.96924,1.87597,.04156),x),dot(float3(.05563,-.20398,1.05697),x)));return saturate(float3(com1(o.r),com1(o.g),com1(o.b)));}
// a towards b by f, both premultiplied.
float4 blend2(float4 a,float4 b,float f,bool pig){float4 o=lerp(a,b,f);if(!pig||a.a<.01||b.a<.01)return o;float3 p=saturate(a.rgb/a.a),q=saturate(b.rgb/b.a);float3 e=abs(p-q);if(max(e.r,max(e.g,e.b))<.02)return o;return float4(km(p,q,b.a*f/max(o.a,1e-4))*o.a,o.a);}
uint2 stow(float4 c){uint4 h=f32tof16(c);return uint2(h.x|(h.y<<16),h.z|(h.w<<16));}
float4 fetch(uint2 h){return f16tof32(uint4(h.x&65535,h.x>>16,h.y&65535,h.y>>16));}
)X";
// A larger canvas gets what is on the one before, see win/widen.h. sA: where that lies in it, and how large it is; sB.x: how wide the new one is.
static const char *HLSL_GROW = R"X(
[numthreads(8,8,1)]void csgrow(uint3 d:SV_DispatchThreadID){if(d.x>=(uint)sA.z||d.y>=(uint)sA.w)return;uint a=d.y*(uint)sA.z+d.x,b=(d.y+(uint)sA.y)*(uint)sB.x+d.x+(uint)sA.x;cv[b]=cv0[a];TAKE}
)X";
// Works out what a mixing brush carries: one call per state, over the square of cells the brush covers. Compiled with CS defined.
static const char *HLSL_MIX = R"X(
float4 carried(int2 p,int N){p=clamp(p,0,N-1);return fa[p.y*N+p.x];}
// q is what was picked up, w how wet, m how much it mixes, left how much of its own paint is still there: an emptied brush only moves what it met.
float4 laid(float4 q,Shape S,Shape X,float w,float m,float left){if(X.scale<=0)return q;float f=m*q.a*saturate(w*5);float3 p=q.a<.01?S.c0.rgb:saturate(q.rgb/q.a);
 // Water (X.follow) takes the place of the brush's own paint: a wet brush then moves more of what it met, a dry one lets it show through. Softening (X.seed) lays back what was picked up, blurred.
 [branch]if(X.follow+X.seed>0){float k=left*(1-X.follow)*(1-.6*X.seed*q.a);return q*(1-left)+q*(left-k)*saturate(2*max(w,X.seed))+float4(X.angle>.5?km(S.c0.rgb,p,f):lerp(S.c0.rgb,p,f),1)*k;}
 return lerp(q,float4(X.angle>.5?km(S.c0.rgb,p,f):lerp(S.c0.rgb,p,f),1),left);}
// sA position, angle, roundness; sB radius, packed settings, state, dabs in this step; sC step length in brush widths, first, step number, packed wetness and mix (4096 more: not the state's first dab); sD corner and size of the canvas; sE row, cells, cells per unit, squares per row
void begincell(uint2 id){if(id.x>=(uint)sD.z||id.y>=(uint)sD.w)return;float4 c=dsT.Load(int3(int2(id)+int2(sA.xy),0));uint i=id.y*(uint)sD.z+id.x;cv[i]=stow(c);under[i]=stow(c);seen[i]=0;}
// Rubbing with a finger instead: only paint moves. Empty canvas in the hold never thins the paint it meets, it just has nothing to give.
float4 rubbed(float4 c,float4 f,float q,bool pig){float a=f.a>c.a?lerp(c.a,f.a,q):c.a,w=saturate(q*f.a/max(f.a*q+c.a*(1-q)+max(c.a-f.a,0)*q,1e-4));if(a<1e-4)return 0;
 float4 m=blend2(c.a>1e-4?float4(c.rgb/c.a,1):float4(f.rgb/max(f.a,1e-4),1),f.a>1e-4?float4(f.rgb/f.a,1):float4(c.rgb/max(c.a,1e-4),1),w,pig);return float4(m.rgb*a,a);}
void mixcell(uint2 id){int N=(int)sE.y;float sg=sE.z,R=abs(sB.x),rn=max(abs(sA.w),.02);uint row=(uint)sE.x;Shape S=shapes[row],D=shapes[row+1],X=shapes[row+4];uint fi=id.y*N+id.x;
 float2 cc=sA.xy*sg-sD.xy,fl=floor(cc+.137),fr=saturate(cc-fl);float2 off=(float2(id)+.5-N*.5-cc+fl)/sg; // the .137 keeps strokes along whole units from flickering between two cells
 int2 at=int2(fl)-N/2+int2(id);bool in1=all(at>=0)&&at.x<(int)sD.z&&at.y<(int)sD.w;uint ci=in1?at.y*(uint)sD.z+at.x:0;
 DP i;i.sv=0;float2 l=rot(off,-sA.z);i.uv=l/float2(R,R*rn)*float2(sB.x<0?-1:1,sA.w<0?-1:1);i.wp=sA.xy+off;i.lp=ISPS?float2(rn+2,0):l;i.k=float4(unpack(sB.y),R);i.c=float4(0,0,0,0);i.s=row;
 bool pig=X.angle>.5;bool smudge=X.c1.y<1.5;float t=0;if(max(abs(i.uv.x),abs(i.uv.y))<1+(ISPS&&D.scale<9e4?1/(R*sg):0))t=saturate(tone(i,D).x*i.k.x);
 bool first=sC.y>.5;float4 c=in1?fetch(cv[ci]):0,u=c;
 // Paint this same pass just laid is not picked up again, or the brush would only ever mix with itself.
 if(!smudge&&in1&&length(l)<R*(X.seed>0?1.5:1.05)){uint q=(uint)sC.z;if(seen[ci]==0||q-seen[ci]>1){under[ci]=cv[ci];}else u=fetch(under[ci]);seen[ci]=q;}
 float4 f=fa[fi];if(first)f=smudge?(X.scale>.5?float4(S.c0.rgb,1):c):(X.scale<=0?c:0);
 // Softens what it meets: what it holds spreads over the brush a little with every step, as far for a given length of line whatever the distance between dabs.
 bool soft=!smudge&&X.seed>0;
 [branch]if(soft){if(first)f=X.scale<=0?c:c*saturate(X.seed*5);else{float r=max(1,X.seed*.3*R*sg);float4 o=0;[loop]for(int j=0;j<8;j++){float h=j*.7854+.4;o+=carried(int2(id)+int2(round(float2(cos(h),sin(h))*r)),N);}f=lerp(f,o/8,1-exp(-sC.x*12*X.seed));}}
 int2 p=int2(id);float4 g=first?f:lerp(lerp(carried(p,N),carried(p+int2(1,0),N),fr.x),lerp(carried(p+int2(0,1),N),carried(p+1,N),fr.x),fr.y);
 uint st=(uint)sB.z,per=(uint)sE.w,wm=(uint)sC.w;bool keep=wm<4096;float wet=X.mat*float(wm&63)/63,mx=X.amount*float((wm>>6)&63)/63;uint2 to=uint2(st%per,st/per)*N+id;
 if(smudge){if(keep)ATW(to,g);
  // Photoshop's finger: what it holds and what it meets blend by the strength alone; the tip only decides where that shows. Measured on a soft tip.
  float m=max(sB.w,1.),q=1-pow(1-t,m),k=max(abs(i.uv.x),abs(i.uv.y))<1?1-pow(1-saturate(i.k.x),m):0;if(in1&&t>.001)cv[ci]=stow(pig?rubbed(c,f,q,pig):blend2(c,f,q,pig));
  // It holds whole tones, two thirds of an 8 bit level apart: fitted to strengths 70 and 90, where a strong finger keeps a trace of all it met.
  float4 n=blend2(c,f,k,pig);if(n.a>.001)n.rgb=floor(n.rgb/n.a*382.5+.5)/382.5*n.a;fb[fi]=n;return;}
 if(keep)ATW(to,laid(g,S,X,wet,mx,i.k.y));float4 d=laid(f,S,X,wet,mx,i.k.y);float q=1-pow(1-t,max(sB.w,1.));
 [branch]if(X.follow+X.seed>0){q=1-pow(max(1-thinly(t,d.a,X),1e-30),max(sB.w,1.));d=float4(d.rgb/max(d.a,1e-4),1);}if(in1&&t>.001)cv[ci]=stow(c*(1-q*d.a)+d*q);
 // To soften, it looks at all it stands on, not only at where its tip lays paint, or its rim would hold emptiness.
 [branch]if(soft){fb[fi]=in1&&length(l)<R*1.5?lerp(f,u*saturate(5*max(wet,X.seed)),1-exp(-sC.x/(.1+1.2*max(wet,.5*X.seed)))):f;return;}
 // Wetter brushes carry what they pick up further.
 fb[fi]=wet>0&&t>.001?lerp(f,u,1-exp(-sC.x/(.1+1.2*wet))):f;}
)X";
