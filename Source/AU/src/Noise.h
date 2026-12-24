// SPDX-License-Identifier: GPL-3.0-only
// Noise generation and one-pole low-pass adapted from CHOW Tape Model's
// DegradeNoise / DegradeFilter, by Jatin Chowdhury (GPLv3), commit
// 604372e4ffd9690c3e283362e4598cb43edbb475. See third_party/CHOWTapeNoise.
// Easy Rig adds a guitar envelope, a voiced noise path, and independent
// random motion for the noise level and colour. Texture also shapes a short
// bright grain on each pick and a darker noise layer during sustain.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace rig {
class Noise {
public:
    void prepare(double rate, std::uint64_t seed) noexcept {
        sampleRate = rate;
        noiseSeed = seed & seedMask;
        motionSeed = (seed ^ 0x9e3779b97f4aULL) & seedMask;
        rampLength = std::max(1, int(std::ceil(rate * .02)));
        maxFilter = filterCoefficient(rate * .46);
        noiseHighPass = highPassCoefficient(80.);
        detectorHighPass = highPassCoefficient(35.);
        noiseScale = std::sqrt(rate / 48000.);
        fastMotion.prepare(rate, .025);
        slowMotion.prepare(rate, .15);
        pickGrain.prepare(rate);
        level.reset(0.);
        previousInput = detector = envelope = 0.;
        clearNoiseHistory();

        toneSetting = textureSetting = attackSetting = releaseSetting = -1.;
        setShape(5.f, 3.f, 1.5f, 28.f);
    }

    void setAmount(float amount) noexcept {
        const double knob = finiteRange(amount, 0., 10., 0.);
        level.setTarget(.1 * std::pow(knob / 10., 2.2), rampLength);
    }

    void setShape(float tone, float texture, float attackMs, float releaseMs) noexcept {
        const double nextTone = finiteRange(tone, 0., 10., 5.);
        const double nextTexture = finiteRange(texture, 0., 10., 3.);
        const double nextAttack = finiteRange(attackMs, .2, 30., 1.5);
        const double nextRelease = finiteRange(releaseMs, 8., 180., 28.);
        const int smoothing = active() ? rampLength : 0;
        if (nextTone != toneSetting) {
            toneSetting = nextTone;
            const double upperHz = std::min(12000., sampleRate * .4);
            const double middleHz = std::min(6000., upperHz * .6);
            const double cutoff = nextTone <= 5.
                ? 700. * std::pow(middleHz / 700., nextTone / 5.)
                : middleHz * std::pow(upperHz / middleHz, (nextTone - 5.) / 5.);
            const double toneCoefficient = filterCoefficient(cutoff);
            lowPass.setTarget(toneCoefficient, smoothing);
            // The impulse energy of this particular one-pole low-pass is b.
            // Compensate against its centre cutoff so Tone doesn't double as Volume.
            toneGain.setTarget(std::sqrt(filterCoefficient(middleHz) / toneCoefficient), smoothing);
        }
        if (nextTexture != textureSetting) {
            textureSetting = nextTexture;
            motionDepth.setTarget(nextTexture / 10., smoothing);
        }
        if (nextAttack != attackSetting) {
            attackSetting = nextAttack;
            attackRate.setTarget(timeCoefficient(nextAttack), smoothing);
        }
        if (nextRelease != releaseSetting) {
            releaseSetting = nextRelease;
            releaseRate.setTarget(timeCoefficient(nextRelease), smoothing);
        }
    }

    bool active() const noexcept { return level.current > 0. || level.remaining > 0; }

    double next(float guitarInput) noexcept {
        const double gain = level.next();
        const double lowPassBase = lowPass.next();
        const double normalizedGain = toneGain.next();
        const double texture = motionDepth.next();
        const double attack = attackRate.next();
        const double release = releaseRate.next();
        if (gain == 0.) {
            clearNoiseHistory();
            pickGrain.reset();
            previousInput = detector = envelope = 0.;
            return 0.;
        }

        // Trigger on dry input, independently of amp compression, the noise
        // gate, the cabinet and any spring tail.
        const double input = finiteRange(guitarInput, -8., 8., 0.);
        detector = detectorHighPass * (detector + input - previousInput);
        previousInput = input;
        const double magnitude = std::min(1., std::abs(detector));
        envelope += (magnitude > envelope ? attack : release) * (magnitude - envelope);
        const double grain = pickGrain.next(detector, magnitude);

        // Soft onset between -68 and -50 dBFS, with an exact silent floor.
        constexpr double floor = .000398107;
        constexpr double kneeTop = .003162278;
        const double knee = std::clamp((envelope - floor) / (kneeTop - floor), 0., 1.);
        if (knee == 0.) {
            clearNoiseHistory();
            return 0.;
        }
        const double pickLevel = std::min(envelope / .075, 1.);
        const double dynamics = pickLevel * knee * knee * (3. - 2. * knee);

        double brightness = lowPassBase;
        double textureGain = 1.;
        if (texture > 0.) {
            // Keep a fine layer after the pick. The independent grain envelope
            // brings the noise forward and brightens it on each new attack.
            textureGain += texture * (.55 * fastMotion.next(motionSeed) + .65 * grain - .07);
            brightness *= 1. + texture * (.22 * slowMotion.next(motionSeed) + .15 * pickLevel - .25 + 1.30 * grain);
            brightness = std::min(brightness, maxFilter);
        }

        const double white = .5 * nextBipolar(noiseSeed) * noiseScale;
        const double low = lowState + brightness * white;
        lowState = brightness * white + (1. - 2. * brightness) * low;
        highState = noiseHighPass * (highState + low - previousLow);
        previousLow = low;
        return highState * normalizedGain * textureGain * gain * dynamics;
    }

private:
    static constexpr std::uint64_t seedMask = 0xffffffffffffULL;

    static double nextBipolar(std::uint64_t& state) noexcept {
        // The 48-bit LCG family used by JUCE Random in CHOW, with independent
        // audio and motion streams. No shared RNG or callback allocation.
        state = (state * 0x5deece66dULL + 11) & seedMask;
        return double(state >> 16) / 2147483648. - 1.;
    }

    static double finiteRange(double value, double minimum, double maximum, double fallback) noexcept {
        return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
    }

    double filterCoefficient(double cutoff) const noexcept {
        const double tangent = std::tan(std::numbers::pi * cutoff / sampleRate);
        return tangent / (1. + tangent);
    }

    double highPassCoefficient(double cutoff) const noexcept {
        return std::exp(-2. * std::numbers::pi * cutoff / sampleRate);
    }

    double timeCoefficient(double milliseconds) const noexcept {
        return 1. - std::exp(-1000. / (milliseconds * sampleRate));
    }

    struct Ramp {
        double current = 0., target = 0., step = 0.;
        int remaining = 0;

        void reset(double value) noexcept { current = target = value; remaining = 0; }
        void setTarget(double value, int samples) noexcept {
            if (samples == 0) {
                reset(value);
            } else if (value != target) {
                target = value;
                remaining = samples;
                step = (target - current) / samples;
            }
        }
        double next() noexcept {
            if (remaining > 0) {
                current += step;
                if (--remaining == 0) current = target;
            }
            return current;
        }
    };

    struct RandomMotion {
        double nominalLength = 1., from = 0., to = 0., phase = 1., increment = 1.;

        void prepare(double rate, double seconds) noexcept { nominalLength = rate * seconds; }
        void reset() noexcept { from = to = 0.; phase = 1.; }
        double next(std::uint64_t& seed) noexcept {
            if (phase >= 1.) {
                from = to;
                to = nextBipolar(seed);
                phase = 0.;
                increment = 1. / (nominalLength * (1. + .35 * nextBipolar(seed)));
            }
            const double weight = phase * phase * (3. - 2. * phase);
            phase += increment;
            return from + (to - from) * weight;
        }
    };

    struct PickGrain {
        void prepare(double rate) noexcept {
            const auto coefficient = [rate](double seconds) { return 1. - std::exp(-1. / (rate * seconds)); };
            edgePole = std::exp(-2. * std::numbers::pi * 1100. / rate);
            bodyRate = coefficient(.0048);
            edgeRate = coefficient(.003);
            slowRate = coefficient(.032);
            fadeInRate = coefficient(.001);
            decayMultiplier = 1. - coefficient(.016);
            minSpacing = int(std::ceil(.027 * rate));
            reset();
        }

        void reset() noexcept {
            previous = high = fastBody = slowBody = fastEdge = slowEdge = drive = grain = 0.;
            cooldown = 0;
            bodyArmed = edgeArmed = true;
        }

        double next(double signal, double body) noexcept {
            high = edgePole * (high + signal - previous);
            previous = signal;
            const double edge = std::min(1., std::abs(high));
            fastBody += bodyRate * (body - fastBody);
            slowBody += slowRate * (body - slowBody);
            fastEdge += edgeRate * (edge - fastEdge);
            slowEdge += slowRate * (edge - slowEdge);

            // Body catches an isolated attack. The high-passed sidechain also
            // catches a pick over an already ringing note. Both smooth over
            // rectified waveform peaks rather than reacting to each crossing.
            const double bodyRise = (fastBody - slowBody) / (.004 + slowBody);
            const double edgeRise = (fastEdge - slowEdge) / (.001 + slowEdge + .08 * slowBody);
            if (cooldown > 0) --cooldown;
            // Re-arm the broad and bright paths separately. A recent pick can
            // leave body energy elevated while its bright edge has settled.
            // Wait out the pick itself before re-arming, as its bright edge
            // can arrive before the body's energy has even started to rise.
            if (cooldown == 0) {
                if (bodyRise < .02) bodyArmed = true;
                if (edgeRise < .12) edgeArmed = true;
                const double rise = std::max(bodyArmed && bodyRise > .38 ? bodyRise : 0.,
                                             edgeArmed && edgeRise > .35 ? edgeRise : 0.);
                if (rise > 0.) {
                    drive = std::max(drive, std::clamp(.66 + .25 * (rise - .35), .66, 1.));
                    cooldown = minSpacing;
                    bodyArmed = edgeArmed = false;
                }
            }

            grain += fadeInRate * (drive - grain);
            drive *= decayMultiplier;
            return grain;
        }

        double edgePole = 0., bodyRate = 0., edgeRate = 0., slowRate = 0., fadeInRate = 0., decayMultiplier = 0.;
        double previous = 0., high = 0., fastBody = 0., slowBody = 0., fastEdge = 0., slowEdge = 0.;
        double drive = 0., grain = 0.;
        int minSpacing = 0, cooldown = 0;
        bool bodyArmed = true, edgeArmed = true;
    };

    void clearNoiseHistory() noexcept {
        lowState = previousLow = highState = 0.;
        fastMotion.reset();
        slowMotion.reset();
    }

    double sampleRate = 48000., maxFilter = 1., noiseScale = 1.;
    double noiseHighPass = 0., detectorHighPass = 0.;
    double lowState = 0., previousLow = 0., highState = 0.;
    double previousInput = 0., detector = 0., envelope = 0.;
    double toneSetting = -1., textureSetting = -1., attackSetting = -1., releaseSetting = -1.;
    int rampLength = 960;
    std::uint64_t noiseSeed = 1, motionSeed = 1;
    Ramp level, lowPass, toneGain, motionDepth, attackRate, releaseRate;
    RandomMotion fastMotion, slowMotion;
    PickGrain pickGrain;
};
}
