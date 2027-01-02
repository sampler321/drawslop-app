// Printed ink leaves out whole samples of a dot where the paper shows, and the same ink laid twice leaves out the same ones: two strokes that cross fit each other's holes. That is only so while they
// are painted together, with four samples a dot, as in an export. A stroke that went on a finished picture of the layer filled half of the holes again, and the crossing was denser on the screen than in
// the file, until the layer was painted anew. So where printed strokes cross, those before are painted again with the new one, in that spot only. The same as native/ios/printed.h. Included by host_win.cpp.
#pragma once
static bool printed(const DsDraw&x){return(x.kind==0||x.kind==2||x.kind==3)&&x.count&&fabsf(shp[x.row&RM].mat-18)<.5f;}
/// Whether draws [a,k) come out another way when they are painted up to q first, and the rest on the finished picture of that. in: where, in the drawing.
static bool crossed(const DsDraw*d,size_t a,size_t q,size_t k,float*in=0){auto none=[&](size_t i){return!d[i].count||d[i].kind==5||d[i].kind==8;};while(q<k&&none(q))q++;if(q>=k)return false;const int how=howOf(d,q,k);if(!how)return false;
 size_t g=q,e=q;while(g>a&&(none(g-1)||howOf(d,g-1,k)==how))g--;while(e<k&&(none(e)||howOf(d,e,k)==how))e++;bool any=false,hit=false;DsDraw all={};
 for(size_t i=q;i<e;i++)if(printed(d[i])){const DsDraw&x=d[i];if(!any)all=x;else{all.x0=std::min(all.x0,x.x0);all.y0=std::min(all.y0,x.y0);all.x1=std::max(all.x1,x.x1);all.y1=std::max(all.y1,x.y1);}any=true;}if(!any)return false;
 for(size_t j=g;j<q;j++)if(printed(d[j])&&touches(all,d[j],1))for(size_t i=q;i<e;i++)if(printed(d[i])&&touches(d[i],d[j],1)){if(!in)return true;const float b[4]={std::max(d[i].x0,d[j].x0)-1,std::max(d[i].y0,d[j].y0)-1,std::min(d[i].x1,d[j].x1)+1,std::min(d[i].y1,d[j].y1)+1};
   for(int n=0;n<2;n++){in[n]=hit?std::min(in[n],b[n]):b[n];in[n+2]=hit?std::max(in[n+2],b[n+2]):b[n+2];}hit=true;}
 return hit;}
