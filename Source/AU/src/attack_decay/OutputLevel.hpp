#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace pedal {
class OutputPeakLimiter {
public:
    static constexpr int lookahead=48; // 1 ms at the monitor's 48 kHz rate
    static constexpr float ceiling=.89125094f; // -1 dBFS sample peak
private:
    static constexpr int slots=64;
    std::array<float,slots> samples{},gainPlan{};
    int read=0;
    double gain=1;
    const double releaseStep=-std::expm1(-1./(48000*.060));
public:
    OutputPeakLimiter(){gainPlan.fill(1);}
    void clearHistory() noexcept { samples.fill(0); gainPlan.fill(1); read=0; gain=1; }
    float run(float x){
        int write=(read+lookahead)%slots;
        samples[write]=x;
        if(std::abs(x)>ceiling){
            float target=ceiling/std::abs(x);
            // Merge overlapping ramps; each peak reaches its target as it exits the delay.
            for(int ahead=1;ahead<=lookahead;ahead++){
                int slot=(read+ahead)%slots;
                float ramp=target+(1.f-target)*float(lookahead-ahead)/lookahead;
                gainPlan[slot]=std::min(gainPlan[slot],ramp);
            }
        }
        gain=std::min(double(gainPlan[read]),gain+(1.-gain)*releaseStep);
        float value=samples[read]*float(gain);
        gainPlan[read]=1;
        read=(read+1)%slots;
        return value;
    }
};
}
