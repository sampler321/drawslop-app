// While something is rubbed out, a smudge goes on with the paint it carried before. What it picks up changes with every line under it that is cut, and with every cut of its own:
// to work that out again for each picture took so long that nothing of the eraser was seen in a layer with many smudges. Once the hand is up all of it is worked out as ever, so
// nothing depends on this in the end.
#pragma once
/// What was lent is let go of, as soon as a layer changes in another way than by the eraser under the hand.
static void lendBack(bool all){if((spotNow.on&&!all)||lentTo.empty())return;for(auto k:lentTo)carries.erase(k);lentTo.clear();}
static float apart(const DsVtx&a,const DsVtx&b){const float x=a.x-b.x,y=a.y-b.y;return sqrtf(x*x+y*y);} // not hypotf: that asks for a newer glibc
/// How far the dabs of `v` are off those at the same place of `was`, each in steps: a stroke that is cut keeps count of its steps (t), so a piece finds its own. Less than 0: no piece.
static float pieceOf(const DsVtx*v,size_t n,const std::vector<DsVtx>&was){float sum=0;size_t j=0;const size_t m=was.size();if(!m)return -1;for(size_t i=0;i<n;i++){while(j+1<m&&fabsf(was[j+1].t-v[i].t)<=fabsf(was[j].t-v[i].t))j++;if(fabsf(was[j].t-v[i].t)>1)return -1;
  auto to=[&](size_t k){return apart(was[j],was[k]);};const float e=apart(was[j],v[i])/(std::max(j?to(j-1):0.f,j+1<m?to(j+1):0.f)+.05f);if(e>1.5f)return -1;sum+=e;}return sum;}
/// Gives every smudge among these that is not worked out what it carried before, or the stroke that it is a piece of. False when that is not there for one of them.
static bool lend(const DsDraw*d,size_t a,size_t k){for(size_t q=a;q<k;q++){const DsDraw&x=d[q];if(x.kind==10){const size_t z=pastGround(d,q,k),at=layerAt;layerAt=q+1;const bool ok=lend(d,q+1,z);layerAt=at;if(!ok)return false;q=z-1;continue;}
  if(x.kind!=7||!x.count||x.src)continue;const uint64_t key=keyOf(d,q);if(carries.count(key))continue;
  auto it=mixV.upper_bound(x.start);if(it==mixV.begin())return false;--it;if(it->first+it->second.size()<x.start+(size_t)x.count)return false;const DsVtx*v=it->second.data()+(x.start-it->first);
  // The nearest, and of those the one that was seen last: what it carried when the eraser came down.
  Carried got;float least=1e9f;const int N=(int)shp[(x.row&RM)+4].c1[2];for(auto&p:carries){const Carried&c=p.second;if((int)lroundf(c->N/c->f)!=N)continue;const float e=pieceOf(v,x.count,c->way);if(e>=0&&(e<least-.01f||(e<least+.01f&&c->used>got->used))){got=c;least=std::min(e,least);}}
  if(!got){if(getenv("DS_LEND"))fprintf(stderr,"none for %zu\n",q);return false;}got->used=stamp;carries[key]=got;lentTo.push_back(key);}return true;}
