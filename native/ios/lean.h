// Settled paint of one colour, kept as how much there is of it (16 bits) and the two highest marks of its dabs (8 bits each): 4 bytes a dot instead
// of 12. The colour comes back when it is laid on the screen. For many mirror images of a stroke at once; a few keep their buffers as they were.
#pragma once
static bool manyLive; // six or more runs of dabs are under the pen
static Paint takeLean(int w,int h){w=bucket(w);h=bucket(h);for(auto&p:pool)if(p.use_count()==1&&p->lean&&p->w==w&&p->h==h){p->last=stamp;return p;}
 auto t=[&](MTLPixelFormat f){MTLTextureDescriptor*d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];d.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead|MTLTextureUsagePixelFormatView;d.storageMode=MTLStorageModePrivate;return[D newTextureWithDescriptor:d];};
 auto p=std::make_shared<Buf>();p->w=w;p->h=h;p->mip=false;p->lean=true;p->last=stamp;p->c=t(MTLPixelFormatR16Float);p->m=t(MTLPixelFormatRG8Unorm);if(!p->c||!p->m)return nullptr;
 auto r=MTLTextureSwizzleRed,o=MTLTextureSwizzleOne;p->cr=[p->c newTextureViewWithPixelFormat:MTLPixelFormatR16Float textureType:MTLTextureType2D levels:NSMakeRange(0,1)slices:NSMakeRange(0,1)swizzle:MTLTextureSwizzleChannelsMake(r,r,r,r)];p->mr=[p->m newTextureViewWithPixelFormat:MTLPixelFormatRG8Unorm textureType:MTLTextureType2D levels:NSMakeRange(0,1)slices:NSMakeRange(0,1)swizzle:MTLTextureSwizzleChannelsMake(r,MTLTextureSwizzleGreen,MTLTextureSwizzleZero,o)];
 if(!p->cr||!p->mr)return nullptr;made_+=p->bytes();pool.push_back(p);return p;}
/// Do all these dabs have the very colour in the first row of their brush? As vsdab() works it out.
static bool oneColour(const DsShape*q,const DsVtx*v,size_t n){if(q[1].angle<0)return false; /* solid ink keeps its cover in all of m, see sides() */const DsShape&d=q[1];if(d.soft!=0||d.rough!=0||d.follow!=0)return false;if(d.c1[3]>=-.5f)return d.seed==0&&q[2].c1[1]==0&&q[2].soft==0&&q[2].rough==0&&q[2].follow==0&&q[2].seed==0;for(size_t i=0;i<n;i++)if(v[i].t!=floorf(v[i].t))return false;return true;}
