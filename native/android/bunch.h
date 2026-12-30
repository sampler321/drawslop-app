// Strokes of dabs that follow each other are painted side by side in the paint buffers, all in one go, and then laid down one after the other. A tablet paints in small tiles: every
// change from the paint to the picture and back writes both to memory and fetches them again, and that took longer than most strokes.
#pragma once
static struct Bunch{const DsDraw*d=0;size_t end=0;uint64_t gen=0;ID3D11Texture2D*on=0;struct At{size_t q;D3D11_RECT r;LONG x,y;};std::vector<At>v;}bunch;
/// How far strokes may be painted ahead: to the end of what is asked for now.
struct BunchTo{Bunch was;BunchTo(const DsDraw*d,size_t end){std::swap(was,bunch);bunch.d=d;bunch.end=end;}~BunchTo(){std::swap(was,bunch);}};
/// Where stroke `q`, which fills box `r` of the page, lies in the paint buffers. 0: it comes alone, as ever.
static const Bunch::At*bunched(const DsFrame*f,const DsDraw*d,size_t q,const D3D11_RECT&r){Bunch&b=bunch;if(b.d!=d||q>=b.end)return 0;auto find=[&]()->const Bunch::At*{for(auto&a:b.v)if(a.q==q&&!memcmp(&a.r,&r,sizeof r))return &a;return 0;};
 if(b.gen==inkGen&&b.on&&b.on==pt.t[0])if(auto*a=find())return a;
 b.v.clear();LONG x=0,y=0,h=0,W=0,W2=0;bool two=false;auto dual=[&](size_t i){return i+1<b.end&&d[i+1].kind==5&&d[i+1].count;};
 for(size_t i=q;i<b.end&&b.v.size()<64;i++){const DsDraw&s=d[i];if(s.kind==7||s.kind==9||s.kind==GROUND)break;if(s.kind!=4||!s.count)continue;if(s.row>>31||padOf(s.row&RM)>0)break; /* its finish looks around */
  D3D11_RECT k;if((size_t)s.start+s.count>(s.src==1?nL:nS)||!screenBox(f->m,s.x0,s.y0,s.x1,s.y1,k)||!inPart(k))continue;partOf(s.row,f->m,k);const LONG w=k.right-k.left,z=k.bottom-k.top;if(w<=0||z<=0)continue;
  if(x+w>(LONG)tw){x=0;y+=h;h=0;}if(y+z>(LONG)th)break;b.v.push_back({i,k,x,y});two|=dual(i);x+=w;h=std::max(h,z);W=std::max(W,x);W2=std::max(W2,y+z);}
 if(b.v.size()<2||!paintTex(0)||(two&&!paintTex(2))){b.v.clear();return 0;}
 const float z[4]={};const D3D11_RECT all={0,0,W,W2};ID3D11ShaderResourceView*nul[8]={};
 for(int at=0;at<(two?4:2);at+=2){C->PSSetShaderResources(0,8,nul);C->OMSetRenderTargets(2,&pt.r[at],0);C->stale(pt.t[at],pt.t[at+1]);C->ClearView(pt.r[at],z,&all,1);C->ClearView(pt.r[at+1],z,&all,1);
  for(auto&a:b.v)if(!at||dual(a.q)){const DsDraw&s=d[a.q+(at?1:0)];if(!at)did.stroke++;C->ox=a.x-a.r.left;C->oy=a.y-a.r.top;paint(s.src?vbL:vbS,s.start,s.count,at,{a.x,a.y,a.x+a.r.right-a.r.left,a.y+a.r.bottom-a.r.top},(d[a.q].row&RM)+(at?2:0),false);}}
 C->ox=C->oy=0;b.gen=++inkGen;b.on=pt.t[0];return find();}
