#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/hid/IOHIDUsageTables.h>
#include <algorithm>
#include <climits>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

namespace radio {
struct Channel { int raw,lo,hi; std::string name; };
struct Device { std::string name,id; std::vector<Channel> channels; };

namespace hid {
constexpr int djiVendor=0x2ca3;
struct Usage { int page, usage; };
constexpr Usage classes[]={
    {kHIDPage_GenericDesktop,kHIDUsage_GD_Joystick},
    {kHIDPage_GenericDesktop,kHIDUsage_GD_GamePad},
    {kHIDPage_GenericDesktop,kHIDUsage_GD_MultiAxisController},
    {kHIDPage_Simulation,kHIDUsage_Sim_FlightSimulationDevice},
    {kHIDPage_Simulation,kHIDUsage_Sim_AirplaneSimulationDevice},
    {kHIDPage_Simulation,kHIDUsage_Sim_HelicopterSimulationDevice},
    {kHIDPage_Simulation,kHIDUsage_Sim_FlightControlStick},
    {kHIDPage_Simulation,kHIDUsage_Sim_FlightStick},
    {kHIDPage_Simulation,kHIDUsage_Sim_FlightYoke}
};

inline std::string label(unsigned page,unsigned usage) {
    if(page==kHIDPage_GenericDesktop) {
        constexpr const char *axes[]={"X","Y","Z","Rx","Ry","Rz","Slider","Dial","Wheel"};
        if(usage>=kHIDUsage_GD_X && usage<=kHIDUsage_GD_Wheel) return axes[usage-kHIDUsage_GD_X];
        if(usage>=kHIDUsage_GD_Vx && usage<=kHIDUsage_GD_Vno)
            return "V"+std::to_string(usage-kHIDUsage_GD_Vx+1);
    }
    if(page==kHIDPage_Simulation) switch(usage) {
        case kHIDUsage_Sim_Aileron: return "Aileron";
        case kHIDUsage_Sim_Elevator: return "Elevator";
        case kHIDUsage_Sim_Rudder: return "Rudder";
        case kHIDUsage_Sim_Throttle: return "Throttle";
        case kHIDUsage_Sim_CollectiveControl: return "Collective";
        case kHIDUsage_Sim_AntiTorqueControl: return "AntiTorque";
        case kHIDUsage_Sim_Accelerator: return "Accelerator";
        case kHIDUsage_Sim_Brake: return "Brake";
        case kHIDUsage_Sim_Steering: return "Steering";
    }
    if(page==kHIDPage_Button && usage>0 && usage<=65535) return "B"+std::to_string(usage);
    return {};
}

inline unsigned number(IOHIDDeviceRef dev,CFStringRef key) {
    CFTypeRef prop=IOHIDDeviceGetProperty(dev,key);
    long long n=0;
    if(prop && CFGetTypeID(prop)==CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)prop,kCFNumberLongLongType,&n);
    return unsigned(n);
}
inline std::string djiName(unsigned productID) {
    if(productID==0x1020) return "DJI FPV Remote Controller 2";
    if(productID==0x1021) return "DJI FPV Remote Controller 3";
    return {};
}
inline std::string product(IOHIDDeviceRef dev) {
    if(number(dev,CFSTR(kIOHIDVendorIDKey))==djiVendor) {
        auto name=djiName(number(dev,CFSTR(kIOHIDProductIDKey)));
        if(!name.empty()) return name;
    }
    CFTypeRef prop=IOHIDDeviceGetProperty(dev,CFSTR(kIOHIDProductKey));
    char name[1024];
    if(prop && CFGetTypeID(prop)==CFStringGetTypeID() &&
       CFStringGetCString((CFStringRef)prop,name,sizeof(name),kCFStringEncodingUTF8) && *name)
        return name;
    return "USB HID";
}

struct Input {
    unsigned page,usage,report,cookie;
    IOHIDElementRef element;
    Channel channel;
    auto order() const { return std::tie(page,usage,report,cookie); }
};
inline void orderInputs(std::vector<Input> &inputs) {
    // Button page (9) comes after all supported axis pages (1 and 2).
    std::sort(inputs.begin(),inputs.end(),[](auto &a,auto &b){return a.order()<b.order();});
    unsigned occurrence=0;
    for(size_t i=0;i<inputs.size();++i) {
        auto &input=inputs[i];
        if(i && input.usage==inputs[i-1].usage && input.page==inputs[i-1].page)
            input.channel.name+="#"+std::to_string(++occurrence);
        else occurrence=1;
    }
}

// Publish only a complete set of current input values. Missing axes never
// inherit the last throttle or switch state from an earlier connection.
template<class Reader>
bool sample(const std::vector<Input> &inputs,Device &out,Reader read) {
    out.channels.clear();
    out.channels.reserve(inputs.size());
    for(const auto &input:inputs) {
        CFIndex value=0;
        if(!read(input.element,value)) {
            out.channels.clear();
            return false;
        }
        auto c=input.channel;
        c.raw=int(std::clamp<CFIndex>(value,c.lo,c.hi));
        out.channels.push_back(std::move(c));
    }
    return true;
}

struct Source {
    IOHIDDeviceRef dev;
    CFArrayRef elements;
    Device info;
    std::vector<Input> inputs;
    bool opened=false;
    std::chrono::steady_clock::time_point nextCheck{};
    explicit Source(IOHIDDeviceRef d):dev(d),elements(IOHIDDeviceCopyMatchingElements(d,nullptr,0)) {
        CFRetain(dev);
        info.name=product(dev);
        // Stable across reconnects to the same port. No serial number needed.
        for(auto key:{CFSTR(kIOHIDVendorIDKey),CFSTR(kIOHIDProductIDKey),CFSTR(kIOHIDLocationIDKey),
                      CFSTR(kIOHIDPrimaryUsagePageKey),CFSTR(kIOHIDPrimaryUsageKey)})
            info.id+="-"+std::to_string(number(dev,key));
        info.id="usb"+info.id;
        if(!elements) return;
        for(CFIndex i=0;i<CFArrayGetCount(elements);++i) {
            auto e=(IOHIDElementRef)CFArrayGetValueAtIndex(elements,i);
            auto type=IOHIDElementGetType(e);
            if(type!=kIOHIDElementTypeInput_Misc && type!=kIOHIDElementTypeInput_Axis &&
               type!=kIOHIDElementTypeInput_Button) continue;
            if(IOHIDElementIsRelative(e) || IOHIDElementIsArray(e)) continue;
            unsigned page=IOHIDElementGetUsagePage(e),usage=IOHIDElementGetUsage(e);
            auto name=label(page,usage);
            CFIndex lo=IOHIDElementGetLogicalMin(e),hi=IOHIDElementGetLogicalMax(e);
            if(name.empty() || lo>=hi || lo<INT_MIN || hi>INT_MAX || hi-lo>INT_MAX) continue;
            inputs.push_back({page,usage,IOHIDElementGetReportID(e),IOHIDElementGetCookie(e),e,
                              {0,int(lo),int(hi),name}});
        }
        orderInputs(inputs);
    }
    ~Source() {
        if(elements) CFRelease(elements);
        if(opened) IOHIDDeviceClose(dev,kIOHIDOptionsTypeNone);
        CFRelease(dev);
    }
    Source(const Source&)=delete;
    Source& operator=(const Source&)=delete;

    bool read(Device &out) {
        // Back up the removal callback if USB is unplugged while the main
        // run loop is suspended. Stationary sticks may not emit new reports.
        auto now=std::chrono::steady_clock::now();
        if(now>=nextCheck) {
            auto service=IOHIDDeviceGetService(dev);
            if(!service || !IORegistryEntryInPlane(service,kIOServicePlane)) return false;
            nextCheck=now+std::chrono::milliseconds(250);
        }
        out=info;
        return sample(inputs,out,[this](IOHIDElementRef e,CFIndex &value) {
            IOHIDValueRef v=nullptr;
            if(IOHIDDeviceGetValue(dev,e,&v)!=kIOReturnSuccess || !v) return false;
            value=IOHIDValueGetIntegerValue(v);
            return true;
        });
    }
};

inline IOHIDManagerRef manager=nullptr;
inline std::mutex guard;
inline std::vector<std::unique_ptr<Source>> sources;

inline void added(void*,IOReturn result,void*,IOHIDDeviceRef dev) {
    if(result!=kIOReturnSuccess || !dev) return;
    for(auto usage:{kHIDUsage_GD_Keyboard,kHIDUsage_GD_Keypad,kHIDUsage_GD_Mouse})
        if(IOHIDDeviceConformsTo(dev,kHIDPage_GenericDesktop,usage)) return;
    std::lock_guard<std::mutex> lock(guard);
    for(auto &s:sources) if(s->dev==dev) return;
    auto s=std::make_unique<Source>(dev);
    if(s->inputs.empty() || s->inputs.front().page==kHIDPage_Button) return;
    if(IOHIDDeviceOpen(dev,kIOHIDOptionsTypeNone)!=kIOReturnSuccess) return;
    s->opened=true;
    // Remove a stale handle if reattachment wins the race with removal.
    sources.erase(std::remove_if(sources.begin(),sources.end(),
        [&](auto &old){return old->info.id==s->info.id;}),sources.end());
    sources.push_back(std::move(s));
    std::sort(sources.begin(),sources.end(),[](auto &a,auto &b){return a->info.id<b->info.id;});
}
inline void removed(void*,IOReturn,void*,IOHIDDeviceRef dev) {
    std::lock_guard<std::mutex> lock(guard);
    sources.erase(std::remove_if(sources.begin(),sources.end(),
        [dev](auto &s){return s->dev==dev;}),sources.end());
}
} // namespace hid

// Start and stop on the application's main run loop. Independent devices
// allow us to reject mixed keyboard/mouse interfaces before any open.
inline void stop() {
    using namespace hid;
    if(!manager) return;
    IOHIDManagerUnscheduleFromRunLoop(manager,CFRunLoopGetMain(),kCFRunLoopCommonModes);
    IOHIDManagerRegisterDeviceMatchingCallback(manager,nullptr,nullptr);
    IOHIDManagerRegisterDeviceRemovalCallback(manager,nullptr,nullptr);
    {
        std::lock_guard<std::mutex> lock(guard);
        sources.clear();
    }
    IOHIDManagerClose(manager,kIOHIDOptionsTypeNone);
    CFRelease(manager);
    manager=nullptr;
}

inline void start() {
    using namespace hid;
    if(manager) return;
    manager=IOHIDManagerCreate(nullptr,kIOHIDManagerOptionIndependentDevices);
    if(!manager) return;
    auto matches=CFArrayCreateMutable(nullptr,0,&kCFTypeArrayCallBacks);
    const void *keys[]={CFSTR(kIOHIDDeviceUsagePageKey),CFSTR(kIOHIDDeviceUsageKey),CFSTR(kIOHIDTransportKey)};
    for(auto c:classes) {
        auto page=CFNumberCreate(nullptr,kCFNumberIntType,&c.page);
        auto usage=CFNumberCreate(nullptr,kCFNumberIntType,&c.usage);
        const void *values[]={page,usage,CFSTR(kIOHIDTransportUSBValue)};
        auto dict=CFDictionaryCreate(nullptr,keys,values,3,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
        CFArrayAppendValue(matches,dict);
        CFRelease(dict); CFRelease(usage); CFRelease(page);
    }
    // Some DJI firmwares advertise a different top-level HID usage.
    // Require the same positive axis check as for standard HID joysticks.
    auto vendor=CFNumberCreate(nullptr,kCFNumberIntType,&djiVendor);
    const void *vendorKeys[]={CFSTR(kIOHIDVendorIDKey),CFSTR(kIOHIDTransportKey)};
    const void *vendorValues[]={vendor,CFSTR(kIOHIDTransportUSBValue)};
    auto dji=CFDictionaryCreate(nullptr,vendorKeys,vendorValues,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    CFArrayAppendValue(matches,dji);
    CFRelease(dji); CFRelease(vendor);
    IOHIDManagerSetDeviceMatchingMultiple(manager,matches);
    CFRelease(matches);
    IOHIDManagerRegisterDeviceMatchingCallback(manager,added,nullptr);
    IOHIDManagerRegisterDeviceRemovalCallback(manager,removed,nullptr);
    IOHIDManagerScheduleWithRunLoop(manager,CFRunLoopGetMain(),kCFRunLoopCommonModes);
    if(IOHIDManagerOpen(manager,kIOHIDOptionsTypeNone)!=kIOReturnSuccess) {
        stop();
        return;
    }
    // Seed devices attached before launch, even before the next run loop turn.
    if(auto present=IOHIDManagerCopyDevices(manager)) {
        CFSetApplyFunction(present,[](const void *value,void*) {
            added(nullptr,kIOReturnSuccess,nullptr,(IOHIDDeviceRef)value);
        },nullptr);
        CFRelease(present);
    }
}

inline std::vector<Device> devices() {
    std::lock_guard<std::mutex> lock(hid::guard);
    std::vector<Device> out;
    for(auto &s:hid::sources) {
        Device current;
        if(s->read(current)) out.push_back(std::move(current));
    }
    return out;
}
} // namespace radio
