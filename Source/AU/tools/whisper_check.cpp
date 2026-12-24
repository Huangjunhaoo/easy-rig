// SPDX-License-Identifier: AGPL-3.0-only
#include "../src/Whisper.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <vector>

static void require(bool passed, const char* name) {
    if (!passed) {
        std::fprintf(stderr, "FAIL %s\n", name);
        std::exit(1);
    }
}

static double tone(double t, bool bright = false, double scale = 1.) {
    const double high = bright ? .045 : .004;
    const double low = bright ? .016 : .059;
    return scale * (low * std::sin(2. * std::numbers::pi * 82. * t)
        + high * std::sin(2. * std::numbers::pi * 1927. * t));
}

static std::vector<double> render(double rate, double lead, double length, bool bright = false,
                                  double scale = 1., float amount = 7.f) {
    rig::Whisper whisper;
    whisper.prepare(rate, 0x66ae0deadULL);
    whisper.setAmount(amount);
    std::vector<double> result(std::size_t(rate * 5.5), 0.);
    for (std::size_t i = 0; i < result.size(); ++i) {
        const double t = double(i) / rate;
        const double note = t >= lead && t < lead + length ? tone(t - lead, bright, scale) : 0.;
        result[i] = whisper.next(note, note, note)[0];
        require(std::isfinite(result[i]) && std::abs(result[i]) < .2, "finite, bounded overlapping voices");
    }
    return result;
}

static std::size_t first(const std::vector<double>& signal) {
    return std::size_t(std::find_if(signal.begin(), signal.end(),
                                   [](double value) { return std::abs(value) > 1.e-6; }) - signal.begin());
}

static double occupancy(const std::vector<double>& signal, double rate, double firstTime, double lastTime) {
    const auto hop = std::size_t(.020 * rate);
    int sounding = 0;
    int total = 0;
    for (std::size_t i = std::size_t(firstTime * rate); i + hop <= std::size_t(lastTime * rate); i += hop) {
        double squares = 0.;
        for (std::size_t j = i; j < i + hop; ++j) squares += signal[j] * signal[j];
        sounding += squares > (hop * 1.e-8);
        ++total;
    }
    return double(sounding) / total;
}

static void checkRoom(double rate) {
    rig::WhisperRoom room;
    room.prepare(rate);
    const auto firstReflection = std::size_t(std::lround(.0077 * rate));
    const auto lastReflection = std::size_t(std::lround(.0470 * rate));
    double earlyPeak = 0.;
    for (std::size_t i = 0; i <= lastReflection; ++i) {
        const auto image = room.next(i == 0 ? 1. : 0.);
        if (i == 0) require(image[0] == image[1] && image[0] > .6, "centered direct sound");
        if (i < firstReflection) require(image[0] == image[1], "no arrivals before the first reflection");
        if (i >= firstReflection) earlyPeak = std::max(earlyPeak, std::abs(image[0] - image[1]));
        if (i == lastReflection) require(std::abs(image[0] - image[1]) > .01, "last early arrival");
    }
    require(earlyPeak > .02, "reflections carry stereo differences");
    room.clear();
    for (std::size_t i = 0; i <= lastReflection; ++i)
        require(room.next(0.) == std::array<double, 2>{}, "cleared history stays silent");
}

int main() {
    for (const double rate : {8000., 44100., 48000., 96000., 192000.}) {
        checkRoom(rate);
        const auto silent = render(rate, 0., 0.);
        require(first(silent) == silent.size(), "idle silence stays exact");
        const auto tap = render(rate, .1, .025);
        require(first(tap) == tap.size(), "short taps cannot arm the voice");
        const auto early = render(rate, .5, 1.1);
        const auto late = render(rate, 1.5, 1.1);
        const auto onset = first(early);
        const auto shifted = first(late);
        require(onset < early.size() && shifted < late.size(), "actual notes bring up the voice");
        require(std::abs(double(shifted) - double(onset) - rate) <= 2., "voice follows input timing");
        require(double(onset) / rate > .532 && double(onset) / rate < .68, "gentle onset during playing");
        require(std::none_of(early.begin() + std::size_t(1.695 * rate), early.end(),
                             [](double value) { return value != 0.; }), "no sound after bounded release");
        const auto bright = render(rate, .5, 1.1, true);
        const auto gentle = render(rate, .5, 1.1, false, .21);
        require(first(bright) < bright.size() && first(gentle) < gentle.size() &&
                bright != early && gentle != early, "tone and dynamics shape a quiet and bright voice");
        const auto longNote = render(rate, .2, 4.6, false, 1., 8.f);
        const double held = occupancy(longNote, rate, .32, 4.75);
        require(held > .72, "voice stays present through a long low note");
        std::printf("PASS %.0f Hz, onset %.3fs after playing, held density %.1f%%, exact silence off\n",
                    rate, double(onset) / rate - .5, held * 100.);
    }
    rig::Whisper stopped;
    stopped.prepare(48000., 111);
    stopped.setAmount(9.f);
    for (int i = 0; i < 28000; ++i) {
        const double note = tone(i / 48000.);
        (void)stopped.next(note, note, note);
    }
    stopped.setAmount(std::numeric_limits<float>::quiet_NaN());
    bool fadeHasSound = false;
    for (int i = 0; i < 1200; ++i) {
        const double value = stopped.next(0., 0., 0.)[0];
        require(std::isfinite(value), "safe fade");
        fadeHasSound |= std::abs(value) > 1.e-6;
    }
    require(fadeHasSound, "knob off fades rather than cutting");
    for (int i = 0; i < 8000; ++i) require(stopped.next(.02, .02, .02)[0] == 0., "exact output when off");
    stopped.setAmount(6.f);
    for (int i = 0; i < 48000; ++i) require(stopped.next(0., 0., 0.)[0] == 0., "no stale voice after re-enabling");
    stopped.clear();
    require(!stopped.active(), "clear drops active voices");
    std::puts("PASS knob fade, re-enable on silence, and no stale voices");

    rig::Whisper stereo;
    stereo.prepare(48000., 111);
    stereo.setAmount(9.f);
    bool leftAudible = false;
    for (int i = 0; i < 48000; ++i) {
        const double note = tone(i / 48000.);
        const auto room = stereo.next(note, note, 0.);
        leftAudible |= std::abs(room[0]) > 1.e-5;
        require(room[1] == 0., "Whisper cannot distract from a silent guitar channel");
    }
    require(leftAudible, "Voice still follows the sounding channel");
    stereo.clear();
    stereo.setAmount(10.f);
    for (int i = 0; i < 48000; ++i) {
        const double note = tone(i / 48000.);
        require(stereo.next(note, 0., 0.)[0] == 0., "Whisper is silent when the processed guitar is silent");
    }
    std::puts("PASS stereo placement and following the sounding guitar rather than only its input");
}
