// The clipboard of the Mac and the iPad, see ds_clip in host.h.
#pragma once
#if TARGET_OS_IPHONE
typedef UIPasteboard Board;static Board*board(){return UIPasteboard.generalPasteboard;}
static NSData*boardData(Board*b,NSString*t){return[b dataForPasteboardType:t];}
#else
typedef NSPasteboard Board;static Board*board(){return NSPasteboard.generalPasteboard;}
static NSData*boardData(Board*b,NSString*t){return[b dataForType:t];}
#endif
static NSInteger clipMine=-1; // the number the clipboard had when something was last copied in the app
static NSString*clipFile(NSString*dir,NSString*end,NSData*d){NSString*p=[dir stringByAppendingPathComponent:[@"pasted." stringByAppendingString:end]];return[d writeToFile:p atomically:YES]?p:nil;}
/// Whether words are an SVG: that tag comes before anything else but what may stand in front of it.
static bool clipSvg(NSString*s){if(s.length<5)return false;NSString*t=[[s substringToIndex:std::min<NSUInteger>(s.length,4000)] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];return[t hasPrefix:@"<"]&&[t rangeOfString:@"<svg"].location!=NSNotFound;}
API int64_t ds_clip(uint32_t how,const uint8_t*p,size_t n,uint8_t*o,size_t m){@autoreleasepool{if(getenv("DS_SCRIPT")&&!getenv("DS_CLIP"))return 0;/* a test takes nothing that somebody copied meanwhile */Board*b=board();if(!how){clipMine=b.changeCount;return 0;}
 if(how==1){if(b.changeCount==clipMine)return 0;NSString*dir=str(p,n),*r=nil;
  for(NSString*t in @[@"public.svg-image",@"image/svg+xml",@"com.adobe.svg"]){NSData*d=r?nil:boardData(b,t);if(d.length)r=clipFile(dir,@"svg",d);}
#if TARGET_OS_IPHONE
  // Asked for only when it is there: the iPad may ask whoever holds it whether this is allowed.
  if(!r&&b.hasStrings){NSString*s=b.string;if(clipSvg(s))r=clipFile(dir,@"svg",[s dataUsingEncoding:NSUTF8StringEncoding]);}
  if(!r&&b.hasImages){NSData*d=boardData(b,@"public.png");if(d.length)r=clipFile(dir,@"png",d);else if(UIImage*i=b.image)if((d=UIImageJPEGRepresentation(i,.95)))r=clipFile(dir,@"jpg",d);}
#else
  if(!r){NSURL*u=[b readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}].firstObject;if(u&&[@[@"svg",@"png",@"jpg",@"jpeg",@"bmp",@"tif",@"tiff",@"gif",@"webp",@"heic",@"heif",@"avif"] containsObject:u.pathExtension.lowercaseString])r=u.path;}
  if(!r){NSString*s=[b stringForType:NSPasteboardTypeString];if(clipSvg(s))r=clipFile(dir,@"svg",[s dataUsingEncoding:NSUTF8StringEncoding]);}
  if(!r){NSData*d=boardData(b,NSPasteboardTypePNG);if(d.length)r=clipFile(dir,@"png",d);else if((d=boardData(b,NSPasteboardTypeTIFF)).length)r=clipFile(dir,@"tiff",d);}
#endif
  return r?out(r,o,m):0;}
 NSData*d=[NSData dataWithContentsOfFile:str(p,n)];if(!d.length)return 0;bool ok=true;
#if TARGET_OS_IPHONE
 [b setData:d forPasteboardType:@"public.png"];
#else
 [b clearContents];ok=[b setData:d forType:NSPasteboardTypePNG];if(NSData*t=[[NSBitmapImageRep imageRepWithData:d] TIFFRepresentation])[b setData:t forType:NSPasteboardTypeTIFF];
#endif
 clipMine=b.changeCount;return ok;}}
