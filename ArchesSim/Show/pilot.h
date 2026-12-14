#pragma once
#include "../game.h"

namespace pilot {
// Rate composition for the simulator's 18° ACRO camera mount. The cues
// describe integrated pan, tilt and bank in degrees, and a throttle fraction.
// Only their derivatives go to the rotational sticks. The simulator owns
// the drone's orientation, trajectory, camera, motors and collision state.
struct Cue {
    double t, pan, tilt, bank, throttle;
};
struct Shot { int start, gate, lead; const Cue* keys; int count; };

inline double stick(double rate) {
    double sign=rate<0?-1:1, x=std::min(1.,std::abs(rate)), u=x;
    for(int i=0;i<6;++i)
        u-=(u*(.42+.58*u*u)-x)/(.42+1.74*u*u);
    return sign*(.99*u+.01*std::min(1.,x/.012));
}

// Cubic Hermite interpolation gives continuous commands across the cues.
// Project the rates to the airframe axes before undoing the radio expo.
inline sim::Input command(const Cue* k,int n,double time) {
    using sim::dynamics::rad;
    int i=0;
    while(i<n-2 && time>k[i+1].t) ++i;
    auto a=k[std::max(0,i-1)], b=k[i], c=k[i+1], d=k[std::min(n-1,i+2)];
    double dt=c.t-b.t, t=std::clamp((time-b.t)/dt,0.,1.);
    auto curve=[&](double Cue::*f,bool derivative) {
        double left=i?(c.*f-a.*f)*dt/(c.t-a.t):0;
        double right=i<n-2?(d.*f-b.*f)*dt/(d.t-b.t):0;
        double delta=c.*f-b.*f;
        double cubic=left+right-2*delta, quad=3*delta-2*left-right;
        return derivative ? (left+t*(2*quad+3*t*cubic))/dt
                          : b.*f+t*(left+t*(quad+t*cubic));
    };
    double p=curve(&Cue::tilt,false)*rad, r=curve(&Cue::bank,false)*rad;
    double dp=curve(&Cue::tilt,true), dr=curve(&Cue::bank,true), dh=curve(&Cue::pan,true);
    double x=dp*std::cos(r)-dh*std::cos(p)*std::sin(r);
    double y=dp*std::sin(r)+dh*std::cos(p)*std::cos(r);
    double z=-dr-dh*std::sin(p);
    constexpr double mount=18*rad;
    sim::Input rc;
    rc.analog=rc.radio=rc.angle=true;
    rc.forward=stick(x/400.);
    rc.yaw=stick((y*std::cos(mount)+z*std::sin(mount))/200.);
    rc.right=stick((y*std::sin(mount)-z*std::cos(mount))/400.);
    rc.lift=std::clamp(2*curve(&Cue::throttle,false)-1.,-1.,1.);
    return rc;
}
inline constexpr Cue delicate[]={
    {-1.700,   0.0000, -18.0000,    0.0000,0.4136249},
    {-1.350,  -2.1460,  41.7116,  -10.8846,0.5175260},
    {-0.700,  -2.4803,  32.4438,   -5.2045,0.4790446},
    { 0.000,   3.5582,  15.0843,   17.4663,0.4532703},
    { 0.500,   3.5163,   7.8196,    9.3123,0.4855733},
    { 0.930,   1.9708,   1.9515,   -1.0958,0.6220019},
    { 1.170,   0.3623,   0.0653,   30.7332,0.3287228},
    { 1.600,  -0.6554,   2.2080,  167.6853,0.1379992},
    { 2.050,   0.5149,   4.5283,  306.2069,0.2456763},
    { 2.380,   1.2345,   2.8324,  360.0324,0.6710323},
    { 2.660,  -2.9323,  -3.5552,  363.9379,0.6770939},
    { 3.080, -18.1601,  -1.4106,  327.5073,0.5752816},
    { 3.620, -53.7421,   8.5287,  305.0191,0.5683150},
    { 4.100, -99.4274,  14.9782,  318.3009,0.5630460},
    { 4.600,-142.9110,  13.8044,  334.7542,0.4666414},
    { 5.140,-171.0062,   9.9802,  345.0031,0.4299585},
    { 5.600,-185.0001,   9.0032,  343.9935,0.4200202},
};
inline constexpr Cue windows[]={
    {-2.050,   0.0000, -18.0000,    0.0000,0.4258467},
    {-1.650,   2.6519,  38.0068,   -2.0820,0.5343080},
    {-1.100,   4.4375,  35.3347,    7.2755,0.4847106},
    {-0.400,   2.0043,  25.1892,   -3.3706,0.4672348},
    { 0.200,  -3.0725,  15.5036,  -11.2541,0.4776285},
    { 0.800,  -7.8243,  14.9551,  -20.6436,0.3989186},
    { 1.280,  -9.6240,  25.0179,  -23.5488,0.4217521},
    { 2.000, -26.6535,  36.4135,  -40.8988,0.3670026},
    { 2.900, -55.6756,  30.2481,  -31.5033,0.4566420},
    { 3.800, -86.3759,  19.1384,  -14.9399,0.5655670},
    { 4.650,-116.5391,  11.1088,  -33.7389,0.6474535},
    { 5.450,-145.3970,   7.4134,  -33.9337,0.5343744},
    { 6.200,-163.0747,   6.5746,  -20.8620,0.3963553},
    { 6.850,-175.8248,   8.7407,  -18.1766,0.3421732},
    { 7.300,-185.4565,  11.3154,    6.3647,0.4246354},
    { 7.900,-175.2621,  17.3864,   43.6278,0.4674476},
    { 8.500,-152.9796,  12.9652,   44.0373,0.4802231},
};
inline constexpr Cue doubleArch[]={
    {-1.850,   0.0000, -18.0000,    0.0000,0.4227035},
    {-1.450,  -0.9779,  41.2191,  -10.7969,0.5549650},
    {-0.850,  -5.1823,  33.6667,   -5.7351,0.4787074},
    {-0.320,   0.6885,  16.8218,   17.4869,0.4461721},
    { 0.340,   4.5903,  14.6304,   19.9750,0.4750495},
    { 0.940,   3.5989,  10.5870,   -8.0539,0.4380921},
    { 1.440,   4.9627,   5.2681,   13.2732,0.4270125},
    { 2.120,  19.9729,   3.1162,   32.8620,0.4389249},
    { 2.800,  37.2772,   7.5869,   37.1551,0.4690614},
    { 3.520,  58.6569,  10.6334,   45.7153,0.4392012},
    { 4.260,  80.3264,  16.4164,   31.2017,0.4314035},
    { 4.930,  92.3650,  15.8613,    3.7707,0.4368843},
    { 5.370,  95.6255,  18.5737,  -17.6690,0.4474235},
    { 5.940, 103.1151,  12.0972,   12.0297,0.4414873},
    { 6.350, 114.6868,   3.6534,   39.5367,0.5818392},
    { 6.900, 129.8885,  -4.7753,   32.1221,0.5500681},
    { 7.500, 148.0130,  -7.0192,   15.9935,0.4700145},
};
inline constexpr Shot shots[]={
    {0,    5, 408, delicate, 17},
    {1200, 0, 492, windows,  17},
    {3120, 2, 444, doubleArch,17},
};
struct Pilot {
    sim::Input step(game::Game &g,int tick) {
        const auto &s=shots[(tick>=shots[1].start)+(tick>=shots[2].start)];
        int local=tick-s.start;
        auto input=[&s](int i){return command(s.keys,s.count,(i+.5)*game::Step);};
        if(local==0) {
            g.start(game::Free,s.gate);
            g.drone.setAcro(true);
            // Launch each take at a real Free Flight spawn. Fly the lead-in
            // at the same tick rate, with the same controls and collisions.
            for (int i=-s.lead;i<0;++i) g.tick(input(i));
        }
        return input(local);
    }
};
} // namespace pilot
