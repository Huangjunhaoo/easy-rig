// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace rig {

class WhisperRoom {
public:
    // Whisper supplies a rate in the interval 8–192 kHz.
    void prepare(double rate) noexcept {
        directSlew = 1. - std::exp(-2. * std::numbers::pi * 2200. / rate);
        reflectionSlew = 1. - std::exp(-2. * std::numbers::pi * 3150. / rate);
        for (std::size_t i = 0; i < taps.size(); ++i)
            delays[i] = std::size_t(std::lround(taps[i].seconds * rate));
        clear();
    }

    void clear() noexcept {
        write = valid = 0;
        directLow = reflectionLow = 0.;
    }

    std::array<double, 2> next(double input) noexcept {
        directLow += directSlew * (input - directLow);
        reflectionLow += reflectionSlew * (input - reflectionLow);
        const double direct = .68 * (input + .16 * (directLow - input));

        double mid = 0., side = 0.;
        for (std::size_t i = 0; i < taps.size(); ++i) {
            const auto delay = delays[i];
            if (delay > valid) break;
            const double reflected = history[(write + history.size() - delay) & indexMask];
            mid += taps[i].mid * reflected;
            side += taps[i].side * reflected;
        }
        history[write] = float(reflectionLow);
        write = (write + 1) & indexMask;
        if (valid < delays.back()) ++valid;
        const double center = direct + 1.20 * mid;
        const double spread = 1.20 * side;
        // Level trim based on the same played guitar used for comparison.
        constexpr double outputTrim = 1.080;
        return {outputTrim * (center + spread), outputTrim * (center - spread)};
    }

private:
    struct Tap { double seconds, mid, side; };
    // Staggered arrivals share a center component and reflect differently on
    // each side. The center remains present when a host plays back in mono.
    static constexpr std::array<Tap, 7> taps{{
        {.0077, .21, .110}, {.0129, .28, -.065}, {.0183, -.14, .137},
        {.0247, .22, -.104}, {.0329, .144, .0568}, {.0419, -.136, .0728},
        {.0470, .104, -.1144},
    }};
    static constexpr std::size_t historySize = 1u << 14;
    static constexpr std::size_t indexMask = historySize - 1;
    static_assert(taps.back().seconds * 192000. < historySize - 1);

    std::array<float, historySize> history{};
    std::array<std::size_t, taps.size()> delays{};
    std::size_t write = 0, valid = 0;
    double directSlew = 0., reflectionSlew = 0.;
    double directLow = 0., reflectionLow = 0.;
};

} // namespace rig
