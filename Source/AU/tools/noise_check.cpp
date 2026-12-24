#include "../src/Noise.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <numbers>

static float guitar(int sample, double rate, double amplitude) {
    return float(amplitude * std::sin(2 * std::numbers::pi * 110 * sample / rate));
}

static rig::Noise configuredNoise(float tone, float texture, float attack, float release, double sampleRate = 48000.) {
    rig::Noise noise;
    noise.prepare(sampleRate, 12345);
    noise.setShape(tone, texture, attack, release);
    noise.setAmount(10);
    for (int i = 0; i < int(.025 * sampleRate); ++i) assert(noise.next(0) == 0);
    return noise;
}

struct NoiseStatistics {
    double rms;
    double brightness;
    double windowVariation;
};

static NoiseStatistics measureSteadyNoise(float tone, float texture) {
    auto noise = configuredNoise(tone, texture, 1.5f, 28);
    constexpr int window = 1200, windows = 100;
    double previous = 0, sumRms = 0, sumRmsSquared = 0, differenceEnergy = 0;
    for (int i = 0; i < 4800; ++i) previous = noise.next(guitar(i, 48000, .1));
    for (int band = 0; band < windows; ++band) {
        double energy = 0;
        for (int i = 0; i < window; ++i) {
            const double sample = noise.next(guitar(4800 + band * window + i, 48000, .1));
            const double difference = sample - previous;
            energy += sample * sample;
            differenceEnergy += difference * difference;
            previous = sample;
        }
        const double rms = std::sqrt(energy / window);
        sumRms += rms;
        sumRmsSquared += rms * rms;
    }
    const double mean = sumRms / windows;
    return {std::sqrt(sumRmsSquared / windows), std::sqrt(differenceEnergy / (sumRmsSquared * window)),
            std::sqrt(sumRmsSquared / windows - mean * mean) / mean};
}

static double measureOnset(float attack) {
    auto noise = configuredNoise(5, 0, attack, 28);
    constexpr int duration = 480;
    double energy = 0;
    for (int i = 0; i < duration; ++i) {
        const double sample = noise.next(guitar(i, 48000, .08));
        energy += sample * sample;
    }
    return std::sqrt(energy / duration);
}

static double measureRelease(float release) {
    auto noise = configuredNoise(5, 0, 1.5f, release);
    for (int i = 0; i < 24000; ++i) noise.next(guitar(i, 48000, .08));
    int last = -1;
    for (int i = 0; i < 72000; ++i)
        if (noise.next(0) != 0) last = i;
    assert(last < 60000);
    for (int i = 0; i < 3200; ++i) assert(noise.next(0) == 0);
    return 1000. * last / 48000.;
}

struct SpectralEnergy {
    void add(double sample, double previous) {
        signal += sample * sample;
        difference += (sample - previous) * (sample - previous);
    }

    double brightness() const { return std::sqrt(difference / signal); }
    double signal = 0., difference = 0.;
};

static void checkRepeatedPickGrains(double rate) {
    // A low string keeps ringing through all five restrikes. A brief upper
    // harmonic burst represents the sharp pick edge over its nearly steady body.
    constexpr std::array onsets{.220, .290, .354, .410, .464};
    auto ringing = configuredNoise(5, 10, 1.5f, 28, rate);
    auto picked = ringing;
    std::array<SpectralEnergy, onsets.size()> ringingWindows{}, pickedWindows{};
    SpectralEnergy lateRinging, latePicked;
    double previousRinging = 0., previousPicked = 0.;
    for (int i = 0; i < int(.8 * rate); ++i) {
        const double t = i / rate;
        const double lowString = .055 * std::sin(2. * std::numbers::pi * 82.41 * t);
        double pickHarmonics = 0.;
        for (double onset : onsets) {
            const double age = t - onset;
            if (age >= 0. && age < .03)
                pickHarmonics += .075 * std::exp(-age / .006) * std::sin(2. * std::numbers::pi * 1700. * age);
        }
        const double reference = ringing.next(float(lowString));
        const double withPick = picked.next(float(lowString + pickHarmonics));
        for (size_t pick = 0; pick < onsets.size(); ++pick) {
            const double age = t - onsets[pick];
            if (age >= .002 && age < .016) {
                ringingWindows[pick].add(reference, previousRinging);
                pickedWindows[pick].add(withPick, previousPicked);
            }
        }
        if (t >= .65) {
            lateRinging.add(reference, previousRinging);
            latePicked.add(withPick, previousPicked);
        }
        previousRinging = reference;
        previousPicked = withPick;
    }

    double smallestRise = 2.;
    for (size_t pick = 0; pick < onsets.size(); ++pick) {
        const double rise = pickedWindows[pick].brightness() / ringingWindows[pick].brightness();
        assert(rise > 1.14);
        smallestRise = std::min(smallestRise, rise);
    }
    const double lateRatio = latePicked.brightness() / lateRinging.brightness();
    assert(std::abs(lateRatio - 1.) < .02);
    std::printf("PASS %.0f Hz: all five restrikes brighten, min ratio %.3f; later sustain ratio %.4f\n",
                rate, smallestRise, lateRatio);
}

int main() {
    for (double rate : {44100., 48000., 96000., 192000.}) {
        rig::Noise noise;
        noise.prepare(rate, 12345);
        for (int i = 0; i < int(rate * .1); ++i)
            assert(noise.next(guitar(i, rate, .2)) == 0);
        noise.setAmount(10);
        for (int i = 0; i < int(rate * .3); ++i)
            assert(noise.next(guitar(i, rate, .00015)) == 0);

        const auto play = [&](double amplitude) {
            double energy = 0;
            int count = int(rate * .3);
            for (int i = 0; i < count; ++i) {
                double sample = noise.next(guitar(i, rate, amplitude));
                assert(std::isfinite(sample) && std::abs(sample) < .15);
                energy += sample * sample;
            }
            return std::sqrt(energy / count);
        };
        const auto rest = [&] {
            int lastNonzero = 0;
            for (int i = 0; i < int(rate * .5); ++i)
                if (noise.next(0) != 0) lastNonzero = i;
            assert(lastNonzero > 0 && lastNonzero < int(rate * .25));
            return 1000. * lastNonzero / rate;
        };

        double soft = play(.008);
        double softRelease = rest();
        double strong = play(.08);
        double strongRelease = rest();
        assert(soft > .0001 && strong > soft * 4);
        assert(play(.02) > soft);
        noise.setAmount(0);
        for (int i = 0; i < int(std::ceil(rate * .02)); ++i)
            noise.next(guitar(i, rate, .06));
        assert(!noise.active());
        for (int i = 0; i < 500; ++i)
            assert(noise.next(guitar(i, rate, .06)) == 0);
        std::printf("PASS %.0f Hz: soft RMS %.7f, strong RMS %.7f, zero after %.1f/%.1f ms; quiet floor, retrigger and amount-off verified\n",
                    rate, soft, strong, softRelease, strongRelease);
    }

    rig::Noise a, b, independent;
    a.prepare(48000, 12345);
    b.prepare(48000, 12345);
    independent.prepare(48000, 98765);
    independent.setAmount(10);
    for (int i = 0; i < 30000; ++i) {
        if (i % 731 == 0) a.setAmount(10);
        if (i % 17 == 0) b.setAmount(10);
        float input = guitar(i, 48000, .06);
        double x = a.next(input), y = b.next(input), z = independent.next(input);
        assert(x == y);
        if (i > 2500) assert(x != z);
    }
    a.setAmount(NAN);
    for (int i = 0; i < 960; ++i) assert(std::isfinite(a.next(INFINITY)));
    assert(!a.active());
    std::puts("PASS independent generator, segmentation invariance, NaN/Inf handling");

    const auto dark = measureSteadyNoise(0, 0), bright = measureSteadyNoise(10, 0);
    assert(bright.brightness > dark.brightness * 2);
    assert(std::abs(20. * std::log10(bright.rms / dark.rms)) < 2.);
    const auto smooth = measureSteadyNoise(5, 0), textured = measureSteadyNoise(5, 10);
    assert(textured.windowVariation > smooth.windowVariation * 3.);

    const double fastOnset = measureOnset(.2f), slowOnset = measureOnset(30.f);
    const double shortRelease = measureRelease(8), longRelease = measureRelease(180);
    assert(fastOnset > slowOnset * 3.);
    assert(shortRelease > 10. && shortRelease < 100.);
    assert(longRelease > shortRelease * 10. && longRelease < 1250.);
    std::printf("PASS Tone brightness %.3f -> %.3f, RMS shift %.2f dB\n", dark.brightness, bright.brightness,
                20. * std::log10(bright.rms / dark.rms));
    std::printf("PASS Texture 25 ms RMS variation %.3f -> %.3f\n", smooth.windowVariation, textured.windowVariation);
    std::printf("PASS Attack 10 ms onset RMS fast %.5f / slow %.5f, Release reaches zero %.1f / %.1f ms\n",
                fastOnset, slowOnset, shortRelease, longRelease);

    for (double rate : {8000., 44100., 48000., 96000., 192000.})
        checkRepeatedPickGrains(rate);

    for (double rate : {8000., 192000.}) {
        auto noise = rig::Noise{};
        noise.prepare(rate, 12345);
        noise.setShape(0, 10, .2f, 180);
        noise.setAmount(10);
        for (int i = 0; i < int(rate); ++i) {
            if (i % 317 == 0) noise.setShape(float((i / 317) % 2 * 10), NAN, -1, INFINITY);
            const double sample = noise.next(guitar(i, rate, .7));
            assert(std::isfinite(sample) && std::abs(sample) < .3);
        }
    }
    std::puts("PASS live parameter sweeps at minimum and maximum sample rates");
}
