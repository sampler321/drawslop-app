// iPad: what reaches the page without touching it: two fingers on a trackpad, the wheel of a mouse, and the double tap and squeeze of an Apple Pencil.
// Everything here runs on the main thread and only posts events; what they mean is decided in src/tools.blood (trackpad) and src/pencil.blood.
#pragma once
@interface Reach:NSObject<UIGestureRecognizerDelegate,UIPencilInteractionDelegate> @property(nonatomic,weak)Canvas*on; @end
@implementation Reach{NSMutableArray<UIGestureRecognizer*>*all;}
-(void)put:(UIGestureRecognizer*)g{[all addObject:g];g.delegate=self;g.cancelsTouchesInView=NO;g.delaysTouchesEnded=NO;[self.on addGestureRecognizer:g];}
-(void)start:(Canvas*)c{self.on=c;all=[NSMutableArray new];
 for(int k=0;k<2;k++){UIPanGestureRecognizer*p=[[UIPanGestureRecognizer alloc]initWithTarget:self action:k?@selector(wheel:):@selector(slide:)];p.allowedScrollTypesMask=k?UIScrollTypeMaskDiscrete:UIScrollTypeMaskContinuous;p.allowedTouchTypes=@[];[self put:p];}
 [self put:[[UIPinchGestureRecognizer alloc]initWithTarget:self action:@selector(pinch:)]];[self put:[[UIRotationGestureRecognizer alloc]initWithTarget:self action:@selector(twist:)]];
 UIPencilInteraction*i=[UIPencilInteraction new];i.delegate=self;[c addInteraction:i];}
/// Only what a trackpad or wheel says: fingers and the Pencil on the glass go to the canvas as before, whatever they do there.
-(BOOL)gestureRecognizer:(UIGestureRecognizer*)g shouldReceiveEvent:(UIEvent*)e{return e.type==([g isKindOfClass:UIPanGestureRecognizer.class]?UIEventTypeScroll:UIEventTypeTransform);}
-(BOOL)gestureRecognizer:(UIGestureRecognizer*)g shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer*)o{return YES;}
/// Whether this counts: not at the end of it, and not while a hand, the Pencil or a mouse button is on the page.
-(bool)heard:(UIGestureRecognizer*)g{return(g.state==UIGestureRecognizerStateBegan||g.state==UIGestureRecognizerStateChanged)&&!self.on.touched;}
/// Sliding, pinching and twisting begin one by one though it is the same two fingers: only the first of them counts as coming down.
-(bool)first:(UIGestureRecognizer*)g{if(g.state!=UIGestureRecognizerStateBegan)return false;for(UIGestureRecognizer*o in all)if(o!=g&&(o.state==UIGestureRecognizerStateBegan||o.state==UIGestureRecognizerStateChanged))return false;return true;}
-(DsEv)at:(UIGestureRecognizer*)g kind:(uint32_t)k{CGPoint p=[g locationInView:self.on];DsEv e={};e.kind=k;e.id=1;e.x=(float)p.x*dpi;e.y=(float)p.y*dpi;e.flags=mods(g.modifierFlags)|(k==15&&[self first:g]?64:0);e.t=nowms();return e;}
/// Two fingers that slide move the page; with Cmd or Ctrl they zoom, as on the Mac.
-(void)slide:(UIPanGestureRecognizer*)g{CGPoint d=[g translationInView:self.on];[g setTranslation:CGPointZero inView:self.on];if(![self heard:g])return;DsEv e=[self at:g kind:15];if(e.flags&8)e.p=(float)d.y*.01f;else{e.tx=(float)d.x*dpi;e.ty=(float)d.y*dpi;}post(e);}
/// A wheel: mice differ in how far one click of it is said to go, so that is kept between a small step and a good one.
-(void)wheel:(UIPanGestureRecognizer*)g{CGPoint d=[g translationInView:self.on];[g setTranslation:CGPointZero inView:self.on];float v=(float)(d.y?:d.x);if(!v||self.on.touched)return;DsEv e=[self at:g kind:4];e.p=copysignf(std::clamp(fabsf(v)/30,.25f,1.5f),v);post(e);}
-(void)pinch:(UIPinchGestureRecognizer*)g{float s=(float)g.scale;g.scale=1;if(![self heard:g])return;DsEv e=[self at:g kind:15];e.p=logf(std::clamp(s,.2f,5.f));post(e);}
-(void)twist:(UIRotationGestureRecognizer*)g{float r=(float)g.rotation;g.rotation=0;if(![self heard:g])return;DsEv e=[self at:g kind:15];e.tw=r;post(e);}
/// what: 1 double tap, 2 a squeeze began, 3 it ended, 4 it was broken off. want: what the iPad's settings say it is for, read every time because people change that. Where the tip hangs, or -1 when it is too far away to tell.
-(void)pencil:(uint32_t)what want:(UIPencilPreferredAction)w place:(const CGPoint*)p{DsEv e={};e.kind=16;e.dev=1;e.id=1;e.key=what;e.tw=(float)w;e.x=p?(float)p->x*dpi:-1;e.y=p?(float)p->y*dpi:-1;e.t=nowms();post(e);}
-(void)pencilInteractionDidTap:(UIPencilInteraction*)i{if(@available(iOS 17.5,*))return;[self pencil:1 want:UIPencilInteraction.preferredTapAction place:nil];}
-(void)pencilInteraction:(UIPencilInteraction*)i didReceiveTap:(UIPencilInteractionTap*)t API_AVAILABLE(ios(17.5)){UIPencilHoverPose*h=t.hoverPose;CGPoint p=h?h.location:CGPointZero;[self pencil:1 want:UIPencilInteraction.preferredTapAction place:h?&p:nil];}
-(void)pencilInteraction:(UIPencilInteraction*)i didReceiveSqueeze:(UIPencilInteractionSqueeze*)s API_AVAILABLE(ios(17.5)){uint32_t k=s.phase==UIPencilInteractionPhaseBegan?2:s.phase==UIPencilInteractionPhaseEnded?3:s.phase==UIPencilInteractionPhaseCancelled?4:0;if(!k)return;UIPencilHoverPose*h=s.hoverPose;CGPoint p=h?h.location:CGPointZero;[self pencil:k want:UIPencilInteraction.preferredSqueezeAction place:h?&p:nil];}
@end
