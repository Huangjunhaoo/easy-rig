#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Build private Whisper wisps from the breath and consonants of a local take."""

import argparse
from array import array
import hashlib
import json
import math
from pathlib import Path
import random
import statistics
import subprocess
import tempfile

from make_private_whisper import write_bank
from make_whisper_voice_data import RATE, condition, read_wave


PRIVATE_ROOT = Path(__file__).resolve().parents[2]
WINDOW_LENGTH = round(.106 * RATE)
GRAIN_LENGTHS = (round(.016 * RATE), round(.024 * RATE))
GRAIN_SEPARATION = round(.048 * RATE)


def rms(signal):
    return math.sqrt(sum(sample * sample for sample in signal) / len(signal))


def filter_band(signal, cutoff, *, high_pass):
    """Apply a Butterworth high- or low-pass section."""
    omega = math.tau * cutoff / RATE
    cosine = math.cos(omega)
    alpha = math.sin(omega) / math.sqrt(2.)
    shape = .5 * (1. + cosine if high_pass else 1. - cosine)
    b0 = shape / (1. + alpha)
    b1 = (-2. if high_pass else 2.) * b0
    a1 = -2. * cosine / (1. + alpha)
    a2 = (1. - alpha) / (1. + alpha)
    state1 = state2 = 0.
    output = array('f')
    for sample in signal:
        value = b0 * sample + state1
        state1 = b1 * sample - a1 * value + state2
        state2 = b0 * sample - a2 * value
        output.append(value)
    return output


def periodicity(signal):
    """Detect stable vocal pitch between approximately 80 and 400 Hz."""
    step = 4
    limit = RATE // (80 * step)
    reference = signal[limit:]
    reference_power = sum(sample * sample for sample in reference)
    if reference_power < 1.e-12:
        return 0.
    correlations = [0.]
    for lag in range(RATE // (400 * step), limit + 1):
        delayed = signal[limit - lag:len(signal) - lag]
        delayed_power = sum(sample * sample for sample in delayed)
        if delayed_power < 1.e-12:
            continue
        product = sum(a * b for a, b in zip(reference, delayed))
        correlations.append(product / math.sqrt(reference_power * delayed_power))
    return max(correlations)


def find_breath_windows(raw, filtered):
    selected = []
    # Search the whole take so there is variation in both texture and microphone distance.
    group_length = max(round(.35 * RATE), len(raw) // 34)
    minimum_rms = max(.0002, .9 * rms(filtered))
    for left in range(0, len(raw) - WINDOW_LENGTH, group_length):
        right = min(len(raw), left + group_length)
        step = max(round(.027 * RATE), group_length // 20)
        candidates = []
        for start in range(left, right - WINDOW_LENGTH + 1, step):
            end = start + WINDOW_LENGTH
            band_rms = rms(filtered[start:end])
            if band_rms < minimum_rms:
                continue
            ratio = band_rms / max(band_rms, rms(raw[start:end]))
            if ratio < .20:
                continue
            decimated = raw[start:end:4]
            half = len(decimated) // 2
            pitch = max(periodicity(decimated[:half]), periodicity(decimated[half:]))
            if pitch > .84:
                continue
            power_score = min(0., math.log(band_rms / (3. * minimum_rms)))
            score = min(.95, ratio) * 1.6 - pitch * 3.2 + .22 * power_score
            candidates.append((score, start, pitch, ratio))
        if candidates:
            _, start, pitch, ratio = max(candidates)
            selected.append((start, pitch, ratio))
    if len(selected) < 12:
        raise ValueError('The take did not provide enough nonperiodic breath windows.')
    return selected


def make_wisp(signal, first, second, rng):
    length = round(rng.uniform(.122, .236) * RATE)
    output = [0.] * length
    weights = [0.] * length
    starts = [start + offset for start in (first, second)
              for offset in range(0, WINDOW_LENGTH - GRAIN_LENGTHS[1] + 1, round(.010 * RATE))]
    used = set()
    previous = -GRAIN_SEPARATION
    destination = -round(.011 * RATE)
    while destination < length:
        eligible = [start for start in starts if abs(start - previous) >= GRAIN_SEPARATION]
        fresh = [start for start in eligible if start not in used]
        source = rng.choice(fresh or eligible)
        used.add(source)
        previous = source
        grain_length = rng.randint(*GRAIN_LENGTHS)
        grain = signal[source:source + grain_length]
        if rng.random() < .48:
            grain.reverse()
        for offset in range(max(0, -destination), min(grain_length, length - destination)):
            position = destination + offset
            weight = math.sin(math.pi * (offset + .5) / grain_length) ** 2
            output[position] += weight * grain[offset]
            weights[position] += weight
        destination += round(grain_length * rng.uniform(.40, .56))

    peak_time = rng.uniform(.25, .47)
    tail = rng.uniform(1.3, 2.0)
    for index, (sample, weight) in enumerate(zip(output, weights)):
        time = index / (length - 1)
        if time <= peak_time:
            envelope = math.sin(.5 * math.pi * time / peak_time)
        else:
            fade = math.cos(.5 * math.pi * (time - peak_time) / (1. - peak_time))
            envelope = max(0., fade) ** tail
        output[index] = envelope * sample / max(.65, weight)

    gain = min(rng.uniform(.078, .113) / rms(output), .42 / max(map(abs, output)))
    return [round(sample * gain * 32767) for sample in output]


def private_destination(value):
    path = value.resolve()
    if not path.is_relative_to(PRIVATE_ROOT):
        raise ValueError('Save the private voice bank and report inside the private project.')
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('recording', type=Path)
    parser.add_argument('header', type=Path)
    parser.add_argument('report', type=Path)
    args = parser.parse_args()
    recording = args.recording.resolve(strict=True)
    header = private_destination(args.header)
    report = private_destination(args.report)
    if header == report or recording in (header, report):
        raise ValueError('The recording, header and report must be different files.')

    with tempfile.TemporaryDirectory(prefix='.breath-whisper-', dir=PRIVATE_ROOT) as directory:
        mono = Path(directory) / 'mono.wav'
        subprocess.run(['/usr/bin/afconvert', '-f', 'WAVE', '-d', f'LEI16@{RATE}', '-c', '1',
                        '--mix', str(recording), str(mono)], check=True)
        raw = condition(read_wave(mono))

    filtered = filter_band(filter_band(raw, 1300., high_pass=True), 5200., high_pass=False)
    selected = find_breath_windows(raw, filtered)
    rng = random.Random(0xB2EA7C)
    fragments = []
    for index, (first, _, _) in enumerate(selected):
        partner = (index + rng.randrange(4, len(selected) - 3)) % len(selected)
        second = selected[partner][0]
        fragment = make_wisp(filtered, first, second, rng)
        fragments.append((first, first + WINDOW_LENGTH, fragment))

    frames = write_bank(header, fragments)
    durations = [len(fragment) / RATE for _, _, fragment in fragments]
    bank_rms = [rms(fragment) / 32767. for _, _, fragment in fragments]
    bank_peak = max(abs(sample) for _, _, fragment in fragments for sample in fragment) / 32767.
    with recording.open('rb') as source:
        source_hash = hashlib.file_digest(source, 'sha256').hexdigest()
    report.write_text(json.dumps({
        'local_only': True,
        'sample_rate': RATE,
        'source_sha256': source_hash,
        'source_seconds': len(raw) / RATE,
        'wisp_count': len(fragments),
        'total_wisp_seconds': frames / RATE,
        'wisp_length_ms_range': [1000. * min(durations), 1000. * max(durations)],
        'grain_length_ms_range': [1000. * length / RATE for length in GRAIN_LENGTHS],
        'minimum_source_grain_separation_ms': 1000. * GRAIN_SEPARATION / RATE,
        'source_periodicity_median': statistics.median(pitch for _, pitch, _ in selected),
        'source_band_rms_ratio_median': statistics.median(ratio for _, _, ratio in selected),
        'median_wisp_rms_dbfs': 20. * math.log10(statistics.median(bank_rms)),
        'wisp_peak_dbfs': 20. * math.log10(bank_peak),
        'bank_header_sha256': hashlib.sha256(header.read_bytes()).hexdigest(),
    }, indent=2) + '\n')
    print(f'{len(fragments)} wisps, {frames / RATE:.2f} seconds of private breath PCM')


if __name__ == '__main__':
    main()
