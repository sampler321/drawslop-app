// iPad and Mac: letters that take more than one key. Japanese, Chinese and Korean are put together first and chosen from a list, an accent waits for its letter, and a letter that is held
// gets another one in its place. The system does all of that, but it asks for the text around the caret, and that is in the app, on another thread. So what was typed since the caret was
// last put somewhere is kept here, which is all it ever changes. What is unfinished goes to the app as kind 17, what is finished as kind 13, see src/compose.blood. Main thread only.
#pragma once
static std::atomic<float>caretX{0},caretY{0},caretH{0};
API void ds_caret(float x,float y,float h){caretX=x;caretY=y;caretH=h;}
#if TARGET_OS_IPHONE || defined(DRAWSLOP_MAC)
static NSMutableString*said_;static NSString*marked_=@"";static NSRange markSel_={0,0}; // what was typed; what is being put together after it; and which of that the choices are for
static std::vector<DsEv>*later_; // where events wait while a key is being looked at: the key itself goes first
static void letter(uint32_t kind,uint32_t key,uint32_t flags=0){DsEv e={};e.kind=kind;e.key=key;e.flags=flags;e.t=nowms();if(later_)later_->push_back(e);else post(e);}
/// Letter by letter: an emoji comes in two halves, and neither of them alone is one. f(letter, where it begins)
template<class F>static void each(NSString*s,F f){for(NSUInteger i=0;i<s.length;i++){const NSUInteger at=i;uint32_t c=[s characterAtIndex:i];if(c>=0xD800&&c<0xDC00){const uint32_t d=i+1<s.length?[s characterAtIndex:i+1]:0;if(d<0xDC00||d>=0xE000)continue;c=0x10000+((c-0xD800)<<10)+(d-0xDC00);i++;}else if(c>=0xDC00&&c<0xE000)continue;f(c,at);}}
static NSMutableString*saidNow(){if(!said_)said_=[NSMutableString string];return said_;}
/// The caret went somewhere else: nobody knows what is around it there.
static void saidGone(){[saidNow() setString:@""];}
static void markGone(){if(marked_.length){marked_=@"";markSel_={0,0};letter(17,0);}}
/// Takes what stands at `r` of what was typed away again, with all after it, and gives that back: the caret is at the end.
static NSString*takeOut(NSRange r){NSMutableString*t=saidNow();if(r.location==NSNotFound||!r.length||NSMaxRange(r)>t.length)return @"";NSString*after=[t substringFromIndex:NSMaxRange(r)];each([t substringFromIndex:r.location],[](uint32_t,NSUInteger){letter(13,8);});[t deleteCharactersInRange:NSMakeRange(r.location,t.length-r.location)];return after;}
/// Finished letters. r: what they take the place of.
static void cmpPut(NSString*s,NSRange r){markGone();NSString*t=[s stringByAppendingString:takeOut(r)];each(t,[](uint32_t c,NSUInteger){if(c==10||c==13)letter(13,13);else if(c>=32&&c!=127&&(c<0xF700||c>0xF8FF))letter(13,c);});
 if([t rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet].length)saidGone();else[saidNow() appendString:t];}
/// Unfinished ones, in place of those before. sel: which of them the choices are for.
static void cmpMark(NSString*s,NSRange sel,NSRange r){if(!marked_.length&&r.location!=NSNotFound&&r.length){NSString*after=takeOut(r);if(after.length)cmpPut(after,NSMakeRange(NSNotFound,0));}if(!s.length)return markGone();
 marked_=[s copy];markSel_=NSMaxRange(sel)<=s.length?sel:NSMakeRange(s.length,0);letter(17,0);each(s,[](uint32_t c,NSUInteger at){letter(17,c,NSLocationInRange(at,markSel_)?1:0);});}
/// They are taken as they are.
static void cmpKeep(){if(!marked_.length)return;NSString*s=marked_;cmpPut(s,NSMakeRange(NSNotFound,0));}
static void cmpBack(){letter(13,8);NSMutableString*t=saidNow();if(t.length)[t deleteCharactersInRange:[t rangeOfComposedCharacterSequenceAtIndex:t.length-1].length>1&&[t characterAtIndex:t.length-1]>=0xDC00&&[t characterAtIndex:t.length-1]<0xE000?NSMakeRange(t.length-2,2):NSMakeRange(t.length-1,1)];}
/// All the system can ask about: what was typed, and after it what is being put together.
static NSString*cmpText(){return[saidNow() stringByAppendingString:marked_];}
static NSRange cmpSel(){const NSUInteger n=saidNow().length;return marked_.length?NSMakeRange(n+markSel_.location,markSel_.length):NSMakeRange(n,0);}
/// Whether these keys choose something in a list of the system's while it is there.
static bool choosing(uint32_t k){return k==27||k==13||k==9||k==32||(k>=33&&k<=40)||(k>=48&&k<=57);}
static bool walks(uint32_t k){return(k>=33&&k<=40)||k==46;}
#endif
