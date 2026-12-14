#pragma once
#include "../interface.h"
#include <array>
namespace show {
using namespace ui;
constexpr int pink=0xFF7DA9,ice=0x60DCFF,gold=0xFFCF64,cream=0xF4F8FC,slate=0xA9BDCC;
constexpr int pane=858,mid=969;
struct Trace {
   sim::Input u;
   float speed,agl;
};
struct FlightData {
    int frame=-1,passed=0,latest=-1000,gate=-1;
    std::deque<Trace> trail;
    void add(const game::Game& g,sim::Input u) {
        trail.push_back({u,3.6f*world::len(g.drone.vel),collision::heightAGL(g.drone.pos)});
        if(trail.size()>90)trail.pop_front();
    }
};
void outline(float x,float y,float w,float h,float r,int c,float a,float thickness) {
    auto path=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r];
    [color(c,a) setStroke];path.lineWidth=thickness;[path stroke];
}
void gradient(NSRect r,int c1,int c2,float angle=90,float radius=0){
    auto gr=[[NSGradient alloc]initWithStartingColor:color(c1) endingColor:color(c2)];
    [gr drawInBezierPath:[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] angle:angle];
}
void glow(float x,float y,float r,int c,float amp) {
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    auto gr=[[NSGradient alloc]initWithStartingColor:color(c,amp) endingColor:color(c,0.)];
    CGContextSaveGState(ctx);[gr drawFromCenter:NSMakePoint(x,y) radius:0 toCenter:NSMakePoint(x,y) radius:r options:0];CGContextRestoreGState(ctx);
}
void gimbal(float x,float y,bool left,const std::deque<Trace>& samples) {
   int c=left?pink:ice;
   auto point=[&](sim::Input u) {
      return NSMakePoint(x+79*(left?u.yaw:u.right),y-79*(left?u.lift:u.forward));
   };
   gradient(NSMakeRect(x-100,y-100,200,200),0x394958,0x182431,90,27);
   outline(x-100,y-100,200,200,27,white,.19,1.4);
   gradient(NSMakeRect(x-96,y-96,192,192),0x101823,0x293744,90,24);
   box(NSMakeRect(x-87,y-87,174,174),0x080F18,1,16);
   outline(x-87,y-87,174,174,16,c,.39,1.5);
   circle(x,y,64,c,.12,1.4);circle(x,y,35,c,.10,1.2);
   for(int i=-3;i<=3;i++){
      float p=19.75*i;
      line(x+p,y-79,x+p,y+79,white,i==0?.33:.072,i==0?1.5:1.);
      line(x-79,y+p,x+79,y+p,white,i==0?.33:.072,i==0?1.5:1.);
      if(i) {
        line(x+p,y-3,x+p,y+3,white,.48,1.2);
        line(x-3,y+p,x+3,y+p,white,.48,1.2);
      }
   }
   for(float a:{-1.f,1.f})for(float b:{-1.f,1.f}){
      float u=x+85*a,v=y+85*b;
      dot2(u,v,4,0x000409);circle(u,v,4,white,.28,1.1);
      line(u-1.5,v-1.5,u+1.5,v+1.5,white,.45,1.1);
   }
   auto p=point(samples.back().u);
   int n=(int)samples.size(),first=std::max(0,n-22);
   for(int i=first+1;i<n;++i){
      auto a=point(samples[i-1].u),b=point(samples[i].u);
      float t=float(i-first)/(n-first);
      line(a.x,a.y,b.x,b.y,c,t*.8,2+4*t);
   }
   glow(p.x,p.y,38,c,.3);
   line(x,y,p.x,p.y,0x050910,.93,8);
   line(x,y,p.x,p.y,c,.80,4);
   dot2(p.x,p.y+3,16,0x030610,.73);
   dot2(p.x,p.y,15,c);circle(p.x,p.y,15,white,.63,1.25);
   dot2(p.x,p.y,10,0x162332);circle(p.x,p.y,7,c,.86,2);
   dot2(p.x,p.y,3.5,cream);
}
void axis(float x,float y,Text name,float value,Text minus,Text plus,int c) {
    bool unipolar=minus==nil;
    int pct=std::lround(value*100);
    label(name,x,y,25,cream,NSFontWeightSemibold);
    if(!unipolar&&pct!=0)label(pct<0?minus:plus,x+196,y,21,c,NSFontWeightSemibold,1);
    label(fmt(@"%d%%",std::abs(pct)),x+286,y,25,cream,NSFontWeightBold,1,1,true);
    float start=unipolar?0:143,finish=unipolar?286*value:143+143*value;
    box(NSMakeRect(x,y+23,286,5),white,.16,2.5);
    box(NSMakeRect(x+std::min(start,finish),y+23,std::abs(finish-start),5),c,1,2.5);
    if(!unipolar)line(x+143,y+20,x+143,y+31,white,.8,2);
    dot2(x+finish,y+25.5,4,c);
}
void telemetry(float x, bool speed,const std::deque<Trace>& trace){
    float n=speed?trace.back().speed:trace.back().agl;
    label(speed?@"速度":@"离地高度",x,911,23,slate,NSFontWeightSemibold,.5);
    label(speed?fmt(@"%.0f",n):fmt(@"%.1f",n),x,968,57,cream,NSFontWeightBold,.5,1,true,-1.2);
    cap(speed?@"KM/H":@"M",x,1018,18,gold,.5);
    auto val=[&](int i){return std::clamp((speed?trace[i].speed/80:trace[i].agl/35),0.f,1.f);};
    float last=0;
    for(int i=0;i<(int)trace.size();++i) {
       float a=x+90+(i-(int)trace.size()+1)*2, b=1055-16*val(i);
       if(i)line(a-2,last,a,b,gold,.13+.76f*i/trace.size(),2.4);
       last=b;
    }
    dot2(x+90,last,3,gold,.9);
}
void quad(float x,float y) {
   for(int sx:{-1,1})for(int sy:{-1,1}){
      int c=sx<0?pink:ice;
      line(x,y,x+sx*23,y+sy*18,cream,.84,4);
      circle(x+sx*23,y+sy*18,10,c,1,3.4);
      dot2(x+sx*23,y+sy*18,3.3,c);
   }
   box(NSMakeRect(x-9,y-19,18,38),cream,1,5);
   box(NSMakeRect(x-6,y-15,12,9),ink,1,2);
}
void bottom(const FlightData &f){
    auto u=f.trail.back().u;
    gradient(NSMakeRect(0,pane,1920,1080-pane),0x172330,0x080F19);
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);CGContextClipToRect(ctx,NSMakeRect(0,pane,1920,1080-pane));
    glow(700,mid,360,pink,.090);glow(1220,mid,360,ice,.105);
    CGContextRestoreGState(ctx);
    line(0,pane,1920,pane,white,.36,1.5);
    line(0,pane,1920*(f.frame+1)/1200.,pane,gold,.99,3.5);
    for(int k:{0,1}){
        bool left=k==0;
        float x=left?293:1341;
        int c=left?pink:ice;
        telemetry(left?133:1787,left,f.trail);
        line(left?258:1662,897,left?258:1662,1042,white,.17,1.5);
        label(left?@"左杆":@"右杆",x,902,27,c,NSFontWeightBold);
        cap(left?@"LEFT":@"RIGHT",x+73,904,17,c,0,.9);
        if(left){
            axis(x,955,@"油门",.5f*(1+u.lift),nil,nil,c);
            axis(x,1020,@"偏航",u.yaw,@"左",@"右",c);
        }else{
            axis(x,955,@"俯仰",u.forward,@"后",@"前",c);
            axis(x,1020,@"横滚",u.right,@"左",@"右",c);
        }
        gimbal(left?728:1192,mid,left,f.trail);
    }
    quad(960,923);
    cap(@"MODE 2",960,987,26,white,.5);
    center(@"美国手",960,1028,23,slate,NSFontWeightSemibold);
}
void top(const FlightData &f,const game::Game &g){
    shade(NSMakeRect(0,0,1920,170),0x050C16,.70,0,90);
    for(int k=0;k<3;++k)line(57+14*k,74,72+14*k,46,gold,1,9);
    label(@"赤岩逐日  FPV",124,60,32,white,NSFontWeightHeavy);
    line(350,44,350,77,white,.47,2);
    int gate=game::nearest(g.drone.pos);
    label(str(game::gates[gate].name),381,61,28,white,NSFontWeightSemibold);
    int t=(f.frame+1)*100/60;
    label(fmt(@"00:%02d.%02d",t/100,t%100),1864,60,33,white,NSFontWeightBold,1,1,true);
    dot2(1674,60,8,0xFF4B52);
    box(NSMakeRect(1453,38,177,44),gold,.98,7);
    center(g.drone.acro?@"手动  ACRO":@"自稳  ANGLE",1541,60,24,ink);
    // The small sight remains fixed to the optical axis through each roll.
    for(int c:{0x101624,cream}) {
        float w=c==cream?2.6:5,a=c==cream?.93:.43;
        for(int m:{-1,1}){
            line(960+m*34,429,960+m*15,429,c,a,w);
            line(960+m*15,429,960+m*9,435,c,a,w);
        }
        dot2(960,429,w*.87,c,a);
    }
    // Cumulative gate count, with the simulator's exact crossing event.
    double dt=(f.frame-f.latest)/60.;
    float alpha=std::clamp(float(std::min(dt*12.,(1.10-dt)*5.)),0.f,1.f);
    if(alpha>0){
        auto ctx=NSGraphicsContext.currentContext.CGContext;
        CGContextSaveGState(ctx);CGContextSetAlpha(ctx,alpha);
        float y=100+(1.-alpha)*16;
        box(NSMakeRect(815,y-26,290,52),0x080F19,.82,26);
        line(840,y-1,847,y+7,teal,1,3.5);line(847,y+7,861,y-8,teal,1,3.5);
        label(fmt(@"穿越成功   %02d / 05",f.passed),878,y,24,cream,NSFontWeightBold);
        CGContextRestoreGState(ctx);
    }
    if(f.frame>=1104) {
       float a=std::clamp((f.frame-1104)/19.f,0.f,1.f);
       shade(NSMakeRect(0,565,1920,293),0x050B12,0,.74f*a,90);
       float y=778+16*(1-a);
       line(60,y-37,60,y+39,gold,a,5);
       label(@"GPT-6.3 Astra Ultra",85,y-20,37,cream,NSFontWeightHeavy,0,a);
       label(@"自主生成",86,y+25,24,gold,NSFontWeightBold,0,a,false,3);
    }
}
} // namespace show
