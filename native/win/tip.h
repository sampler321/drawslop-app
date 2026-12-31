// Of a line under the pen only the end changes from one picture to the next: the points before it are the same ones, and what they paint is as well. So only the box around
// what differs is painted again. All of the line was, and it became slower the longer it was. Included by host_win.cpp.
#pragma once
/// The draws of the last picture, with their points and all else that they look like.
struct Tip{struct Q{DsDraw x;uint64_t look;size_t at;Item wet;/* water: its pool, and how far it had run */};std::vector<Q>q;std::vector<DsVtx>v;
 static bool isWet(const DsDraw&x){const DsShape&s=shp[x.row&RM];return(x.kind==2||x.kind==6)&&s.mat>15.5f&&s.mat<16.5f;}
 /// How far its water has run is left out for wet paint: differs() looks at that by itself.
 static uint64_t lookOf(const DsDraw&x){if(isWet(x)){uint32_t k[sizeof(DsShape)*6/4];memcpy(k,&shp[x.row&RM],sizeof k);k[offsetof(DsShape,seed)/4]=0;return hash(k,sizeof k,gens(x.row)*31+1);}return hash(&shp[x.row&RM],sizeof(DsShape)*6,gens(x.row)*31+poolGen(shp[x.row&RM])+1);}
 void keep(const DsDraw*d,size_t a,size_t b){q.clear();v.clear();for(size_t i=a;i<b;i++){const DsDraw&x=d[i];q.push_back({x,lookOf(x),v.size(),isWet(x)?itemOf(d,i):Item{}});if(x.src==1&&(size_t)x.start+x.count<=liveV.size())v.insert(v.end(),liveV.begin()+x.start,liveV.begin()+x.start+x.count);else if(x.src==1)q.back().look=0;}}
 /// The box where the draws [a,b) differ from those, empty when nowhere. False: that can't be told.
 bool differs(const float*m,const DsDraw*d,size_t a,size_t b,D3D11_RECT&o,bool&ran)const{ran=false;if(q.size()!=b-a)return false;o={(LONG)tw,(LONG)th,0,0};const float z=sqrtf(fabsf(m[0]*m[4]-m[1]*m[3]));
  for(size_t i=0;i<q.size();i++){const DsDraw&x=d[a+i],&y=q[i].x;if(x.kind!=y.kind||x.src!=y.src||x.row!=y.row||x.more!=y.more||x.kind>6||(x.kind==6&&x.src==1&&!isWet(x))||x.kind==3||!q[i].look||lookOf(x)!=q[i].look)return false;const bool dab=x.kind>=4;if(dab&&x.row>>31)return false;
   // Water runs on for seconds after a stroke. All of the stroke was painted again for each of its steps, and a step changes about a third of the pool.
   if(q[i].wet.pool>=0){const Item now=itemOf(d,a+i);float w[4];if(now.gen!=q[i].wet.gen){if(!waterBox(now,q[i].wet.gen,now.gen,w))return false;D3D11_RECT e,all;if(w[2]>w[0]&&screenBox(m,w[0],w[1],w[2],w[3],e)&&screenBox(m,x.x0,x.y0,x.x1,x.y1,all)){grow(e,3);grow(all,3);e={std::max(e.left,all.left),std::max(e.top,all.top),std::min(e.right,all.right),std::min(e.bottom,all.bottom)};if(e.right>e.left&&e.bottom>e.top){ran=true;o={std::min(o.left,e.left),std::min(o.top,e.top),std::max(o.right,e.right),std::max(o.bottom,e.bottom)};}}}}
   if(x.src!=1){if(x.start!=y.start||x.count!=y.count||x.ver!=y.ver)return false;continue;}if((size_t)x.start+x.count>liveV.size())return false;
   // Paint of a wet stroke is wherever any of its many small pieces lies: a new one changes nothing elsewhere. The cover over them only grows along with them.
   const bool wet=q[i].wet.pool>=0;if(wet&&x.kind==2)continue;
   const size_t T=dab||wet?1:3,n=x.count/T,k=y.count/T,most=std::min(n,k);const DsVtx*u=liveV.data()+x.start,*w=v.data()+q[i].at;size_t p=0,e=0;while(p<most&&!memcmp(u+p*T,w+p*T,T*sizeof*u))p++;while(e<most-p&&!memcmp(u+(n-1-e)*T,w+(k-1-e)*T,T*sizeof*u))e++;
   // What a dab changes is looked at around it when the stroke is laid down.
   const float far=dab?20+(float)padOf(x.row&RM)+std::max(0.f,shp[(x.row&RM)+2].c1[3])*z*.2f:4;
   auto add=[&](const DsVtx*c,size_t from,size_t to){for(size_t j=from*T;j<to*T;j++){const float X=m[0]*c[j].x+m[1]*c[j].y+m[2],Y=m[3]*c[j].x+m[4]*c[j].y+m[5],r=far+(dab?1.4143f*fabsf(c[j].w)*std::max(1.f,fabsf(c[j].v))*z:0);
     if(X+r<0||Y+r<0||X-r>tw||Y-r>th)if(dab)continue;o.left=std::min(o.left,(LONG)std::max(-1.f,floorf(X-r)));o.top=std::min(o.top,(LONG)std::max(-1.f,floorf(Y-r)));o.right=std::max(o.right,(LONG)std::min(tw+1.f,ceilf(X+r)));o.bottom=std::max(o.bottom,(LONG)std::min(th+1.f,ceilf(Y+r)));}};
   if(wet){// a piece goes from one point to the next, and to the point it turns about
    auto piece=[&](const DsVtx*c,size_t from,size_t to){for(size_t j=from;j<to;j++)for(int h=0;h<(c[j].w>=.5f?2:1);h++){const float x_=h?c[j].u:c[j].x,y_=h?c[j].v:c[j].y,X=m[0]*x_+m[1]*y_+m[2],Y=m[3]*x_+m[4]*y_+m[5];o.left=std::min(o.left,(LONG)std::max(-1.f,floorf(X-4)));o.top=std::min(o.top,(LONG)std::max(-1.f,floorf(Y-4)));o.right=std::max(o.right,(LONG)std::min(tw+1.f,ceilf(X+4)));o.bottom=std::max(o.bottom,(LONG)std::min(th+1.f,ceilf(Y+4)));}};
    if(p<n-e||p<k-e){const size_t from=p?p-1:0;piece(u,from,std::min(n,n-e+1));piece(w,from,std::min(k,k-e+1));}continue;}
   add(u,p,n-e);add(w,p,k-e);}
  o={std::max(o.left,(LONG)0),std::max(o.top,(LONG)0),std::min(o.right,(LONG)tw),std::min(o.bottom,(LONG)th)};return true;}};
static Tip tip;
