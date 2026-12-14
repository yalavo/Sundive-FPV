#pragma once
#include "radio.h"
#include <cmath>

namespace sticks {
using radio::Device;
using radio::Channel;

// Calibration endpoints always in ascending raw order. The direction of
// positive travel is independent of the HID logical minimum/maximum.
struct Axis { int ch=-1,lo=0,mid=0,hi=0; bool reverse=false; };

inline int midpoint(int lo,int hi) { return int((double(lo)+hi)*.5); }
inline bool analog(const Channel &c) {
    return double(c.hi)-c.lo>=16 && !(c.name.size()>1 && c.name[0]=='B' && c.name[1]>='0' && c.name[1]<='9');
}
inline bool present(const Device &d,int ch) { return ch>=0 && size_t(ch)<d.channels.size(); }

struct Mapping {
    // Throttle, roll, forward pitch, yaw, optional mode switch.
    Axis axis[5]{};
    void assign(const Device &d,int role,int channel) {
        if(role<0 || role>=5) return;
        if(!present(d,channel)){axis[role]={};return;}
        auto &c=d.channels[channel];
        axis[role]={channel,c.lo,midpoint(c.lo,c.hi),c.hi,false};
    }
    void defaults(const Device &d) {
        *this=Mapping{};
        // Prefer semantic HID labels. Otherwise try AETR as a starting
        // layout only. The wizard is independent of channel order.
        constexpr const char *names[]={"Throttle","Aileron","Elevator","Rudder"};
        for(int r=0;r<4;++r) {
            for(int i=0;i<int(d.channels.size());++i) {
                auto &c=d.channels[i];
                if(analog(c) && c.name==names[r]) {assign(d,r,i);break;}
            }
        }
        int channel=0;
        for(int role:{1,2,0,3}) {
            if(axis[role].ch>=0) continue;
            while(present(d,channel)) {
                int i=channel++;
                if(!analog(d.channels[i])) continue;
                bool taken=false;
                for(auto &a:axis) if(a.ch==i) taken=true;
                if(!taken){assign(d,role,i);break;}
            }
        }
    }
    bool usable(const Device &d,int role) const {
        if(role<0 || role>=5) return false;
        auto &a=axis[role];
        if(!present(d,a.ch)) return false;
        auto &c=d.channels[a.ch];
        if(a.lo<c.lo || a.hi>c.hi || a.lo>=a.hi) return false;
        if(role==4) return true; // Includes digital 0/1 switches.
        double range=double(a.hi)-a.lo;
        return analog(c) && range>=8 && a.mid-a.lo*1.>=.2*range && double(a.hi)-a.mid>=.2*range;
    }
    bool valid(const Device &d) const {
        for(int i=0;i<5;++i){
            if(i==4 && axis[i].ch==-1) continue;
            if(!usable(d,i)) return false;
            for(int j=0;j<i;++j) if(axis[i].ch==axis[j].ch) return false;
        }
        return true;
    }
    float value(const Device &d,int role) const {
        if(!usable(d,role)) return role==0 ? -1.f : 0.f;
        auto &a=axis[role];
        double raw=d.channels[a.ch].raw;
        double v;
        if(role==0 || role==4) {
            // One linear span for throttle and switches, even for odd ranges.
            v=2.*(raw-a.lo)/(double(a.hi)-a.lo)-1.;
        } else {
            v=(raw-a.mid)/(raw<a.mid ? double(a.mid)-a.lo : double(a.hi)-a.mid);
            if(std::abs(v)<.01) return 0; // matches the physics stick deadband
        }
        return float(std::clamp(a.reverse ? -v : v,-1.,1.));
    }
};

struct Wizard {
    int step=0;
    Mapping result;
    void begin() { *this=Wizard{}; }
    bool confirm(const Device &d) {
        if(step==0){
            if(std::count_if(d.channels.begin(),d.channels.end(),analog)<4) return false;
            baseline=d;
        } else if(step<1 || step>5 || !sameDevice(d)) {
            return false;
        } else if(step<5){
            int channel=moved(d);
            if(channel<0) return false;
            int rest=baseline.channels[channel].raw, end=d.channels[channel].raw;
            int mid=step==1 ? midpoint(rest,end) : rest;
            result.axis[step-1]={channel,std::min(rest,end),mid,std::max(rest,end),end<rest};
        } else {
            if(!result.valid(d) || result.value(d,0)>-.85f || result.value(baseline,0)>-.85f) return false;
            for(int i=1;i<4;++i) if(std::abs(result.value(d,i))>.12f) return false;
        }
        ++step;
        return true;
    }
    void observe(const Device &d) {
        if(step!=5 || !sameDevice(d)) return;
        for(int i=0;i<4;++i) {
            auto &a=result.axis[i];
            int raw=d.channels[a.ch].raw;
            a.lo=std::min(a.lo,raw);
            a.hi=std::max(a.hi,raw);
            if(i==0) a.mid=midpoint(a.lo,a.hi);
        }
    }
private:
    Device baseline;
    bool sameDevice(const Device &d) const {
        if(d.id!=baseline.id || d.channels.size()!=baseline.channels.size()) return false;
        for(size_t i=0;i<d.channels.size();++i){
            auto &a=d.channels[i], &b=baseline.channels[i];
            if(a.name!=b.name || a.lo!=b.lo || a.hi!=b.hi || a.raw<a.lo || a.raw>a.hi) return false;
        }
        return true;
    }
    int moved(const Device &d) const {
        // Require previous controls to be at rest. Compare movement as a
        // fraction of each channel's own range, ignoring digital buttons.
        for(int i=0;i<step-1;++i) {
            auto &a=result.axis[i];
            double delta=double(d.channels[a.ch].raw)-baseline.channels[a.ch].raw;
            if(std::abs(delta)>.14*(double(a.hi)-a.lo)) return -1;
        }
        int winner=-1;
        double best=0,second=0;
        for(int i=0;i<int(d.channels.size());++i) {
            auto &c=d.channels[i];
            if(!analog(c)) continue;
            double delta=std::abs(double(c.raw)-baseline.channels[i].raw);
            if(delta<8) continue;
            double score=delta/(double(c.hi)-c.lo);
            if(score>best){second=best;best=score;winner=i;}
            else second=std::max(second,score);
        }
        if(best<.01 || second>.35*best) return -1;
        for(auto &a:result.axis) if(a.ch==winner) return -1;
        return winner;
    }
};
} // namespace sticks
