// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "WhisperRoom.h"
#include "WhisperVoiceData.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace rig {

// The player follows the guitar's dynamics while it is sounding.
class Whisper {
public:
    void prepare(double sampleRate, std::uint64_t seed) noexcept {
        rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000., 192000.) : 48000.;
        randomSeed = seed != 0 ? seed : 0x6d697374ULL;
        rampLength = framesFor(.025);
        minimumPlaying = framesFor(.037);
        quietLimit = framesFor(.018);
        detectorAttack = coefficient(.008);
        detectorRelease = coefficient(.018);
        colorSlew = coefficient(.032);
        dcSlew = coefficient(.008);
        lowSlew = 1. - std::exp(-2. * std::numbers::pi * 1050. / rate);
        pickAttack = coefficient(.0032);
        pickRelease = coefficient(.017);
        averageSlew = coefficient(.108);
        accentAttack = coefficient(.013);
        accentRelease = coefficient(.087);
        speakerAttack = coefficient(.010);
        speakerRelease = coefficient(.048);
        speakerToneSlew = coefficient(.029);
        speakerLowSlew = 1. - std::exp(-2. * std::numbers::pi * 1300. / rate);
        tuckAttack = coefficient(.012);
        tuckRelease = coefficient(.058);
        clickAttack = coefficient(.00026);
        clickRelease = coefficient(.005);
        clickAverageSlew = coefficient(.020);
        fadeInStep = 1. / framesFor(.075);
        fadeOutStep = 1. / framesFor(.073);
        mouthFilter.set(1050., rate, 1.55);
        rumbleCut.set(380., rate, std::numbers::sqrt2);
        edgeFilter.set(std::min(4400., .43 * rate), rate, std::numbers::sqrt2);
        airFilter.set(2280., rate, std::numbers::sqrt2);
        room.prepare(rate);
        previousSlice = -1;
        remainingSlices = 0;
        clear();
        prepareResampler();
    }

    void resetPlayback(std::uint64_t seed) noexcept {
        randomSeed = seed != 0 ? seed : 0x6d697374ULL;
        previousSlice = -1;
        remainingSlices = 0;
        clear();
    }

    void clear() noexcept {
        resetDetector();
        clearVoices();
        amount = gain = targetGain = gainStep = 0.;
        rampRemaining = 0;
        playMix = 0.;
    }

    void setAmount(float value) noexcept {
        const double level = std::isfinite(value) ? std::clamp(double(value) / 10., 0., 1.) : 0.;
        if (level == amount) return;
        if (level == 0.) {
            playing = false;
            playingFrames = 0;
        } else if (amount == 0. && !active()) {
            resetDetector();
        }
        amount = level;
        targetGain = .183 * amount * std::sqrt(amount);
        rampRemaining = rampLength;
        gainStep = (targetGain - gain) / rampRemaining;
    }

    bool active() const noexcept { return gain > 0. || targetGain > 0.; }

    std::array<double, 2> next(double input, double left, double right) noexcept {
        if (rampRemaining > 0) {
            gain += gainStep;
            if (--rampRemaining == 0) gain = targetGain;
        }
        if (gain == 0.) {
            if (hasVoices) clearVoices();
            playMix = 0.;
            return {};
        }

        const bool freshInput = amount > 0. && track(std::isfinite(input) ? std::clamp(input, -4., 4.) : 0.);
        followSpeaker(left, right);
        playMix = playing ? std::min(1., playMix + fadeInStep) : std::max(0., playMix - fadeOutStep);
        if (playMix == 0.) {
            if (hasVoices) clearVoices();
            return {};
        }
        if (playing && untilNext > 0) --untilNext;
        if (playing && freshInput && untilNext == 0) {
            for (auto& voice : voices) {
                if (voice.length != 0) continue;
                beginVoice(voice);
                break;
            }
        }

        double mixed = 0., taperSum = 0.;
        for (auto& voice : voices) {
            if (voice.length == 0) continue;
            const double start = voice.cursor / voice.fadeIn;
            const double tail = (voice.length - 1. - voice.cursor) / voice.fadeOut;
            const double taper = smooth(std::clamp(std::min(start, tail), 0., 1.));
            mixed += taper * voice.accent * read(voice);
            taperSum += taper;
            voice.cursor += voice.step;
            if (voice.cursor >= voice.length - 1.) voice.length = 0;
        }
        const double voice = mixed / std::max(1., taperSum);
        const double shaded = .75 * voice - .405 * mouthFilter.bandpass(voice);
        const double filtered = edgeFilter.lowpass(rumbleCut.highpass(shaded));
        const double air = airFilter.highpass(filtered);
        const double clickGain = tameClicks(air);
        const double airGain = (.92 + .055 * clickGain + .28 * speakerColor) * clickGain;
        // The same short click often has a quieter knock below the air band.
        const double bodyGain = .72 + .28 * clickGain;
        const double audible = bodyGain * (filtered - air) + airGain * air;
        const double inputLevel = std::min(1.48, signalEnvelope / (.019 + .51 * signalEnvelope));
        const double voiceSample = std::clamp(audible, -1., 1.);
        const double dynamics = gain * smooth(playMix) * inputLevel * (.73 + .50 * pickAccent);

        // Follow the sound that actually reaches the mix. A smooth relative
        // ceiling lets a chord carry the whisper as its notes change level.
        const double voiceMagnitude = std::abs(voiceSample * dynamics);
        voiceEnvelope += (voiceMagnitude > voiceEnvelope ? speakerAttack : speakerRelease)
                       * (voiceMagnitude - voiceEnvelope);
        const double speakerMean = .5 * (speakerEnvelope[0] + speakerEnvelope[1]);
        const double ceiling = (.36 * speakerMean + .64 * speakerMid) * (.054 + .113 * amount);
        const double targetTuck = ceiling / std::sqrt(1.e-16 + ceiling * ceiling + voiceEnvelope * voiceEnvelope);
        tuckedGain += (targetTuck < tuckedGain ? tuckAttack : tuckRelease) * (targetTuck - tuckedGain);
        // Apply the current guitar dynamics to all arrivals, including the
        // delayed sound, so the room follows the pick and fades with it.
        const auto image = room.next(voiceSample);
        const double roomGain = dynamics * tuckedGain;
        const double scale = 1. / std::max(1.e-7, speakerMean);
        return {image[0] * roomGain * std::min(1.5, speakerEnvelope[0] * scale),
                image[1] * roomGain * std::min(1.5, speakerEnvelope[1] * scale)};
    }

private:
    static constexpr int phases = 48;
    static constexpr int taps = 16;
    static constexpr int firstTap = 1 - taps / 2;
    static constexpr int sliceCount = int(whisperVoiceData::slices.size());
    static_assert(sliceCount >= 2, "Provide at least two phrases");
    static_assert([] {
        for (const auto& slice : whisperVoiceData::slices) {
            if (slice.offset > whisperVoiceData::samples.size()
                || slice.length > whisperVoiceData::samples.size() - slice.offset
                || slice.length < whisperVoiceData::sampleRate * .40
                || slice.length > whisperVoiceData::sampleRate * 1.10) return false;
        }
        return true;
    }(), "Phrases must be short and within the private bank");

    struct Clip {
        int slice = 0;
        int length = 0;
        double cursor = 0., step = 1.;
        double fadeIn = 1., fadeOut = 1.;
        double accent = 1.;
    };

    // With fixed damping the high-pass and bands share a stable topology.
    struct Filter {
        struct Stages { double band, low; };
        double s1 = 0., s2 = 0., g = 0., a = 1., k = 1.14;
        void set(double hz, double sampleRate, double damping = 1.14) noexcept {
            g = std::tan(std::numbers::pi * hz / sampleRate);
            k = damping;
            a = 1. / (1. + g * (g + k));
        }
        Stages process(double input) noexcept {
            const double v = (s1 + g * (input - s2)) * a;
            const double low = s2 + g * v;
            s1 = 2. * v - s1;
            s2 = 2. * low - s2;
            return {v, low};
        }
        double bandpass(double input) noexcept { return process(input).band; }
        double lowpass(double input) noexcept { return process(input).low; }
        double highpass(double input) noexcept {
            const auto stages = process(input);
            return input - k * stages.band - stages.low;
        }
        void clear() noexcept { s1 = s2 = 0.; }
    };

    double randomUnit() noexcept {
        randomSeed ^= randomSeed >> 12;
        randomSeed ^= randomSeed << 25;
        randomSeed ^= randomSeed >> 27;
        return double((randomSeed * 0x2545f4914f6cdd1dULL) >> 40) * (1. / 16777216.);
    }

    static double smooth(double t) noexcept { return t * t * (3. - 2. * t); }
    double coefficient(double seconds) const noexcept { return 1. - std::exp(-1. / (seconds * rate)); }
    int framesFor(double seconds) const noexcept { return std::max(1, int(std::round(seconds * rate))); }

    void resetDetector() noexcept {
        signalEnvelope = highEnvelope = dc = lowBand = 0.;
        pickEnvelope = playingAverage = pickAccent = 0.;
        speakerEnvelope = {};
        speakerLow = {};
        speakerMid = speakerTop = 0.;
        speakerColor = .5;
        inputColor = .5;
        playing = false;
        quietFrames = playingFrames = 0;
    }

    void clearVoices() noexcept {
        voices = {};
        mouthFilter.clear();
        rumbleCut.clear();
        edgeFilter.clear();
        airFilter.clear();
        room.clear();
        clickPeak = clickAverage = 0.;
        voiceEnvelope = 0.;
        tuckedGain = 1.;
        untilNext = 0;
        hasVoices = false;
    }

    bool track(double input) noexcept {
        dc += dcSlew * (input - dc);
        const double clean = input - dc;
        lowBand += lowSlew * (clean - lowBand);
        const double magnitude = std::abs(clean);
        signalEnvelope += (magnitude > signalEnvelope ? detectorAttack : detectorRelease)
                        * (magnitude - signalEnvelope);
        highEnvelope += colorSlew * (std::abs(clean - lowBand) - highEnvelope);
        // Follow the pick's short push relative to the recent level. This
        // bends the voice already playing and never starts another clip.
        pickEnvelope += (magnitude > pickEnvelope ? pickAttack : pickRelease) * (magnitude - pickEnvelope);
        playingAverage += averageSlew * (signalEnvelope - playingAverage);
        const double accent = smooth(std::clamp((pickEnvelope - 1.07 * playingAverage)
                                              / (.0045 + .75 * playingAverage), 0., 1.));
        pickAccent += (accent > pickAccent ? accentAttack : accentRelease) * (accent - pickAccent);
        // Use a fresh sample to start each clip; the DC filter's decay alone
        // cannot launch one at the end of playing.
        const bool fresh = std::abs(input) > .00135 && magnitude > .0011;
        quietFrames = fresh ? 0 : std::min(quietLimit, quietFrames + 1);
        if (quietFrames >= quietLimit || signalEnvelope < (playing ? .0011 : .0022)) {
            playing = false;
            playingFrames = 0;
            return false;
        }
        if (!playing && fresh && ++playingFrames >= minimumPlaying) playing = true;
        if (fresh)
            inputColor += colorSlew * (std::clamp(1.65 * highEnvelope / signalEnvelope, 0., 1.) - inputColor);
        return fresh;
    }

    void followSpeaker(double left, double right) noexcept {
        const double sample[] = {
            std::isfinite(left) ? std::clamp(left, -8., 8.) : 0.,
            std::isfinite(right) ? std::clamp(right, -8., 8.) : 0.
        };
        double upper = 0.;
        for (std::size_t channel = 0; channel < speakerEnvelope.size(); ++channel) {
            const double input = sample[channel];
            const double magnitude = std::abs(input);
            auto& level = speakerEnvelope[channel];
            level += (magnitude > level ? speakerAttack : speakerRelease) * (magnitude - level);
            speakerLow[channel] += speakerLowSlew * (input - speakerLow[channel]);
            upper += .5 * std::abs(input - speakerLow[channel]);
        }
        const double mid = std::abs(.5 * (sample[0] + sample[1]));
        speakerMid += (mid > speakerMid ? speakerAttack : speakerRelease) * (mid - speakerMid);
        speakerTop += speakerToneSlew * (upper - speakerTop);
        const double total = .5 * (speakerEnvelope[0] + speakerEnvelope[1]);
        if (total > .0005) {
            const double color = std::clamp(2.30 * speakerTop / (total + .0004), 0., 1.);
            speakerColor += speakerToneSlew * (color - speakerColor);
        }
    }

    int takeSlice() noexcept {
        if (remainingSlices == 0) {
            for (int i = 0; i < sliceCount; ++i) sliceOrder[std::size_t(i)] = i;
            remainingSlices = sliceCount;
        }
        // Draw each slice once per cycle, also avoiding a repeat across cycles.
        const bool avoidPrevious = remainingSlices == sliceCount && previousSlice >= 0;
        int choice = int(randomUnit() * (remainingSlices - int(avoidPrevious)));
        if (avoidPrevious && choice >= previousSlice) ++choice;
        const auto index = std::size_t(choice);
        previousSlice = sliceOrder[index];
        sliceOrder[index] = sliceOrder[std::size_t(--remainingSlices)];
        return previousSlice;
    }

    void beginVoice(Clip& clip) noexcept {
        clip.slice = takeSlice();
        clip.length = int(whisperVoiceData::slices[std::size_t(clip.slice)].length);
        clip.cursor = 0.;
        const double strength = std::clamp(std::sqrt(signalEnvelope / .09), 0., 1.);
        clip.step = whisperVoiceData::sampleRate / rate
                  * (.91 + .10 * strength + .045 * inputColor + .025 * randomUnit());
        clip.fadeIn = .094 * whisperVoiceData::sampleRate;
        clip.fadeOut = .126 * whisperVoiceData::sampleRate;
        clip.accent = .74 + .20 * strength;
        const double spacing = .23 * (1. - amount) - .18 * amount + .045 * randomUnit();
        untilNext = std::max(1, int(std::round(clip.length / clip.step + spacing * rate)));
        hasVoices = true;
    }

    double tameClicks(double air) noexcept {
        const double level = std::abs(air);
        clickPeak += (level > clickPeak ? clickAttack : clickRelease) * (level - clickPeak);
        clickAverage += clickAverageSlew * (level - clickAverage);
        // Shave brief upper-band peaks while leaving sustained breath intact.
        const double threshold = 3.4 * clickAverage + .0012;
        const double ratio = threshold / std::max(threshold, clickPeak);
        return std::max(.36, ratio * ratio);
    }

    void prepareResampler() noexcept {
        const double cutoff = std::min(.47, .46 * rate / (whisperVoiceData::sampleRate * 1.08));
        for (int phase = 0; phase <= phases; ++phase) {
            auto& kernel = kernels[std::size_t(phase)];
            const double fraction = double(phase) / phases;
            double sum = 0.;
            for (int tap = 0; tap < taps; ++tap) {
                const double distance = firstTap + tap - fraction;
                const double angle = 2. * std::numbers::pi * cutoff * distance;
                const double sinc = std::abs(angle) < 1.e-12 ? 1. : std::sin(angle) / angle;
                const double window = .5 + .5 * std::cos(std::numbers::pi * distance / (taps * .5));
                kernel[std::size_t(tap)] = float(sinc * window);
                sum += kernel[std::size_t(tap)];
            }
            for (auto& weight : kernel) weight = float(weight / sum);
        }
    }

    double read(const Clip& clip) const noexcept {
        const auto& span = whisperVoiceData::slices[std::size_t(clip.slice)];
        const int sourceIndex = int(clip.cursor);
        const double phase = (clip.cursor - sourceIndex) * phases;
        const int leftPhase = std::min(int(phase), phases - 1);
        const auto& left = kernels[std::size_t(leftPhase)];
        const auto& right = kernels[std::size_t(leftPhase + 1)];
        const double fraction = phase - leftPhase;
        const int first = sourceIndex + firstTap;
        const int firstValidTap = std::max(0, -first);
        const int endValidTap = std::min(taps, int(span.length) - first);
        double result = 0.;
        for (int tap = firstValidTap; tap < endValidTap; ++tap) {
            const auto at = std::size_t(tap);
            const auto value = whisperVoiceData::samples[std::size_t(span.offset) + std::size_t(first + tap)];
            result += std::lerp(double(left[at]), double(right[at]), fraction) * value;
        }
        return result * (1. / 32768.);
    }

    std::array<std::array<float, taps>, phases + 1> kernels{};
    std::array<Clip, 2> voices{};
    Filter mouthFilter, rumbleCut, edgeFilter, airFilter;
    WhisperRoom room;
    std::array<double, 2> speakerEnvelope{}, speakerLow{};
    std::uint64_t randomSeed = 1;
    double rate = 48000.;
    double amount = 0., gain = 0., targetGain = 0., gainStep = 0.;
    double signalEnvelope = 0., highEnvelope = 0., dc = 0., lowBand = 0.;
    double pickEnvelope = 0., playingAverage = 0., pickAccent = 0.;
    double speakerMid = 0., speakerTop = 0., speakerColor = .5, voiceEnvelope = 0., tuckedGain = 1.;
    double clickPeak = 0., clickAverage = 0.;
    double inputColor = .5, playMix = 0.;
    double detectorAttack = 0., detectorRelease = 0., colorSlew = 0., dcSlew = 0.;
    double lowSlew = 0., fadeInStep = 0., fadeOutStep = 0.;
    double pickAttack = 0., pickRelease = 0., averageSlew = 0., accentAttack = 0., accentRelease = 0.;
    double speakerAttack = 0., speakerRelease = 0., speakerToneSlew = 0., speakerLowSlew = 0.;
    double tuckAttack = 0., tuckRelease = 0.;
    double clickAttack = 0., clickRelease = 0., clickAverageSlew = 0.;
    int rampLength = 1200, rampRemaining = 0, minimumPlaying = 2496;
    int untilNext = 0;
    int playingFrames = 0, quietFrames = 0, quietLimit = 864;
    std::array<int, sliceCount> sliceOrder{};
    int previousSlice = -1, remainingSlices = 0;
    bool playing = false, hasVoices = false;
};

} // namespace rig
