// What a copy of a picture still lacks. A stroke that blends, rubs out or smudges reads what lies under it from a copy, for a chip can't read what it is painting in. That copy was
// brought up to date for all that was painted since, wherever it was: two small strokes in two corners took the whole window. Here every place counts for itself: only what a stroke
// really looks at is copied, and nothing at all when nothing was painted there since. Used by both win/spot.h (Direct3D) and android/d3d.h (OpenGL).
#pragma once
/// The boxes of a picture that its copy does not have yet. id: which copy; 0: nobody keeps one.
struct Since{static const int MOST=20;uint64_t id=0;int n=0;D3D11_RECT b[MOST];
 static int64_t size(const D3D11_RECT&r){return r.right>r.left&&r.bottom>r.top?(int64_t)(r.right-r.left)*(r.bottom-r.top):0;}
 static D3D11_RECT both(const D3D11_RECT&a,const D3D11_RECT&b){return{std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};}
 static D3D11_RECT join(const D3D11_RECT&a,const D3D11_RECT&b){return{std::min(a.left,b.left),std::min(a.top,b.top),std::max(a.right,b.right),std::max(a.bottom,b.bottom)};}
 static bool in(const D3D11_RECT&a,const D3D11_RECT&o){return a.left>=o.left&&a.top>=o.top&&a.right<=o.right&&a.bottom<=o.bottom;}
 void add(const D3D11_RECT&r){if(!id||!size(r))return;for(int i=0;i<n;i++)if(in(r,b[i]))return;for(int i=n;i--;)if(in(b[i],r))b[i]=b[--n];if(n<MOST){b[n++]=r;return;}
  // No place left: it goes with the one that grows the least by it.
  int k=0;int64_t least=INT64_MAX;for(int i=0;i<n;i++){const int64_t g=size(join(b[i],r))-size(b[i]);if(g<least){least=g;k=i;}}const D3D11_RECT o=join(b[k],r);b[k]=b[--n];add(o);}
 /// A new copy, which differs from the picture within `r` at most.
 void begin(uint64_t no,const D3D11_RECT&r){id=no;n=0;add(r);}
 /// It is known from elsewhere that they only differ in `r`.
 void only(const D3D11_RECT&r){for(int i=n;i--;){b[i]=both(b[i],r);if(!size(b[i]))b[i]=b[--n];}}
 /// What of `r` has to be copied. Nothing: it is all there.
 bool lacks(const D3D11_RECT&r,D3D11_RECT&o)const{bool any=false;for(int i=0;i<n;i++){const D3D11_RECT k=both(b[i],r);if(!size(k))continue;o=any?join(o,k):k;any=true;}return any;}
 /// `r` was copied: what sticks out of it on its four sides is all that is left of a box.
 void got(const D3D11_RECT&r){D3D11_RECT was[MOST];const int k=n;std::copy(b,b+k,was);n=0;for(int i=0;i<k;i++){D3D11_RECT o=was[i];if(!size(both(o,r))){add(o);continue;}if(o.top<r.top){add({o.left,o.top,o.right,r.top});o.top=r.top;}if(o.bottom>r.bottom){add({o.left,r.bottom,o.right,o.bottom});o.bottom=r.bottom;}if(o.left<r.left)add({o.left,o.top,r.left,o.bottom});if(o.right>r.right)add({r.right,o.top,o.right,o.bottom});}}};
/// What went into strokes that look at what is under them, in dots: for the log. times, dots: copied; spared: times that nothing had to be copied; fetched: strokes that read it while they paint.
static struct Under{UINT times=0,spared=0,fetched=0,ahead=0,widened=0;double dots=0,laid=0;}underDid;
/// For measuring: as it was before, everything copied and laid whole.
static bool copyAll(){static const bool on=getenv("DS_COPYALL")!=0;return on;}
