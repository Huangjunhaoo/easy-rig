// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace rig {
inline constexpr std::array<const char*,5> offsetNames={"Standard","Sweetened GTR","Electric Sweet","G Compensation","James Taylor"};
// Columns are physical strings 6..1: low E2, A2, D3, G3, B3, high E4.
inline constexpr std::array<int,6> stringMidi={40,45,50,55,59,64};
inline constexpr double offsetCents[5][6]={
 {0,0,0,0,0,0},{-2.3,0,0,-.4,-2.1,-2.3},{0,0,0,-4,-2,0},
 {0,0,0,-5,0,0},{-12,-10,-8,-4,-6,-3}};
inline double offsetFor(int preset,int midi)noexcept{
    preset=std::clamp(preset,0,4);
    for(size_t i=0;i<stringMidi.size();++i)if(midi==stringMidi[i])return offsetCents[preset][i];
    return 0;
}
inline double targetFrequency(int preset,int midi)noexcept{
    return 440.*std::pow(2.,(midi-69)/12.+offsetFor(preset,midi)/1200.);
}
inline double tunerCents(double hz,int preset,int midi)noexcept{
    return 1200.*std::log2(hz/targetFrequency(preset,midi));
}
struct TuningReading {int midi=69;double cents=0;};
inline TuningReading nearestTarget(double hz,int preset)noexcept{
    if(!std::isfinite(hz)||hz<=0)return {};
    const int base=int(std::lround(69+12*std::log2(hz/440.)));
    TuningReading best{base,tunerCents(hz,preset,base)};
    for(int midi:{base-1,base+1}){
        const double cents=tunerCents(hz,preset,midi);
        if(std::abs(cents)<std::abs(best.cents)-1e-9)best={midi,cents};
    }
    return best;
}
}
