// What is selected moves as a picture of its own. A layer that something was picked on is painted in two parts besides: what stays (the rest) and
// what the hand has, each as large as the screen, a bit every frame. While the hand moves, only those two are laid over each other; put down where
// every dot of it falls on a dot, the picture stays as it is and the layer takes it over. Whatever the parts can't tell for certain is painted anew
// behind the scenes, while they show it.
#pragma once
static void mul(const float*a,const float*b,float*o);static void scene(Set&s,const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,bool force,float left);
static void wholeM(int t); // see tiles.h
static Set H;static bool handBusy,handOne; // handBusy: a part is still being painted; handOne: the one at hand is
struct Split{int of=0,rest=-1,took=-1,over=-1;/* over: the paint that lies over what the hand has, see part 3 of ds_hands */uint32_t state=0,how=0;float mv[6]={1,0,0,0,1,0};bool show=false,was=false;Box at={0,0,0,0};id<MTLTexture>sum;int left=-1,right=-1,top=-1;float sumM[6];uint32_t gens[3]={0,0,0};uint64_t sumAt=0;int sumHow=-1;uint32_t last=0;bool coarse=false,fined=false,due=false,run=false;float runM[6],sent=1;float look[4]={0,0,0,0},fade=1,fade0=1;bool bentOn=false,bentWas=false;float bent[9],bent0[9],far[2]={0,0};float gone[6]={1,0,0,0,1,0};float took0[6]={0,0,0,0,0,0};uint32_t genL=0;/* a smudge shows paint of the layer: which picture of that */bool stands=false,again=false;/* took0: where it was last taken out of that; again: painted once more behind the scenes, with what came in from beyond the screen; see lay(): the layer's own picture stands in for what stays; gone: from where the strokes lie now to where that picture still shows them */bool held()const{return state==1||state==6;}bool looks()const{return look[3]>.5f||fade!=1;}}; // gens: which pictures of the two sum was made of // of: the tex of its layer; left, right: places of its two parts in H
static id<MTLTexture>both; // what the hand has, with what lies over it on top of it
static std::vector<Split>splits,leaving;static std::vector<DsLayer>partV;static uint32_t handAt,liveAt;static float handM[6];static float spare;static int handIdle;
static void scene(Set&s,const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,bool force,float left);
/// a after b.
static void mul(const float*a,const float*b,float*o){float r[6]={a[0]*b[0]+a[1]*b[3],a[0]*b[1]+a[1]*b[4],a[0]*b[2]+a[1]*b[5]+a[2],a[3]*b[0]+a[4]*b[3],a[3]*b[1]+a[4]*b[4],a[3]*b[2]+a[4]*b[5]+a[5]};memcpy(o,r,24);}
static void mul3(const float*a,const float*b,float*o){float r[9];for(int i=0;i<3;i++)for(int j=0;j<3;j++)r[i*3+j]=a[i*3]*b[j]+a[i*3+1]*b[3+j]+a[i*3+2]*b[6+j];memcpy(o,r,36);}
static void full3(const float*m,float*o){memcpy(o,m,24);o[6]=o[7]=0;o[8]=1;}
static bool back3(const float*m,float*o){float a=m[4]*m[8]-m[5]*m[7],b=m[5]*m[6]-m[3]*m[8],c=m[3]*m[7]-m[4]*m[6],det=m[0]*a+m[1]*b+m[2]*c;if(fabsf(det)<1e-20f)return false;float r[9]={a,m[2]*m[7]-m[1]*m[8],m[1]*m[5]-m[2]*m[4],b,m[0]*m[8]-m[2]*m[6],m[2]*m[3]-m[0]*m[5],c,m[1]*m[6]-m[0]*m[7],m[0]*m[4]-m[1]*m[3]};for(int i=0;i<9;i++)o[i]=r[i]/det;return true;}
static bool shifts(const float*m){return m[0]==1&&m[4]==1&&m[1]==0&&m[3]==0;}
/// Takes the parts out of the list of layers; what is left is the drawing.
static void sortParts(const DsLayer*l,size_t nl,std::vector<DsLayer>&o){o.clear();partV.clear();std::vector<Split>now;for(size_t i=0;i<nl;i++){if(!l[i].part){o.push_back(l[i]);continue;}
  int t=(int)(l[i].tex%MAXL);Split*s=nullptr;for(auto&q:now)if(q.of==t)s=&q;if(!s){now.push_back({});s=&now.back();s->of=t;for(auto&q:splits)if(q.of==t){s->was=q.show;s->at=q.at;memcpy(s->sumM,q.sumM,24);memcpy(s->gens,q.gens,12);s->last=q.state;s->coarse=q.coarse;s->fined=q.fined;s->due=q.due;s->run=q.run;s->sent=q.sent;memcpy(s->runM,q.runM,24);memcpy(s->look,q.look,16);s->fade=q.fade;s->fade0=q.fade0;s->bentOn=q.bentOn;s->bentWas=q.bentWas;memcpy(s->bent,q.bent,36);memcpy(s->bent0,q.bent0,36);memcpy(s->gone,q.gone,24);memcpy(s->took0,q.took0,24);s->genL=q.genL;s->stands=q.stands;s->again=q.again;s->sum=q.sum;s->sumAt=q.sumAt;s->sumHow=q.sumHow;s->left=q.left;s->right=q.right;s->top=q.top;}}
  (l[i].part==1?s->rest:l[i].part==3?s->over:s->took)=(int)partV.size();if(l[i].part==2){s->state=l[i].state;s->how=l[i].how;for(int j=0;j<6;j++)s->mv[j]=l[i].mv[j];s->far[0]=l[i].far[0];s->far[1]=l[i].far[1];}partV.push_back(l[i]);}
 bool used[MAXL]={};for(auto&q:now)for(int p:{q.left,q.right,q.top})if(p>=0)used[p]=true;for(auto&q:now)for(int*p:{&q.left,&q.right,&q.top})if(*p<0&&(p!=&q.top||q.over>=0)){int k=0;while(k<MAXL-1&&used[k])k++;used[k]=true;*p=k;}
 for(auto&q:splits){bool still=false;for(auto&p:now)still|=p.of==q.of;if(!still)for(int p:{q.left,q.right,q.top})if(p>=0&&!used[p]&&H.w){H.ly[p]=nil;H.ls[p]=LState{};if(H.job==p)H.job=-1;}}
 // Let go before its layer was painted anew: what the two show goes over to the layer, see takeOver().
 for(auto&q:splits){if(!q.show||!q.sum)continue;bool still=false,clean=false;for(auto&p:now)still|=p.of==q.of;for(auto&x:o)clean|=(int)(x.tex%MAXL)==q.of&&!x.dirty;if(!still&&clean)leaving.push_back(q);}
 splits=std::move(now);for(auto&q:splits){if(q.rest>=0)partV[q.rest].tex=q.left;if(q.took>=0)partV[q.took].tex=q.right;if(q.over>=0)partV[q.over].tex=q.top;}}
/// Another picture that shows just this: what is on a layer and nothing else. For what is in the hand one that is still to be sharpened will do, when it is better than `soft`.
static id<MTLTexture>twin(const Set&s,int t,const float*m,const DsDraw*d,size_t a,size_t k,int&soft){if(k<=a||(&s!=&M&&&s!=&H)||splits.empty())return nil;uint64_t first=0;
 for(const Set*o:{(const Set*)&M,(const Set*)&H}){if(o->w!=s.w||o->h!=s.h)continue;for(int u=0;u<MAXL;u++){const LState&z=o->ls[u];if((o==&s&&u==t)||!o->ly[u]||!z.ok||z.soft>=soft||o->dirt[u]||z.bare||!z.over.empty()||!z.over2.empty()||z.made!=lostN+1||z.n!=k-a||z.it.size()!=k-a||memcmp(z.m,m,24))continue;
   if(!first)first=item(d,a).id;if(z.it[0].id!=first)continue;bool same=true;for(size_t q=a+1;q<k&&same;q++)same=item(d,q).id==z.it[q-a].id;if(same){soft=z.soft;return o->ly[u];}}}return nil;}
/// Takes such a picture over. True when there was one.
static bool adopt(Set&s,int t,const float*m,const DsDraw*d,size_t a,size_t k){LState&z=s.ls[t];int soft=&s==&M?1:z.ok&&!memcmp(z.m,m,24)&&!s.dirt[t]?z.soft:3;id<MTLTexture>x=twin(s,t,m,d,a,k,soft);if(!x)return false;if(&s==&M)keep(s,t,1e12f);if(!s.ly[t])s.ly[t]=tex(s.w,s.h,PF,1,true);id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:x sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(s.w,s.h,1)toTexture:s.ly[t] destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];
 z.it.clear();note(z,d,a,k);z.n=k-a;memcpy(z.m,m,24);z.ok=true;z.soft=soft;z.half=soft>0;z.cells=0;z.cut=0;memset(z.has,0,sizeof z.has);z.over=z.over2={0,0,0,0};z.bare=false;s.mip[t]=true;s.dirt[t]=0;if(s.job==t)s.job=-1;return true;}
/// The picture of a layer is whole, also while the layer counts as not painted: what comes in its place is painted behind the scenes.
static struct Whole{uint32_t gen=0;float m[6]={};}wholeL[MAXL];
static void wholeNow(int t){wholeL[t].gen=M.mip[t].gen;memcpy(wholeL[t].m,M.ls[t].m,24);}
static bool wholeYet(int t){return M.ly[t]&&(M.ls[t].ok||(wholeL[t].gen==M.mip[t].gen&&!memcmp(wholeL[t].m,M.ls[t].m,24)));}
static size_t countOf(const DsLayer&l,size_t nd){return std::min<size_t>(l.first+l.count,nd)-std::min<size_t>(l.first,nd);}
static Box paintOf(const Set&s,int t,const float*m);
/// Merged down: what was on a layer of its own lies on top of another one now. The picture of the first is laid over that of the second, or its paint
/// would be gone until the two are painted as one. That still follows: `over` tells where.
static void joined(Set&s,const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){if(&s!=&M)return;bool there[MAXL]={};for(size_t i=0;i<nl;i++)there[l[i].tex%MAXL]=true;
 for(int u=0;u<MAXL;u++){const LState&g=s.ls[u];if(there[u]||!s.ly[u]||!g.ok||g.soft>1||g.it.empty()||g.it.size()!=g.n||g.made!=lostN+1||memcmp(g.m,f.m,24)||!g.over.empty())continue;
  for(size_t i=0;i<nl;i++){int t=l[i].tex%MAXL;LState&z=s.ls[t];if(!l[i].dirty||!l[i].visible||!s.ly[t]||!z.ok||z.it.size()!=z.n||z.made!=lostN+1||memcmp(z.m,f.m,24)||countOf(l[i],nd)!=z.n+g.n)continue;size_t a=l[i].first;bool same=item(d,a+z.n).id==g.it[0].id&&(!z.n||item(d,a).id==z.it[0].id);for(size_t q=1;q<g.n&&same;q++)same=item(d,a+z.n+q).id==g.it[q].id;if(!same)continue;
   Box b=paintOf(s,u,f.m);if(b.empty())continue;keep(s,t,1e12f);id<MTLRenderCommandEncoder>e=onto(s.ly[t],true);[e setScissorRect:rect(b)];[e setFragmentTexture:s.ly[u] atIndex:0];quad(e,pOver);[e endEncoding];s.mip[t].in(b);z.over=join(z.over,b);break;}}}
/// A layer that is gone, merged or deleted: its picture waits among the last ones, for undo.
static void shelve(Set&s,int t){LState&z=s.ls[t];size_t most=pastMost();if(&s!=&M||!most||!z.ok||z.soft||!z.over.empty()||!z.over2.empty()||z.made!=lostN+1||z.it.size()!=z.n||!z.n||!s.ly[t])return;uint64_t k=pastKey(z.it,z.m,s);for(auto&p:past)if(p.key==k)return;
 while(past.size()>=most)past.erase(std::min_element(past.begin(),past.end(),[](const Past&a,const Past&b){return a.used<b.used;}));past.push_back({s.ly[t],k,z.it,z.n,++pastNo,z.moved});}
/// The layer needn't be painted: the part that was put down is all that is on it, and only its edges are still missing.
static bool comes(const DsLayer&l,const DsDraw*d,size_t a,size_t k){for(auto&q:splits)if(q.of==(int)(l.tex%MAXL)&&q.rest<0&&q.took>=0&&H.w){const LState&z=H.ls[q.right];if(z.ok&&!z.soft&&z.bare&&z.it.size()==k-a&&k>a&&item(d,a).id==z.it[0].id)return true;}return false;}
static bool settledIn(const Set&s,int t,const float*m,size_t n){const LState&z=s.ls[t];return z.ok&&z.soft!=2&&!s.dirt[t]&&z.n==n&&z.over.empty()&&!z.bare&&!memcmp(z.m,m,24);}
/// The parts are gone and their layer still shows the strokes where they were: it gets the picture of the two, and knows where that is still to be painted.
static void takeOver(const DsFrame&f,const std::vector<DsLayer>&l,const DsDraw*d,size_t nd){for(auto&q:leaving)for(auto&x:l){if((int)(x.tex%MAXL)!=q.of||x.dirty||!x.visible||memcmp(q.sumM,f.m,24)||!M.ly[q.of]||settledIn(M,q.of,f.m,countOf(x,nd)))continue;
   LState&z=M.ls[q.of];size_t a=x.first,k=a+countOf(x,nd);while(k>a&&d[k-1].src)k--;Box b;LState y=z;bool known=z.ok&&!memcmp(z.m,f.m,24)&&differs(M,y,f.m,d,a,k,b);
   // Only where it differs: a layer that is half painted behind the scenes began with what is around that.
   Box g=known?b:Box{0,0,M.w,M.h};if(!g.empty()){id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:q.sum sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(g.x0,g.y0,0)sourceSize:MTLSizeMake(g.x1-g.x0,g.y1-g.y0,1)toTexture:M.ly[q.of] destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(g.x0,g.y0,0)];[o endEncoding];}M.mip[q.of]=true;M.mip[q.of].ext={0,0,M.w,M.h};
   if(known)z.over=join(z.over,b);else{z.ok=false;z.it.clear();memcpy(z.m,f.m,24);z.over=z.over2={0,0,0,0};}z.bare=false;M.dirt[q.of]=1;wholeNow(q.of);}
 leaving.clear();}
/// What is picked is being changed this very moment, on this layer (-1: on any): painting the layer itself would start over with every step.
static bool changing(int t){for(auto&q:splits)if((t<0||q.of==t)&&(q.state==4||(q.state==5&&nowms()-liveAt<350)||q.run||q.due))return true;return false;}
/// What a part costs to paint `u` times as sharp as the view is.
static float estAt(const DsFrame&f,const DsDraw*d,size_t a,size_t k,float u,float*most=nullptr){float m[6],o=0;for(int i=0;i<6;i++)m[i]=f.m[i]*u;asHand=true;for(size_t i=a;i<k;i++){float c=costOf(d[i],m,H);o+=c;if(most)*most=std::max(*most,c);}asHand=false;return o;}
/// While this lives, the erasers a part is made of are painted on a full sheet.
struct Sheet{Sheet(bool on){sheet_=on;}~Sheet(){sheet_=0;}};
static void plainLook(Split&q){q.bentOn=false;q.look[3]=0;q.fade=1;q.fade0=1/std::max(q.sent,1e-3f);}
/// Paints a part in one go, `u` times as sharp.
static void coarse(Split&q,const DsFrame&f,int t,const DsDraw*d,size_t a,size_t k,float u,float&left){LState&z=H.ls[t];DsFrame g=f;for(int i=0;i<6;i++)g.m[i]*=u;left-=estAt(f,d,a,k,u);Sheet full((q.how&255)==3);asHand=true;
 if(!H.ly[t])H.ly[t]=tex(H.w,H.h,PF,1,true);layerAt=a;layerEnd=k;if(u<1)only={0,0,std::min(H.w,(int)(H.w*u)+3),std::min(H.h,(int)(H.h*u)+3)};run(H,con(H,g,false),g.m,d,a,k,H.ly[t],false);only={0,0,1<<20,1<<20};asHand=false;
 z.it.clear();note(z,d,a,k);z.n=k-a;memcpy(z.m,g.m,24);z.ok=true;z.soft=u<1?2:0;z.half=true;z.cells=0;z.cut=0;memset(z.has,0,sizeof z.has);z.over=z.over2={0,0,0,0};z.bare=false;H.dirt[t]=0;if(H.job==t)H.job=-1;H.mip[t]=true;q.coarse=u<1;q.due=q.run=false;plainLook(q);}
/// Follows what changes: as sharp as one frame allows, or over a few frames when even the least of it is more than that. What was begun is finished
/// before the next begins, or nothing would ever be seen.
static void follow(Split&q,const DsFrame&f,DsLayer&x,int t,const DsDraw*d,size_t nd,size_t a,size_t k,float&left){LState&z=H.ls[t];const float one=pace()>0?pace()*14:1e12f;float big=0;
 if(!q.run){float u=1;while(u>.12f&&estAt(f,d,a,k,u)>one)u*=.8f;if(estAt(f,d,a,k,u)<=one)return coarse(q,f,t,d,a,k,u,left);
  // No stroke of it may need more than a frame: one that is left half done starts over when it changes.
  u=1;for(;;u*=.8f){big=0;if(estAt(f,d,a,k,u,&big)<=one*6&&big<left*.9f)break;if(u<=.12f)break;}for(int i=0;i<6;i++)q.runM[i]=f.m[i]*u;q.run=true;q.due=false;if(H.job==t)H.job=-1;}
 big=0;estAt(f,d,a,k,zoom(q.runM)/zoom(f.m),&big);left=std::max(left,big*1.05f);
 DsFrame g=f;memcpy(g.m,q.runM,24);x.dirty=0;H.dirt[t]=0;if(z.ok)z.soft=2;z.over=z.over2={0,0,0,0};z.bare=false;{Sheet full((q.how&255)==3);asHand=true;scene(H,g,&x,1,d,nd,false,left);asHand=false;}left=spare;
 if(z.ok&&!z.soft){q.run=false;q.coarse=memcmp(z.m,f.m,24);if(q.coarse||q.due)z.soft=2; /* what changed meanwhile may be half in it */z.half=true;plainLook(q);}handBusy=true;}
static void back2(const float*m,float*o){float det=m[0]*m[4]-m[1]*m[3];if(fabsf(det)<1e-12f)det=1e-12f;float v[6]={m[4]/det,-m[1]/det,0,-m[3]/det,m[0]/det,0};v[2]=-(v[0]*m[2]+v[1]*m[5]);v[5]=-(v[3]*m[2]+v[4]*m[5]);memcpy(o,v,24);}
/// Something else is picked while the last one, just put down, is only right in the picture of the two: the layer gets that, or it would show it at its old place again.
static void passOn(const DsDraw*d,size_t nd){for(auto&q:splits){if(q.took<0||q.held()||q.state||!q.was||!q.sum||!H.w)continue;const DsLayer&x=partV[q.took];const LState&z=H.ls[q.right];if(!x.dirty||!z.ok)continue;size_t a=x.first,n=countOf(x,nd);bool same=z.it.size()==n;for(size_t i=0;i<n&&same;i++)same=item(d,a+i).id==z.it[i].id;if(same)continue;
   leaving.push_back(q);q.was=false;for(int i=0;i<6;i++)q.gone[i]=i==0||i==4;}}
/// What stays is the layer without what was picked: it begins as the picture of the layer, and only where that was has to be painted.
static void fromLayer(const Split&q,const DsLayer&x,const float*m,const DsDraw*d,size_t a,size_t k){const int t=(int)x.tex;LState&z=H.ls[t];const LState&y=M.ls[q.of];layerAt=a;layerEnd=k;
 if(!M.ly[q.of]||!y.ok||y.soft||M.dirt[q.of]||!y.over.empty()||!y.over2.empty()||y.bare||y.made!=lostN+1||y.it.size()!=y.n||!y.n||memcmp(y.m,m,24))return;
 const bool here=z.ok&&!z.soft&&!memcmp(z.m,m,24);if(here&&(!x.dirty||sameAs(z,d,a,k)))return;
 if(!H.ly[t])H.ly[t]=tex(H.w,H.h,PF,1,true);if(!H.ly[t])return;id<MTLBlitCommandEncoder>o=[cmd() blitCommandEncoder];[o copyFromTexture:M.ly[q.of] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(M.w,M.h,1)toTexture:H.ly[t] destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];[o endEncoding];
 static const bool tell=getenv("DS_HAND");if(tell){LState c=y;Box b;if(differs(M,c,m,d,a,k,b)){only=b;float by[10]={},n[10]={};for(size_t i=a;i<k;i++)if(float u=costOf(d[i],m,M);u>0){by[std::min(9u,d[i].kind)]+=u/1e6f;n[std::min(9u,d[i].kind)]++;}only={0,0,1<<20,1<<20};printf("REST from the layer, box %d,%d to %d,%d:",b.x0,b.y0,b.x1,b.y1);for(int i=0;i<10;i++)if(n[i])printf(" kind %d %.0f = %.1fM",i,n[i],by[i]);puts("");}else puts("REST differs in all");}
 z=y;H.dirt[t]=1;H.mip[t]=true;if(H.job==t)H.job=-1;}
/// Brings the parts up to date. What is left of `left` is for the drawing.
static float hand(const DsFrame&f,const std::vector<DsLayer>&l,const DsDraw*d,size_t nd,float left){static const bool softs=getenv("DS_SOFT");if(softs){printf("SOFT");for(auto&x:l)if(x.visible&&M.ls[x.tex%MAXL].soft)printf(" %u:%d",x.tex,M.ls[x.tex%MAXL].soft);puts("");}
 for(auto*v:{&splits,&leaving})for(auto&q:*v)wholeM(q.of);handBusy=false;passOn(d,nd);takeOver(f,l,d,nd);if(partV.empty()){both=nil;if(H.w&&++handIdle>90){H=Set();handIdle=0;}return left;}handIdle=0;
 if(H.w!=M.w||H.h!=M.h){H=Set();H.w=M.w;H.h=M.h;for(auto&q:splits)q.sum=nil;}H.ms=M.ms;H.st=M.st;if(M.tmp)H.tmp=M.tmp;
 for(auto&q:splits){for(int w=0;w<3;w++){int at=w==2?q.over:w?q.rest:q.took;if(at<0)continue;DsLayer&x=partV[at];int t=(int)x.tex;LState&z=H.ls[t];size_t a=x.first,k=a+countOf(x,nd);DsFrame g=f;x.visible=1;
   bool whole=q.rest<0;if(w==1)fromLayer(q,x,f.m,d,a,k);if(w==2&&x.dirty&&z.ok&&sameAs(z,d,a,k))x.dirty=0; // it does not change when something under it is moved
   if(!w&&q.state==2){float v[6];back2(q.mv,v);mul(q.gone,v,q.gone);}
   // Something else is picked now: its picture starts from nothing, or for a moment the last one would move along with the hand.
   if(!w&&q.state==6&&z.ok&&!x.dirty){ // seen from an angle: its picture is, and stays what it is
    float n[9];full3(q.mv,n);n[6]=q.far[0];n[7]=q.far[1];if(q.last!=6){q.bentWas=q.bentOn;memcpy(q.bent0,q.bent,36);if(H.mip[t]){mips(H.ly[t]);H.mip[t]=false;}}if(q.bentWas)mul3(n,q.bent0,q.bent);else memcpy(q.bent,n,36);q.bentOn=true;continue;}
   if(!w&&q.state==7&&z.ok&&q.bentOn&&z.n==k-a){z.it.clear();note(z,d,a,k);z.soft=2;z.half=true;z.over=z.over2={0,0,0,0};z.bare=false;H.dirt[t]=0;x.dirty=0;if(H.job==t)H.job=-1;handBusy=true;continue;}
   if(!w&&q.state==4){ // it changes under the hand. Another colour or strength is laid over the picture there is, anything else painted as sharp as one frame allows
    liveAt=nowms();q.fined=false;q.sent=q.mv[3];if(q.last!=4&&q.last!=5)q.fade0=q.fade;x.dirty=0;handBusy=true;
    if(q.mv[5]<.5f&&!q.bentOn&&(q.how&255)!=3&&!q.run&&!q.due&&z.ok&&H.ly[t]&&!H.dirt[t]&&z.n==k-a&&z.over.empty()&&!z.bare){if(q.mv[4]>.5f){memcpy(q.look,q.mv,12);q.look[3]=1;}q.fade=q.fade0*q.mv[3];z.it.clear();note(z,d,a,k);z.soft=2;z.half=true;if(H.job==t)H.job=-1;continue;}
    q.due=true;}
   if(!w&&(q.due||q.run)&&!q.held()&&q.state!=2){follow(q,f,x,t,d,nd,a,k,left);continue;}
   if(!w&&(q.state==5||q.state==3)&&q.coarse&&!q.fined&&(q.state==3||nowms()-liveAt>120)){q.fined=true;float u=1,most=pace()>0?pace()*30:1e12f;while(u>.05f&&estAt(f,d,a,k,u)>most)u*=.8f;if(u>zoom(z.m)/zoom(f.m)*1.4f)coarse(q,f,t,d,a,k,u,left);}
   if(!w&&q.state==5){handBusy=true;continue;}
   if(!w&&q.state!=2&&x.dirty&&z.ok){bool same=z.it.size()==k-a,ran=false;/* only its water moved: the picture stays, a coarse one until the sharp one is there, which has the water as it is then */for(size_t i=a;i<k&&same;i++){const Item n=item(d,i);const Item&o=z.it[i-a];if(n.id==o.id)continue;same=n.pool>=0&&o.pool>=0&&n.dry==o.dry;ran=true;}if(same&&ran&&z.soft)x.dirty=0;if(!same){z.ok=false;z.it.clear();z.over=z.over2={0,0,0,0};z.bare=false;H.dirt[t]=0;if(H.job==t)H.job=-1;}}
   if(!w&&q.again&&q.state!=1){q.again=false;if(z.soft==2)z.soft=0;if(H.job==t)H.job=-1;}
   if(!w&&q.state==2&&z.ok){ // put down: the same picture, seen as the strokes lie now
    float det=q.mv[0]*q.mv[4]-q.mv[1]*q.mv[3],v[6]={q.mv[4]/det,-q.mv[1]/det,0,-q.mv[3]/det,q.mv[0]/det,0};bool sure=(q.how>>8&1)&&(q.how&255)!=3&&shifts(q.mv)&&!z.soft&&!H.dirt[t]&&z.over.empty()&&!z.bare&&z.n==k-a;
    if(q.bentOn){float n[9];full3(q.mv,n);mul3(n,q.bent,q.bent);sure=false;}else if(shifts(q.mv)){z.m[2]-=z.m[0]*q.mv[2]+z.m[1]*q.mv[5];z.m[5]-=z.m[3]*q.mv[2]+z.m[4]*q.mv[5];}else{v[2]=-(v[0]*q.mv[2]+v[1]*q.mv[5]);v[5]=-(v[3]*q.mv[2]+v[4]*q.mv[5]);mul(z.m,v,z.m);}
    z.it.clear();note(z,d,a,k);z.n=k-a;z.soft=sure?0:2;z.half=true;z.over=z.over2={0,0,0,0};z.bare=false;H.dirt[t]=0;x.dirty=0;if(H.job==t)H.job=-1;H.mip[t]=true;
    if(sure&&memcmp(z.m,f.m,24)&&fabsf(f.m[2]-z.m[2])<.02f&&fabsf(f.m[5]-z.m[5])<.02f)memcpy(z.m,f.m,24);}
   static const bool tell=getenv("DS_HAND");auto say=[&](const char*at){if(tell&&!w)printf("PART %s ok %d soft %d dirt %u x.dirty %u n %zu it %zu/%zu over %d,%d,%d,%d bare %d x %.4f y %.4f lin %d how %u\n",at,z.ok,z.soft,H.dirt[t],x.dirty,z.n,z.it.size(),k-a,z.over.x0,z.over.y0,z.over.x1,z.over.y1,z.bare,z.m[2]-g.m[2],z.m[5]-g.m[5],!memcmp(z.m,g.m,8)&&!memcmp(z.m+3,g.m+3,8),q.how);};if(q.state==2)say("landed");
   if(!w&&q.state==1&&!z.ok){ // pulled before it was painted: as sharp as a frame allows, at once
    const float one=pace()>0?pace()*25:1e12f;float u=1;while(u>.12f&&estAt(f,d,a,k,u)>one)u*=.9f;if(estAt(f,d,a,k,u)<=one*2){coarse(q,f,t,d,a,k,u,left);x.dirty=0;}}
   if(!w&&q.state==1&&q.coarse&&z.ok)memcpy(g.m,f.m,24); // and behind the scenes as sharp as it should be
   else if(!w&&q.state==1){ // in the hand. When it brings paint from beyond the screen along, or rests after it was turned or made larger, it is painted where it is
    float v[6];mul(f.m,q.mv,v);if(memcmp(v,handM,24)){memcpy(handM,v,24);handAt=nowms();}bool still=nowms()-handAt>120,off=false;
    if(z.ok&&memcmp(z.m,v,24)){float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;for(size_t i=a;i<k;i++){x0=std::min(x0,d[i].x0);y0=std::min(y0,d[i].y0);x1=std::max(x1,d[i].x1);y1=std::max(y1,d[i].y1);}if(x1>x0)for(int c=0;c<4;c++){float X=c&1?x1:x0,Y=c&2?y1:y0,u=z.m[0]*X+z.m[1]*Y+z.m[2],w=z.m[3]*X+z.m[4]*Y+z.m[5];off|=u<0||w<0||u>H.w||w>H.h;}
     float far=fabsf(v[2]-z.m[2])+fabsf(v[5]-z.m[5]);bool flat=shifts(q.mv)&&!memcmp(v,z.m,8)&&!memcmp(v+3,z.m+3,8);const bool heavy=estAt(f,d,a,k,1)>left*.5f;bool go=(q.how&255)!=3&&(flat?off&&(still||(far>48&&!heavy)):still);
     // One that takes a while keeps the picture it has until the new one is finished; pulled on meanwhile it was for nothing.
     if(q.again&&!go){q.again=false;z.soft=0;if(H.job==t)H.job=-1;}if(go&&heavy&&!z.soft){q.again=true;z.soft=2;}
     if(go)memcpy(g.m,v,24);else memcpy(g.m,z.m,24);}
    else if(z.ok)memcpy(g.m,z.m,24);}
   if(!w&&whole&&q.state==1&&z.ok&&!x.dirty&&!memcmp(g.m,z.m,24))continue;
   // What has to be painted anew where it lies now: the layer goes first, and may be all there is to paint.
   if(!w&&!q.held()&&(z.ok?z.soft==2:whole)){if(adopt(H,t,f.m,d,a,k)){q.coarse=q.bentOn=false;q.look[3]=0;q.fade=q.fade0=1;continue;}bool first=false;for(auto&y:l)if((int)(y.tex%MAXL)==q.of)first=!settledIn(M,q.of,f.m,countOf(y,nd));if(first&&!(q.coarse&&q.stands)){handBusy=true;continue;}} // coarse, and what it was taken out of shows through: this comes first
   {Sheet full(!w&&(q.how&255)==3);asHand=true;scene(H,g,&x,1,d,nd,false,left);asHand=false;}left=spare;if(!w&&!z.soft)q.again=false;if(!w&&z.soft!=2){q.coarse=q.bentOn=false;q.look[3]=0;q.fade=q.fade0=1;}if(q.state==2)say("after");if(H.tmp)M.tmp=H.tmp;}}
 return left;}
/// Whether the parts show a layer now, and the picture that stands for it. Adds to `bits` what of the screen changed; that another picture stands for the layer now the stack notices by itself.
static void lay(const DsFrame&f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,std::vector<Box>&bits){Box scr={0,0,M.w,M.h};for(auto&q:splits){const DsLayer*x=nullptr;for(size_t i=0;i<nl;i++)if((int)(l[i].tex%MAXL)==q.of)x=&l[i];q.show=false;if(!x||!x->visible)continue;if(q.took<0||!H.w)continue;
  auto fine=[&](int at,bool loose){if(at<0)return true;const DsLayer&y=partV[at];const LState&z=H.ls[y.tex];return z.ok&&H.ly[y.tex]&&z.n==countOf(y,nd)&&(loose||z.bare||!H.dirt[y.tex]);};
  bool hands=q.held(),part=fine(q.took,hands),ready=part&&fine(q.rest,false),old=!settledIn(M,q.of,f.m,countOf(*x,nd));if(!old)for(int i=0;i<6;i++)q.gone[i]=i==0||i==4;
  // What stays isn't painted yet: the picture the layer has stands in for it, with what was picked taken out of it. So it moves from the first pull on, and stays where it was put down.
  q.stands=!ready&&part&&q.rest>=0&&!q.bentOn&&wholeYet(q.of);if(M.ls[q.of].ok)wholeNow(q.of);q.show=(ready||q.stands)&&(hands||old);
  static const bool tell=getenv("DS_HAND");if(tell){const LState&z=H.ls[partV[q.took].tex],&y=M.ls[q.of];printf("HAND of %d state %u show %d: ready %d old %d, part ok %d soft %d dirt %u n %zu/%zu x %.1f, layer ok %d soft %d dirt %u n %zu/%zu job %d hand job %d\n",q.of,q.state,q.show,ready,old,z.ok,z.soft,H.dirt[partV[q.took].tex],z.n,countOf(partV[q.took],nd),z.m[2]-f.m[2],y.ok,y.soft,M.dirt[q.of],y.n,countOf(*x,nd),M.job,H.job);if(q.stands)puts("STANDS");}
  if(!q.show){q.at={0,0,0,0};continue;}
  const DsLayer&y=partV[q.took];float v[6];if(q.state==1)mul(f.m,q.mv,v);else memcpy(v,f.m,24);Box b={0,0,0,0};
  {float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;for(size_t i=y.first;i<y.first+y.count&&i<nd;i++){x0=std::min(x0,d[i].x0);y0=std::min(y0,d[i].y0);x1=std::max(x1,d[i].x1);y1=std::max(y1,d[i].y1);}Box r;
   // Made larger or smaller, the edge of a picture runs on a little past where the strokes end: a few of its own dots.
   const float*was=H.ls[y.tex].m;int more=!memcmp(was,v,8)&&!memcmp(was+3,v+3,8)?0:4+(int)std::min(200.f,ceilf(3*std::max(1.f,zoom(v)/std::max(zoom(was),1e-6f))));
   if(x1>x0&&worldBox(v,x0,y0,x1,y1,6+more,M,r))b=meet(grown(r,more),scr);
   if(x1>x0&&q.bentOn)b=scr;}
  // What lies over it goes on top of what the hand has, as far as that reaches. Until it is painted the hand lies over all.
  const bool up=q.over>=0&&q.rest>=0&&(q.how&255)==0&&fine(q.over,false);
  uint32_t g[3]={H.mip[y.tex].gen,q.rest<0?0:q.stands?M.mip[q.of].gen:H.mip[partV[q.rest].tex].gen,up?H.mip[partV[q.over].tex].gen:0};
  // The sum of the last frame is still there, and what stays is what it was: only where the hand was and where it is now it is put together again.
  const int how=q.rest<0?0:q.how&255,sort=how*2+(q.rest>=0)+(q.stands?8:0)+(up?16:0)+(int)lostN*32;if(q.sumHow!=sort)bits.push_back(scr);const bool taken=q.stands&&how==0,moved=taken&&(g[0]!=q.gens[0]||memcmp(q.took0,q.gone,24)),other=how==4&&q.genL!=M.mip[q.of].gen; // where it was taken out it has to be done again as well
  if(taken)memcpy(q.took0,q.gone,24);std::vector<Box>spots;q.genL=M.mip[q.of].gen;if(!moved&&!other&&q.sum&&(int)q.sum.width==M.w&&(int)q.sum.height==M.h&&q.sumAt==stamp-1&&q.sumHow==sort&&g[1]==q.gens[1]&&g[2]==q.gens[2]&&!memcmp(q.sumM,f.m,24)){Box u=meet(q.at,scr);if(!meet(u,b).empty())spots={join(u,b)};else for(Box x:{u,b})if(!x.empty())spots.push_back(x);}else spots={scr};q.sumAt=stamp;q.sumHow=sort;
  if(moved||other||g[1]!=q.gens[1]||g[2]!=q.gens[2])bits.push_back(scr);memcpy(q.gens,g,12);bits.push_back(q.at);bits.push_back(b);q.at=b;if(spots.empty())continue;
  if(!q.sum||(int)q.sum.width!=M.w||(int)q.sum.height!=M.h)q.sum=tex(M.w,M.h,PF,1,false);memcpy(q.sumM,f.m,24);
  // Shown smaller than it was painted a part is read from its smaller sizes: without them that is memory nobody wrote, over all of the page.
  auto smaller=[&](int at,const float*to){if(at<0)return;int t=(int)partV[at].tex;if(H.mip[t]&&zoom(to)<zoom(H.ls[t].m)*.9999f){mips(H.ly[t]);H.mip[t]=false;}};smaller(q.took,v);if(!q.stands)smaller(q.rest,f.m);else if(M.mip[q.of]&&zoom(f.m)<zoom(M.ls[q.of].m)*.9999f){mips(M.ly[q.of]);M.mip[q.of]=false;}if(up)smaller(q.over,f.m);
  if(up&&(!both||(int)both.width!=M.w||(int)both.height!=M.h))both=tex(M.w,M.h,PF,1,false);
  auto make=[&](id<MTLTexture>to,const std::vector<Box>&in){const bool all=in[0].x0==0&&in[0].y0==0&&in[0].x1==M.w&&in[0].y1==M.h;Box far=in[0];for(Box x:in)far=join(far,x);id<MTLRenderCommandEncoder>e;
   auto put=[&](int at,const float*to,id<MTLRenderPipelineState>raw,id<MTLRenderPipelineState>bent,bool look){int t=(int)partV[at].tex;bool same=!look&&bent!=pHand[3]&&!memcmp(H.ls[t].m,to,24);float k[16]={1};k[3]=1;if(look){float o[16]={q.look[0],q.look[1],q.look[2],q.look[3],q.fade};[e setFragmentBytes:o length:64 atIndex:3];}if(!same)warp(H.ls[t].m,to,k+4);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentTexture:H.ly[t] atIndex:0];quad(e,same?raw:bent);};
   // Seen from an angle: what takes a dot of the screen back to one of the picture.
   auto mine=[&]{float A[9],B[9],V[9];if(q.bentOn&&how<3){full3(v,V);mul3(V,q.bent,V);if(back3(V,B)){full3(H.ls[y.tex].m,A);mul3(A,B,A);float k[16]={1,0,0,1,A[0],A[1],A[2],0,A[3],A[4],A[5],0,A[6],A[7],A[8],0},o[16]={q.look[0],q.look[1],q.look[2],q.look[3],q.fade};[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentBytes:o length:64 atIndex:3];[e setFragmentTexture:H.ly[y.tex] atIndex:0];quad(e,pBend[how]);}}
     else put(q.took,v,how==1?pAtop:how==2?pZap:pOver,q.looks()?pLook[how]:pHand[how],q.looks());};
   if(up){e=onto(both,false);for(Box x:in){[e setScissorRect:rect(x)];mine();put(q.over,f.m,pAtop,pHand[1],false);}[e endEncoding];}
   e=onto(to,!all,far);
   for(Box x:in){[e setScissorRect:rect(x)];if(q.stands){const float*was=M.ls[q.of].m;bool same=!memcmp(was,f.m,24);float k[16]={1};k[3]=1;if(!same)warp(was,f.m,k+4);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentTexture:M.ly[q.of] atIndex:0];quad(e,same?pRaw:pWarp[0]);
      if(how==0){float old[6];mul(f.m,q.gone,old);for(int i=q.coarse?4:1;i--;)put(q.took,old,pZap,pHand[2],false); /* a coarse picture is paler than the strokes are */
       if(up){ /* what lay over them was taken out there as well */const int t=(int)partV[q.over].tex;float k[16]={1},o[16]={1};k[3]=o[3]=1;warp(H.ls[y.tex].m,old,k+4);warp(H.ls[t].m,f.m,o+4);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentBytes:o length:64 atIndex:3];[e setFragmentTexture:H.ly[y.tex] atIndex:0];[e setFragmentTexture:H.ly[t] atIndex:1];quad(e,pSmear);}}}
     else if(q.rest>=0)put(q.rest,f.m,pRaw,pWarp[0],false);else if(!all)quad(e,pZero);
     if(up){[e setFragmentTexture:both atIndex:0];quad(e,pOver);}else if(q.bentOn&&how<3)mine();
     else if(how==4){if(M.ly[q.of]){float k[16]={1},o[16]={1},was[6];k[3]=o[3]=1;warp(H.ls[y.tex].m,v,k+4);mul(M.ls[q.of].m,q.gone,was);warp(was,v,o+4);[e setFragmentBytes:k length:64 atIndex:2];[e setFragmentBytes:o length:64 atIndex:3];[e setFragmentTexture:H.ly[y.tex] atIndex:0];[e setFragmentTexture:M.ly[q.of] atIndex:1];quad(e,pSmear);}}
     else mine();}[e endEncoding];};
  make(q.sum,spots);
#if !TARGET_OS_IPHONE
  // DS_CHECK=1 puts all of it together again as well, and tells when that is another picture.
  static const bool check=getenv("DS_CHECK");if(check){static size_t n,bad_;id<MTLTexture>t=tex(M.w,M.h,PF,1,false);make(t,{scr});size_t B=(size_t)M.w*M.h*4;id<MTLBuffer>o[2];id<MTLBlitCommandEncoder>c=[cmd() blitCommandEncoder];for(int i=0;i<2;i++){o[i]=[D newBufferWithLength:B options:MTLResourceStorageModeShared];[c copyFromTexture:i?t:q.sum sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)sourceSize:MTLSizeMake(M.w,M.h,1)toBuffer:o[i] destinationOffset:0 destinationBytesPerRow:M.w*4 destinationBytesPerImage:B];}[c endEncoding];finish();
   n++;if(memcmp(o[0].contents,o[1].contents,B)){bad_++;printf("CHECK hand: the picture of what moves is DIFFERENT\n");}if(n%10==0)printf("CHECK hand: %zu pictures, %zu of them wrong\n",n,bad_);}
#endif
 }}
static bool inParts(const Set&s,int t){if(&s==&M)for(auto&q:splits)if(q.of==t&&q.show)return true;return false;}
/// The picture that stands for a layer in the stack.
static id<MTLTexture>faceOf(const Set&s,int t){if(&s==&M)for(auto&q:splits)if(q.of==t&&q.show)return q.sum;return s.ly[t];}
/// How many layers can have something of theirs in the hand at once. 0: the app has to do it another way.
API int32_t ds_hands(void){
#if TARGET_OS_IPHONE
 return lean||os_proc_available_memory()<(400u<<20)?1:os_proc_available_memory()<(800u<<20)?3:3|512; // 512: takes what lies over it as well, one more picture as large as the screen
#else
 return 3|512;
#endif
}
