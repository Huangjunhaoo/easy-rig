#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Make a local-only Whisper bank from a recording selected by its owner."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile

from make_whisper_voice_data import RATE, clip_boundaries, condition, read_wave


def load_recording(path):
    with tempfile.TemporaryDirectory(prefix='easy-rig-voice-') as directory:
        converted = Path(directory) / 'mono.wav'
        subprocess.run(['/usr/bin/afconvert', '-f', 'WAVE', '-d', f'LEI16@{RATE}',
                        '-c', '1', '--mix', str(path), str(converted)], check=True)
        return condition(read_wave(converted))


def condition_recording(samples):
    energy = [0.]
    high_energy = [0.]
    low = mid = 0.
    low_coefficient = 1. - math.exp(-math.tau * 500. / RATE)
    mid_coefficient = 1. - math.exp(-math.tau * 1950. / RATE)
    for index, sample in enumerate(samples):
        low += low_coefficient * (sample - low)
        sample -= .48 * low
        mid += mid_coefficient * (sample - mid)
        samples[index] = sample
        energy.append(energy[-1] + sample * sample)
        high_energy.append(high_energy[-1] + (sample - mid) ** 2)
    return energy, high_energy


def choose_fragments(samples):
    energy, high_energy = condition_recording(samples)
    lengths = (.081, .104, .090, .126, .071, .111)
    colors = (.39, .22, .48, .17, .31, .25)
    span_length = max(round(.32 * RATE), len(samples) // 42)
    result = []
    for index, left in enumerate(range(0, len(samples) - span_length + 1, span_length)):
        right = left + span_length
        length = round(lengths[index % len(lengths)] * RATE)
        brightness = colors[index % len(colors)]

        def score(start):
            end = start + length
            power = energy[end] - energy[start]
            spectral_ratio = (high_energy[end] - high_energy[start]) / max(1.e-15, power)
            return math.log(max(1.e-15, power / length)) - 8. * (spectral_ratio - brightness) ** 2

        guard = round(.065 * RATE)
        start = max(range(left + guard, right - guard - length, round(.012 * RATE)), key=score)
        start, end = clip_boundaries(samples, start, start + length)
        fragment = samples[start:end]
        rms = math.sqrt(sum(x * x for x in fragment) / len(fragment))
        if rms < 10 ** (-55. / 20.):
            continue
        peak = max(map(abs, fragment))
        gain = min(.135 / rms, .8 / peak)
        result.append((start, end, [round(x * gain * 32767) for x in fragment]))
    if len(result) < 12:
        raise ValueError('The recording did not provide enough distinct articulated fragments.')
    return result


def write_bank(path, fragments):
    pcm = []
    slices = []
    for _, _, fragment in fragments:
        slices.append((len(pcm), len(fragment)))
        pcm.extend(fragment)
    with path.open('w') as header:
        header.write('''// Private voice recording. For local use only.
#pragma once
#include <array>
#include <cstdint>
namespace rig::whisperVoiceData {
struct Slice { std::uint32_t offset; std::uint32_t length; std::uint32_t voice; };
inline constexpr double sampleRate = 24000.;
''')
        header.write(f'inline constexpr std::array<std::int16_t, {len(pcm)}> samples{{\n')
        for i in range(0, len(pcm), 16):
            header.write('    ' + ', '.join(map(str, pcm[i:i + 16])) + ',\n')
        header.write('};\n')
        header.write(f'inline constexpr std::array<Slice, {len(slices)}> slices{{{{\n')
        for offset, length in slices:
            header.write(f'    {{{offset}, {length}, 0}},\n')
        header.write('}};\n} // namespace rig::whisperVoiceData\n')
    return len(pcm)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('recording', type=Path)
    parser.add_argument('header', type=Path)
    parser.add_argument('report', type=Path)
    args = parser.parse_args()
    samples = load_recording(args.recording.resolve(strict=True))
    fragments = choose_fragments(samples)
    frames = write_bank(args.header, fragments)
    args.report.write_text(json.dumps({
        'local_only': True,
        'source_sha256': hashlib.sha256(args.recording.read_bytes()).hexdigest(),
        'source_duration_seconds': len(samples) / RATE,
        'sample_rate': RATE,
        'fragment_count': len(fragments),
        'fragment_source_spans': [[start, end] for start, end, _ in fragments],
        'bank_duration_seconds': frames / RATE,
        'bank_header_sha256': hashlib.sha256(args.header.read_bytes()).hexdigest(),
    }, indent=2) + '\n')
    print(f'{len(fragments)} fragments, {frames / RATE:.2f} seconds of local voice')


if __name__ == '__main__':
    main()
