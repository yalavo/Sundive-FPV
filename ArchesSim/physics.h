#pragma once
#include "../Arches/camera.h"

namespace sim {
using flight::Cam;
using flight::V;

// Normalized [-1,1]. Positive forward pitches nose down, positive right
// banks right, positive yaw turns right. Lift commands climb rate in
// assist and manual throttle in Angle and Acro.
struct Input {
    float forward=0, right=0, yaw=0, lift=0;
    bool boost=false, brake=false, analog=false;
    bool radio=false; // calibrated RC axes, absolute throttle end to end
    bool angle=false; // self-level with manual throttle when !Drone::acro
};

inline V routeVelocity(double seconds) {
    constexpr double h=1./240.;
    return ((flight::tracking::path(seconds+h)-flight::tracking::path(seconds-h))*(.5/h)).toFloat();
}

namespace dynamics {
using flight::tracking::D;
using flight::tracking::rad;
constexpr D X{1,0,0}, Y{0,1,0}, Z{0,0,1};
inline D wide(V v) { return {v.x,v.y,v.z}; }
inline double dot(D a,D b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline D cross(D a,D b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline double length(D a) { return std::sqrt(dot(a,a)); }
inline D limit(D a,double maximum) {
    double n=length(a);
    return n>maximum ? a*(maximum/n) : a;
}
inline double response(double dt,double tau) { return 1.-std::exp(-dt/tau); }
inline double expo(double x,double curve,double deadZone) {
    x=std::clamp(x,-1.,1.);
    if (deadZone>0) x=std::copysign(std::max(0.,std::abs(x)-deadZone)/(1.-deadZone),x);
    return x*(1.-curve+curve*x*x);
}

// +X right, +Y up, +Z forward. Compose local rotations on the right.
struct Q {
    double w=1;
    D v{};
    Q operator*(Q b) const {
        return {w*b.w-dot(v,b.v), v*b.w+b.v*w+cross(v,b.v)};
    }
    Q unit() const {
        double inv=1./std::sqrt(w*w+dot(v,v));
        return {w*inv,v*inv};
    }
    D rotate(D axis) const {
        D t=cross(v,axis)*2.;
        return axis+t*w+cross(v,t);
    }
};
inline Q turn(D axis,double angle) {
    return {std::cos(.5*angle),axis*std::sin(.5*angle)};
}
inline Q follow(Q from,Q to,double amount) {
    double t=(from.w*to.w+dot(from.v,to.v)<0) ? -amount : amount;
    return Q{from.w*(1.-amount)+to.w*t,from.v*(1.-amount)+to.v*t}.unit();
}
inline double bearing(D f,D r) {
    return std::hypot(f.x,f.z)>1e-7 ? std::atan2(f.x,f.z) : std::atan2(-r.z,r.x);
}
// Only decompose a view at handoff. Acro never integrates Euler angles.
inline Q viewRotation(Cam c,double heading) {
    Q yaw=turn(Y,heading);
    D r=yaw.rotate(X);
    double pitch=-std::atan2(c.f.y,std::hypot(c.f.x,c.f.z));
    double roll=-std::atan2(dot(wide(c.u),r),dot(wide(c.r),r));
    return yaw*turn(X,pitch)*turn(Z,roll);
}
} // namespace dynamics

struct Drone {
    static constexpr float hover=.4f;
    V pos{}, vel{};
    float throttle=hover;
    bool acro=false;
    void reset(Cam c,V velocity={},bool acroMode=false) {
        *this=Drone{};
        pos=c.o; vel=velocity; acro=acroMode;
        heading=dynamics::bearing(dynamics::wide(c.f),dynamics::wide(c.r));
        attitude=dynamics::viewRotation(c,heading);
    }
    void setAcro(bool active) {
        if (active==acro) return;
        acro=active;
        stick={};
        climb=0;
        heading=dynamics::bearing(attitude.rotate(dynamics::Z),attitude.rotate(dynamics::X));
    }
    Cam camera() const {
        using namespace dynamics;
        Q q=attitude*turn(X,-cameraTilt);
        return {pos,q.rotate(Z).toFloat(),q.rotate(X).toFloat(),q.rotate(Y).toFloat()};
    }
    // Host advances at fixed 240 Hz, resolving contacts after each step.
    void step(const Input &input, double dt=1./240.) {
        using namespace dynamics;
        if (dt<=0.) return;
        bool direct=(acro || input.angle) && !input.brake;
        bool analog=input.radio || input.analog;
        if (!direct || analog) keyboardThrottle=hover;
        if (input.brake) {
            stick={}; climb=0;
        } else {
            const double curve=acro ? .58 : .28;
            double dz=input.radio ? .01 : (analog ? .06 : 0.);
            D demand{expo(input.forward,curve,dz),expo(input.yaw,curve,dz),
                     -expo(input.right,curve,dz)};
            double gain=response(dt,input.radio ? .014 : (analog ? .026 : .095));
            double release=acro && !analog ? response(dt,.035) : gain;
            auto smooth=[=](double x,double target) {
                return x+(target-x)*(target==0 ? release : gain);
            };
            stick={smooth(stick.x,demand.x),smooth(stick.y,demand.y),smooth(stick.z,demand.z)};
            if (direct) climb=0;
            else climb+=(expo(input.lift,.28,dz)-climb)*gain;
        }
        // Ease into an upward camera mount without jumping on mode changes.
        cameraTilt+=((acro ? 18.*rad : 0.)-cameraTilt)*response(dt,.24);
        D v=wide(vel);
        D a=direct ? manual(input,v,dt) : assisted(input,v,dt);
        D next=v+a*dt;
        D p=wide(pos)+fraction+(v+next)*(.5*dt);
        pos=p.toFloat();
        fraction=p-wide(pos); // preserve motion below a float's resolution
        vel=next.toFloat();
    }
private:
    dynamics::Q attitude;
    dynamics::D stick{},fraction{};
    double heading=0,cameraTilt=0,climb=0,keyboardThrottle=hover;
    static constexpr double gravity=9.81;
    static dynamics::D drag(dynamics::D v) {
        return v*(.09+.021*dynamics::length(v));
    }
    void motor(double target,double dt) {
        target=std::clamp(target,0.,1.);
        throttle=std::abs(target-throttle)<1e-6 ? float(target)
            : float(throttle+(target-throttle)*dynamics::response(dt,.04));
    }
    void rateControl(double rate,double yawRate,double dt) {
        using namespace dynamics;
        // Body rates, in degrees/s at full stick. Integrating a single
        // rotation vector keeps simultaneous pitch, yaw and roll symmetric.
        D rates={stick.x*rate,stick.y*yawRate,stick.z*rate};
        double n=length(rates);
        if (n>1e-10) {
            double angle=n*rad*dt;
            attitude=(attitude*turn(rates*(1./n),angle)).unit();
            heading=bearing(attitude.rotate(Z),attitude.rotate(X));
        }
    }
    void angleControl(double maxTilt,double yawRate,double dt) {
        using namespace dynamics;
        // Yaw changes the heading, pitch and roll set the desired tilt.
        // Limit the total tilt even when both axes are fully deflected.
        double dyaw=stick.y*yawRate*rad*dt;
        heading=std::remainder(heading+dyaw,2.*flight::tracking::pi);
        double n=std::hypot(stick.x,stick.z);
        Q target=turn(Y,heading);
        if (n>1e-10) {
            // Solve for pitch and roll from the desired thrust direction.
            // A diagonal stick command must not change the camera heading.
            double tilt=std::min(n,1.)*maxTilt*rad;
            double s=std::sin(tilt)/n;
            double pitch=std::atan2(stick.x*s,std::cos(tilt));
            double roll=std::asin(stick.z*s);
            target=target*turn(X,pitch)*turn(Z,roll);
        }
        attitude=follow(turn(Y,dyaw)*attitude,target,response(dt,.09));
    }
    dynamics::D manual(const Input &input,dynamics::D v,double dt) {
        using namespace dynamics;
        bool analog=input.radio || input.analog;
        double boost=input.boost ? 1.55 : 1.;
        double yawRate=(analog ? 200. : 145.)*boost;
        if (acro) rateControl((analog ? 400. : 235.)*boost,yawRate,dt);
        else angleControl(input.boost ? 60. : 45.,yawRate,dt);

        // The transmitter has a non-centering throttle stick. Its full
        // travel maps to the motor command without expo or a dead zone.
        if (input.radio) {
            motor((1.+input.lift)*.5,dt);
        } else if (input.analog) {
            // Map the center of a spring-loaded gamepad stick to hover.
            double lift=expo(input.lift,.34,.06);
            motor(hover+lift*(lift>0 ? 1.-hover : hover),dt);
        } else {
            // Keyboard nudges the setpoint. Releasing the key holds it.
            keyboardThrottle=std::clamp(keyboardThrottle+.65*dt*std::clamp(input.lift,-1.f,1.f),0.,1.);
            motor(keyboardThrottle,dt);
        }
        // Both modes use actual body thrust, including when tilted or
        // inverted. Re-centering Angle never brakes or holds altitude.
        double rpm=throttle/hover;
        return attitude.rotate(Y)*(gravity*rpm*rpm)-Y*gravity-drag(v);
    }
    dynamics::D assisted(const Input &input,dynamics::D v,double dt) {
        using namespace dynamics;
        bool brake=input.brake;
        double dyaw=stick.y*105.*rad*dt;
        heading=std::remainder(heading+dyaw,2.*flight::tracking::pi);
        Q yaw=turn(Y,heading);
        D f=yaw.rotate(Z), r=yaw.rotate(X);
        D target=f*(stick.x*(stick.x>=0 ? 23. : 14.))-r*(stick.z*16.);
        target=limit(target,23.)*(input.boost ? 1.78 : 1.);
        D flat={v.x,0,v.z};
        double horizontalLimit=brake ? 45. : (input.boost ? 31. : 22.);
        D a=limit((target-flat)*(brake ? 8. : 4.),horizontalLimit);
        double vertical=climb*(input.boost ? 14. : 8.);
        double verticalLimit=brake ? 42. : 21.;
        a.y=std::clamp((vertical-v.y)*(brake ? 9. : 6.),-verticalLimit,verticalLimit);

        // Feed lateral acceleration into the bank, so yaw at a standstill
        // keeps the horizon level and faster turns lean more steeply.
        double pitch=stick.x*8.*rad+.11*std::atan2(dot(a,f),gravity);
        double bank=std::clamp(.62*std::atan2(dot(a,r),12.)-stick.z*13.*rad,-.85,.85);
        Q goal=brake ? yaw : yaw*turn(X,pitch)*turn(Z,-bank);
        attitude=follow(turn(Y,dyaw)*attitude,goal,response(dt,brake ? .09 : .15));
        double load=length(a+Y*gravity+drag(v));
        motor(hover*std::sqrt(load/gravity),dt);
        return a;
    }
};
} // namespace sim
