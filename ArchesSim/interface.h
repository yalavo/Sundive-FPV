#pragma once
#import <AppKit/AppKit.h>
#include "game.h"

namespace ui {
using namespace game;
constexpr float W=1440,H=810;
constexpr int widths[]={1280,1920,2560,3840};
constexpr int optics[]={125,140,155};
constexpr int amber=0xFFCA61,white=0xFFFDF6,ink=0x10171F,mist=0xD4DDE2,teal=0x80F8DA;
struct Settings {
 int quality=2,lens=2;
 bool blur=true, fast=false, muted=false, hud=true;
 int width() const{return widths[quality];}
 int degrees() const{return optics[lens];}
 void restore(){
   auto d=NSUserDefaults.standardUserDefaults;
   if(![d boolForKey:@"prefs"])return;
   quality=clamp((int)[d integerForKey:@"quality"],0,3);lens=clamp((int)[d integerForKey:@"lens"],0,2);
   blur=[d boolForKey:@"motion"]; fast=[d boolForKey:@"fast"]; muted=[d boolForKey:@"mute"];
 }
 void persist() const{
   auto d=NSUserDefaults.standardUserDefaults;
   [d setBool:YES forKey:@"prefs"];[d setInteger:quality forKey:@"quality"];[d setInteger:lens forKey:@"lens"];
   [d setBool:blur forKey:@"motion"];[d setBool:fast forKey:@"fast"];[d setBool:muted forKey:@"mute"];
 }
};
enum Panel { Home,Flight,Pause,SettingsPage,Help,Results,Radio };
struct Session {
 Game g;
 Settings prefs;
 Panel page=Home,back=Home;
 int choice=0,loading=0;
 bool pad=false,rc=false,angle=false,waiting=false,low=false,detected=false,offline=false;
 double fps=0;
 NSString *toast=nil;
 double toastTime=0;
 bool ready()const{return loading>=12;}
 bool inFlight()const{return page==Flight;}
 bool front()const{return page==Home||((page==SettingsPage||page==Help||page==Radio)&&back==Home);}
 int items()const{
   switch(page){case Home:return 6;case Radio:return 10;case Pause:return 5;case Results:return 3;
     case SettingsPage:return 6;case Help:return 1;default:return 0;}
 }
 NSRect bounds(int row) const {
   if(page==Home){
     if(row==5)return NSMakeRect(395,711,157,54);
     if(row==3)return NSMakeRect(82,711,162,54);
     if(row==4)return NSMakeRect(254,711,148,54);
     return NSMakeRect(88,340+100*row,467,84);
   }
   if(page==Help)return NSMakeRect(892,651,196,54);
   if(page==SettingsPage)return NSMakeRect(403,223+74*row,634,61);
   if(page==Pause)return NSMakeRect(455,254+76*row,530,63);
   return NSMakeRect(463,403+73*row,514,60);
 }
 int hit(NSPoint p) const {
   for(int i=0;i<items();i++)if(NSPointInRect(p,bounds(i)))return i;
   return -1;
 }
 void tell(NSString *s){toast=s;toastTime=1.6;}
};
NSColor *color(int v,float alpha=1) {
 return [NSColor colorWithSRGBRed:((v>>16)&255)/255. green:((v>>8)&255)/255. blue:(v&255)/255. alpha:alpha];
}
void box(NSRect r,int c,float a=1,float radius=0){
 [color(c,a) setFill];[[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] fill];
}
void line(float x,float y,float x2,float y2,int c=white,float a=1,float w=1){
 auto p=[NSBezierPath bezierPath];[p moveToPoint:{x,y}];[p lineToPoint:{x2,y2}];
 [color(c,a) setStroke];p.lineWidth=w;p.lineCapStyle=NSLineCapStyleRound;[p stroke];
}
void dot2(float x,float y,float r,int c,float a=1){
 [color(c,a) setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)]fill];
}
void circle(float x,float y,float r,int c,float a=1,float w=2){
 auto p=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)];
 [color(c,a)setStroke];p.lineWidth=w;[p stroke];
}
void shade(NSRect r,int c,float a,float b,CGFloat angle){
 auto gradient=[[NSGradient alloc]initWithStartingColor:color(c,a) endingColor:color(c,b)];
 [gradient drawInRect:r angle:angle];
}
using Text=NSString*;
Text str(const char*s){return [NSString stringWithUTF8String:s];}
Text fmt(Text format,...){
 va_list args;va_start(args,format);Text v=[[NSString alloc]initWithFormat:format arguments:args];va_end(args);return v;
}
Text clockText(double t){
 int centis=int(t*100+.0001);
 return fmt(@"%02d:%02d.%02d",centis/6000,centis/100%60,centis%100);
}
void label(Text s,float x,float y,float size,int c=white,CGFloat weight=NSFontWeightMedium,
           float align=0,float a=1,bool mono=false,float track=0){
 NSFont* font=mono?[NSFont monospacedSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
 auto attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:color(c,a),NSKernAttributeName:@(track)};
 auto sz=[s sizeWithAttributes:attrs];
 [s drawAtPoint:NSMakePoint(round(x-align*sz.width),round(y-sz.height*.5)) withAttributes:attrs];
}
void cap(Text s,float x,float y,float size=14,int c=white,float align=0,float a=1){
 label(s,x,y,size,c,NSFontWeightSemibold,align,a,true,1.25);
}
void center(Text s,float x,float y,float size,int c=white,CGFloat w=NSFontWeightBold){
 label(s,x,y,size,c,w,.5);
}
void arrow(float x,float y,float d,int c,float alpha=1){
 line(x-d,y,x+d,y,c,alpha,2.3);line(x+d*.26,y-d*.72,x+d,y,c,alpha,2.3);line(x+d*.26,y+d*.72,x+d,y,c,alpha,2.3);
}
void btnIcon(int type,float x,float y,int c){
 if(type==0){
  for(float sx:{-1.f,1.f})for(float sy:{-1.f,1.f}){
    circle(x+sx*9,y+sy*9,7,c,1,2.2);
    line(x+sx*2,y+sy*2,x+sx*9,y+sy*9,c,1,2.4);
  }
  dot2(x,y,4,c);
 }else if(type==1){
    circle(x,y+2,14,c,1,2.2);line(x-4,y-16,x+4,y-16,c,1,2.8);
    line(x,y-1,x+6,y-6,c,1,2.4);dot2(x,y+1,2.5,c);
    line(x+11,y-9,x+14,y-12,c,1,2.2);
 }else{
    circle(x,y,16,c,1,2.1);auto p=[NSBezierPath bezierPath];[p moveToPoint:{x-4,y-7}];[p lineToPoint:{x+8,y}];[p lineToPoint:{x-4,y+7}];[p closePath];[color(c)setFill];[p fill];
 }
}
void key(float x,float y,float w,Text s,int c=white){
 box(NSMakeRect(x,y-15,w,30),c,.12,6);center(s,x+w*.5,y,15,c,NSFontWeightSemibold);
}
void home(Session &s, NSImage *photo){
 box(NSMakeRect(0,0,W,H),ink);
 [photo drawInRect:NSMakeRect(173,-12,1483,834) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
 box(NSMakeRect(0,0,175,H),0x080F16);
 shade(NSMakeRect(173,0,788,H),0x080F16,1,0,0);
 shade(NSMakeRect(0,0,813,H),0x080F16,.83,0,0);
 shade(NSMakeRect(0,H-150,W,150),0x0A111B,0,.78,90);
 for(int i=0;i<3;i++)line(92+i*11,74,105+i*11,51,amber,1-.22*i,6.5);
 cap(@"SUNDIVE    /    FPV",147,63,17);
 label(@"赤岩逐日",82,177,86,white,NSFontWeightBlack,0,1,false,4);
 cap(@"A R C H E S    /    U T A H",92,256,15,amber);
 if(s.ready()){
   NSArray *names=@[@"自由飞行",@"六门计时",@"电影航线"];
   NSArray *desc=@[@"从精致拱门起飞，探索整片峡谷",
                    s.g.record>0?fmt(@"个人最佳   %@",clockText(s.g.record)):@"依次穿越六座石拱，挑战最快用时",
                    @"沿原片飞行 84 秒，随时接管"];
   for(int i=0;i<3;i++){
     NSRect r=s.bounds(i);bool on=s.choice==i;int c=on?ink:white;float x=r.origin.x,y=NSMidY(r);
     box(r,on?amber:0x101924,on?1:.78,12);
     btnIcon(i,x+44,y,c);
     label(names[i],x+86,y-13,23,c,NSFontWeightBold);
     label(desc[i],x+86,y+16,15,c,NSFontWeightMedium,0,on?.80:.72);
     arrow(NSMaxX(r)-39,y,10,c,on?1:.65);
   }
   if(s.page==Home&&s.choice>2)box(s.bounds(s.choice),amber,.32,10);
   key(89,738,34,@"?");label(@"操控指南",134,738,16);
   key(257,738,34,@"O");label(@"设置",304,738,16);
   key(410,738,34,@"C");label(@"遥控器",456,738,16);
   if(s.rc||s.detected)label(s.offline?@"遥控器已断开":s.rc?@"USB 遥控器已启用":@"发现 USB 摇杆    按 C 校准",1365,63,18,s.offline?amber:teal,NSFontWeightBold,1);
   label(s.pad?@"手柄已连接    A  确认":@"↑ ↓  选择      ↵  确认",1366,738,16,white,NSFontWeightMedium,1,.9);
 }else{
   Text status=s.loading<2?@"正在构建砂岩地貌":s.loading<3?@"正在生成雪山与天空":s.loading<4?@"正在准备碰撞检测":@"正在计算峡谷光照";
   label(status,90,513,22);cap(fmt(@"%02d%%",int(s.loading*100/12)),552,513,17,amber,1);
   box(NSMakeRect(90,550,462,4),white,.24,2);
   box(NSMakeRect(90,550,462*s.loading/12.,4),amber,1,2);
 }
}
void panel(Session &s) {
 auto&g=s.g;
 box(NSMakeRect(0,0,W,H),0x070F17,.58);
 bool help=s.page==Help,opts=s.page==SettingsPage,done=s.page==Results;
 NSRect r=help?NSMakeRect(302,69,836,672):opts?NSMakeRect(362,96,716,620):NSMakeRect(415,109,610,591);
 box(r,0x101923,.964,22);
 if(help){
   cap(@"PILOT  /  02",350,124,15,amber);
   label(@"操控指南",350,174,36,white,NSFontWeightBold);
   NSArray *keys=@[@"W  /  S",@"A  /  D",@"←  /  →",@"↑  /  ↓",@"Shift",@"空格",@"Tab"];
   NSArray *easy=@[@"前进 / 后退",@"左移 / 右移",@"向左 / 向右转向",@"上升 / 下降",@"加速",@"刹停并回正",@"切换为手动模式"];
   NSArray *manual=@[@"俯冲 / 抬头",@"向左 / 向右横滚",@"偏航",@"增减油门，松开保持",@"提高角速度",@"按住回正，恢复悬停油门",@"切换为辅助模式"];
   label(@"键盘",352,234,17,mist);label(@"辅助飞行",542,234,17,amber);label(@"手动  ACRO",817,234,17,amber);
   for(int i=0;i<7;i++){
     float y=277+37*i;key(352,y,100,keys[i]);label(easy[i],542,y,17);label(manual[i],817,y,17);
   }
   line(352,531,1087,531,white,.15);
   label(@"美国手  Mode 2    左杆油门和偏航，右杆俯仰和横滚。手柄 A 刹停，RT 加速。",350,562,17);
   label(@"自由飞行按 1–6 换起点。计时赛按 R 回到检查点，Shift + R 重赛。",350,599,17);
   label(@"C 校准遥控器     L 自稳     Tab 手动     V 电影航线     空格接管",350,636,17);
   label(@"J 回放    H 仪表    M 静音    Esc 暂停",350,683,16,mist);
   box(s.bounds(0),amber,1,9);center(@"返回    ↵",990,678,18,ink);
   return;
 }
 if(opts){
   cap(@"PREFERENCES",404,145,15,amber);label(@"飞行设置",402,188,32,white,NSFontWeightBold);
 }else if(done){
   cap(g.personalBest?@"PERSONAL BEST":@"COURSE CLEAR",720,163,15,amber,.5);
   center(g.personalBest?@"刷新个人最佳":@"六门全部通过",720,211,32);
   label(clockText(g.elapsed),720,278,54,amber,NSFontWeightBold,.5,1,true);
   center(fmt(@"%.0f m 飞程     %.0f km/h 极速      %d 次重置",g.distance,g.top*3.6,g.crashes),720,345,17,mist,NSFontWeightMedium);
 }else{
   cap(@"ON HOLD",720,158,15,amber,.5);
   center(@"已暂停",720,205,35);
 }
 NSArray *names=opts?@[@"渲染分辨率    P",@"对角视场角    F",@"动态模糊    B",@"目标帧率    T",@"声音    M",@"返回"]:
    done?@[@"再次挑战",@"回放最后 10 秒",@"返回主菜单"]:@[@"继续飞行",@"重新开始",@"操控指南",@"飞行设置",@"返回主菜单"];
 NSArray *values=@[fmt(@"%d × %d",s.prefs.width(),s.prefs.width()*9/16),fmt(@"%d°",s.prefs.degrees()),
                  s.prefs.blur?@"开":@"关",s.prefs.fast?@"120 fps":@"60 fps",s.prefs.muted?@"关":@"开",@"↵"];
 for(int i=0;i<s.items();i++){
    auto rr=s.bounds(i);bool on=i==s.choice;int c=on?ink:white;
    box(rr,on?amber:white,on?1:.065,10);
    label(names[i],rr.origin.x+25,NSMidY(rr),19,c,NSFontWeightSemibold);
    if(opts)label(values[i],NSMaxX(rr)-25,NSMidY(rr),18,c,NSFontWeightSemibold,1);
    else if(on)arrow(NSMaxX(rr)-34,NSMidY(rr),9,c);
 }
 if(opts)center(@"← → 调整    ·    Esc 返回    ·    帧率受显示器刷新率与场景负载影响",720,675,15,mist,NSFontWeightRegular);
 else if(!done)center(s.offline?@"遥控器已断开，请重连或按 C 切换输入":@"Esc 继续    ·    C 遥控器    ·    回车确认",720,660,15,s.offline?amber:mist,NSFontWeightRegular);
}

// Match the film's stereographic lens, including the roll and pitch of the view.
struct Projection {
 Cam view;
 float k;
 bool show(V point,NSPoint& pos)const {
   V d=point-view.o;
   float z=dot(d,view.f),denom=k*max(.001f,len(d)+z);
   pos.x=W*.5+W*dot(d,view.r)/denom;
   pos.y=H*.5-W*dot(d,view.u)/denom;
   return z>0 && pos.x>0 && pos.x<W && pos.y>0 && pos.y<H;
 }
};
void guidance(const Game&g,Projection proj){
 if(g.next>5||g.guide.points.empty())return;
 V pos=proj.view.o;
 const auto&gate=gates[g.next];float d=len(gate.center-pos);
 int close=g.guide.closest(pos);
 const auto&pts=g.guide.points;int n=(int)pts.size();
 int lead=min(n-1,close+6);
 V aim=pts[lead];
 // Guide a missed approach back to the entry side before targeting the centre.
 bool missed=dot(pos-gate.center,gate.normal)>0 && close>=n-3;
 if(missed)aim=gate.center-gate.normal*14;
 for(int i=min(n-1,close+34);i>=close;i--){
    NSPoint p;
    if(!proj.show(pts[i],p)||p.y<92||p.y>H-112)continue;
    float dist=len(pts[i]-pos);if(dist<3)continue;
    float r=clamp(63.f/(dist+1.f),2.1f,5.5f);
    float alpha=clamp(1.12f-dist/73,.15f,.91f);
    dot2(p.x,p.y,r+1.6,ink,alpha*.62f);
    dot2(p.x,p.y,r,i==lead?white:amber,alpha);
 }
 NSPoint gateCtr;
 if(!missed && proj.show(gate.center,gateCtr) && d>2 && d<180){
    auto p=[NSBezierPath bezierPath];bool open=false;
    for(int i=0;i<=120;i++){
      float a=2*M_PI*i/120;
      auto v=gate.center+gate.side()*(gate.halfWidth*cosf(a))+V{0,gate.halfHeight*sinf(a),0};
      NSPoint q;
      if(!proj.show(v,q)||i%30>=22){open=false;continue;}
      if(open)[p lineToPoint:q];else [p moveToPoint:q];
      open=true;
    }
    p.lineWidth=6;[color(ink,.30)setStroke];[p stroke];
    p.lineWidth=3;[color(amber,.93)setStroke];[p stroke];
 }
 NSPoint marker;
 bool ahead=proj.show(aim,marker);
 if(!ahead||marker.x<110||marker.x>W-110||marker.y<139||marker.y>H-152){
    V offset=aim-pos;
    float x=dot(offset,proj.view.r),y=-dot(offset,proj.view.u);
    if(x*x+y*y<.0001)x=1;
    float angle=atan2f(y,x);
    float factor=1/max(abs(x)/562.f,abs(y)/238.f);
    float a=W/2+x*factor,b=H/2+y*factor;
    dot2(a,b,22,ink,.75);
    for(int sign:{-1,1})line(a+10*cosf(angle),b+10*sinf(angle),a+13*cosf(angle+sign*2.41f),b+13*sinf(angle+sign*2.41f),amber,1,3.4);
 }
 if(missed){
    if(ahead){circle(marker.x,marker.y,18,ink,.60,6);circle(marker.x,marker.y,18,amber,1,3);dot2(marker.x,marker.y,4,amber);}
    center(@"请先回到金色标记，再从入口侧穿门",720,168,18,amber);
 }
}
void hud(Session &s) {
 auto&g=s.g;
 auto fr=g.sample();
 if(g.crash>0){
   box(NSMakeRect(0,0,W,H),0x951E06,clamp(float(g.crash-.39)*1.62f,0.f,.45f));
   box(NSMakeRect(548,365,344,80),ink,.85,15);
   center(g.cue==Boundary?@"已到达场景边界":g.mode==Race?@"碰撞     +2.00 秒":@"碰撞 · 正在复位",720,405,24,white);
   return;
 }
 if(!s.prefs.hud&&s.toastTime<=0)return;
 if(s.prefs.hud) {
    float speed=len(fr.speed)*3.6f, alt=collision::heightAGL(fr.cam.o);
    bool film=g.mode==Film,trial=g.mode==Race;
    shade(NSMakeRect(0,0,W,134),0x060C13,.65,0,90);
    shade(NSMakeRect(0,H-168,W,168),0x060C13,0,.80,90);
    if(!g.playing && trial)guidance(g,{fr.cam,gpu::lensFactor(s.prefs.degrees())});
    // Flight mode and current location.
    Text mode=g.playing?@"回放  ×0.5":film?@"电影航线":g.drone.acro?@"手动  M":s.angle?@"自稳  A":@"辅助飞行";
    int stateC=g.playing?teal:g.drone.acro?0xFF9768:amber;
    box(NSMakeRect(49,41,116,38),stateC,1,7);
    center(mode,107,60,17,ink);
    Text area=trial&&g.next<6?fmt(@"%02d / 06     %@",g.next+1,str(gates[g.next].name)):
       str(gates[nearest(fr.cam.o)].name);
    label(area,184,60,20,white,NSFontWeightBold);
    if(trial&&g.next<6&&!g.playing){
      label(fmt(@"距门 %.0f m",len(fr.cam.o-gates[g.next].center)),50,110,18,white);
    }
    if(!film&&!g.playing){
      int hd=int(round(atan2f(fr.cam.f.x,fr.cam.f.z)*180/M_PI)+360)%360;
      for(int i=-7;i<=7;i++){
        float x=720+18*i-3.6*(hd%5);
        if(abs(x-720)<34)continue;
        line(x,51,x,51+((hd/5+i)%3==0?13:6),white,1-abs(x-720)*.0059,1.6);
      }
      label(fmt(@"%03d°",hd),720,58,19,white,NSFontWeightBold,.5,1,true);
      float x=720,y=405;
      for(int c:{ink,white}){
        float w=c==ink?4:2;
        float a=c==ink?.42:.91;
        for(int side:{-1,1}){
          line(x+side*13,y,x+side*30,y,c,a,w);
          line(x+side*13,y,x+side*7,y+5,c,a,w);
        }
        dot2(x,y,w*.72,c,a);
      }
    }
    double timer=g.playing?g.playhead/120.:film?g.film:g.elapsed;
    Text value=clockText(timer);
    label(value,1387,58,26,white,NSFontWeightBold,1,1,true);
    if(trial && !g.playing){
      for(int i=0;i<6;i++)box(NSMakeRect(1248+i*24,86,19,4),i<g.next?amber:white,i<g.next?1:.42,2);
    }else if(!film&&!g.playing)label(fmt(@"已穿越 %d 次",g.punches),1387,95,15,white,NSFontWeightRegular,1,.9);
    if(s.prefs.muted)cap(@"MUTE",1153,59,14,amber,1);
    if(s.rc)cap(@"USB  /  MODE 2",1153,87,13,teal,1);
    cap(@"KM/H",51,707,13,mist);
    label(fmt(@"%.0f",speed),48,752,42,white,NSFontWeightBold,0,1,true);
    line(155,710,155,769,white,.32);
    cap(@"AGL  /  M",184,707,13,mist);
    label(fmt(alt<99.95?@"%.1f":@"%.0f",alt),182,752,42,alt<2?amber:white,NSFontWeightBold,0,1,true);
    cap(fmt(@"THR   %02d%%",int(fr.throttle*100+.5)),1390,710,15,white,1);
    for(int i=0;i<24;i++)box(NSMakeRect(1154+i*10,740,7,21),i<roundf(fr.throttle*24)?stateC:white,i<roundf(fr.throttle*24)?1:.26,1.7);
    if(g.playing||film){
       float t=g.playing?g.playhead/g.history.size():g.film/84.;
       box(NSMakeRect(460,757,520,4),white,.34,2);
       box(NSMakeRect(460,757,520*clamp(t,0.f,1.f),4),stateC,1,2);
       center(g.playing?@"J  结束回放，继续飞行":s.rc?@"油门先拉低，再推高接管     ·     1–6 跳转航段":@"按空格接管飞行     ·     数字键 1–6 跳转航段",720,724,17,white,NSFontWeightSemibold);
    }else if(s.rc && s.waiting){
       center(s.low?@"缓慢上推左杆     ·     水平悬停约 40%":@"左杆拉到底，右杆回中",720,723,20,amber);
       center(@"C 校准遥控器    ·    Tab 切换手动和自稳    ·    空格回正",720,758,16,mist,NSFontWeightMedium);
    }else if(!g.started){
       Text launchTip=(g.drone.acro||s.angle)?@"轻点 W 俯冲     ·     ↑ ↓ 调整油门     ·     空格回正":
         trial?@"按 W 开始计时     ·     沿金色光点依次穿门":@"按 W 穿过拱门     ·     方向键转向和升降";
       if(s.pad)launchTip=g.drone.acro?@"左杆控制油门和偏航     ·     右杆控制俯仰和横滚":@"右杆移动     ·     左杆升降和转向     ·     按住 A 刹停";
       center(launchTip,720,723,20);
       center(trial?@"R 返回检查点并加罚 2 秒     ·     Esc 暂停":@"1–6 切换起点     ·     空格刹停     ·     Esc 暂停",720,758,16,mist,NSFontWeightMedium);
    }else {
       cap(fmt(@"%.0f M     /     %.0f FPS",g.distance,s.fps),720,756,14,white,.5,.87);
       if(g.drone.acro)center(@"空格  ·  刹停回正",720,720,17);
    }
    if(margin(fr.cam.o)<90)center(@"接近场景边缘，请掉头",720,184,20,amber);
 }
 Text msg=nil;
 if(s.toastTime>0)msg=s.toast;
 else if(g.notice>0&&s.prefs.hud&&!g.playing) {
   if(g.cue==GatePass&&g.passed>=0)msg=fmt(@"已穿过  %@",str(gates[g.passed].name));
   if(g.cue==Handoff)msg=@"已接管飞行";
   if(g.cue==Restart)msg=g.mode==Race?@"已返回检查点":@"已复位";
 }
 if(msg){box(NSMakeRect(559,107,322,44),ink,.82,10);center(msg,720,129,18,white);}
}
void draw(Session &s,NSImage *photo,NSSize size){
 [NSGraphicsContext saveGraphicsState];
 auto tf=[NSAffineTransform transform];[tf scaleXBy:size.width/W yBy:size.height/H];[tf concat];
 if(s.front())home(s,photo);
 if(s.inFlight())hud(s);
 else if(s.page!=Home&&s.page!=Radio)panel(s);
 [NSGraphicsContext restoreGraphicsState];
}
} // ui
