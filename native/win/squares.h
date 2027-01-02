// Which squares of the window a picture is right in already. What is only needed around the brush is made square by square, when the brush gets there, and not for all of the window at the moment the
// pen comes down.
#pragma once
struct Patch{static const LONG S=128;int w=0,h=0;bool all=false;std::vector<uint8_t>on;
 void none(){w=(int)((tw+S-1)/S);h=(int)((th+S-1)/S);on.assign((size_t)w*h,0);all=false;}void full(){all=true;}
 /// Box `r` on whole squares.
 static D3D11_RECT round(const D3D11_RECT&r){D3D11_RECT o={std::max<LONG>(0,r.left)/S*S,std::max<LONG>(0,r.top)/S*S,std::min<LONG>((LONG)tw,(r.right+S-1)/S*S),std::min<LONG>((LONG)th,(r.bottom+S-1)/S*S)};if(o.right<=o.left||o.bottom<=o.top)o={};return o;}
 /// Box `r`, and with it the squares of it that are not there yet: those are laid anew as a whole.
 D3D11_RECT with(const D3D11_RECT&r)const{D3D11_RECT o=r;const D3D11_RECT b=round(r);for(LONG y=b.top/S;y*S<b.bottom;y++)for(LONG x=b.left/S;x*S<b.right;x++)if(!all&&!on[(size_t)y*w+x])o={std::min(o.left,x*S),std::min(o.top,y*S),std::max(o.right,std::min<LONG>((LONG)tw,(x+1)*S)),std::max(o.bottom,std::min<LONG>((LONG)th,(y+1)*S))};return o;}
 /// The squares of box `r` that are not there yet, as boxes apart from each other; they count as there from now on.
 std::vector<D3D11_RECT>take(const D3D11_RECT&r){std::vector<D3D11_RECT>v;const D3D11_RECT b=round(r);if(all||!b.right)return v;const int x1=(int)((b.right+S-1)/S),y1=(int)((b.bottom+S-1)/S);
  for(int y=(int)(b.top/S);y<y1;y++)for(int x=(int)(b.left/S);x<x1;){if(on[(size_t)y*w+x]){x++;continue;}int e=x;while(e<x1&&!on[(size_t)y*w+e])on[(size_t)y*w+e++]=1;const D3D11_RECT q={x*S,y*S,std::min<LONG>((LONG)tw,e*S),std::min<LONG>((LONG)th,(y+1)*S)};bool more=false;for(auto&p:v)if(p.left==q.left&&p.right==q.right&&p.bottom==q.top){p.bottom=q.bottom;more=true;break;}if(!more)v.push_back(q);x=e;}
  return v;}};
