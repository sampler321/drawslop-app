// A newer version, see native/update.h. Java (Update.java) brings it in, looks whether it is the real one and hands it to Android, which puts it in place: that ends the app, without a word.
#pragma once
static std::atomic<int>updPart{0};static jclass Up;static std::string updMine,updDir;static bool updSelf;
#define U(r,n) extern "C" JNIEXPORT r JNICALL Java_app_drawslop_Update_##n
/// Bringing in happens on threads that Java knows nothing of: they are introduced for as long as it takes.
struct UpdJava{JNIEnv*e=0;bool known;UpdJava(){known=vm->GetEnv((void**)&e,JNI_VERSION_1_6)==JNI_OK;if(!known&&vm->AttachCurrentThread(&e,0)!=JNI_OK)e=0;}~UpdJava(){if(!known&&e)vm->DetachCurrentThread();}
 jmethodID on(const char*n,const char*kind){return e?e->GetStaticMethodID(Up,n,kind):0;}bool bad(){if(!e->ExceptionCheck())return false;e->ExceptionDescribe();e->ExceptionClear();return true;}
 int number(const char*n){jmethodID m=on(n,"()I");if(!m)return 0;const int r=e->CallStaticIntMethod(Up,m);return bad()?0:r;}
 bool yes(const char*n,const std::string&s){jmethodID m=on(n,"(Ljava/lang/String;)Z");if(!m)return false;jstring j=e->NewStringUTF(s.c_str());const bool r=e->CallStaticBooleanMethod(Up,m,j);const bool b=bad();e->DeleteLocalRef(j);return r&&!b;}};
static bool updTest(){return true;} // see ready() below: only a file of the app's own can stand in for the list
static std::string updOwn(){return updMine;}
static std::string updKind(){return updSelf?"android":"";}
static std::string updRoom(){return updDir;}
static bool updGet(const std::string&url,const std::string&file,std::string*text){UpdJava j;jmethodID m=j.on("bring","(Ljava/lang/String;Ljava/lang/String;)[B");if(!m)return false;jstring a=j.e->NewStringUTF(url.c_str()),b=j.e->NewStringUTF(file.c_str());auto r=(jbyteArray)j.e->CallStaticObjectMethod(Up,m,a,b);if(j.bad())r=0;
 if(r&&text){text->resize((size_t)j.e->GetArrayLength(r));j.e->GetByteArrayRegion(r,0,(jsize)text->size(),(jbyte*)&(*text)[0]);}const bool ok=r!=0;j.e->DeleteLocalRef(a);j.e->DeleteLocalRef(b);if(r)j.e->DeleteLocalRef(r);return ok;}
static std::string updSum(const std::string&file){UpdJava j;jmethodID m=j.on("sum","(Ljava/lang/String;)Ljava/lang/String;");if(!m)return"";jstring a=j.e->NewStringUTF(file.c_str());auto r=(jstring)j.e->CallStaticObjectMethod(Up,m,a);if(j.bad())r=0;const std::string s=plain8(j.e,r);j.e->DeleteLocalRef(a);if(r)j.e->DeleteLocalRef(r);return s;}
/// The same app, newer, and signed with the same key as this one.
static bool updRight(const std::string&file){return UpdJava().yes("real",file);}
static int updWhy(){const int w=UpdJava().number("why");return w?w:6;}
static void updHalt(){UpdJava().number("halt");}
static bool updStart(const std::string&file){return UpdJava().yes("put",file);}
static void updClose(){} // Android does that, when it gets there
static void updPage(const std::string&u){tell("page",u);}
static void updHome(){if(!UpdJava().number("shop"))updPage("https://drawslop.pages.dev");}
#define UPD_COMING 14
#define UPD_NONE 7
#include "../update.h"
/// self: this one may do it. Otherwise nothing is ever asked from the website, and only the way to the shop or the website is offered. list: for a test, a file in the folder of the drawings.
U(void,begin)(JNIEnv*e,jclass c,jstring own,jstring room,jboolean self,jstring list){e->GetJavaVM(&vm);Up=(jclass)e->NewGlobalRef(c);updMine=plain8(e,own);updDir=plain8(e,room);updSelf=self;if(!self)updState=7;const std::string l=plain8(e,list);if(!l.empty())setenv("DS_UPDATE",("file://"+l).c_str(),1);logf("update: this is %s, %s",updMine.c_str(),self?"it can renew itself":"the shop or the website renews it");}
U(void,state)(JNIEnv*,jclass,jint s){updState=s;logf("update: %d",s);}
/// In percent.
U(void,part)(JNIEnv*,jclass,jint p){updPart=p;}
