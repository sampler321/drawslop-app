// Printed ink leaves out whole samples of a dot where the paper shows, and the same ink laid twice leaves out the same ones: two strokes that cross fit each other's holes. That is only so while they
// are painted together, with four samples a dot, as in an export. A stroke that was put on a picture of the layer as it was met dots that were one colour by then, and filled half of the holes again:
// the crossing was denser on the screen than in the file, until the layer was painted anew. So where printed strokes cross, the ones before are painted again with the new one, in that spot only.
#pragma once
static bool printed(const DsDraw&x){return(x.kind==0||x.kind==2||x.kind==3)&&x.count&&fabsf(rows()[x.row&0x3fffffff].mat-18)<.5f;}
/// Where the row of lines began that q goes on with; q itself when it begins one. The same that plain() takes together.
static size_t rowStart(const DsDraw*d,size_t a,size_t q,size_t k){if(q>=k||!lines(d[q]))return q;const uint32_t how=d[q].more&3;const bool zap=clears(d,q,k);size_t g=q;while(g>a&&lines(d[g-1])&&(d[g-1].more&3)==how&&clears(d,g-1,k)==zap)g--;return g;}
/// Whether draws [a,k) come out another way when they are painted up to q first and the rest on top of that. in: where, in the drawing.
static bool crossed(const DsDraw*d,size_t a,size_t q,size_t k,float*in=nullptr){const size_t g=rowStart(d,a,q,k);if(g==q)return false;const size_t e=groupEnd(d,q,k);DsDraw all={};bool any=false,hit=false;
 auto join_=[](DsDraw&o,const DsDraw&x,bool first){o.x0=first?x.x0:std::min(o.x0,x.x0);o.y0=first?x.y0:std::min(o.y0,x.y0);o.x1=first?x.x1:std::max(o.x1,x.x1);o.y1=first?x.y1:std::max(o.y1,x.y1);};
 for(size_t i=q;i<e;i++)if(printed(d[i])){join_(all,d[i],!any);any=true;}if(!any)return false;DsDraw u={};
 for(size_t j=g;j<q;j++)if(printed(d[j])&&touches(all,d[j],1))for(size_t i=q;i<e;i++)if(printed(d[i])&&touches(d[i],d[j],1)){if(!in)return true;DsDraw v={};v.x0=std::max(d[i].x0,d[j].x0)-1;v.y0=std::max(d[i].y0,d[j].y0)-1;v.x1=std::min(d[i].x1,d[j].x1)+1;v.y1=std::min(d[i].y1,d[j].y1)+1;join_(u,v,!hit);hit=true;}
 if(hit){in[0]=u.x0;in[1]=u.y0;in[2]=u.x1;in[3]=u.y1;}return hit;}
