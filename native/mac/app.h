// Mac: a window for the Metal renderer of the iPad, with mouse, trackpad, pen tablet and keys, menus and file windows.
// Part of native/ios/host_ios.mm when that is built with -DDRAWSLOP_MAC. The app runs on a thread of its own; everything AppKit happens on the main one.
// For tests: DS_DATA=folder keeps the drawings there, DS_SCRIPT=file plays the lines the test host takes, in the window, and "snap FILE" saves what is in it.
#pragma once
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <Carbon/Carbon.h> // which keyboard it is, for the tests
extern "C" int blood_main(int,char**,char**);
static NSWindow*W;static std::atomic<bool>leaving_{false};static std::atomic<float>newDpi{0};
static void onMain(void(^b)(void)){if(NSThread.isMainThread)b();else dispatch_async(dispatch_get_main_queue(),b);}
static NSString*dataDir(){static NSString*d;static dispatch_once_t o;dispatch_once(&o,^{const char*e=getenv("DS_DATA");d=e&&*e?@(e):[NSHomeDirectory() stringByAppendingPathComponent:@"Drawslop"];[NSFileManager.defaultManager createDirectoryAtPath:d withIntermediateDirectories:YES attributes:nil error:nil];});return d;}
static std::atomic<int>heard{0}; // keys that went to the app, for the tests
static void say(uint32_t kind,uint32_t key=0,uint32_t flags=0){DsEv e={};if(kind==5)heard++;e.kind=kind;e.key=key;e.flags=flags;e.t=nowms();if(kind==8){e.x=cwWant;e.y=chWant;}post(e);}
static uint32_t mods(NSEventModifierFlags m){return(m&(NSEventModifierFlagControl|NSEventModifierFlagCommand)?8:0)|(m&NSEventModifierFlagShift?16:0)|(m&NSEventModifierFlagOption?32:0);}
/// The number Windows gives a key. Letters go by what the keyboard types, or by their place where it types another alphabet; the rest by their place.
static uint32_t vk(NSEvent*e){NSString*s=e.charactersIgnoringModifiers.uppercaseString;unichar c=s.length?[s characterAtIndex:0]:0;if(c>='A'&&c<='Z')return c;
 switch(e.keyCode){case 0x24:case 0x4c:return 13;case 0x30:return 9;case 0x31:return 32;case 0x33:return 8;case 0x35:return 27;case 0x75:return 46;case 0x74:return 33;case 0x79:return 34;case 0x7b:return 37;case 0x7e:return 38;case 0x7c:return 39;case 0x7d:return 40;
  case 0x7a:return 112;case 0x78:return 113;case 0x63:return 114;case 0x76:return 115;case 0x60:return 116;case 0x61:return 117;case 0x62:return 118;case 0x64:return 119;case 0x65:return 120;case 0x6d:return 121;case 0x67:return 122;case 0x6f:return 123;}
 static const char at[]="ASDFHGZXCV\0BQWERYT123465=97-80]OU[IP\0LJ\0K\0\0\0NM.";unsigned k=e.keyCode;char q=k<sizeof at-1?at[k]:0;
 // By their place: the row of numbers, which types other things in France, and the two keys right of P.
 if(q>='0'&&q<='9')return q;if(c=='[')return 219;if(c==']')return 221;if(q=='[')return 219;if(q==']')return 221;
 if(c>='0'&&c<='9')return c;NSString*b=[e charactersByApplyingModifiers:0];/* a sign that Shift turned into another one is still that key */switch(b.length?[b characterAtIndex:0]:c){case'=':case'+':return 187;case'-':return 189;case',':return 188;case'.':return 190;case';':return 186;case'/':return 191;case'`':return 192;case'\\':return 220;case'\'':return 222;}
 if(q>='A'&&q<='Z')return c>127||!c?q:0;return q=='='?187:q=='-'?189:q=='.'?190:0;}
/// What is printed on the two keys right of P. Asked when the app starts, and again whenever one is pressed.
static std::atomic<uint16_t>signs_[2];
static void signAt(CGKeyCode k){if(k!=0x21&&k!=0x1e)return;CGEventRef g=CGEventCreateKeyboardEvent(nullptr,k,true);if(!g)return;CGEventSetFlags(g,(CGEventFlags)0);NSString*s=[NSEvent eventWithCGEvent:g].charactersIgnoringModifiers.uppercaseString;CFRelease(g);if(s.length==1)signs_[k==0x1e]=[s characterAtIndex:0];}
API int64_t ds_key_name(uint32_t k,uint8_t*o,size_t n){@autoreleasepool{uint16_t c=k==219?signs_[0].load():k==221?signs_[1].load():0;return c>32&&c!=127?out([NSString stringWithCharacters:&c length:1],o,n):0;}}
/// Files the app was asked to open, several at once perhaps: it takes one a round.
static std::mutex om;static std::vector<NSString*>handed;
static void handOver(NSString*p){{std::lock_guard<std::mutex>g(om);handed.push_back(p);}say(8);}
#include "bar.h"
@interface Canvas:NSView<NSTextInputClient> -(void)keepLetters;-(void)wantsText:(bool)on; @end
@implementation Canvas{bool called,rubs,penNear;uint32_t held,penKey;NSTrackingArea*area;NSEventModifierFlags was;bool fresh;CGFloat turned;}
-(instancetype)initWithFrame:(NSRect)f{self=[super initWithFrame:f];self.wantsLayer=YES;self.layerContentsRedrawPolicy=NSViewLayerContentsRedrawNever;[self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];return self;}
-(CALayer*)makeBackingLayer{return ML=[CAMetalLayer layer];}
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(BOOL)mouseDownCanMoveWindow{return NO;}
-(void)updateTrackingAreas{[super updateTrackingAreas];if(area)[self removeTrackingArea:area];area=[[NSTrackingArea alloc]initWithRect:self.bounds options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect|NSTrackingCursorUpdate owner:self userInfo:nil];[self addTrackingArea:area];}
/// Tells the app how many pixels there are now, and how many go into a point.
-(void)sized{CGFloat s=self.window.backingScaleFactor?:2;NSSize z=self.bounds.size;float w=(float)std::round(z.width*s),h=(float)std::round(z.height*s);if(w<64||h<64)return;ML.contentsScale=s;cwWant=w;chWant=h;if(!pumped){cw=w;ch=h;dpi=(float)s;}else newDpi=(float)s;say(8);}
-(void)setFrameSize:(NSSize)n{[super setFrameSize:n];[self sized];}
-(void)viewDidChangeBackingProperties{[super viewDidChangeBackingProperties];[self sized];}
/// `k`: 1 down, 2 move, 3 up, 10 hover.
-(void)send:(NSEvent*)n kind:(uint32_t)k flag:(uint32_t)b{bool pen=n.subtype==NSEventSubtypeTabletPoint;NSPoint p=[self convertPoint:n.locationInWindow fromView:nil];float s=(float)self.window.backingScaleFactor;DsEv e={};e.kind=k;e.dev=pen?1:0;e.id=pen?7:1;e.flags=mods(n.modifierFlags)|b;e.x=(float)p.x*s;e.y=(float)p.y*s;e.p=.5f;e.t=(uint32_t)(std::max(0.,n.timestamp-t0_)*1000);
 // The tilt goes from -1 to 1, up is positive; the app takes degrees, down is positive.
 if(pen){e.p=k==10?.5f:(float)n.pressure;e.tx=(float)n.tilt.x*64;e.ty=(float)n.tilt.y*-64;e.tw=n.rotation;if(rubs)e.flags|=1;e.key=penKey;}post(e);}
-(uint32_t)button:(NSEvent*)e{return e.type==NSEventTypeRightMouseDown||e.type==NSEventTypeLeftMouseDown&&(e.modifierFlags&NSEventModifierFlagControl)?2:e.type==NSEventTypeOtherMouseDown?4:1;}
/// One button at a time: a second one while the first is down is passed over. held: 1 left, 2 right, 4 middle.
-(void)press:(NSEvent*)e{if(held)return;[self keepLetters];held=[self button:e];[self send:e kind:1 flag:held&6];}
-(void)drag:(NSEvent*)e{if(held)[self send:e kind:2 flag:held&6];}
-(void)lift:(NSEvent*)e of:(uint32_t)b{if(!(held&b))return;uint32_t f=held&6;held=0;[self send:e kind:3 flag:f];}
-(void)mouseDown:(NSEvent*)e{NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];CGFloat s=self.window.backingScaleFactor;if(!held&&barPressed(e,NSMakePoint(p.x*s,p.y*s)))return;[self press:e];}
-(void)rightMouseDown:(NSEvent*)e{[self press:e];}
// The two at the thumb are keys, with the numbers Windows has for them.
static uint32_t thumb(NSEvent*e){return e.buttonNumber==3?5:e.buttonNumber==4?6:0;}
-(void)otherMouseDown:(NSEvent*)e{if(uint32_t k=thumb(e))say(5,k,mods(e.modifierFlags));else[self press:e];}
-(void)mouseDragged:(NSEvent*)e{[self drag:e];}
-(void)rightMouseDragged:(NSEvent*)e{[self drag:e];}
-(void)otherMouseDragged:(NSEvent*)e{[self drag:e];}
-(void)mouseUp:(NSEvent*)e{[self lift:e of:3];} // Control and a click count as the right button, but the left one is let go
-(void)rightMouseUp:(NSEvent*)e{[self lift:e of:2];}
-(void)otherMouseUp:(NSEvent*)e{if(uint32_t k=thumb(e))say(6,k,mods(e.modifierFlags));else[self lift:e of:4];}
-(void)mouseMoved:(NSEvent*)e{if(!held)[self send:e kind:10 flag:0];}
-(void)mouseExited:(NSEvent*)e{if(!held)say(14);}
/// Which pen it is, so that it gets its own settings: the number of this one pen, or else nothing.
-(void)tabletProximity:(NSEvent*)e{penNear=e.enteringProximity;if(penNear){uint64_t u=e.uniqueID?:e.pointingDeviceSerialNumber;penKey=(uint32_t)u^(uint32_t)(u>>32)*16777619u;}rubs=penNear&&e.pointingDeviceType==NSPointingDeviceTypeEraser;if(!penNear&&!held)say(14);}
/// The window lost the keys or the mouse: what is down will never lift.
/// The window is not the one that is typed in any more, if only for a moment: a message of the system can do that. Keys and buttons are let go of. Letters that are being put together stay so, as
/// everywhere on a Mac: the system goes on with them afterwards. Once they were taken as they were, and stood there beside the finished ones.
-(void)letGo{if(held){held=0;DsEv e={};e.kind=11;for(uint32_t pen:{0u,1u}){e.dev=pen;e.id=pen?7:1;e.t=nowms();post(e);}}for(uint32_t k:{16u,17u,18u,0u})say(6,k);was=0;}
// A wheel zooms, as on Windows. A trackpad says how far the fingers went, so the page goes along; with Command it zooms.
-(void)scrollWheel:(NSEvent*)n{if(held)return;NSPoint p=[self convertPoint:n.locationInWindow fromView:nil];float s=(float)self.window.backingScaleFactor;DsEv e={};e.id=1;e.x=(float)p.x*s;e.y=(float)p.y*s;e.flags=mods(n.modifierFlags);e.t=nowms();
 if(!n.hasPreciseScrollingDeltas){float d=(float)(n.scrollingDeltaY?:n.scrollingDeltaX);if(!d)return;e.kind=4;e.p=std::clamp(d,-3.f,3.f);post(e);return;}
 e.kind=15;if(n.phase&NSEventPhaseBegan)e.flags|=64;if(!n.scrollingDeltaX&&!n.scrollingDeltaY)return;if(n.modifierFlags&NSEventModifierFlagCommand)e.p=(float)n.scrollingDeltaY*.01f;else{e.tx=(float)n.scrollingDeltaX*s;e.ty=(float)n.scrollingDeltaY*s;}post(e);}
-(void)pinch:(NSEvent*)n zoom:(float)z turn:(float)t{if(held)return;NSPoint p=[self convertPoint:n.locationInWindow fromView:nil];float s=(float)self.window.backingScaleFactor;DsEv e={};e.kind=15;e.id=1;e.x=(float)p.x*s;e.y=(float)p.y*s;e.p=z;e.tw=t;e.flags=mods(n.modifierFlags)|(n.phase&NSEventPhaseBegan?64:0);e.t=nowms();post(e);}
-(void)magnifyWithEvent:(NSEvent*)e{[self pinch:e zoom:logf(std::max(.2f,1+(float)e.magnification)) turn:0];}
-(void)rotateWithEvent:(NSEvent*)e{[self pinch:e zoom:0 turn:-e.rotation*(float)M_PI/180];}
-(void)smartMagnifyWithEvent:(NSEvent*)e{say(5,2015);say(6,2015);}
// Keys.
-(void)keyDown:(NSEvent*)e{signAt(e.keyCode);const uint32_t f=mods(e.modifierFlags)|(e.isARepeat?64:0),k=vk(e);
 if(!typing_||e.modifierFlags&NSEventModifierFlagCommand){if(k){say(5,k,f);if(e.modifierFlags&NSEventModifierFlagCommand)say(6,k,f&~64u);}return;} // with Command down nobody hears of keys that lift
 // While the app wants text the system looks at the key first. One that it used to put letters together, or to choose from its list, is none for the app: an arrow would move the caret away meanwhile.
 std::vector<DsEv>v;later_=&v;called=false;const bool was=marked_.length;[self interpretKeyEvents:@[e]];later_=nullptr;
 if(k&&!was&&!marked_.length&&(called||!choosing(k))){say(5,k,f);if(walks(k))saidGone();}for(const DsEv&x:v)post(x);}
-(void)keyUp:(NSEvent*)e{if(uint32_t k=vk(e))say(6,k,mods(e.modifierFlags));}
-(void)flagsChanged:(NSEvent*)e{NSEventModifierFlags now=e.modifierFlags;const struct{NSEventModifierFlags f;uint32_t k;}q[]={{NSEventModifierFlagShift,16},{NSEventModifierFlagControl|NSEventModifierFlagCommand,17},{NSEventModifierFlagOption,18}};for(auto&x:q){bool a=was&x.f,b=now&x.f;if(a!=b)say(b?5:6,x.k,mods(now));}was=now;}
// What the menu did is done: with NO for an answer the system asks the menu once more, and every one of its keys worked twice.
-(BOOL)performKeyEquivalent:(NSEvent*)e{if(self.window.firstResponder!=self||!(e.modifierFlags&NSEventModifierFlagCommand))return[super performKeyEquivalent:e];if([NSApp.mainMenu performKeyEquivalent:e])return YES;[self keyDown:e];return YES;}
// The system's side of typing, see ios/compose.h. Only while the app wants text: otherwise there is no input context, and every key is a shortcut.
-(NSTextInputContext*)inputContext{return typing_?[super inputContext]:nil;}
/// The mouse or another window comes in between: what was being put together stays as it is.
-(void)keepLetters{if(marked_.length){cmpKeep();[[super inputContext] discardMarkedText];}saidGone();}
-(void)wantsText:(bool)on{NSTextInputContext*c=[super inputContext];if(!on){markGone();[c discardMarkedText];[c deactivate];}saidGone();if(on&&self.window.isKeyWindow)[c activate];}
static NSString*bare(id t){return[t isKindOfClass:NSAttributedString.class]?[t string]:t;}
-(void)insertText:(id)t{[self insertText:t replacementRange:NSMakeRange(NSNotFound,0)];}
-(void)insertText:(id)t replacementRange:(NSRange)r{called=true;if(typing_)cmpPut(bare(t),r);}
-(void)setMarkedText:(id)t selectedRange:(NSRange)q replacementRange:(NSRange)r{called=true;if(typing_)cmpMark(bare(t),q,r);}
-(void)unmarkText{called=true;cmpKeep();}
-(BOOL)hasMarkedText{return marked_.length>0;}
-(NSRange)markedRange{return marked_.length?NSMakeRange(saidNow().length,marked_.length):NSMakeRange(NSNotFound,0);}
-(NSRange)selectedRange{return cmpSel();}
-(NSAttributedString*)attributedSubstringForProposedRange:(NSRange)r actualRange:(NSRangePointer)o{NSString*t=cmpText();if(r.location>t.length)return nil;r.length=std::min(r.length,t.length-r.location);if(o)*o=r;return r.length?[[NSAttributedString alloc]initWithString:[t substringWithRange:r]]:nil;}
-(NSArray<NSAttributedStringKey>*)validAttributesForMarkedText{return @[];}
-(NSUInteger)characterIndexForPoint:(NSPoint)p{return NSNotFound;}
/// The window with the choices stands at the caret.
-(NSRect)firstRectForCharacterRange:(NSRange)r actualRange:(NSRangePointer)o{if(o)*o=r;const CGFloat s=self.window.backingScaleFactor?:1;return[self.window convertRectToScreen:[self convertRect:NSMakeRect(caretX/s,caretY/s,2,std::max(caretH/s,16.)) toView:nil]];}
-(void)insertNewline:(id)s{letter(13,13);saidGone();}
-(void)deleteBackward:(id)s{cmpBack();}
-(void)doCommandBySelector:(SEL)s{called=true;if(s==@selector(insertNewline:)||s==@selector(deleteBackward:))((void(*)(id,SEL,id))[self methodForSelector:s])(self,s,nil);} // the others would beep
-(void)cursorUpdate:(NSEvent*)e{[cursor_ set];}
-(void)resetCursorRects{[self addCursorRect:self.bounds cursor:cursor_?:NSCursor.arrowCursor];}
// It says which line of the app's own list it is, whatever key that has: also by mouse, and when it has none.
-(void)menuKey:(NSMenuItem*)m{say(5,(uint32_t)m.tag);say(6,(uint32_t)m.tag);}
-(BOOL)validateMenuItem:(NSMenuItem*)m{return YES;}
// Files dropped on the window: all that take_file() in past.blood knows, drawings, pictures, brushes, palettes and fonts, also several at once.
-(NSArray<NSURL*>*)dropped:(id<NSDraggingInfo>)i{static NSSet*known;if(!known)known=[NSSet setWithArray:[@"slop svg png jpg jpeg jfif bmp tif tiff gif webp heic heif avif ttf otf ttc otc slopbrush abr ai brush brushset brushlibrary ase aco act gpl swatches hex pal" componentsSeparatedByString:@" "]];
 NSMutableArray*v=[NSMutableArray array];for(NSURL*u in[i.draggingPasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}])if([known containsObject:u.pathExtension.lowercaseString])[v addObject:u];return v;}
-(NSDragOperation)draggingEntered:(id<NSDraggingInfo>)i{return[self dropped:i].count?NSDragOperationCopy:NSDragOperationNone;}
-(BOOL)performDragOperation:(id<NSDraggingInfo>)i{NSArray<NSURL*>*v=[self dropped:i];for(NSURL*u in v)handOver(u.path);return v.count>0;}
@end
static Canvas*C;
API void ds_typing(uint32_t on){onMain(^{typing_=on!=0;[C wantsText:typing_];});} // where the keys are heard: between the two a letter could come in and be forgotten
/// A line of the menu shows the key it has now.
API void ds_menu(uint32_t row,uint32_t k,uint32_t f){onMain(^{NSMenuItem*i=nil;for(NSMenuItem*t in NSApp.mainMenu.itemArray)if((i=[t.submenu itemWithTag:2000+row]))break;if(!i)return;
 unichar c=k>='A'&&k<='Z'?k+32:k>='0'&&k<='9'?k:k>=112&&k<=123?NSF1FunctionKey+k-112:k==33?NSPageUpFunctionKey:k==34?NSPageDownFunctionKey:k==35?NSEndFunctionKey:k==36?NSHomeFunctionKey:k==9?9:k==186?';':k==187?'=':k==188?',':k==189?'-':k==190?'.':k==191?'/':k==192?'`':k==219?'[':k==220?'\\':k==221?']':k==222?'\'':0;
 i.keyEquivalent=c?[NSString stringWithCharacters:&c length:1]:@"";i.keyEquivalentModifierMask=NSEventModifierFlagCommand|(f&16?NSEventModifierFlagShift:0)|(f&32?NSEventModifierFlagOption:0);});}
API void ds_cursor(uint32_t k){static uint32_t l=99;if(k==l)return;l=k;onMain(^{static NSCursor*none;if(!none)none=[[NSCursor alloc]initWithImage:[[NSImage alloc]initWithSize:NSMakeSize(16,16)] hotSpot:NSZeroPoint];
 cursor_=k==1?none:k==2?NSCursor.openHandCursor:k==3?NSCursor.pointingHandCursor:k==4?NSCursor.crosshairCursor:NSCursor.arrowCursor;[W invalidateCursorRectsForView:C];if(C&&W.isKeyWindow&&NSPointInRect([C convertPoint:W.mouseLocationOutsideOfEventStream fromView:nil],C.bounds))[cursor_ set];});}
API int32_t ds_fullscreen(void){onMain(^{[W toggleFullScreen:nil];});return 1;}
static void titled(NSString*s){onMain(^{W.title=s.length?s:@"Drawslop";});}
API void ds_reveal(const uint8_t*p,size_t n){NSURL*u=[NSURL fileURLWithPath:str(p,n)];onMain(^{NSURL*t=[NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:@"com.apple.TextEdit"];if(t)[NSWorkspace.sharedWorkspace openURLs:@[u] withApplicationAtURL:t configuration:[NSWorkspaceOpenConfiguration configuration] completionHandler:nil];else[NSWorkspace.sharedWorkspace openURL:u];});}
API int32_t ds_share(const uint8_t*p,size_t n){if(!n)return 0;NSMutableArray*v=[NSMutableArray array];for(NSString*s in [str(p,n) componentsSeparatedByString:@"\n"])if(s.length)[v addObject:[NSURL fileURLWithPath:s]];onMain(^{[NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:v];});return 0;}
API int32_t ds_put(const uint8_t*,size_t,const uint8_t*,size_t){return -1;}
API int32_t ds_backup(uint32_t,const uint8_t*,size_t,const uint8_t*,size_t){return -1;}
API int64_t ds_datadir(uint8_t*o,size_t n){@autoreleasepool{return out(dataDir(),o,n);}}
// What a file brings is only painted in the round after something happened, so something does (14), as on Windows.
API int64_t ds_opened(uint8_t*o,size_t n){NSString*s=nil;{std::lock_guard<std::mutex>g(om);if(handed.empty())return 0;s=handed.front();handed.erase(handed.begin());}say(14);return out(s,o,n);}
#include "../ios/clip.h"
/// The app waits here while the window for a file is up.
API int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){@autoreleasepool{k=std::min(k,14u);if(const char*e=getenv("DS_DIALOG"))return out(@(e),o,n);static NSString*const X[]={@"slop",@"slop",@"svg",@"png",@"svg",@"png",@"slopbrush",@"slopbrush",@"pdf",@"jpg",@"ai",@"psd",@"ttf",@"ase",@"slop"};bool save=k==0||k==2||k==3||k==6||(k>=8&&k<12);size_t m=0;while(m<n&&o[m])m++;NSString*name=m?str(o,m):@"Untitled";
 __block NSString*r=nil;dispatch_semaphore_t s=dispatch_semaphore_create(0);
 onMain(^{NSSavePanel*p=save?[NSSavePanel savePanel]:[NSOpenPanel openPanel];UTType*own=[UTType typeWithFilenameExtension:X[k]];
  if(save){p.nameFieldStringValue=[name.pathExtension.lowercaseString isEqual:X[k]]?name:[name stringByAppendingPathExtension:X[k]];p.canCreateDirectories=YES;p.extensionHidden=NO;if(own)p.allowedContentTypes=@[own];}
  else if(k==5)p.allowedContentTypes=@[UTTypeImage];
  // A folder, for backups or an export.
  else if(k==14){NSOpenPanel*f=(NSOpenPanel*)p;f.canChooseFiles=NO;f.canChooseDirectories=YES;f.canCreateDirectories=YES;f.prompt=@"Choose";}
  // Brushes come as several kinds of file, .slopbrush, .brush, .brushset, .abr and .ai: the app tells them apart itself.
  else if(k==12)p.allowedContentTypes=@[UTTypeFont];
  else if(k!=7&&k!=13&&own)p.allowedContentTypes=@[own];
  [p beginSheetModalForWindow:W completionHandler:^(NSModalResponse q){if(q==NSModalResponseOK)r=p.URL.path;[W makeFirstResponder:C];dispatch_semaphore_signal(s);}];});
 dispatch_semaphore_wait(s,DISPATCH_TIME_FOREVER);return r?out(r,o,n):0;}}
API int32_t ds_open(void){@autoreleasepool{if(!gpu()){onMain(^{NSAlert*a=[NSAlert new];a.messageText=@"Drawslop could not start its graphics";a.informativeText=@"Your drawings are safe. Restart the Mac and try again. If that does not help, there is more about it in graphics.txt in the folder Drawslop.";[a runModal];exit(1);});for(;;)sleep(1000);}return 1;}}
// Tests: a script that plays in the window.
static std::mutex sm;static NSString*snapTo;static dispatch_semaphore_t snapped;
/// Where the time of a picture goes, for `stat` too: making it, waiting for the screen, for the chip, and for a picture to draw in.
static struct{int n=0,late=0,drawn=0;double work=0,tick=0,chip=0,next=0,most=0;}waits;
static void nextTold(double ms){if(!tests||ms<0)return;waits.drawn++;waits.next+=ms;waits.most=std::max(waits.most,ms);}
/// For `stat` in a script: how many pictures there were, and how long the longest pauses between two of them.
static std::mutex gapM;static std::vector<float>gapV;
static void gaps(){if(!tests)return;static double was;const double t=CACurrentMediaTime();std::lock_guard<std::mutex>g(gapM);if(was&&t-was<.4)gapV.push_back((float)((t-was)*1000));was=t;}
static void play(FILE*f){char b[600],w[400];float ms;usleep(3000000);while(fgets(b,sizeof b,f)){DsEv e={};if(sscanf(b,"wait %f",&ms)==1){usleep((useconds_t)(ms*1000));continue;}
  if(sscanf(b,"stat %399s",w)==1){static double ms_,px_;const double m=chipMs,x=chipPx;printf("STAT %s: the chip was busy for %.0f ms, %.0f million brush pixels\n",w,m-ms_,(x-px_)/1e6);{std::lock_guard<std::mutex>g(gapM);std::sort(gapV.begin(),gapV.end());if(size_t k=gapV.size())printf("GAPS %s: %zu pictures, usual %.1f ms, of ten the slowest %.1f, longest %.1f; speed %.2f\n",w,k,gapV[k/2],gapV[k*9/10],gapV[k-1],pace()/1e6);gapV.clear();}if(waits.n)printf("WAITS %s: %d rounds, %d late; each %.2f ms work (of these %.2f for one of %d pictures to draw in, longest %.2f), %.2f for the screen, %.2f for the chip\n",w,waits.n,waits.late,waits.work/waits.n,waits.drawn?waits.next/waits.drawn:0,waits.drawn,waits.most,waits.tick/waits.n,waits.chip/waits.n);waits={};fflush(stdout);ms_=m;px_=x;continue;}
  if(!strncmp(b,"anew",4)){bad=2;continue;} // as after a failed frame: all is made again, to compare with
  // A key pressed for real, through all that the system does with it: "real z 6 0" is Command Z, its place on the keyboard, and 1 for Shift, 2 for Control. Says how often the app heard it.
  {unsigned code,sh;if(sscanf(b,"real %399s %u %u",w,&code,&sh)==3){const int n=heard;NSString*c=@(w);dispatch_sync(dispatch_get_main_queue(),^{[W makeFirstResponder:C];
    [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagCommand|(sh&1?NSEventModifierFlagShift:0)|(sh&2?NSEventModifierFlagControl:0) timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:W.windowNumber context:nil characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:(unsigned short)code]];});
    usleep(300000);printf("REAL %s%s: heard %d times\n",sh&1?"Shift ":sh&2?"Control ":"",w,heard-n);fflush(stdout);continue;}}
  // Letters as an input method gives them: "mark TEXT" is still being put together, "put TEXT" is finished, "swap TEXT" takes the place of the last one, as the menu of accents does.
  {const char*p=!strncmp(b,"mark ",5)?b+5:!strncmp(b,"put ",4)?b+4:!strncmp(b,"swap ",5)?b+5:nullptr;if(p){NSString*t=[@(p) stringByTrimmingCharactersInSet:NSCharacterSet.newlineCharacterSet];const char how=*b;dispatch_sync(dispatch_get_main_queue(),^{const NSRange no=NSMakeRange(NSNotFound,0);
    if(how=='m')[C setMarkedText:t selectedRange:NSMakeRange(0,std::min<NSUInteger>(1,t.length)) replacementRange:no];else[C insertText:t replacementRange:how=='s'?NSMakeRange([C selectedRange].location-1,1):no];
    const NSRect r=[C firstRectForCharacterRange:[C selectedRange] actualRange:nil];printf("LETTERS %c: in the works %d, the choices at %.0f %.0f of the window\n",how,(int)[C markedRange].length,r.origin.x-W.frame.origin.x,NSMaxY(W.frame)-NSMaxY(r));});fflush(stdout);continue;}}
  // "elsewhere MS": for so long another small window is the one that is typed in.
  if(sscanf(b,"elsewhere %f",&ms)==1){__block NSPanel*q=nil;dispatch_sync(dispatch_get_main_queue(),^{q=[[NSPanel alloc]initWithContentRect:NSMakeRect(20,20,120,60) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];q.releasedWhenClosed=NO;[q makeKeyAndOrderFront:nil];printf("ELSEWHERE: typed in there %d, here %d\n",q.isKeyWindow,W.isKeyWindow);});
   usleep((useconds_t)(ms*1000));dispatch_sync(dispatch_get_main_queue(),^{[q close];[W makeKeyAndOrderFront:nil];[W makeFirstResponder:C];printf("BACK: typed in here %d\n",W.isKeyWindow);});fflush(stdout);continue;}
  // "source ID" switches another keyboard or input method on, "tap CODE SHIFT MS" presses a key of the computer itself so long: both only for a computer nobody sits at.
  if(sscanf(b,"source %399s",w)==1){NSString*n=@(w);dispatch_sync(dispatch_get_main_queue(),^{NSArray*v=CFBridgingRelease(TISCreateInputSourceList((__bridge CFDictionaryRef)@{(__bridge NSString*)kTISPropertyInputSourceID:n},true));OSStatus a=-1,c=-1;for(id q in v){a=TISEnableInputSource((__bridge TISInputSourceRef)q);c=TISSelectInputSource((__bridge TISInputSourceRef)q);}
    TISInputSourceRef now=TISCopyCurrentKeyboardInputSource();printf("SOURCE %s: found %lu, switched on %d, chosen %d, now %s\n",n.UTF8String,(unsigned long)v.count,(int)a,(int)c,((__bridge NSString*)TISGetInputSourceProperty(now,kTISPropertyInputSourceID)).UTF8String);CFRelease(now);});fflush(stdout);usleep(1500000);continue;}
  {unsigned code,sh,hold;if(sscanf(b,"tap %u %u %u",&code,&sh,&hold)==3){for(int down=1;down>=0;down--){CGEventRef q=CGEventCreateKeyboardEvent(nullptr,(CGKeyCode)code,down);CGEventSetFlags(q,sh?kCGEventFlagMaskShift:(CGEventFlags)0);CGEventPost(kCGHIDEventTap,q);CFRelease(q);if(!down||hold<400){usleep((down?hold:60)*1000);continue;}
    // Held, a key says so again and again.
    usleep(400000);for(unsigned t=400;t<hold;t+=60){CGEventRef r=CGEventCreateKeyboardEvent(nullptr,(CGKeyCode)code,true);CGEventSetIntegerValueField(r,kCGKeyboardEventAutorepeat,1);CGEventPost(kCGHIDEventTap,r);CFRelease(r);usleep(60000);}}usleep(150000);continue;}}
  // The mouse of the computer itself, in points from the top left of the window: "hand x y x2 y2 clicks" goes there, clicks so often (0: none) or drags to the second place. Only for a computer nobody sits at.
  {float x,y,x2,y2;int c;if(sscanf(b,"hand %f %f %f %f %d",&x,&y,&x2,&y2,&c)==5){__block NSRect now;dispatch_sync(dispatch_get_main_queue(),^{now=W.frame;now.origin.y=NSMaxY(NSScreen.screens.firstObject.frame)-NSMaxY(now);});const NSRect r=now;
    auto at=[&](CGEventType k,float px,float py,int n){CGEventRef e=CGEventCreateMouseEvent(nullptr,k,CGPointMake(r.origin.x+px,r.origin.y+py),kCGMouseButtonLeft);CGEventSetIntegerValueField(e,kCGMouseEventClickState,n);CGEventPost(kCGHIDEventTap,e);CFRelease(e);usleep(30000);};
    at(kCGEventMouseMoved,x,y,0);usleep(200000);for(int i=1;i<=c;i++){at(kCGEventLeftMouseDown,x,y,i);if(x2!=x||y2!=y)for(int k=1;k<=20;k++)at(kCGEventLeftMouseDragged,x+(x2-x)*k/20,y+(y2-y)*k/20,i);at(kCGEventLeftMouseUp,x2,y2,i);}usleep(1500000);continue;}}
  // Where the window is, for a script that moves it: from the top left of the screen.
  if(sscanf(b,"window %399s",w)==1){const char*as=w;dispatch_sync(dispatch_get_main_queue(),^{NSRect r=W.frame;printf("WINDOW %s: %.0f %.0f %.0f x %.0f, full %d, own bar %d, in use %d, title \"%s\", screen %.0f x %.0f, may toggle %d, may close %d\n",as,r.origin.x,NSMaxY(NSScreen.screens.firstObject.frame)-NSMaxY(r),r.size.width,r.size.height,(W.styleMask&NSWindowStyleMaskFullScreen)!=0,!plainBar.load(),W.isKeyWindow,W.title.UTF8String,W.screen.frame.size.width,W.screen.frame.size.height,[W validateMenuItem:[NSApp.mainMenu.itemArray[3].submenu.itemArray lastObject]],[W standardWindowButton:NSWindowCloseButton].enabled);});fflush(stdout);continue;}
  if(sscanf(b,"snap %399s",w)==1){{std::lock_guard<std::mutex>g(sm);snapTo=@(w);}dispatch_semaphore_signal(wake);dispatch_semaphore_wait(snapped,dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC));continue;}
  if(sscanf(b,"%u %u %u %u %f %f %f %u %f %f %f",&e.kind,&e.dev,&e.id,&e.flags,&e.x,&e.y,&e.p,&e.key,&e.tx,&e.ty,&e.tw)<7)continue;e.t=nowms();post(e);if(e.kind==2)usleep(4000);}
 fclose(f);printf("SCRIPT done\n");fflush(stdout);say(9);}
static void snapNow(){NSString*to;{std::lock_guard<std::mutex>g(sm);to=snapTo;snapTo=nil;}if(!to)return;bool ok=shot&&png(to,shot,false,0,0);printf("snap %s %s, window %.0f x %.0f at %.1f\n",to.UTF8String,ok?"saved":"FAILED",cw,ch,dpi);fflush(stdout);dispatch_semaphore_signal(snapped);}
API int64_t ds_peek(DsEv*o,size_t n){onlyBar=true;std::lock_guard<std::mutex>g(qm);size_t k=std::min(n,Q.size());for(size_t i=0;i<k;i++)if(Q[i].kind==8){cw=Q[i].x;ch=Q[i].y;}memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}
API int64_t ds_pump(DsEv*o,size_t n,uint32_t wait){@autoreleasepool{pumped=true;
 // Another screen with other pixels: the letters are made anew, the app notices by itself.
 if(float d=newDpi.exchange(0);d>0&&d!=dpi){finish();dpi=d;fonts();force_=true;}
 if(shown){shown=false;gaps();const double t0=CACurrentMediaTime();
  // A tick that came while this picture was made: with DS_TICK=1 the next one begins at once, without waiting for another.
  static const bool go=getenv("DS_TICK");int late=0;while(!dispatch_semaphore_wait(tick,DISPATCH_TIME_NOW))late++;if(!go||!late)dispatch_semaphore_wait(tick,dispatch_time(DISPATCH_TIME_NOW,40*NSEC_PER_MSEC));const double t1=CACurrentMediaTime();
  if(!begun&&!dispatch_semaphore_wait(inflight,dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_MSEC)))dispatch_semaphore_signal(inflight);
  if(tests){static double was;const double t2=CACurrentMediaTime();waits.n++;waits.late+=late>0;waits.work+=was?(t0-was)*1000:0;waits.tick+=(t1-t0)*1000;waits.chip+=(t2-t1)*1000;was=t2;}}
 const double from=CACurrentMediaTime();static double lull;static bool rested;
 for(;;){snapNow();{std::lock_guard<std::mutex>g(qm);if(!Q.empty()){lull=0;rested=false;while(!dispatch_semaphore_wait(wake,DISPATCH_TIME_NOW)){}size_t k=std::min(n,Q.size());for(size_t i=0;i<k;i++)if(Q[i].kind==8){cw=Q[i].x;ch=Q[i].y;}memcpy(o,Q.data(),k*sizeof(DsEv));Q.erase(Q.begin(),Q.begin()+k);return(int64_t)k;}}
  if(!wait){lull=0;rested=false;return 0;}double t=CACurrentMediaTime();if(!lull)lull=t;if(!rested&&t-lull>1.5){rested=true;@autoreleasepool{rest();}}
  if((t-from)*1000>=wait)return 0;dispatch_semaphore_wait(wake,dispatch_time(DISPATCH_TIME_NOW,(int64_t)std::max(1.,wait-(t-from)*1000)*NSEC_PER_MSEC));}}}
/// A test needs a window of just the size it asks for: macOS makes one that is larger than the screen smaller.
@interface TestWindow:NSWindow @end
@implementation TestWindow -(NSRect)constrainFrameRect:(NSRect)r toScreen:(NSScreen*)s{return r;}@end
@interface AppDelegate:NSObject<NSApplicationDelegate,NSWindowDelegate> @end
@implementation AppDelegate
-(void)menus{NSMenu*bar=[NSMenu new];auto top=[&](NSString*t){NSMenuItem*i=[bar addItemWithTitle:t action:nil keyEquivalent:@""];NSMenu*m=[[NSMenu alloc]initWithTitle:t];i.submenu=m;return m;};
 // These press the key for the app: it does the rest, also when it has to ask first.
 auto key=[&](NSMenu*m,NSString*t,NSString*k,int row,bool shift){NSMenuItem*i=[m addItemWithTitle:t action:@selector(menuKey:) keyEquivalent:k];i.tag=2000+row;i.target=C;i.keyEquivalentModifierMask=NSEventModifierFlagCommand|(shift?NSEventModifierFlagShift:0);};
 NSMenu*a=top(@"Drawslop");[a addItemWithTitle:@"About Drawslop" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];[a addItem:NSMenuItem.separatorItem];[a addItemWithTitle:@"Show Drawings Folder" action:@selector(folder:) keyEquivalent:@""].target=self;[a addItem:NSMenuItem.separatorItem];
 [a addItemWithTitle:@"Hide Drawslop" action:@selector(hide:) keyEquivalent:@"h"];[a addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"].keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagOption;[a addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];[a addItem:NSMenuItem.separatorItem];[a addItemWithTitle:@"Quit Drawslop" action:@selector(terminate:) keyEquivalent:@"q"];
 NSMenu*f=top(@"File");key(f,@"Your Drawings",@"n",34,false);key(f,@"Open…",@"o",33,false);[f addItem:NSMenuItem.separatorItem];key(f,@"Save",@"s",31,false);key(f,@"Save As…",@"s",32,true);
 NSMenu*e=top(@"Edit");key(e,@"Undo",@"z",19,false);key(e,@"Redo",@"z",20,true);[e addItem:NSMenuItem.separatorItem];key(e,@"Cut",@"x",21,false);key(e,@"Copy",@"c",22,false);key(e,@"Paste",@"v",23,false);key(e,@"Duplicate",@"d",24,false);key(e,@"Select All",@"a",25,false);[e addItem:NSMenuItem.separatorItem];key(e,@"Group",@"g",26,false);key(e,@"Ungroup",@"g",27,true);
 NSMenu*v=top(@"View");key(v,@"Whole Page",@"0",15,false);[v addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"].keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagControl;
 NSMenu*w=top(@"Window");[w addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];[w addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];[w addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];NSApp.mainMenu=bar;NSApp.windowsMenu=w;}
-(void)folder:(id)s{[NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:dataDir() isDirectory:YES]];}
-(void)applicationWillFinishLaunching:(NSNotification*)n{common();cursor_=NSCursor.arrowCursor;}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
 // It never naps: an export goes on behind other windows.
 static id busy;busy=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"drawing"];
 [NSUserDefaults.standardUserDefaults registerDefaults:@{@"NSQuitAlwaysKeepsWindows":@NO}];NSEvent.mouseCoalescingEnabled=NO;NSWindow.allowsAutomaticWindowTabbing=NO;NSApp.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
 boxStart(dataDir());NSRect r=NSScreen.mainScreen.visibleFrame;r=NSInsetRect(r,r.size.width*.06,r.size.height*.05);float w,h;const char*z=getenv("DS_SIZE");
 W=[[(getenv("DS_SCRIPT")&&z?TestWindow.class:NSWindow.class) alloc]initWithContentRect:r styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView backing:NSBackingStoreBuffered defer:NO];W.releasedWhenClosed=NO;W.title=@"Drawslop";W.delegate=self;W.contentMinSize=NSMakeSize(600,572);/* as on Windows: below that the buttons at the sides lie on each other, see room_tests.blood */W.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;W.backgroundColor=[NSColor colorWithWhite:.067 alpha:1];
 C=[[Canvas alloc]initWithFrame:((NSView*)W.contentView).bounds];W.contentView=C;barStart();if(z&&sscanf(z,"%fx%f",&w,&h)==2)[W setContentSize:NSMakeSize(w,h)];else{W.frameAutosaveName=@"Drawslop";NSSize k=((NSView*)W.contentView).frame.size,m=W.contentMinSize;if(k.width<m.width||k.height<m.height)[W setContentSize:NSMakeSize(std::max(k.width,m.width),std::max(k.height,m.height))];/* one kept from when it could be smaller */}
 ML.device=MTLCreateSystemDefaultDevice();ML.pixelFormat=PF;ML.framebufferOnly=!tests;ML.opaque=YES;ML.maximumDrawableCount=3;ML.contentsGravity=kCAGravityTopLeft;ML.backgroundColor=[NSColor colorWithWhite:.067 alpha:1].CGColor;
 // The colours of a drawing are sRGB; without this a screen that can show more would make them glaring.
 CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);ML.colorspace=cs;CGColorSpaceRelease(cs);[self menus];signAt(0x21);signAt(0x1e);[C sized];ML.drawableSize=CGSizeMake(cw,ch);
 [W makeKeyAndOrderFront:nil];[W makeFirstResponder:C];[NSApp activateIgnoringOtherApps:YES];
 CADisplayLink*l=[C displayLinkWithTarget:self selector:@selector(vsync:)];[l addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
 if(tests){snapped=dispatch_semaphore_create(0);FILE*f=fopen(getenv("DS_SCRIPT"),"r");if(!f){printf("no script\n");exit(1);}std::thread([f]{@autoreleasepool{play(f);}}).detach();}
 NSThread*t=[[NSThread alloc]initWithBlock:^{static char nm[]="drawslop";char*v[]={nm,nullptr};blood_main(1,v,*_NSGetEnviron());boxOn(false);dispatch_group_wait(onTheWay(),dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC));exit(0);}];t.stackSize=16<<20;t.qualityOfService=NSQualityOfServiceUserInteractive;[t start];}
-(void)vsync:(CADisplayLink*)l{tickOf((l.targetTimestamp-l.timestamp)*1000);dispatch_semaphore_signal(tick);}
// The app saves and ends by itself; the window stays until then.
-(BOOL)windowShouldClose:(NSWindow*)w{[C keepLetters];say(9);return NO;}
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)a{[C keepLetters];say(9);return NSTerminateLater;}
-(BOOL)applicationSupportsSecureRestorableState:(NSApplication*)a{return YES;}
-(void)application:(NSApplication*)a openURLs:(NSArray<NSURL*>*)u{for(NSURL*x in u)if(x.isFileURL)handOver(x.path);}
-(void)applicationDidBecomeActive:(NSNotification*)n{boxOn(true);}
-(void)applicationDidResignActive:(NSNotification*)n{[C letGo];boxOn(false);say(12);}
-(void)windowWillEnterFullScreen:(NSNotification*)n{setBar(true);}
-(void)windowDidFailToEnterFullScreen:(NSWindow*)w{setBar(false);}
-(void)windowWillExitFullScreen:(NSNotification*)n{setBar(false);}
-(void)windowDidFailToExitFullScreen:(NSWindow*)w{setBar(true);}
-(void)windowDidEnterFullScreen:(NSNotification*)n{if(tests){printf("FULL begun\n");fflush(stdout);}}
-(void)windowDidExitFullScreen:(NSNotification*)n{if(tests){printf("FULL ended\n");fflush(stdout);}}
-(void)windowDidResignKey:(NSNotification*)n{[C letGo];}
/// Behind other windows, minimised or on another desktop: nothing is waited for from the screen, see drawTo().
-(void)windowDidChangeOcclusionState:(NSNotification*)n{bool see=W.occlusionState&NSWindowOcclusionStateVisible;if(unseen.exchange(!see)&&see){force_=true;[C sized];}}
@end
int main(int c,const char**v){@autoreleasepool{dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{shaders();});NSApplication*a=NSApplication.sharedApplication;static AppDelegate*d;d=[AppDelegate new];a.delegate=d;[a setActivationPolicy:NSApplicationActivationPolicyRegular];[a run];}return 0;}
#include "update.h"
