// A newer version, see native/update.h. On the Mac the app is put in the place of the old one. On an iPad SideStore does that, or the website tells how.
#pragma once
#include <atomic>
static std::atomic<int>updPart{0};
#define UPD_PAGE "https://drawslop.pages.dev"
#import <CommonCrypto/CommonDigest.h>
static bool updTest(){return getenv("DS_SCRIPT")!=nullptr;}
static std::string updOwn(){static std::string s=[]{NSString*v=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleVersion"];return std::string(v?v.UTF8String:"");}();return s;}
static bool updGet(const std::string&url,const std::string&file,std::string*text){@autoreleasepool{NSURL*u=[NSURL URLWithString:@(url.c_str())];if(!u)return false;__block bool ok=false;dispatch_semaphore_t s=dispatch_semaphore_create(0);NSURLSessionConfiguration*c=NSURLSessionConfiguration.ephemeralSessionConfiguration;c.timeoutIntervalForRequest=30;c.HTTPAdditionalHeaders=@{@"User-Agent":@"Drawslop"};NSURLSession*q=[NSURLSession sessionWithConfiguration:c];
 auto right=[](NSURLResponse*r){return ![r isKindOfClass:NSHTTPURLResponse.class]||((NSHTTPURLResponse*)r).statusCode==200;};NSURLSessionTask*t;
 if(file.empty())t=[q dataTaskWithURL:u completionHandler:^(NSData*d,NSURLResponse*r,NSError*e){if(d&&!e&&right(r)&&d.length<1u<<20){text->assign((const char*)d.bytes,d.length);ok=true;}dispatch_semaphore_signal(s);}];
 else t=[q downloadTaskWithURL:u completionHandler:^(NSURL*at,NSURLResponse*r,NSError*e){if(at&&!e&&right(r)){NSURL*to=[NSURL fileURLWithPath:@(file.c_str())];[NSFileManager.defaultManager removeItemAtURL:to error:nil];ok=[NSFileManager.defaultManager moveItemAtURL:at toURL:to error:nil];}dispatch_semaphore_signal(s);}];
 [t resume];while(dispatch_semaphore_wait(s,dispatch_time(DISPATCH_TIME_NOW,200*NSEC_PER_MSEC)))if(!file.empty()&&t.countOfBytesExpectedToReceive>0)updPart=(int)(t.countOfBytesReceived*100/t.countOfBytesExpectedToReceive);[q finishTasksAndInvalidate];return ok;}}
static std::string updSum(const std::string&file){FILE*f=fopen(file.c_str(),"rb");if(!f)return"";CC_SHA256_CTX c;CC_SHA256_Init(&c);std::vector<uint8_t>b(1<<16);for(size_t n;(n=fread(b.data(),1,b.size(),f))>0;)CC_SHA256_Update(&c,b.data(),(CC_LONG)n);fclose(f);uint8_t d[32];CC_SHA256_Final(d,&c);std::string o;for(uint8_t x:d){char t[3];snprintf(t,3,"%02x",x);o+=t;}return o;}
static std::string updRoom(){NSString*p=[NSTemporaryDirectory() stringByAppendingPathComponent:@"drawslop-update"];[NSFileManager.defaultManager createDirectoryAtPath:p withIntermediateDirectories:YES attributes:nil error:nil];return p.UTF8String;}
#ifdef DRAWSLOP_MAC
static NSString*updBundle(){return NSBundle.mainBundle.bundlePath;}
/// Not where macOS shows a copy that may not be written: an app that was opened right where it came in.
static std::string updKind(){static std::string s=[]{NSString*b=updBundle();return std::string([b.pathExtension isEqual:@"app"]&&![b containsString:@"/AppTranslocation/"]&&[NSFileManager.defaultManager isWritableFileAtPath:b.stringByDeletingLastPathComponent]&&[NSFileManager.defaultManager isWritableFileAtPath:b]?"mac":"");}();return s;}
static bool updRun(NSString*what,NSArray*with){NSTask*t=[NSTask new];t.executableURL=[NSURL fileURLWithPath:what];t.arguments=with;if(![t launchAndReturnError:nil])return false;[t waitUntilExit];return t.terminationStatus==0;}
static bool updStart(const std::string&file){@autoreleasepool{NSString*at=[@(updRoom().c_str()) stringByAppendingPathComponent:@"new"],*app=[at stringByAppendingPathComponent:@"Drawslop.app"],*me=updBundle();NSFileManager*m=NSFileManager.defaultManager;[m removeItemAtPath:at error:nil];
 if(!updRun(@"/usr/bin/ditto",@[@"-xk",@(file.c_str()),at])||![[NSBundle bundleWithPath:app].bundleIdentifier isEqual:NSBundle.mainBundle.bundleIdentifier]||!updRun(@"/usr/bin/codesign",@[@"--verify",@"--strict",app]))return false;[m removeItemAtPath:@(file.c_str()) error:nil];
 // When this one is gone: the new one beside it first, so there is a whole app in its place at any moment.
 NSTask*t=[NSTask new];t.executableURL=[NSURL fileURLWithPath:@"/bin/sh"];t.arguments=@[@"-c",@"while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done; rm -rf \"$3.new\" \"$3.old\"; if ditto \"$2\" \"$3.new\" && mv \"$3\" \"$3.old\"; then mv \"$3.new\" \"$3\" || mv \"$3.old\" \"$3\"; rm -rf \"$3.old\"; fi; open \"$3\"",@"sh",@(getpid()).stringValue,app,me];return [t launchAndReturnError:nil];}}
static void updPage(const std::string&u){NSURL*l=[NSURL URLWithString:@(u.c_str())];onMain(^{[NSWorkspace.sharedWorkspace openURL:l];});}
static void updClose(){say(9);}
#else
#define UPD_SHOP
static std::string updKind(){return "ipad";}
static bool updStart(const std::string&){return false;}
static void updClose(){}
static void updPage(const std::string&u){NSURL*l=[NSURL URLWithString:@(u.c_str())];onMain(^{[UIApplication.sharedApplication openURL:l options:@{} completionHandler:nil];});}
static void updShop(const std::string&u){NSURL*l=[NSURL URLWithString:[@"sidestore://install?url=" stringByAppendingString:@(u.c_str())]];onMain(^{[UIApplication.sharedApplication openURL:l options:@{} completionHandler:^(BOOL ok){if(!ok)updPage(UPD_PAGE);}];});}
#endif
#include "../update.h"
