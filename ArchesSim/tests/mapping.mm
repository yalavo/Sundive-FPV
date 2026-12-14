// Synthetic HID snapshots. No device is opened by this test.
#include "../mapping.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using radio::Device;
using sticks::Mapping;
using sticks::Wizard;
using Order=std::array<int,4>;

static Device fixture(const char *name,int lo,int hi) {
    Device d{name,name,{}};
    for(auto axis:{"X","Y","Z","Rx","Ry"}) d.channels.push_back({(lo+hi)/2,lo,hi,axis});
    d.channels.push_back({0,0,1,"B7"});
    return d;
}

static void calibrate(Device d,Order ch,Order base,Order positive,Order negative) {
    Wizard w;
    w.begin();
    for(int r=0;r<4;++r) d.channels[ch[r]].raw=base[r];
    auto rest=d;
    assert(w.confirm(rest) && w.step==1);
    for(int r=0;r<4;++r) {
        auto sample=rest;
        sample.channels[ch[r]].raw=positive[r];
        sample.channels[ch[(r+1)%4]].raw+=1; // cross-axis noise
        assert(w.confirm(sample) && w.step==r+2);
        if (r<3) assert(!w.confirm(sample) && w.step==r+2); // duplicate
    }
    assert(!w.confirm(rest) && w.step==5); // missing opposite endpoints
    for(auto values:{negative,positive}) {
        for(int r=0;r<4;++r) d.channels[ch[r]].raw=values[r];
        w.observe(d);
    }
    assert(!w.confirm(d) && w.step==5); // sticks still held
    assert(w.confirm(rest) && w.step==6);
    Mapping m=w.result;
    assert(m.valid(rest) && m.axis[4].ch==-1);
    assert(m.value(rest,0)==-1);
    for(int r=0;r<4;++r){
        assert(m.axis[r].ch==ch[r]);
        assert(m.axis[r].reverse==(positive[r]<base[r]));
        if(r) assert(m.value(rest,r)==0);
        d.channels[ch[r]].raw=positive[r];
        assert(m.value(d,r)==1);
        d.channels[ch[r]].raw=negative[r];
        assert(m.value(d,r)==-1);
        d.channels[ch[r]].raw=(base[r]+positive[r])/2;
        assert(std::abs(m.value(d,r)-(r?.5f:0.f))<.01f);
    }
    m.assign(d,4,5);
    assert(m.valid(d) && m.value(d,4)==-1);
    d.channels[5].raw=1;
    assert(m.value(d,4)==1);
    m.axis[4].reverse=true;
    assert(m.value(d,4)==-1);
    m.assign(d,4,-1);
    assert(m.valid(d) && m.value(d,4)==0);
    m.assign(d,4,ch[2]);
    assert(!m.valid(d));
    w.begin();
    assert(w.step==0 && !w.result.valid(d));
}

static void rejectBadData() {
    auto d=fixture("Unconfigured",-1024,1024);
    Mapping m;
    m.defaults(d);
    assert(m.valid(d) && m.axis[0].ch==2 && m.axis[1].ch==0 && m.axis[2].ch==1 && m.axis[3].ch==3);
    m.assign(d,0,5);
    assert(!m.valid(d)); // no button throttle
    m.assign(d,0,99);
    assert(!m.valid(d) && m.value(d,0)==-1);
    m.defaults(d);
    m.axis[1].mid=m.axis[1].hi;
    assert(!m.valid(d) && m.value(d,1)==0);
    Wizard w;
    assert(w.confirm(d));
    d.channels[2].raw=3;
    assert(!w.confirm(d));
    d.channels[2].raw=1024;
    d.channels[1].raw=940;
    assert(!w.confirm(d) && w.step==1);
    d.channels[1].raw=0;
    d.id="Other";
    assert(!w.confirm(d));
    d.channels.clear();
    assert(!w.confirm(d));
    w.begin();
    assert(!w.confirm(d));
}

int main() {
    rejectBadData();
    calibrate(fixture("DJI FPV Remote Controller 2",0,2047),{2,0,1,3},
              {180,1020,1015,1024},{1912,1940,120,1916},{180,144,1894,182});
    calibrate(fixture("DJI FPV Remote Controller 3",-1024,1024),{2,0,1,3},
              {-990,4,-8,10},{995,992,1001,950},{-990,-974,-988,-998});
    // Custom EdgeTX mixer, reversed throttle/roll/yaw, with HID advertising
    // considerably more range than the transmitter actually sends.
    calibrate(fixture("EdgeTX",-32768,32767),{0,3,4,1},
              {1010,4,13,-7},{-990,-810,940,-999},{1010,900,-870,900});
    std::puts("Transmitter mapping and calibration tests passed");
}
