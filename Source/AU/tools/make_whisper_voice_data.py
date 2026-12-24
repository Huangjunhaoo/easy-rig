#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Rebuild the CC0 voice bank from the documented 24 kHz mono previews."""
import argparse
import array
import hashlib
import json
import math
from pathlib import Path
import wave

RATE = 24000
SOURCES = (
    ('frosthardr-346638', ((10., 11.9), (25., 26.9), (28., 29.9), (31., 32.9),
                         (35., 36.9), (40., 42.9)), .019),
    ('BlueSiren-377743', ((.38, 2.1), (2.7, 5.3), (5.7, 7.5), (7.9, 10.35)), .045),
)


def read_wave(path):
    with wave.open(str(path), 'rb') as file:
        if (file.getframerate(), file.getnchannels(), file.getsampwidth()) != (RATE, 1, 2):
            raise ValueError(f'Expected mono 24 kHz PCM16: {path}')
        pcm = array.array('h')
        pcm.frombytes(file.readframes(file.getnframes()))
    return pcm


def condition(pcm):
    """Remove proximity rumble while keeping the shape of the breath and consonants."""
    rumble = 0.
    filtered = 0.
    high = 1. - math.exp(-math.tau * 125. / RATE)
    low = 1. - math.exp(-math.tau * 6900. / RATE)
    voice = array.array('f')
    for value in pcm:
        unit = value / 32768.
        rumble += high * (unit - rumble)
        filtered += low * (unit - rumble - filtered)
        voice.append(filtered)
    return voice


def clip_boundaries(samples, start, stop):
    # Prefer lower-energy cut points within +/- 14 ms of each nominal edge.
    radius, nearby, step = round(.014 * RATE), round(.004 * RATE), round(.002 * RATE)
    def quiet_point(point):
        return min(range(point - radius, point + radius + 1, step),
                   key=lambda n: sum(x * x for x in samples[n - nearby:n + nearby]))
    return quiet_point(start), quiet_point(stop)


def prepare_bank(directory):
    levels = (.168, .216, .194, .234, .149, .206)
    data, slices, provenance = [], [], []
    for voice, (stem, regions, min_rms) in enumerate(SOURCES):
        path = directory / f'{stem}.wav'
        samples = condition(read_wave(path))
        chosen = []
        for lo, hi in regions:
            time = lo
            while time + .28 < hi and len(chosen) < 21:
                length = levels[len(chosen) % len(levels)]
                start, stop = clip_boundaries(samples, round(time * RATE), round((time + length) * RATE))
                bank = samples[start:stop]
                rms = math.sqrt(sum(x * x for x in bank) / len(bank))
                if rms >= min_rms:
                    gain = min(.14 / rms, .85 / max(map(abs, bank)))
                    slices.append((len(data), len(bank), voice))
                    data.extend(round(gain * x * 32767) for x in bank)
                    chosen.append((start, stop))
                time += .355
        if len(chosen) < 8:
            raise ValueError(f'Not enough voiced fragments in {path}')
        provenance.append(dict(input=path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                               sample_spans=chosen, voice=voice, clip_count=len(chosen)))
    return data, slices, provenance


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('preview_wavs', type=Path)
    parser.add_argument('header', type=Path)
    parser.add_argument('report', type=Path)
    args = parser.parse_args()
    data, slices, provenance = prepare_bank(args.preview_wavs)
    with args.header.open('w') as header:
        header.write('''// SPDX-License-Identifier: CC0-1.0
// Voice fragments from CC0 recordings by frosthardr (346638) and BlueSiren (377743).
// Sources, preview checksums and reproducible extraction in THIRD_PARTY.md.
#pragma once
#include <array>
#include <cstdint>
namespace rig::whisperVoiceData {
struct Slice { std::uint32_t offset; std::uint32_t length; std::uint32_t voice; };
inline constexpr double sampleRate = 24000.;
''')
        header.write(f'inline constexpr std::array<std::int16_t, {len(data)}> samples{{\n')
        for i in range(0, len(data), 16):
            header.write('    ' + ', '.join(map(str, data[i:i+16])) + ',\n')
        header.write('};\n')
        header.write(f'inline constexpr std::array<Slice, {len(slices)}> slices{{{{\n')
        for position, length, voice in slices:
            header.write(f'    {{{position}, {length}, {voice}}},\n')
        header.write('}};\n} // namespace rig::whisperVoiceData\n')
    args.report.write_text(json.dumps(dict(sample_rate=RATE, bank_frames=len(data), slices=len(slices),
                                           sources=provenance, header_sha256=hashlib.sha256(args.header.read_bytes()).hexdigest()), indent=2)+'\n')
    print(f'{len(slices)} distinct fragments, {len(data) / RATE:.2f} seconds of PCM')


if __name__ == '__main__':
    main()
