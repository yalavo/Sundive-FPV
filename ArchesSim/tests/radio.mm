// clang++ -std=c++17 -fobjc-arc -O2 tests/radio.mm -framework IOKit -framework CoreFoundation -o /private/tmp/test-radio
#include "../radio.h"
#include <cassert>
#include <cstdio>

// Synthetic channel metadata only. Does not inject events or create any
// virtual input device on the machine running the tests.
static void checkProfile(unsigned axes,int low,int high) {
    using namespace radio;
    std::vector<hid::Input> inputs;
    auto add=[&](unsigned page,unsigned usage,int lo,int hi) {
        auto name=hid::label(page,usage);
        assert(!name.empty());
        inputs.push_back({page,usage,0,unsigned(inputs.size()),nullptr,{0,lo,hi,name}});
    };
    for(unsigned i=24;i>0;--i) add(kHIDPage_Button,i,0,1);
    for(unsigned i=axes;i>0;--i) add(kHIDPage_GenericDesktop,kHIDUsage_GD_X+i-1,low,high);
    hid::orderInputs(inputs);
    Device d;
    unsigned i=0;
    assert(hid::sample(inputs,d,[&](IOHIDElementRef,CFIndex &raw) {
        raw=(i++%2) ? high+1 : low-1;
        return true;
    }));
    assert(d.channels.size()==axes+24 && d.channels[axes].name=="B1" && d.channels.back().name=="B24");
    assert(d.channels[0].name=="X" && d.channels[3].name=="Rx");
    assert(d.channels[0].raw==low && d.channels[1].raw==high);
    assert(d.channels.back().raw==((axes+23)%2));
    i=0;
    assert(!hid::sample(inputs,d,[&](IOHIDElementRef,CFIndex &raw) {
        raw=high;
        return ++i!=3;
    }));
    assert(d.channels.empty());
}

int main() {
    using namespace radio;
    checkProfile(6,-1024,1024);
    checkProfile(5,-660,660);
    checkProfile(8,0,2047);
    assert(hid::djiName(0x1020)=="DJI FPV Remote Controller 2");
    assert(hid::djiName(0x1021)=="DJI FPV Remote Controller 3");
    assert(hid::djiName(0).empty());
    assert(hid::label(kHIDPage_GenericDesktop,kHIDUsage_GD_X)=="X");
    assert(hid::label(kHIDPage_GenericDesktop,kHIDUsage_GD_Rz)=="Rz");
    assert(hid::label(kHIDPage_Simulation,kHIDUsage_Sim_Throttle)=="Throttle");
    assert(hid::label(kHIDPage_Button,12)=="B12");
    assert(hid::label(kHIDPage_KeyboardOrKeypad,4).empty());
    assert(hid::label(kHIDPage_GenericDesktop,kHIDUsage_GD_Mouse).empty());
    for(int i=0;i<2;++i) {
        start();
        start();
        if(!hid::manager) {
            std::fprintf(stderr,"Failed to open HID manager\n");
            return 1;
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,.35,false);
        auto list=devices();
        std::printf("USB joystick/flight devices: %zu\n",list.size());
        std::string last;
        for(auto &d:list) {
            assert(!d.name.empty() && d.id>last && !d.channels.empty());
            last=d.id;
            bool buttons=false;
            for(auto &c:d.channels) {
                assert(c.hi>c.lo && c.raw>=c.lo && c.raw<=c.hi && !c.name.empty());
                if(c.name[0]=='B' && c.name.size()>1 && c.name[1]>='0' && c.name[1]<='9') buttons=true;
                else assert(!buttons);
            }
            std::printf("Input channels: %zu\n",d.channels.size());
        }
        stop();
        stop();
        assert(devices().empty());
    }
    std::puts("Radio tests passed");
}
