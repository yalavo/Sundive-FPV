#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#import <MetalKit/MetalKit.h>
#include "renderer.h"
#include "interface.h"
#include "sound.h"
#include "transmitter.h"
#include <bitset>

using ui::Session;
static bool smoke=false;
static NSImage *background(){
 auto path=[NSBundle.mainBundle pathForResource:@"Sunrise" ofType:@"jpg"];
 return [[NSImage alloc]initWithContentsOfFile:path];
}
@interface Pilot : NSObject<NSApplicationDelegate,NSWindowDelegate,MTKViewDelegate>{
 @public Session s;
}
-(void)key:(int)code down:(BOOL)down modifiers:(NSUInteger)mods;
-(void)select:(int)row;
-(void)activateChoice;
-(void)layout;
@end
@interface GameWindow : NSWindow
@property(weak) Pilot *pilot;
@end
@interface Canvas : NSView
@property(weak) Pilot *pilot;
@property NSImage *photo;
@end
@implementation GameWindow
-(void)sendEvent:(NSEvent*)event {
 auto type=event.type;
 if(type==NSEventTypeFlagsChanged)[self.pilot key:-1 down:NO modifiers:event.modifierFlags];
 if((type==NSEventTypeKeyDown||type==NSEventTypeKeyUp) &&
    (!(event.modifierFlags & NSEventModifierFlagCommand) || type==NSEventTypeKeyUp)){
    if(!event.isARepeat)[self.pilot key:event.keyCode down:type==NSEventTypeKeyDown modifiers:event.modifierFlags];
    return;
 }
 [super sendEvent:event];
}
@end
@implementation Canvas
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return NO;}
-(void)drawRect:(NSRect)dirty {
 auto p=self.pilot;if(!p)return;
 [NSColor.clearColor setFill];
 NSRectFillUsingOperation(dirty,NSCompositingOperationCopy);
 ui::draw(p->s,self.photo,self.bounds.size);
 rx::render(p->s,self.bounds.size);
}
-(int)item:(NSEvent*)event {
 auto p=self.pilot;if(!p||!p->s.ready())return -1;
 NSPoint q=[self convertPoint:event.locationInWindow fromView:nil];
 auto pt=NSMakePoint(q.x*ui::W/self.bounds.size.width,q.y*ui::H/self.bounds.size.height);
 if(p->s.page==ui::Radio){
    int row=rx::hit(pt);
    if(rx::tx.calibrating && row!=8 && row!=9)return -1;
    return row;
 }
 return p->s.hit(pt);
}
-(void)mouseMoved:(NSEvent*)event{
 int row=[self item:event];
 if(row>=0){[self.pilot select:row];[NSCursor.pointingHandCursor set];}else [NSCursor.arrowCursor set];
}
-(void)mouseDown:(NSEvent*)event{
 int row=[self item:event];if(row<0)return;
 [self.pilot select:row];[self.pilot activateChoice];
}
@end

namespace keys {
constexpr int A=0,S=1,D=2,F=3,H=4,V=9,B=11,W=13,R=15,T=17,O=31,P=35,Enter=36,J=38,
 Help=44,M=46,Tab=48,Space=49,Esc=53,Left=123,Right=124,Down=125,Up=126;
int site(int code){
 int numbers[]={18,19,20,21,23,22};for(int i=0;i<6;i++)if(code==numbers[i])return i;
 return -1;
}
}
@implementation Pilot {
 GameWindow *window;
 MTKView *screen;
 Canvas *hud;
 NSTimer *padTimer;
 std::bitset<128> pressed;
 bool shift,validCamera,stickMode,waitForA;
 unsigned padLatch;
 double stamp,remainder,fpsStamp;
 int frames;
 dispatch_semaphore_t slots;
 flight::Cam lastCamera;
}
-(void)applicationDidFinishLaunching:(NSNotification*)note {
 if(!smoke){radio::start();rx::tx.load();s.rc=rx::tx.enabled();s.prefs.restore();s.g.record=[NSUserDefaults.standardUserDefaults doubleForKey:@"courseBest"];}
 gpu::d=MTLCreateSystemDefaultDevice();
 if(!gpu::d){[self error:@"无法启用 Metal 图形设备。请在支持 Metal 的 Mac 上打开。"];return;}
 slots=dispatch_semaphore_create(2);
 auto bounds=NSScreen.mainScreen.visibleFrame;
 double w=std::min({1440.,bounds.size.width*.90,(bounds.size.height-50)*1.58});
 NSRect r=NSMakeRect(0,0,round(w/16)*16,round(w/16)*9);
 window=[[GameWindow alloc]initWithContentRect:r styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
 window.title=@"赤岩逐日   ·   SUNDIVE FPV";
 window.contentMinSize=NSMakeSize(832,468);
 window.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
 window.backgroundColor=NSColor.blackColor;
 window.delegate=self;window.pilot=self;window.acceptsMouseMovedEvents=YES;window.releasedWhenClosed=NO;
 window.contentView.wantsLayer=YES;
 screen=[[MTKView alloc]initWithFrame:r device:gpu::d];
 screen.autoResizeDrawable=NO;screen.paused=YES;screen.enableSetNeedsDisplay=NO;
 screen.colorPixelFormat=MTLPixelFormatBGRA8Unorm;screen.framebufferOnly=NO;
 screen.preferredFramesPerSecond=s.prefs.fast?120:60;
 auto layer=(CAMetalLayer*)screen.layer;
 auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);layer.colorspace=cs;CGColorSpaceRelease(cs);
 screen.delegate=self;
 [window.contentView addSubview:screen];
 hud=[[Canvas alloc]initWithFrame:r];hud.pilot=self;hud.photo=background();hud.wantsLayer=YES;
 hud.layer.opaque=NO;hud.layer.backgroundColor=NSColor.clearColor.CGColor;
 hud.layerContentsRedrawPolicy=NSViewLayerContentsRedrawDuringViewResize;
 [window.contentView addSubview:hud];
 [self layout];[window center];[window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
 __weak Pilot *weakSelf=self;
 padTimer=[NSTimer scheduledTimerWithTimeInterval:1./30 repeats:YES block:^(NSTimer*timer){
    Pilot *pilot=weakSelf;
    if(pilot && pilot->s.ready() && !pilot->s.inFlight() && NSApp.active)[pilot pollPad];
 }];
 dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
   @autoreleasepool{
     try{
       gpu::load(NSBundle.mainBundle.resourcePath,collision::build,^(int n){
          if(n<12)dispatch_async(dispatch_get_main_queue(),^{self->s.loading=n;self->hud.needsDisplay=YES;});
       });
       dispatch_async(dispatch_get_main_queue(),^{
           self->s.loading=12;self->hud.needsDisplay=YES;
           if(smoke)[self exercise];
       });
     }catch(const std::exception &e){
       auto msg=ui::str(e.what());dispatch_async(dispatch_get_main_queue(),^{[self error:msg];});
     }
   }
 });
}
-(void)error:(NSString*)message {
 if(smoke){fprintf(stderr,"smoke: %s\n",message.UTF8String);exit(4);}
 auto alert=[NSAlert new];alert.messageText=@"赤岩逐日无法完成加载";alert.informativeText=message;[alert runModal];[NSApp terminate:nil];
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
-(void)applicationWillTerminate:(NSNotification*)note{[padTimer invalidate];radio::stop();sound::stop();}
-(void)windowDidResize:(NSNotification*)n{[self layout];}
-(void)windowDidResignKey:(NSNotification*)n{
 if(smoke){fprintf(stderr,"Window focus lost at %.2fs; test input remains local.\n",s.g.elapsed);return;}
 pressed.reset();shift=false;
 if(s.inFlight())[self pause];
}
-(void)layout {
 NSSize q=window.contentView.bounds.size;
 double w=std::min(q.width,q.height*16/9),h=w*9/16;
 NSRect rect=NSMakeRect((q.width-w)*.5,(q.height-h)*.5,w,h);
 screen.frame=rect;hud.frame=rect;hud.needsDisplay=YES;
 int pixel=s.prefs.width();screen.drawableSize=CGSizeMake(pixel,pixel*9/16);
}
-(void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size{}
-(void)select:(int)row {if(row!=s.choice){s.choice=row;hud.needsDisplay=YES;}}
-(void)navigate:(ui::Panel)page {
 if(page==ui::Flight && rx::tx.offline){page=ui::Pause;s.offline=true;}
 if(page==ui::Radio){rx::tx.refresh();rx::tx.open();}
 s.page=page;s.choice=page==ui::Radio?1:0;s.g.paused=!s.inFlight();s.toastTime=0;
 pressed.reset();shift=false;waitForA=(padLatch&1);
 stamp=fpsStamp=CACurrentMediaTime();frames=0;remainder=0;validCamera=false;
 hud.needsDisplay=YES;screen.paused=!s.inFlight();[NSCursor.arrowCursor set];
 if(!s.inFlight() && page!=ui::Results)sound::update(0,0,0,false);
 if(page==ui::Home)sound::stop();
}
-(void)pause { [self navigate:ui::Pause]; }
-(void)begin:(game::Mode)mode place:(int)place{
 if(!smoke&&!s.prefs.muted)sound::start();
 stickMode=false;s.g.start(mode,place);s.prefs.hud=true;
 rx::tx.guard();s.rc=rx::tx.enabled();s.angle=s.rc;s.waiting=s.rc;s.low=false;
 if(s.rc && mode!=game::Film)s.g.drone.setAcro(rx::tx.activeAcro);
 [self navigate:ui::Flight];
}
-(void)showPage:(ui::Panel)p{
 s.back=s.page;[self navigate:p];
}
-(void)setting:(int)i delta:(int)step {
 auto &p=s.prefs;
 switch(i){
   case 0:p.quality=(p.quality+step+4)%4;[self layout];s.tell(ui::fmt(@"分辨率   %d × %d",p.width(),p.width()*9/16));break;
   case 1:p.lens=(p.lens+step+3)%3;s.tell(ui::fmt(@"对角视场角   %d°",p.degrees()));break;
   case 2:p.blur=!p.blur;s.tell(p.blur?@"动态模糊已开启":@"动态模糊已关闭");break;
   case 3:p.fast=!p.fast;screen.preferredFramesPerSecond=p.fast?120:60;s.tell(p.fast?@"目标帧率   120":@"目标帧率   60");break;
   case 4:p.muted=!p.muted;if(p.muted)sound::stop();else if(!s.front()&&!smoke)sound::start();
          s.tell(p.muted?@"声音已关闭":@"声音已开启");break;
   default:return;
 }
 if(!smoke)p.persist();hud.needsDisplay=YES;
}
-(void)activateChoice {
 using namespace ui;
 if(!s.ready())return;
 int i=s.choice;
 switch(s.page){
   case Radio:{
      if(rx::tx.calibrating && i==9){rx::tx.calibrating=false;rx::tx.message=nil;s.choice=1;hud.needsDisplay=YES;break;}
      int result=rx::tx.confirm(s.choice);
      if(result){
        s.rc=rx::tx.enabled();s.offline=rx::tx.offline;
        s.angle=s.rc;s.waiting=s.rc;s.low=false;stickMode=false;
        if(s.g.mode!=game::Film)s.g.drone.setAcro(s.rc&&rx::tx.activeAcro);
        [self navigate:s.back];
      }
      hud.needsDisplay=YES;break;
   }
   case Home:
    if(i<3)[self begin:(game::Mode)i place:5];
    else [self showPage:i==3?Help:i==4?SettingsPage:Radio];break;
   case Flight:break;
   case SettingsPage:
    if(i<5)[self setting:i delta:1];else [self navigate:s.back];break;
   case Help:[self navigate:s.back];break;
   case Pause:
    if(!i)[self navigate:Flight];
    else if(i==1)[self begin:s.g.mode place:s.g.place];
    else if(i==2||i==3)[self showPage:i==2?Help:SettingsPage];
    else [self navigate:Home];break;
   case Results:
    if(!i)[self begin:Race place:5];
    else if(i==1&&s.g.replay())[self navigate:Flight];
    else [self navigate:Home];break;
 }
}
-(void)key:(int)code down:(BOOL)down modifiers:(NSUInteger)mods {
 using namespace keys;
 shift=(mods & NSEventModifierFlagShift)!=0;
 if(code<0||code>=128||!s.ready())return;
 pressed.set(code,down);
 if(!down)return;
 if(s.page==ui::Radio){
   auto &tx=rx::tx;
   if(code==Esc||code==rx::C){
     if(tx.learning){tx.learn();}
     else if(tx.calibrating){tx.calibrating=false;tx.message=nil;s.choice=1;}
     else [self navigate:s.back];
   }else if(code==Enter||code==Space){
     if(tx.calibrating)s.choice=8;
     [self activateChoice];
   }else if(!tx.calibrating){
     if(code==40){s.choice=6;tx.learn();}
     else if(tx.learning)return;
     else if(code==51 && s.choice==6){tx.draft.map.axis[4]={};tx.message=nil;}
     else if(code==rx::X)tx.flip(s.choice);
     else if(code==Left||code==Right)tx.alter(s.choice,code==Left?-1:1);
     else if(code==Up||code==Down||code==Tab)s.choice=(s.choice+(code==Up?9:1))%10;
   }
   hud.needsDisplay=YES;return;
 }
 if(code==rx::C&&(s.page==ui::Home||s.page==ui::Pause||s.inFlight())){
   [self showPage:ui::Radio];return;
 }
 if(code==Esc){
   if(s.inFlight()){
     if(s.g.playing){s.g.playing=false;validCamera=false;}
     else [self pause];
   }else if(s.page==ui::Pause)[self navigate:ui::Flight];
   else if(s.page==ui::Results)[self navigate:ui::Home];
   else if(s.page!=ui::Home)[self navigate:s.back];
   return;
 }
 if(s.page==ui::Help){if(code==Enter||code==Space||code==Help)[self navigate:s.back];return;}
 if(code==O){
   if(s.page==ui::SettingsPage)[self navigate:s.back];
   else if(s.page!=ui::Results)[self showPage:ui::SettingsPage];
   return;
 }
 if(code==Help && s.page!=ui::SettingsPage&&s.page!=ui::Results){[self showPage:ui::Help];return;}
 if(code==M||code==B||code==F||code==P||code==T){
   [self setting:code==P?0:code==F?1:code==B?2:code==T?3:4 delta:shift?-1:1];return;
 }
 if(!s.inFlight()){
   if(code==Enter||code==Space)[self activateChoice];
   else if(code==Up||code==Down||code==Tab){
     int n=s.items();[self select:((s.choice>=n?0:s.choice)+n+(code==Up?-1:1))%n];
   }else if(s.page==ui::SettingsPage&&(code==Left||code==Right))[self setting:s.choice delta:code==Left?-1:1];
   else if(s.page==ui::Home&&site(code)>=0)[self begin:game::Free place:site(code)];
   return;
 }
 auto &g=s.g;
 if(code==H){s.prefs.hud=!s.prefs.hud;s.toastTime=0;return;}
 if(code==J){if(!g.replay())s.tell(@"先手动飞行一段再回放");validCamera=false;return;}
 if(g.playing||g.finished)return;
 if(code==Tab||code==rx::L){
   if(s.rc){
     if(rx::tx.switched()){s.tell(@"请用已绑定的模式开关切换");return;}
     rx::tx.activeAcro=code==Tab?!rx::tx.activeAcro:false;
     if(g.mode!=game::Film)g.drone.setAcro(rx::tx.activeAcro);
     s.tell(rx::tx.activeAcro?@"ACRO  ·  手动模式":@"ANGLE  ·  自稳模式");return;
   }
   if(code==rx::L){
     if(g.mode==game::Film)g.takeover();
     s.angle=!s.angle||g.drone.acro;g.drone.setAcro(false);
   }else g.acro();
   s.tell(g.drone.acro?@"ACRO  ·  手动模式":s.angle?@"ANGLE  ·  自稳模式":@"辅助飞行  ·  松杆悬停");return;
 }
 if(code==V){[self begin:game::Film place:5];return;}
 if(code==R){
   if(shift)[self begin:g.mode place:g.place];
   else if(g.crash<=0){rx::tx.guard();g.respawn();validCamera=false;if(g.mode==game::Race&&g.started)s.tell(@"已返回检查点     +2.00 秒");}
   return;
 }
 int index=site(code);
 if(index>=0){
   if(g.mode==game::Free)[self begin:game::Free place:index];
   else if(g.mode==game::Film){
     g.film=std::max(0.,game::gates[index].time-2.35);validCamera=false;s.tell(ui::str(game::gates[index].name));
   }else s.tell(@"计时中不能跳过赛门");
 }
}
-(sim::Input)pollPad {
 using namespace keys;
 auto &tx=rx::tx;
 if(!smoke){
   tx.refresh();bool dirty=s.detected!=!tx.list.empty()||s.offline!=tx.offline;
   s.detected=!tx.list.empty();s.offline=tx.offline;
   if(dirty)hud.needsDisplay=YES;
   if(s.page==ui::Radio){tx.monitor();hud.needsDisplay=YES;return {};}
   if(tx.enabled()){
     s.pad=false;
     if(!s.inFlight())return {};
     if(tx.offline){[self pause];return {};}
     auto input=tx.poll();
     s.waiting=!tx.engaged;s.low=tx.lowSeen;s.angle=true;
     if(s.g.mode==game::Film&&(input.radio||pressed[Space]))s.g.takeover();
     if(s.g.mode!=game::Film)s.g.drone.setAcro(tx.activeAcro);
     input.brake=pressed[Space];input.boost=shift;
     return input;
   }
 }
 GCExtendedGamepad *gp=smoke?nil:GCController.controllers.firstObject.extendedGamepad;
 bool had=s.pad;s.pad=gp!=nil;
 if(had!=s.pad){
    hud.needsDisplay=YES;
    if(!gp){stickMode=false;padLatch=0;waitForA=false;if(s.inFlight())[self pause];}
 }
 sim::Input in{};
 if(gp) {
   unsigned flags=gp.buttonA.pressed|(gp.buttonB.pressed<<1)|(gp.buttonX.pressed<<2)|
     (gp.buttonY.pressed<<3)|(gp.buttonMenu.pressed<<4)|(gp.dpad.up.pressed<<5)|
     (gp.dpad.down.pressed<<6)|(gp.dpad.left.pressed<<7)|(gp.dpad.right.pressed<<8);
   unsigned taps=flags&~padLatch;padLatch=flags;
   if(!(flags&1))waitForA=false;
   int cmds[]={Enter,Esc,R,Tab,Esc,Up,Down,Left,Right};
   for(int i=0;i<9;i++)if(taps&(1u<<i)){
      if(s.inFlight()&&(i==0||i>=5))continue;
      [self key:cmds[i] down:YES modifiers:0];[self key:cmds[i] down:NO modifiers:0];break;
   }
   if(s.inFlight()){
     auto dead=[](float x){return std::abs(x)<.095f?0.f:x;};
     in.forward=dead(gp.rightThumbstick.yAxis.value);
     in.right=dead(gp.rightThumbstick.xAxis.value);
     in.lift=dead(gp.leftThumbstick.yAxis.value);in.yaw=dead(gp.leftThumbstick.xAxis.value);
     in.boost=gp.rightTrigger.value>.32f;in.brake=gp.buttonA.pressed&&!waitForA;
     if(game::Game::moving(in)||in.brake||in.boost)stickMode=true;
   }
 }
 sim::Input kb{};
 kb.forward=int(pressed[W])-int(pressed[S]);kb.right=int(pressed[D])-int(pressed[A]);
 kb.lift=int(pressed[Up])-int(pressed[Down]);kb.yaw=int(pressed[Right])-int(pressed[Left]);
 kb.boost=shift;kb.brake=pressed[Space];
 if(game::Game::moving(kb)||kb.brake||kb.boost)stickMode=false;
 in.analog=stickMode;
 auto result=stickMode?in:kb;result.angle=s.angle;return result;
}
-(void)drawInMTKView:(MTKView*)view {
 @autoreleasepool {
 if(!s.ready()||!s.inFlight())return;
 auto in=[self pollPad];if(!s.inFlight())return;
 auto&g=s.g;
 double t=CACurrentMediaTime(),dt=std::clamp(t-stamp,0.,.10);stamp=t;
 s.toastTime-=dt;
 remainder+=dt;
 while(remainder>=game::Step){
    double was=g.notice;auto prevCue=g.cue;bool replaying=g.playing;
    bool hold=s.rc&&s.waiting&&g.mode!=game::Film&&!g.playing&&g.crash<=0;
    if(!hold)g.tick(in);
    remainder-=game::Step;
    bool changed=g.cue!=prevCue || g.notice>was;
    if(changed && g.cue==game::Restart && s.rc){rx::tx.guard();s.waiting=true;s.low=false;}
    if((changed&&g.cue==game::Restart)||replaying!=g.playing)validCamera=false;
    if(changed&&!s.prefs.muted&&!smoke) {
      if(g.cue==game::Impact||g.cue==game::Boundary)sound::crash();
      if(g.cue==game::GatePass)sound::gate();
      if(g.cue==game::Finish)sound::finish();
    }
 }
 auto sample=g.sample();
 bool running=g.crash<=0&&(!g.finished||g.playing) && (!s.rc||!s.waiting||g.mode==game::Film||g.playing);
 sound::update(running?sample.throttle:0,running?world::len(sample.speed):0,
   -sample.cam.r.y,!s.prefs.muted&&!smoke);
 if(g.finished&&!g.playing){
   if(g.personalBest&&!smoke)[NSUserDefaults.standardUserDefaults setDouble:g.record forKey:@"courseBest"];
   [self navigate:ui::Results];return;
 }
 if(dispatch_semaphore_wait(slots,DISPATCH_TIME_NOW))return;
 auto target=view.currentDrawable;
 if(!target){dispatch_semaphore_signal(slots);return;}
 int w=s.prefs.width();
 if(target.texture.width!=w||target.texture.height!=w*9/16){
   dispatch_semaphore_signal(slots);[self layout];return;
 }
 try {
   auto cam=sample.cam;
   auto cmd=gpu::encode(cam,validCamera?lastCamera:cam,t,dt,w,s.prefs.degrees(),s.prefs.blur,target);
   validCamera=true;lastCamera=cam;
   dispatch_semaphore_t guard=slots;
   [cmd addCompletedHandler:^(id<MTLCommandBuffer>b){
     if(b.error)NSLog(@"Sundive GPU: %@",b.error);
     dispatch_semaphore_signal(guard);
   }];
   [cmd commit];
   frames++;
   if(t-fpsStamp>=.65){
     s.fps=frames/(t-fpsStamp);fpsStamp=t;frames=0;
     if(smoke)fprintf(stderr,"Frame: %.1f fps, input %.1f, time %.2f, distance %.2fm, z %.2f, passes %d, collisions %d\n",s.fps,in.forward,g.elapsed,g.distance,g.drone.pos.z,g.punches,g.crashes);
   }
   hud.needsDisplay=YES;
 }catch(const std::exception&e){
   dispatch_semaphore_signal(slots);[self pause];[self error:ui::str(e.what())];
 }
 }
}
// A short integration check drives only this application's own key handlers.
// Never post system events, change player defaults or play audio during tests.
-(void)exercise {
 [self key:rx::C down:YES modifiers:0];
 if(s.page!=ui::Radio)[self error:@"Radio panel failed"];
 [self key:keys::Esc down:YES modifiers:0];
 if(s.page!=ui::Home)[self error:@"Radio return failed"];
 [self select:0];[self key:keys::Enter down:YES modifiers:0];[self key:keys::Enter down:NO modifiers:0];
 [self key:rx::L down:YES modifiers:0];
 if(!s.angle)[self error:@"Angle selection failed"];
 [self key:keys::Tab down:YES modifiers:0];if(!s.g.drone.acro)[self error:@"Acro failed"];
 [self key:keys::Tab down:YES modifiers:0];[self key:rx::L down:YES modifiers:0];
 if(s.angle||s.g.drone.acro)[self error:@"Assist return failed"];
 [self key:keys::W down:YES modifiers:0];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
   auto &v=self->s;
   fprintf(stderr,"Live %.1f fps, %.1f m, %d passed at %d px\n",v.fps,v.g.distance,v.g.punches,v.prefs.width());
   if(v.g.punches!=1||v.fps<1||v.g.crashes)[self error:@"Free flight input or drawable failed"];
   [self key:keys::W down:NO modifiers:0];
   [self key:keys::Esc down:YES modifiers:0];if(v.page!=ui::Pause)[self error:@"Pause failed"];
   [self key:keys::Esc down:YES modifiers:0];[self key:keys::P down:YES modifiers:0];
   [self key:keys::V down:YES modifiers:0];[self key:23 down:YES modifiers:0];
   dispatch_after(dispatch_time(DISPATCH_TIME_NOW,1300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
     auto&v=self->s;
     if(v.g.mode!=game::Film||v.g.film<31||v.fps<1)[self error:@"Film jump failed"];
     fprintf(stderr,"Live %.1f fps at %d px, film %.2fs\n",v.fps,v.prefs.width(),v.g.film);
     [self key:keys::Space down:YES modifiers:0];
     dispatch_after(dispatch_time(DISPATCH_TIME_NOW,250*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
       if(self->s.g.mode!=game::Free)[self error:@"Takeover failed"];
       fprintf(stderr,"Window smoke passed\n");[NSApp terminate:nil];
     });
   });
 });
}
@end
#include "tests/preview.h"
#ifdef SUNDIVE_SHOW
#include "Show/record.h"
#endif
static void menus(){
 NSMenu *bar=[NSMenu new],*file=[NSMenu new];
 auto first=[NSMenuItem new];[bar addItem:first];first.submenu=file;
 [file addItemWithTitle:@"隐藏赤岩逐日" action:@selector(hide:) keyEquivalent:@"h"];
 [file addItemWithTitle:@"退出赤岩逐日" action:@selector(terminate:) keyEquivalent:@"q"];
 auto view=[[NSMenu alloc]initWithTitle:@"显示"];auto second=[NSMenuItem new];[bar addItem:second];second.submenu=view;
 auto full=[view addItemWithTitle:@"切换全屏" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
 full.keyEquivalentModifierMask=NSEventModifierFlagControl|NSEventModifierFlagCommand;
 [view addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
 [view addItemWithTitle:@"关闭窗口" action:@selector(performClose:) keyEquivalent:@"w"];
 NSApp.mainMenu=bar;
}
int main(int argc,char **argv){
 @autoreleasepool{
#ifdef SUNDIVE_SHOW
   if(argc==3&&!strcmp(argv[1],"--show-mix"))return show::capture(argv[2],show::Mix);
   if(argc==3&&!strcmp(argv[1],"--show-stills"))return show::capture(argv[2],show::Stills);
   if(argc==3&&!strcmp(argv[1],"--show-video"))return show::capture(argv[2],show::Video);
#endif
   [NSApplication sharedApplication];
   if(argc==3&&!strcmp(argv[1],"--preview"))return renderPreviews(ui::str(argv[2]));
   smoke=argc==2&&!strcmp(argv[1],"--smoke");
   [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
   menus();
   Pilot *__attribute__((objc_precise_lifetime)) pilot=[Pilot new];
   NSApp.delegate=pilot;[NSApp run];
   return 0;
 }
}
