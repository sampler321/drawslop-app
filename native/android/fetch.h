// A tablet paints in small tiles, in memory of its own. To look at a copy of what is under a stroke it has to put all tiles away first and fetch them again after that, for every such
// stroke. Nearly all of these chips can read the dot they are about to paint instead. Every sample of a dot is alike by then (see settle()), so it is the same number the copy has.
#pragma once
/// Makes the shader of a stroke that blends (pscovb) read it there. False: it does not look as expected, and the copy does as ever. Two things have to be as they are with a copy, or some dots
/// come out another way: a shader that reads its dot runs once for every sample, and then is told the place of that sample, not the middle of the dot: a stroke with relief looked beside it. And the
/// colour goes through a picture of all 256 steps (bytesV), so that it becomes a number in the very way that the chip reads the copy.
static bool fetchIn(std::string&q){if(!fetchKind)return false;auto all=[&](const std::string&a,const std::string&b){for(size_t i=0;(i=q.find(a,i))!=std::string::npos;i+=b.size())q.replace(i,a.size(),b);};
 const size_t a=q.find("texelFetch(SPIRV_Cross_CombinedudT");if(a==std::string::npos)return false;const size_t n=q.find(',',a);size_t e=q.find('(',a);int deep=0;for(;e<q.size();e++){if(q[e]=='(')deep++;else if(q[e]==')'&&!--deep)break;}if(e>=q.size()||n>=e)return false;
 const std::string from=q.substr(a,n-a);/* "texelFetch(" and the name of the picture */q.replace(a,e+1-a,"under_");const bool x=fetchKind==1;
 const std::string top="#version 320 es\n",out="layout(location = 0) out highp vec4 _entryPointOutput;";const size_t o=q.find(out);if(o==std::string::npos||q.find(top)==std::string::npos||q.find("void main()")==std::string::npos||q.find("texelFetch(SPIRV_Cross_CombinedudT")!=std::string::npos)return false;
 all("gl_FragCoord","middle_");all("void main()","void main_()");all(out,"");all(top,top+(x?"#extension GL_EXT_shader_framebuffer_fetch : require\n":"#extension GL_ARM_shader_framebuffer_fetch : require\n"));
 const size_t m=q.find("precision highp int;");if(m==std::string::npos)return false;q.insert(m+20,std::string("\nhighp vec4 under_,middle_;layout(location = 0) ")+(x?"inout":"out")+" highp vec4 paint_;highp vec4 _entryPointOutput;\n");
 auto one=[&](const char*c){return from+",ivec2(q."+c+",0),0)."+c;};
 q+=std::string("\nvoid main(){middle_=vec4(floor(gl_FragCoord.xy)+0.5,gl_FragCoord.zw);highp ivec4 q=ivec4(")+(x?"paint_":"gl_LastFragColorARM")+"*255.0+0.5);under_=vec4("+one("x")+","+one("y")+","+one("z")+","+one("w")+");main_();paint_=_entryPointOutput;}\n";return true;}
static ID3D11ShaderResourceView*bytesV;
static bool bytesMade(){if(bytesV)return true;const D3D11_TEXTURE2D_DESC d={256,1,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};ID3D11Texture2D*t=0;uint8_t v[1024];for(int i=0;i<1024;i++)v[i]=(uint8_t)(i/4);if(FAILED(D->CreateTexture2D(&d,0,&t)))return false;const D3D11_BOX b={0,0,0,256,1,1};C->UpdateSubresource(t,0,&b,v,1024,0);D->CreateShaderResourceView(t,0,&bytesV);SAFE(t);return bytesV!=0;}
/// Tried once on a small picture before anything relies on it: a slanted shape, its dots settled, and each of them read where it is painted over. Only a chip that hands over exactly what a copy
/// has may do without the copy. `soft`: as `soft` in d3d.h.
static bool fetchRight(bool soft){
 const GLsizei W=32;const char*top="#version 320 es\n",*fine="precision highp float;precision highp int;precision highp sampler2D;\n";const bool x=fetchKind==1;
 const std::string all=std::string(top)+"void main(){gl_Position=vec4(float(gl_VertexID&1)*2.0-1.0,float(gl_VertexID>>1)*2.0-1.0,0.0,1.0);}",
  slant=std::string(top)+"void main(){gl_Position=vec4(gl_VertexID==0?vec2(-1.0,-1.0):gl_VertexID==1?vec2(1.0,-0.83):vec2(-0.7,1.0),0.0,1.0);}",
  paint=std::string(top)+fine+"layout(location=0)out vec4 o;void main(){o=vec4(0.8,0.4,0.2,1.0);}",
  lay=std::string(top)+fine+"uniform sampler2D s;layout(location=0)out vec4 o;void main(){o=texelFetch(s,ivec2(gl_FragCoord.xy),0);}",
  in=std::string(top)+(x?"#extension GL_EXT_shader_framebuffer_fetch : require\n":"#extension GL_ARM_shader_framebuffer_fetch : require\n")+fine+"layout(location=0)"+(x?"inout":"out")+" vec4 o;void main(){vec4 q=floor("+(x?"o":"gl_LastFragColorARM")+"*255.0+0.5)/255.0;o=vec4(q.rgb,1.0-q.a);}";
 auto pair=[](const std::string&v,const std::string&f){const GLuint a=compile(GL_VERTEX_SHADER,v,"try"),b=compile(GL_FRAGMENT_SHADER,f,"try"),p=glCreateProgram();glAttachShader(p,a);glAttachShader(p,b);glLinkProgram(p);glDeleteShader(a);glDeleteShader(b);return p;};
 wrong();GLint was=0;glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&was);GLuint va=0,t[3],f[4];glGenVertexArrays(1,&va);glBindVertexArray(va);glGenTextures(3,t);glGenFramebuffers(4,f);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);
 for(int i=0;i<3;i++){const bool four=!i&&!soft;const GLenum k=four?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D;glBindTexture(k,t[i]);if(four)glTexStorage2DMultisample(k,4,GL_RGBA8,W,W,GL_TRUE);else{glTexStorage2D(k,1,GL_RGBA8,W,W);glTexParameteri(k,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(k,GL_TEXTURE_MAG_FILTER,GL_NEAREST);}
  glBindFramebuffer(GL_FRAMEBUFFER,f[i]);if(!i&&soft)softTex(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[0],0,4);else glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,k,t[i],0);}
 glBindFramebuffer(GL_FRAMEBUFFER,f[3]);if(soft)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[0],0);
 for(GLenum k:{GL_BLEND,GL_SCISSOR_TEST,GL_STENCIL_TEST,GL_DITHER})glDisable(k);glColorMask(1,1,1,1);glViewport(0,0,W,W);
 auto copy=[&](int i,std::vector<uint8_t>&o){glBindFramebuffer(GL_READ_FRAMEBUFFER,f[soft?3:0]);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,f[i]);glBlitFramebuffer(0,0,W,W,0,0,W,W,GL_COLOR_BUFFER_BIT,GL_NEAREST);glBindFramebuffer(GL_FRAMEBUFFER,f[i]);o.assign((size_t)W*W*4,1);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,W,W,GL_RGBA,GL_UNSIGNED_BYTE,o.data());};
 const GLuint p[3]={pair(slant,paint),pair(all,lay),pair(all,in)};std::vector<uint8_t>a,b;const float none[4]={};glBindFramebuffer(GL_FRAMEBUFFER,f[0]);glClearBufferfv(GL_COLOR,0,none);glUseProgram(p[0]);glDrawArrays(GL_TRIANGLES,0,3);copy(1,a);
 glBindFramebuffer(GL_FRAMEBUFFER,f[0]);glUseProgram(p[1]);glBindTexture(GL_TEXTURE_2D,t[1]);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glUseProgram(p[2]);glDrawArrays(GL_TRIANGLE_STRIP,0,4);copy(2,b);
 bool ok=!wrong(),edge=false;for(size_t i=0;i<a.size();i++){ok=ok&&b[i]==(i%4==3?255-a[i]:a[i]);edge|=i%4==3&&a[i]>0&&a[i]<255;}ok=ok&&edge;
 glUseProgram(0);for(GLuint q:p)glDeleteProgram(q);glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteFramebuffers(4,f);glDeleteTextures(3,t);glBindVertexArray((GLuint)was);glDeleteVertexArrays(1,&va);return ok;}
/// Both ways a picture can be painted in, where the chip has both.
static bool fetchGood(){if(!fetchKind)return false;const double t=tick();const bool ok=bytesMade()&&fetchRight(false)&&(!softly()||fetchRight(true));logf("what is under a stroke is %s, tried in %.0f ms",ok?"read in place":"copied",tick()-t);return ok;}
