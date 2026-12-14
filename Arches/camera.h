#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// One continuous take. Positions are in metres, y up, z along the opening run.
namespace flight {
struct V { float x,y,z; };
struct Cam { V o,f,r,u; };

namespace tracking {
constexpr double pi = 3.14159265358979323846, rad = pi / 180.;
struct D {
    double x=0,y=0,z=0;
    D operator+(D b) const {return {x+b.x,y+b.y,z+b.z};}
    D operator-(D b) const {return {x-b.x,y-b.y,z-b.z};}
    D operator*(double s) const {return {x*s,y*s,z*s};}
    V toFloat() const {return {float(x),float(y),float(z)};}
};
struct Key {double time; D v;};
inline double ease(double a,double b,double t) {
    double u=std::clamp((t-a)/(b-a),0.,1.);
    return u*u*u*(10.+u*(6.*u-15.));
}
inline double mix(double a,double b,double w){return a+(b-a)*w;}
inline double angleMix(double a,double b,double w){
    return a+std::remainder(b-a,2*pi)*w;
}

// Natural cubic interpolants, with one shared second derivative at each gate.
// Keep the aperture centres as interpolation constraints, even on tight turns.
template<std::size_t N> struct Spline {
    const Key *k;
    std::array<D,N> second{};
    explicit Spline(const Key (&knots)[N]) : k(knots) {
        std::array<double,N> upper{};
        for(std::size_t i=1;i+1<N;++i) {
            double a=k[i].time-k[i-1].time,b=k[i+1].time-k[i].time;
            D dv=(k[i+1].v-k[i].v)*(1./b)-(k[i].v-k[i-1].v)*(1./a);
            double inv=1./(2*(a+b)-a*upper[i-1]);
            upper[i]=b*inv;
            second[i]=(dv*6.-second[i-1]*a)*inv;
        }
        for(std::size_t i=N-2;i>0;--i)
            second[i]=second[i]-second[i+1]*upper[i];
    }
    D operator()(double t) const {
        auto p=std::upper_bound(k+1,k+N-1,t,[](double t, const Key &a){return t<a.time;});
        std::size_t i=(p-k)-1;
        double h=k[i+1].time-k[i].time,b=(t-k[i].time)/h,a=1.-b;
        return k[i].v*a+k[i+1].v*b+
          (second[i]*(a*a*a-a)+second[i+1]*(b*b*b-b))*(h*h/6.);
    }
};

inline Key loop(double t) {
    double a=(t-33.)*(2.*pi/6.25);
    a+=.195*std::sin(a); // carry speed through the bottom, float at the apex
    double h=1.-std::cos(a);
    return {t,{-239.-1.8*h,14.+24.*std::pow(h,1.35),-29.+25.*std::sin(a)}};
}
inline Key around(double t,double degrees,double radius,double height) {
    return {t,{-291.+radius*std::sin(degrees*rad),height,228.+radius*std::cos(degrees*rad)}};
}
inline D path(double t){
    static const Key route[]={
        {-2,{-43,84,-295}}, {0,{-25,62,-241}}, {2,{-11,34,-191}},
        {4,{-18,9,-141}}, {5,{-8,5,-116}}, {6,{7,4,-94}}, {7,{9,4.5,-72}},
        {8,{2,7,-51}}, {9,{10,12,-28}}, {10.25,{21,15,0}},
        {11.5,{15,15,25}}, {13,{-14,12,35}}, {14.5,{-35,11,25}},
        {16,{-40,14,0}}, {17,{-46,10,-19}}, {18,{-62,6,-33}},
        {19,{-82,6,-43}}, {20,{-99,8,-53}}, {21,{-116,9,-65}},
        {22,{-126,12,-84}}, {23.5,{-128,17,-116}},
        {24.5,{-131.5,19,-131}}, {25.5,{-141.5,17.5,-140.5}},
        {26.5,{-156,15,-143}}, {28,{-189,11,-141}}, {29.5,{-215,8,-124}},
        {31,{-231,10,-88}}, {32,{-237,12.4,-59}},
        loop(33),loop(33.5),loop(34),loop(34.5),loop(35),loop(35.5),
        loop(36.125),loop(36.75),loop(37.25),loop(37.75),loop(38.25),
        loop(38.75),loop(39.25),
        {40.5,{-231,8,1}}, {41.7,{-218,5,24}}, {43,{-222,4,49}},
        {44.5,{-248,6,68}}, {46,{-266,8,92}}, {47,{-265,13,111}},
        {48.5,{-278,30,136}}, {50,{-290,43,157}}, {51.7,{-295,45,193}},
        {53.5,{-291,47,228}}, {54.5,{-286,52,243}}, {55.3,{-281.5,61,249}},
        {55.75,{-284,66,251}},
        // At the far lip, let the aircraft slide sideways into a descending orbit.
        around(56.2,0,24,70),around(57.125,-45,26,74),around(58.05,-90,27,70),
        around(58.975,-135,24,62),around(59.9,-180,18,55),around(60.825,-225,17,53),
        around(61.75,-270,21,58),around(62.675,-315,25,64),around(63.6,-360,27,66),
        around(64.525,-405,25,61),around(65.45,-450,22,54),around(66.375,-495,20,50),
        around(67.3,-540,22,48.8),around(68.225,-585,25,50),around(69.15,-630,24,52),
        around(70.075,-675,19,49),around(71,-720,17,47),around(71.925,-765,18,50),
        around(72.85,-810,21,56),around(73.775,-855,24,60),around(74.7,-900,23,58),
        {75.55,{-281,53,209}}, {76.45,{-285,49,216}}, {77.5,{-291,46.4,228}},
        {78.55,{-296,50,243}}, {80,{-307,60,265}}, {82,{-319,71,286}},
        {84,{-326,77,301}}, {86,{-330,80,312}}
    };
    static const Spline routeSpline(route);
    return routeSpline(t);
}
inline double rollCycle(double t) {
    // Ramp angular velocity up and down over 0.4s, without a spike at inversion.
    double u=std::clamp(.5*(t-19.),0.,1.);
    auto edge=[](double x){double q=x/.2;return .2*q*q*q*(1.-.5*q)/.8;};
    return 2*pi*(u<.2?edge(u):(u>.8?1.-edge(1.-u):(u-.1)/.8));
}
inline D loopAttitude(double t) {
    // Unwrapped pitch avoids a roll discontinuity at either vertical. Lead the
    // nose over the crest so that the span returns to frame before the dive.
    static const Key keys[]={
        {31.4,{-12,4,7}}, {32.3,{-6,4,4}}, {33,{-2,14,1}},
        {33.5,{-3,54,-2}}, {34,{-5,114,-3}}, {34.6,{-2,176,0}},
        {35.25,{2,224,4}}, {36.125,{3,257,6}}, {37,{5,289,4}},
        {38,{4,326,0}}, {38.8,{2,347,-3}}, {39.25,{4,355,-1}},
        {39.95,{19,348,12}}, {40.7,{30,351,0}}
    };
    static const Spline profile(keys);
    return profile(t)*rad;
}

inline Cam sample(double t) {
    D p=path(t);
    auto chord=[&](double at,double span){return path(at+span)-path(at-span);};
    D v=chord(t+.205,.54);
    double yaw=std::atan2(v.x,v.z);
    double pitch=std::atan2(v.y,std::hypot(v.x,v.z));
    // Bank anticipates the load. Average lateral acceleration over nearly
    // a second to prevent the horizon twitching at spline knots.
    D acc=(chord(t+.64,.43)-chord(t-.35,.43))*(1./(.99*.86));
    double lat=acc.x*std::cos(yaw)-acc.z*std::sin(yaw);
    double bank=.85*std::atan(lat/12.5);
    pitch+=rad*(1.5-3.7*ease(0,4,t)*ease(8,6,t));
    bank*=1.-.8*ease(18,19.3,t)*ease(21.9,20.7,t);
    bank+=rollCycle(t);

    if(t>32.05&&t<40.4) {
        D a=loopAttitude(t);
        double w=ease(32.05,33.,t)*ease(40.4,39.25,t);
        yaw=angleMix(yaw,a.x,w); pitch=angleMix(pitch,a.y,w);
        bank=angleMix(bank,a.z,w);
    }
    if(t>40.65&&t<47.95){
        // Knife edge in the split, with a slower recovery on the climb.
        static const Key cuts[]={
            {40.65,{4}}, {41.25,{-20}}, {42.16,{-68}}, {42.95,{-46}},
            {43.55,{-13}}, {44.2,{12}}, {45.35,{62}}, {46.05,{31}},
            {46.9,{-31}}, {47.95,{-12}}
        };
        static const Spline cut(cuts);
        bank=angleMix(bank,rad*cut(t).x,ease(40.65,41.6,t)*ease(47.95,46.85,t));
    }
    if(t>49.5&&t<=53.5) {
        double w=ease(49.5,51,t)*ease(53.5,52.35,t);
        yaw=angleMix(yaw,std::atan2(-291.-p.x,228.-p.z),w);
        pitch=mix(pitch,std::atan2(49.5-p.y,228.-p.z),w);
    }
    if(t>52.9&&t<77.48) {
        // The first yaw starts as a gentle skid, before a sustained subject lock.
        static const Key pan[]={
            {52.5,{10,5,4}}, {53.5,{10,10,-3}}, {54,{-10,14,-17}},
            {54.7,{-70,4,-28}}, {55.4,{-137,-18,-16}}, {56.2,{-180,-35,-6}},
            {57.1,{-225,-39,0}}
        };
        static const Spline spin(pan);
        const double dx=-291.-p.x,dz=228.-p.z;
        double q=t-56.2;
        double aimYaw=std::atan2(dx,dz)+rad*(-3.3+2.8*std::sin(q*1.4));
        double aimPitch=std::atan2(51.9+1.25*std::sin(q*1.05)-p.y,std::hypot(dx,dz));
        double aimBank=rad*(-5.8-4.5*std::cos(q*1.18)+3.3*std::sin(q*1.93));
        if(t<56.85) {
            D a=spin(t)*rad;
            double w=ease(55.45,56.85,t);
            aimYaw=angleMix(a.x,aimYaw,w);
            aimPitch=mix(a.y,aimPitch,w);aimBank=mix(a.z,aimBank,w);
        }
        double w=ease(52.9,53.8,t)*ease(77.36,75.7,t);
        yaw=angleMix(yaw,aimYaw,w);pitch=mix(pitch,aimPitch,w);
        bank=angleMix(bank,aimBank,w);
    }
    if(t>77.25) {
        static const Key finale[]={
            {77.2,{-23,1,0}}, {77.95,{-22,16,-12}}, {78.65,{-53,24,-28}},
            {79.45,{-119,9,-32}}, {80.25,{-176,-10,-18}},
            {81.35,{-205,-11,-4}}, {82.6,{-211,-6,1}}, {84.5,{-212,-3,0}},
            {86,{-213,-2,0}}
        };
        static const Spline reveal(finale);
        D a=reveal(t)*rad;
        double w=ease(77.25,78.15,t);
        yaw=angleMix(yaw,a.x,w);pitch=mix(pitch,a.y,w);
        bank=angleMix(bank,a.z,w);
    }
    // Low amplitude wind buffeting, attenuated for the showcase and final vista.
    double gust=rad*(1.-.54*ease(48.,53.,t)-.39*ease(78.,84.,t));
    yaw+=gust*(.18*std::sin(7.63*t)+.057*std::sin(19.3*t+1.)+.022*std::sin(44.7*t));
    pitch+=gust*(.19*std::sin(6.36*t+2.)+.083*std::sin(15.7*t)+.034*std::sin(35.6*t));
    bank+=gust*(.38*std::sin(5.8*t)+.11*std::sin(12.73*t+1.)+.061*std::sin(31.7*t));
    double sy=std::sin(yaw),cy=std::cos(yaw),sp=std::sin(pitch),cp=std::cos(pitch);
    double sb=std::sin(bank),cb=std::cos(bank);
    D f{sy*cp,sp,cy*cp},r{cy,0,-sy},u{-sy*sp,cp,-cy*sp};
    return {p.toFloat(),f.toFloat(),(r*cb-u*sb).toFloat(),(u*cb+r*sb).toFloat()};
}
} // tracking
inline Cam camera(double seconds) {return tracking::sample(seconds);}
} // flight
