// Laying down a finished mixing stroke a bit every frame, see mixStroke(): its dabs go one after the other on a fine copy of the layer.
#pragma once
/// Goes on with it on `to`. True once it lies there; with `wait` once all that is left to do is to put it there.
static bool mixAhead(Set&s,const Con&c,const float*m,const DsDraw&x,const DsDraw*d,size_t q,id<MTLTexture>to,Laying&y,bool keep,float&left,bool wait){if(!to)return true;uint64_t key=hash(&to,sizeof to,halfKey(s,m,x))|1;
 if(!keep&&(y.key!=key)){id<MTLRenderCommandEncoder>e=onto(to,false);[e endEncoding];}
 const uint64_t own=keyOf(d,q);Carried k;if(y.key==key&&y.c)k=y.c;else k=carriedBy(own);
 // Gone again before it was laid: it is worked out once more. Taken for laid it would be missing, and in all that is smudged after it.
 if(!k){const bool nothing=nothingK==own&&nothingAt==stamp;static const bool tell=getenv("DS_TWICE");if(tell&&!nothing)printf("NOT LAID YET: smudge at draw %zu, what it carries is gone\n",q);return nothing;}
 k->used=stamp;rough|=k->rough;
 if(y.key!=key){y={};Box r;if(!worldBox(m,x.x0,x.y0,x.x1,x.y1,0,s,r))return true;r=meet(r,{0,0,s.w,s.h});if(r.empty())return true;y.p=take(r.x1-r.x0,r.y1-r.y0,false);if(!y.p){y={};return true;}y.key=key;y.r=r;y.c=k;
  auto a=pass(y.p->c);a.renderTargetWidth=r.x1-r.x0;a.renderTargetHeight=r.y1-r.y0;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:a];shift(e,1,to,r.x0,r.y0);[e endEncoding];}
 const Box&r=y.r;Paint p=y.p;p->last=stamp;int w=r.x1-r.x0,g=r.y1-r.y0;float per=std::max(20.f,(costOf(x,m,s)-x.count*4000.f)/x.count);uint32_t n=std::min(x.count-y.at,std::max<uint32_t>(1,(uint32_t)(std::max(left,0.f)/per)));
 while(n){uint32_t one=std::min(n,std::max<uint32_t>(32,(uint32_t)(slice()/per)));auto a=pass(p->c);a.colorAttachments[0].loadAction=MTLLoadActionLoad;a.renderTargetWidth=w;a.renderTargetHeight=g;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:a];Con z=c;z.k[2]-=r.x0;z.k[6]-=r.y0;z.k[8]=p->w;z.k[9]=p->h;z.k[10]=1.f/p->w;z.k[11]=1.f/p->h;[e setViewport:MTLViewport{0,0,(double)p->w,(double)p->h,0,1}];[e setScissorRect:MTLScissorRect{0,0,(NSUInteger)w,(NSUInteger)g}];mixDabs(e,1,vbS,x.start+y.at,one,x.row&0x3fffffff,z,*k);[e endEncoding];y.at+=one;n-=one;left-=one*per;work+=one*per;if(work>slice())breathe();}
 if(y.at<x.count)return false;if(wait)return true;
 auto a=pass(to);a.colorAttachments[0].loadAction=MTLLoadActionLoad;id<MTLRenderCommandEncoder>e=[cmd() renderCommandEncoderWithDescriptor:a];[e setScissorRect:rect(r)];shift(e,0,p->c,-r.x0,-r.y0);[e endEncoding];y={};unload();return true;}
/// A smudge of a piece for an export that was laid down bit by bit before the piece was asked for: only puts it there. False when it was not.
static bool laidAhead(Set&s,const Con&c,const float*m,const DsDraw*d,size_t q,id<MTLTexture>to){if(&s!=pieces||!laying[5].key||laying[5].at<d[q].count||laying[5].key!=(hash(&to,sizeof to,halfKey(s,m,d[q]))|1)||layOf!=keyOf(d,q))return false;work=std::max(0.f,work-(costOf(d[q],m,s)-d[q].count*4000.f)); /* counted when it was laid */ float left=1e12f;return mixAhead(s,c,m,d[q],d,q,to,laying[5],true,left);}
