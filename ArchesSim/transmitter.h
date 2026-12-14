#pragma once
#include "radio.h"
#include "mapping.h"
#include "interface.h"

namespace rx {
using namespace ui;
using radio::Device;
using sticks::Mapping;
struct Profile {
 Mapping map;
 bool acro=false;
 void save(const Device &d)const {
    NSMutableArray*values=[NSMutableArray array];
    for(auto &a:map.axis)[values addObject:@[@(a.ch),@(a.lo),@(a.mid),@(a.hi),@(a.reverse)]];
    [NSUserDefaults.standardUserDefaults setObject:@{@"axes":values,@"acro":@(acro)} forKey:str(("axes."+d.id).c_str())];
 }
 bool read(const Device &d){
    map.defaults(d);acro=false;
    auto stored=[NSUserDefaults.standardUserDefaults dictionaryForKey:str(("axes."+d.id).c_str())];
    NSArray *values=stored[@"axes"];
    if(values.count!=5)return false;
    Mapping m;
    for(int i=0;i<5;i++){
       NSArray *v=values[i];if(v.count!=5)return false;
       auto &a=m.axis[i];a.ch=[v[0] intValue];a.lo=[v[1] intValue];a.mid=[v[2] intValue];a.hi=[v[3] intValue];a.reverse=[v[4] boolValue];
    }
    if(!m.valid(d))return false;
    map=m;acro=[stored[@"acro"]boolValue];return true;
 }
};
struct Control {
 std::vector<Device> list;
 std::string selected,assigned;
 Profile draft,active;
 sticks::Wizard wizard;
 bool calibrating=false,lowSeen=false,engaged=false,activeAcro=false,offline=false;
 Text message=nil;
 Device reference;
 bool learning=false;
 void learn(){
   if(calibrating)return;
   if(learning){learning=false;message=nil;return;}
   auto d=find(selected);if(!d)return;
   reference=*d;learning=true;message=@"请保持摇杆不动，将模式拨杆从自稳切到手动。K 取消";
 }
 void guard(){lowSeen=engaged=false;}
 Device* find(const std::string &id){
    for(auto &d:list)if(d.id==id)return &d;return nullptr;
 }
 bool enabled()const{return !assigned.empty();}
 bool connected(){auto d=find(assigned);return d && active.map.valid(*d);}
 bool switched()const{return enabled() && active.map.axis[4].ch>=0;}
 void refresh(){
   list=radio::devices();
   list.erase(std::remove_if(list.begin(),list.end(),[](const Device&d){
      return std::count_if(d.channels.begin(),d.channels.end(),[](const auto&c){return c.hi-c.lo>1;})<4;
   }),list.end());
   offline=enabled()&&!connected();
   if(offline)guard();
 }
 void load(){
    refresh();auto wanted=[NSUserDefaults.standardUserDefaults stringForKey:@"rc.active"];
    if(!wanted.length)return;
    auto d=find(wanted.UTF8String);
    if(d&&active.read(*d)){assigned=d->id;activeAcro=active.acro;}
 }
 void choose(const std::string &id){
   learning=false;calibrating=false;message=nil;selected=id;
   if(auto d=find(id)){
      bool saved=draft.read(*d);
      if(saved)message=@"已载入此设备的校准数据";
   }
 }
 void open(){
    choose(connected()?assigned:list.empty()?"":list[0].id);
 }
 void monitor(){
   if(auto d=find(selected)){
      if(calibrating)wizard.observe(*d);
      if(learning && reference.channels.size()==d->channels.size()){
         double maximum=.39;int winner=-1;bool negative=false;
         for(int idx=0;idx<(int)d->channels.size();++idx){
           bool primary=false;for(int k=0;k<4;k++)if(draft.map.axis[k].ch==idx)primary=true;
           if(primary)continue;
           const auto &ch=d->channels[idx];
           double delta=(double(ch.raw)-reference.channels[idx].raw)/(double(ch.hi)-ch.lo);
           if(std::abs(delta)>maximum||(std::abs(delta)==maximum&&delta>0)){
              maximum=std::abs(delta);winner=idx;negative=delta<0;
           }
         }
         if(winner>=0){
            draft.map.assign(*d,4,winner);draft.map.axis[4].reverse=negative;
            learning=false;message=@"模式已绑定。拨回自稳应显示负值，X 反向，删除键清除";
         }
      }
   }
   else if(list.empty()){choose("");}
   else choose(list[0].id);
 }
 void clear(){
   assigned.clear();offline=false;guard();[NSUserDefaults.standardUserDefaults removeObjectForKey:@"rc.active"];
 }
 void switchChannel(int role,int delta) {
    auto d=find(selected);if(!d)return;
    int n=(int)d->channels.size(),k=draft.map.axis[role].ch;
    for(int i=0;i<=n;i++){
      k=(k+1+delta+n+1)%(n+1)-1;
      if(role==4||(k>=0&&d->channels[k].hi-d->channels[k].lo>1)){
        draft.map.assign(*d,role,k);message=nil;return;
      }
    }
 }
 void flip(int row){
    if(row<2||row>6||!find(selected)||calibrating)return;
    auto &a=draft.map.axis[row-2];if(a.ch>=0)a.reverse=!a.reverse;
 }
 void alter(int row,int delta=1) {
    if(list.empty()||calibrating||learning)return;
    if(row==0){
      int i=0,n=int(list.size());while(i<n&&list[i].id!=selected)i++;
      if(n>1)choose(list[(i+delta+n)%n].id);
      else message=@"当前仅接入一台遥控器";
    }else if(row>=2&&row<=6)switchChannel(row-2,delta);
    else if(row==7)draft.acro=!draft.acro;
 }
 // Return 1 to start RC operation, 2 to leave it, 0 to keep editing.
 int confirm(int &row){
   if(learning){learn();return 0;}
   if(!calibrating && row==9){clear();return 2;}
   auto d=find(selected);if(!d){message=@"等待 USB 遥控器";return 0;}
   if(calibrating){
      if(!wizard.confirm(*d)){
         message=wizard.step==5?@"请再次打满四角，再将油门拉低、其余回中":@"未识别到单一通道，请按提示打满并保持";
      }else if(wizard.step==6){
         auto mode=draft.map.axis[4];
         draft.map=wizard.result;
         draft.map.axis[4]=mode;
         if(!draft.map.valid(*d))draft.map.axis[4]={};
         calibrating=false;row=8;message=@"四轴校准完成。对照青绿色圆点检查双杆方向，再保存并启用";
      }else message=nil;
   }else if(row==1){
      wizard.begin();calibrating=true;message=nil;
   }else if(row==8){
      if(!draft.map.valid(*d)){message=@"四个主轴必须独立，模式通道不能重复。请重新校准";return 0;}
      active=draft;assigned=selected;active.save(*d);activeAcro=active.acro;
      [NSUserDefaults.standardUserDefaults setObject:str(assigned.c_str()) forKey:@"rc.active"];
      guard();offline=false;return 1;
   }else alter(row);
   return 0;
 }
 // The simulator starts in the air. Freeze at the starting pose until
 // throttle has been taken low, then raised deliberately.
 sim::Input poll(){
   sim::Input in{};
   auto d=find(assigned);if(!d||!active.map.valid(*d)){guard();return in;}
   auto norm=[&](int i){return active.map.value(*d,i);};
   float lift=norm(0);
   if(switched()){
     float mode=norm(4);
     if(mode>.32f)activeAcro=true;else if(mode<-.32f)activeAcro=false;
   }
   if(lift<-.86f)lowSeen=true;
   if(lowSeen && lift>-.72f)engaged=true;
   if(!engaged)return in;
   in.radio=in.analog=in.angle=true;
   in.lift=lift;in.right=norm(1);in.forward=norm(2);in.yaw=norm(3);
   return in;
 }
} tx;
constexpr int X=7,C=8,L=37;
NSRect rcBox(int i){
 if(i==8)return NSMakeRect(296,634,406,54);
 if(i==9)return NSMakeRect(718,634,424,54);
 return NSMakeRect(295,135+i*44,848,37);
}
int hit(NSPoint p){
 for(int i=0;i<10;i++)if(NSPointInRect(p,rcBox(i)))return i;
 return -1;
}
// Coordinates are in pilot space, positive up/right. Only the last
// drawing operation inverts Y for AppKit's flipped view.
struct Sticks {
 float lx=0,ly=-1,rx=0,ry=0;
};
Sticks mode2(const Mapping &m,const Device &d){
 return {m.value(d,3),m.value(d,0),m.value(d,1),m.value(d,2)};
}
void gimbal(float x,float y,float r,float dx,float dy,int c,bool small=false){
 const float a=r+(small?6:10);
 box(NSMakeRect(x-a,y-a,2*a,2*a),0x060D15,small?.58:.8,9);
 auto rim=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x-r,y-r,2*r,2*r) xRadius:4 yRadius:4];
 [color(c,.42) setStroke];rim.lineWidth=1.25;[rim stroke];
 line(x-r,y,x+r,y,white,.32,1);
 line(x,y-r,x,y+r,white,.32,1);
 float px=x+dx*r,py=y-dy*r;
 line(x,y,px,py,c,.64,small?1.6:2.5);
 dot2(px,py,small?8:11,c,.20);
 dot2(px,py,small?4.4:6,c);
 dot2(px,py,small?1.35:2,ink,.9);
}
void stickPanel(const Sticks &p,bool target,bool live){
 int tint=target?amber:live?teal:mist;
 for(int k=0;k<2;k++){
    float x=295+432*k;
    box(NSMakeRect(x,496,416,120),white,.041,11);
    gimbal(x+64,556,40,k?p.rx:p.lx,k?p.ry:p.ly,tint);
    label(k?@"右杆":@"左杆",x+135,524,19,white,NSFontWeightBold);
    label(target?@"目标位置":live?@"实时杆位":@"起始位置",x+391,524,14,tint,NSFontWeightSemibold,1);
    label(k?@"↑  低头       ↓  抬头":@"↑  加油       ↓  收油",x+135,557,16,mist);
    label(k?@"←  左滚       →  右滚":@"←  左偏航    →  右偏航",x+135,587,16,mist);
 }
}
void render(Session&s,NSSize size){
 const bool flying=s.inFlight()&&s.rc&&s.prefs.hud&&!s.g.playing&&s.g.mode!=game::Film&&s.g.crash<=0;
 if(s.page!=Radio&&!flying)return;
 [NSGraphicsContext saveGraphicsState];
 auto tf=[NSAffineTransform transform];[tf scaleXBy:size.width/W yBy:size.height/H];[tf concat];
 if(flying){
    if(auto d=tx.find(tx.assigned)){
       auto p=mode2(tx.active.map,*d);
       gimbal(361,737,29,p.lx,p.ly,teal,true);
       gimbal(1079,737,29,p.rx,p.ry,teal,true);
    }
    [NSGraphicsContext restoreGraphicsState];return;
 }
 box(NSMakeRect(0,0,W,H),0x070F17,.64);
 box(NSMakeRect(251,40,938,730),0x0E1721,.977,22);
 label(@"FPV 遥控器",295,94,34,white,NSFontWeightBold);
 label(@"美国手   /   MODE 2",515,96,18,amber,NSFontWeightSemibold);
 auto d=tx.find(tx.selected);
 cap(d?@"USB  /  HID":@"USB  /  WAITING",1141,93,16,d?teal:amber,1);
 auto choice=[&](int i,Text left,Text right){
    NSRect r=rcBox(i);bool on=i==s.choice;
    int c=on?ink:white;box(r,on?amber:white,on?1:.071,8);
    label(left,NSMinX(r)+19,NSMidY(r),17,c,NSFontWeightSemibold);
    if(right)label(right,NSMaxX(r)-19,NSMidY(r),16,c,NSFontWeightMedium,1);
 };
 if(d && tx.calibrating) {
    int i=tx.wizard.step;
    Text prompts[]={@"左杆拉到底，左右居中，右杆回中",@"左杆向上推满，左右居中，右杆回中",@"左杆拉到底并居中，右杆向右打满",@"左杆保持在底边中点，右杆向前推满",@"右杆回中，左杆沿底边推到最右",@"双杆各绕满四角，再将左杆拉到底边中点，右杆回中"};
    constexpr Sticks positions[]={{},{0,1,0,0},{0,-1,1,0},{0,-1,0,1},{1,-1,0,0},{}};
    cap(fmt(@"CALIBRATION    %02d / 06",i+1),296,163,16,amber);
    label(prompts[i],295,224,28,white,NSFontWeightBold);
    label(@"按下方金色圆点摆好双杆，保持杆位并按回车。Esc 取消",296,276,18,mist);
    for(int k=0;k<6;k++)box(NSMakeRect(296+k*142,319,133,4),k<=i?amber:white,k<=i?1:.18,2);
    int k=0;
    for(auto &a:d->channels){
       if(a.hi-a.lo<=1||k>=12)continue;
       float x=296+(k/6)*432,y=346+25*(k%6);
       float n=clamp((float(a.raw)-a.lo)/(a.hi-a.lo),0.f,1.f);
       label(str(a.name.c_str()),x,y,14);
       box(NSMakeRect(x+111,y-3,200,6),white,.14,3);
       box(NSMakeRect(x+111,y-3,200*n,6),teal,1,3);
       label(fmt(@"%d",a.raw),x+398,y,15,mist,NSFontWeightRegular,1,1,true);
       k++;
    }
    stickPanel(positions[i],true,false);
    box(rcBox(8),amber,1,8);center(i==5?@"完成校准    ↵":@"下一步    ↵",499,661,18,ink);
    center(@"取消    Esc",930,661,18);
 }else{
    Text dev=d?str(d->name.c_str()):@"等待连接";
    if(dev.length>40)dev=[[dev substringToIndex:39]stringByAppendingString:@"…"];
    choice(0,@"输入设备",dev);
    if(!d){
       label(@"用 USB 数据线直连 Mac",296,221,28,white,NSFontWeightBold);
       label(@"DJI FPV 遥控器 2 / 3",296,281,21,amber,NSFontWeightSemibold);
       label(@"开启遥控器后接线，等待系统识别摇杆。",296,318,18,mist);
       label(@"HelloRadio V14  /  EdgeTX",296,375,21,amber,NSFontWeightSemibold);
       label(@"使用数据接口，连接时选择 USB Joystick（HID），建议用 Classic。",296,412,18,mist);
       label(@"连接后按回车进入四轴校准。飞行中按 C 可重新打开此页。",296,465,17,mist);
    }else{
       choice(1,@"四轴校准",@"按打杆动作自动识别通道与方向    ↵");
       NSArray *axes=@[@"左杆  ↕    油门",@"右杆  ↔    横滚",@"右杆  ↕    俯仰",@"左杆  ↔    偏航",@"模式开关     K 学习"];
       for(int i=0;i<5;i++){
          auto a=tx.draft.map.axis[i];int r=i+2;
          bool bound=a.ch>=0&&a.ch<(int)d->channels.size();
          Text name=bound?fmt(@"%s    %@",d->channels[a.ch].name.c_str(),a.reverse?@"反向":@"正向"):i==4?@"未分配   ·   Tab 切换":@"未分配";
          choice(r,axes[i],name);
          if(!bound)continue;
          float value=tx.draft.map.value(*d,i),x=504,y=NSMidY(rcBox(r));
          int c=s.choice==r?ink:teal;
          box(NSMakeRect(x,y-3,280,6),c,.19,3);
          float a0=i==0?0:140,a1=140*(value+1);
          box(NSMakeRect(x+min(a0,a1),y-3,abs(a1-a0),6),c,1,3);
          if(i>0)line(x+140,y-8,x+140,y+8,c,.92,1.4);
          label(i?fmt(@"%+.0f",value*100):fmt(@"%.0f%%",(value+1)*50),868,y,16,c,NSFontWeightSemibold,1,1,true);
       }
       choice(7,@"起飞模式",tx.draft.map.axis[4].ch>=0?@"低位自稳  /  高位手动":tx.draft.acro?@"手动   ACRO":@"自稳   ANGLE");
    }
    stickPanel(d?mode2(tx.draft.map,*d):Sticks{},false,d!=nullptr);
    choice(8,d?@"保存并启用遥控器":@"等待 USB 摇杆",d?@"↵":nil);
    choice(9,@"使用键盘或普通手柄",nil);
 }
 Text help=tx.calibrating?@"青绿色条显示 USB 通道读数，金色圆点标出每步的目标位置":@"↑ ↓ 选择     ← → 换通道     X 反向     ↵ 确认     Esc 返回";
 center(tx.message?:help,720,727,16,tx.message?amber:mist,NSFontWeightMedium);
 [NSGraphicsContext restoreGraphicsState];
}
} // rx
