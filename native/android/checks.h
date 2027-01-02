// For tests: what the chip's driver says to every call, and how much is asked of it. A script with "check" in its name (on Linux also DS_GLCHECK=1) plays like that. Tablets differ in what they
// forgive: what OpenGL ES leaves undefined looks right on one and ends the app on another.
#pragma once
static bool checking(){static int k=-1;if(k<0){const char*s=getenv("DS_SCRIPT"),*q=s?strrchr(s,'/'):0;k=getenv("DS_GLCHECK")||(s&&strstr(q?q:s,"check"));}return k>0;}
/// With "calm" in the script's name the chip finishes every picture before the next is begun: the tablet that a computer plays crashes in its own graphics when a full drawing keeps it busy.
static bool calmly(){static int k=-1;if(k<0){const char*s=getenv("DS_SCRIPT");k=s&&strstr(s,"calm");}return k>0;}
/// What is held now and at its highest: pictures, buffers, and their bytes. Counted always, it is two sums.
struct Held{double now=0,most=0;int n=0,mostN=0;void add(double b){now+=b;n++;most=std::max(most,now);mostN=std::max(mostN,n);}void sub(double b){now-=b;n--;}};static Held heldPics,heldBufs;
/// For tests: steps of smudging, how often the chip had to be done with some before the next, pictures made and how large they were together.
static struct{uint64_t steps=0,waits=0;UINT made=0;double mb=0;}labour;
static struct Checks{const std::string*src=0;/* the shader that is being put together */const char*srcOf="";std::map<std::string,int>said,live,peak;/* pictures by size and kind: now, and when they took most */double peakAt=0;const char*where="";UINT draws=0,steps=0,mostDraws=0,mostSteps=0,verts=0,mostVerts=0;int shown=0;
 /// A picture comes (1) or goes (-1).
 void pic(const std::string&k,int n){if(!(live[k]+=n))live.erase(k);if(heldPics.now>peakAt+4e7){peakAt=heldPics.now;peak=live;}}
 /// Each complaint once, and how often in the end.
 void say(const std::string&s){if(!said[s]++&&shown++<200)logf("CHECK %s",s.c_str());}
 static void GL_APIENTRY heard(GLenum,GLenum type,GLuint id,GLenum sev,GLsizei n,const GLchar*m,const void*){if(sev==GL_DEBUG_SEVERITY_NOTIFICATION)return;const char*k=type==GL_DEBUG_TYPE_ERROR?"error":type==GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR?"undefined":type==GL_DEBUG_TYPE_PERFORMANCE?"slow":type==GL_DEBUG_TYPE_PORTABILITY?"not everywhere":type==GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR?"old":"other";char b[60];snprintf(b,sizeof b,"%s %x: ",k,id);std::string t(m,n>0?(size_t)n:strlen(m));for(char&c:t)if(c=='\n')c=' ';extern void checkHeard(const std::string&);checkHeard(std::string(b)+t.substr(0,300));}
 /// What a shader has on the line a complaint names.
 std::string lineOf(const std::string&s)const{size_t a=s.find("0:");int n=0;if(!src||a==std::string::npos||(n=atoi(s.c_str()+a+2))<1)return"";size_t i=0;while(--n>0&&(i=src->find('\n',i))!=std::string::npos)i++;return i==std::string::npos?"":std::string(" | ")+srcOf+": "+src->substr(i,src->find('\n',i)-i).substr(0,400);}
 void begin(){if(!checking())return;GLint f=0;glGetIntegerv(GL_CONTEXT_FLAGS,&f);glEnable(GL_DEBUG_OUTPUT);glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);glDebugMessageCallback(heard,0);glDebugMessageControl(GL_DONT_CARE,GL_DONT_CARE,GL_DONT_CARE,0,0,GL_TRUE);logf("CHECK on, the driver %s",f&GL_CONTEXT_FLAG_DEBUG_BIT?"tells all it has to say":"has no debug context");}
 /// A frame is done.
 void turn(){mostDraws=std::max(mostDraws,draws);mostSteps=std::max(mostSteps,steps);mostVerts=std::max(mostVerts,verts);draws=steps=verts=0;if(checking())if(GLenum e=glGetError()){char b[90];snprintf(b,sizeof b,"an error %x nobody asked for, by the end of a frame",e);say(b);}}
 void tell(const char*w){if(!checking())return;logf("CHECK %s: pictures %d, %.0f MB (most %d, %.0f MB); buffers %d, %.0f MB (most %.0f MB); most in a frame: %u draws, %uK corners, %u steps of smudging",w,heldPics.n,heldPics.now/1048576,heldPics.mostN,heldPics.most/1048576,heldBufs.n,heldBufs.now/1048576,heldBufs.most/1048576,mostDraws,mostVerts/1000,mostSteps);mostDraws=mostSteps=mostVerts=0;
  // Which they are, the largest first: what is still there on an empty page says who keeps it.
  std::vector<std::pair<double,std::string>>v;for(auto&q:live){int x=0,y=0;sscanf(q.first.c_str(),"%dx%d",&x,&y);v.push_back({-(double)x*y*q.second,std::to_string(q.second)+" of "+q.first});}std::sort(v.begin(),v.end());std::string t;for(size_t i=0;i<v.size()&&i<14;i++)t+=(i?", ":"")+v[i].second;logf("CHECK %s holds %s",w,t.c_str());}
 void end(){if(!checking())return;tell("in all");{std::string s;for(auto&q:peak)s+=", "+std::to_string(q.second)+" of "+q.first;logf("CHECK when pictures took most, about %.0f MB%s",peakAt/1048576,s.c_str());}for(auto&q:said)logf("CHECK %d times: %s",q.second,q.first.c_str());logf("CHECK done, %zu kinds of complaint",said.size());}}checks;
void checkHeard(const std::string&s){checks.say(s+checks.lineOf(s));}
