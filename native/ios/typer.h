// iPad: a place and a stretch in what was typed, as UITextInput wants them. They are numbers, see compose.h.
#pragma once
@interface LetterSpot:UITextPosition @property(nonatomic)NSInteger n;+(instancetype)at:(NSInteger)n; @end
@implementation LetterSpot +(instancetype)at:(NSInteger)n{LetterSpot*s=[self new];s.n=n;return s;} @end
@interface LetterSpan:UITextRange @property(nonatomic)NSRange r;+(instancetype)of:(NSRange)r; @end
@implementation LetterSpan +(instancetype)of:(NSRange)r{LetterSpan*s=[self new];s.r=r;return s;}
-(UITextPosition*)start{return[LetterSpot at:(NSInteger)self.r.location];}
-(UITextPosition*)end{return[LetterSpot at:(NSInteger)NSMaxRange(self.r)];}
-(BOOL)isEmpty{return self.r.length==0;} @end
static NSRange span(UITextRange*r){return r?((LetterSpan*)r).r:NSMakeRange(NSNotFound,0);}
