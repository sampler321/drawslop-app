// The page in large, painted ahead while nobody does anything, in squares and the middle of the screen first. Whoever zooms in sees that at once, where there was the old view made larger until all layers
// were painted again. As the iPad does for its layers at 100%; here it is one picture of all layers together, so thirty of them take no more room than one. After a stroke only the squares it
// touched are painted again. Only where there is memory for it.
#pragma once
/// A pen is close: nothing is painted ahead until it has been gone for a moment.
static bool penNear(){return penWas&&nowms()-penAt<1500;}
static bool powerLow(); // whether work that only helps later had better wait: linux/app.h and android/leave.h
static struct Ahead{static const LONG S=512,RIM_=64;ID3D11Texture2D*t=0;ID3D11RenderTargetView*r=0;ID3D11ShaderResourceView*v=0;UINT w=0,h=0;int cols=0,rows=0;float m[6]={};std::vector<uint8_t>ok;
 TS set={};decltype(job)at={};Slow slow_;int tile=-1;/* the square that is being painted */uint64_t now=0,look=0,no=0;/* what it was last compared with; for what drawing there is no room */std::map<uint32_t,std::vector<Item>>of;bool due=false;/* its smaller copies are out of date */
 void gone(){swapset(set);::drop();for(auto&q:ls)q.ok=false;tw=th=0;swapset(set);slow_.drop();at.t=-1;tile=-1;SAFE(r);SAFE(v);SAFE(t);w=h=0;ok.clear();of.clear();look=now=0;due=false;}
 bool all()const{return t&&!ok.empty()&&std::find(ok.begin(),ok.end(),0)==ok.end();}
 D3D11_RECT box(int i)const{const LONG x=i%cols*S,y=i/cols*S;return{x,y,std::min<LONG>((LONG)w,x+S),std::min<LONG>((LONG)h,y+S)};}
 /// How large: up to 100 %, and no more than eight million dots.
 static float scaleOf(const DsFrame*f){const float W=f->art[2],H=f->art[3];return std::min(dpi,sqrtf(8e6f/(W*H)));}
 static bool may(const DsFrame*f){if(f->art[2]<1||f->art[3]<1||roomStep||exporting||f->bg[3]>1.5f)return false;/* where the processor does the work of a chip it costs more than it gives; DS_AHEAD=1, for tests */static const bool off=getenv("DS_NOAHEAD")||(!getenv("DS_AHEAD")&&[]{const char*g=(const char*)glGetString(GL_RENDERER);return g&&(strstr(g,"llvmpipe")||strstr(g,"softpipe")||strstr(g,"SwiftShader"));}());if(off)return false;const uint32_t l=ds_left();const float s=scaleOf(f),fit=std::min(tw/f->art[2],th/f->art[3]);return s>fit*1.25f&&(!l||l>900);}
 /// Looks what changed since, once for every state of the drawing. Squares that something came to or went from are not right any more.
 void compare(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){if(now==whole.now||!t)return;now=whole.now;tile=-1;const float s=m[0];const uint64_t k=hash(f->bg,16,wholeLook(f,l,nl));bool same=k==look&&fabsf(m[2]+f->art[0]*s)<.01f&&fabsf(m[5]+f->art[1]*s)<.01f;look=k;std::map<uint32_t,std::vector<Item>>is;for(size_t i=0;i<nl;i++)if(l[i].visible)is[l[i].tex]=wholeItems(l[i],d,nd);
  auto hit=[&](const Item&i){const float p=12;const int x0=std::max(0,(int)floorf((i.b[0]*s+m[2]-p)/S)),y0=std::max(0,(int)floorf((i.b[1]*s+m[5]-p)/S)),x1=std::min(cols-1,(int)floorf((i.b[2]*s+m[2]+p)/S)),y1=std::min(rows-1,(int)floorf((i.b[3]*s+m[5]+p)/S));for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)ok[(size_t)y*cols+x]=0;};
  for(auto&q:is){if(!same)break;auto o=of.find(q.first);if(o==of.end()){same=false;break;}std::vector<uint64_t>a,b,u,v_;for(auto&i:o->second)a.push_back(i.id);for(auto&i:q.second)b.push_back(i.id);std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());for(auto&i:o->second)if(std::binary_search(b.begin(),b.end(),i.id))u.push_back(i.id);else hit(i);for(auto&i:q.second)if(std::binary_search(a.begin(),a.end(),i.id))v_.push_back(i.id);else hit(i);same=u==v_;}
  if(!same)std::fill(ok.begin(),ok.end(),0);of=std::move(is);}
 /// Whether there is something to paint for it now.
 bool wants(){return whole.still&&!pending&&!navOwes&&!roughAt(-1)&&heldV.empty()&&!opening&&no!=whole.now&&may(&lf)&&!powerLow()&&!wholeWants()&&(now!=whole.now||!all()||due);}
 /// A bit of it. Says what that cost.
 float step(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){if(t&&(roomStep||exporting))gone();if(!nl||penNear()||!wants()||nowms()-touched<(t?2000u:900u)/* who goes on painting is not to feel it */||nowms()-whole.at<900)return 0;const float s=scaleOf(f);const UINT W=(UINT)ceilf(f->art[2]*s),H=(UINT)ceilf(f->art[3]*s);
  if(!t||w!=W||h!=H||m[0]!=s){gone();const bool was=scant,lack=lacking;D3D11_TEXTURE2D_DESC q={W,H,0,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};if(SUCCEEDED(D->CreateTexture2D(&q,0,&t))){D->CreateRenderTargetView(t,0,&r);D->CreateShaderResourceView(t,0,&v);}scant=was;lacking=lack;if(!t||!r||!v){gone();no=whole.now;return 0;}
   w=W;h=H;cols=(int)((W+S-1)/S);rows=(int)((H+S-1)/S);ok.assign((size_t)cols*rows,0);const float k[6]={s,0,-f->art[0]*s,0,s,-f->art[1]*s};memcpy(m,k,24);}
  compare(f,l,nl,d,nd);if(all()){if(due){C->GenerateMips(v);due=false;}return 1e6f;}
  if(tile<0||ok[(size_t)tile]){float o[8],best=1e30f;warp(m,f->m,o);const float cx=o[0]*tw/2+o[1]*th/2+o[2],cy=o[4]*tw/2+o[5]*th/2+o[6];for(size_t i=0;i<ok.size();i++)if(!ok[i]){const D3D11_RECT b=box((int)i);const float x=(b.left+b.right)*.5f-cx,y=(b.top+b.bottom)*.5f-cy;if(x*x+y*y<best){best=x*x+y*y;tile=(int)i;}}at.t=-1;swapset(set);for(auto&q:ls)q.ok=false;ex.stackK=0;swapset(set);}
  const D3D11_RECT b=box(tile);DsFrame g=*f;memcpy(g.m,m,24);const LONG X=b.left-RIM_,Y=b.top-RIM_;g.m[2]-=(float)X;g.m[5]-=(float)Y;const UINT Z=(UINT)(S+2*RIM_);g.w=g.h=(float)Z;g.grid=0;std::vector<DsLayer>k(l,l+nl);for(auto&x:k){x.dirty=0;/* a layer with nothing here costs nothing */bool any=false;const size_t e=std::min<size_t>((size_t)x.first+x.count,nd);for(size_t q=x.first;q<e&&!any;q++){const DsDraw&y=d[q];any=y.count&&y.kind!=8&&(y.kind>7||(y.x1*s+g.m[2]>-8&&y.x0*s+g.m[2]<Z+8.f&&y.y1*s+g.m[5]>-8&&y.y0*s+g.m[5]<Z+8.f));}if(!any)x.visible=0;}
  const float nav_=navSpent;navSpent=0;swapset(set);std::swap(job,at);std::swap(slow,slow_);inNav=easily=true;if(tw!=Z||th!=Z||!canPaint()){tw=th=Z;texs();}bool can=canPaint();const int a=can?scene(&g,k.data(),nl,d,nd,false):0;const bool done=can&&!pending;if(done){for(size_t i=0;i<nl;i++)if(k[i].visible&&!lyV[k[i].tex%MAXL])can=false;
   if(can){C->OMSetRenderTargets(0,0,0);const D3D11_BOX x={(UINT)RIM_,(UINT)RIM_,0,(UINT)(RIM_+b.right-b.left),(UINT)(RIM_+b.bottom-b.top),1};C->CopySubresourceRegion(t,0,(UINT)b.left,(UINT)b.top,0,acT[a],0,&x);}}
  pending=false;inNav=easily=false;std::swap(slow,slow_);std::swap(job,at);swapset(set);C->OMSetRenderTargets(0,0,0);const float cost=navSpent;navSpent=nav_;
  if(!can){gone();no=whole.now;}else if(done){ok[(size_t)tile]=1;tile=-1;due=true;if(all()){/* only the picture is kept: what it was painted in takes as much again */swapset(set);::drop();for(auto&q:ls)q.ok=false;tw=th=0;swapset(set);slow_.drop();}}
  again(f);return std::max(cost,1e6f);}
 /// Is all of the page that view `n` shows in it, and is it worth looking at there?
 bool covers(const float*n)const{if(!useful(n))return false;const D3D11_RECT q=part(n);for(int y=q.top;y<q.bottom;y++)for(int x=q.left;x<q.right;x++)if(!ok[(size_t)y*cols+x])return false;return true;}
 bool useful(const float*n)const{return t&&now==whole.now&&n[1]==0&&n[3]==0&&n[0]>0&&n[4]>0&&(n[0]>=m[0]||(!due&&all()));}
 /// Which squares lie in view `n`.
 D3D11_RECT part(const float*n)const{float o[8];warp(m,n,o);auto at_=[](float v,int most){return(LONG)std::clamp((int)floorf(v/S),0,most);};return{at_(o[2],cols-1),at_(o[6],rows-1),at_(o[0]*tw+o[2],cols-1)+1,at_(o[5]*th+o[6],rows-1)+1};}
 /// Where square x, y lies in view `n`. Two next to each other meet without a gap.
 D3D11_RECT lies_(const float*n,LONG x0,LONG y0,LONG x1,LONG y1)const{float o[8];warp(n,m,o);auto X=[&](LONG x){return x<=0?0:x>=cols?(LONG)tw:(LONG)std::clamp(lroundf(o[0]*(x*S)+o[2]),0l,(long)tw);};auto Y=[&](LONG y){return y<=0?0:y>=rows?(LONG)th:(LONG)std::clamp(lroundf(o[5]*(y*S)+o[6]),0l,(long)th);};return{X(x0),Y(y0),X(x1),Y(y1)};}
}ahead_;
static bool aheadWants(){return ahead_.wants();}
