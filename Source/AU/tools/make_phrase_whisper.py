#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Build a local-only bank of contiguous, naturally performed whispers."""

import argparse
from array import array
from dataclasses import dataclass
import hashlib
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

from make_breath_whisper import PRIVATE_ROOT, filter_band, private_destination, rms
from make_private_whisper import write_bank
from make_whisper_voice_data import RATE, read_wave


HOP = round(.020 * RATE)


@dataclass(frozen=True)
class Span:
    start: int
    end: int
    score: float


def percentile(values, fraction):
    return sorted(values)[round(fraction * (len(values) - 1))]


def detect_impacts(raw, clean, levels):
    rejected = set()
    for frame in range(1, len(levels) - 1):
        start, end = frame * HOP, (frame + 1) * HOP
        block = raw[start:end]
        peak = max(map(abs, block))
        level = rms(block)
        isolated = max(levels[frame - 1], levels[frame + 1]) < .24 * levels[frame]
        low_frequency = rms(clean[start:end]) < .46 * level
        if peak > .089 or (peak > .032 and low_frequency) or (peak > .025 and isolated):
            rejected.update((frame - 1, frame, frame + 1))
    return rejected


def choose_spans(raw, clean):
    levels = [rms(clean[i:i + HOP]) for i in range(0, len(clean) - HOP + 1, HOP)]
    reference = percentile(levels, .85)
    floor = max(.00020, .26 * reference, 3. * percentile(levels, .18))
    rejected = detect_impacts(raw, clean, levels)
    endings = [[] for _ in range(len(levels) + 1)]
    for start in range(1, len(levels) - 25):
        for length in range(25, min(49, len(levels) - start) + 1, 2):
            end = start + length
            if not rejected.isdisjoint(range(start, end)):
                continue
            level = levels[start:end]
            activity = sum(value > floor for value in level) / length
            loud = percentile(level, .84)
            if activity < .38 or loud < .36 * reference:
                continue
            edge = (sum(level[:3]) + sum(level[-3:])) / (6. * loud)
            movement = (loud - percentile(level, .28)) / loud
            score = (.035 * length + .32 * math.log(loud / reference)
                     + .35 * movement - .75 * edge - .70 * abs(activity - .74))
            endings[end].append(Span(start, end, score))

    # Find the best set of non-overlapping passages at each possible count.
    # Use an extra block of space so neighboring phrases have separate edits.
    zero = (0., ())
    previous = [zero] * len(endings)
    choices = []
    for count in range(1, 13):
        current = [None] * len(endings)
        for end in range(1, len(endings)):
            best = current[end - 1]
            for span in endings[end]:
                prefix = previous[span.start - 1]
                if prefix is None:
                    continue
                score = prefix[0] + span.score
                if best is None or score > best[0]:
                    best = score, prefix[1] + (span,)
            current[end] = best
        previous = current
        if count >= 8 and current[-1] is not None:
            score, spans = current[-1]
            coverage = sum(span.end - span.start for span in spans) * HOP / RATE
            if coverage >= 7.:
                choices.append((abs(count - 10), -score, spans))
    if not choices:
        raise ValueError('Need eight or more usable contiguous whispers spanning seven seconds.')
    return min(choices, key=lambda choice: choice[:2])[2], floor, rejected


def prepare_bank(clean, spans):
    prepared = []
    for span in spans:
        start, end = span.start * HOP, span.end * HOP
        phrase = clean[start:end]
        attack = round(.021 * RATE)
        release = round(.041 * RATE)
        for index in range(len(phrase)):
            progress = min(1., index / attack, (len(phrase) - 1 - index) / release)
            phrase[index] *= .5 - .5 * math.cos(math.pi * progress)
        prepared.append((start, end, phrase, rms(phrase)))

    bank = []
    details = []
    reference = statistics.median(entry[3] for entry in prepared)
    for start, end, phrase, level in prepared:
        # Apply one gain per phrase so the original motion remains intact.
        balance = min(1.58, max(.63, (reference / level) ** .55))
        gain = min(.073 * balance / reference, .58 / max(map(abs, phrase)))
        quantized = [round(sample * gain * 32767.) for sample in phrase]
        upper = filter_band(phrase, 1850., high_pass=True)
        details.append(dict(source_start_seconds=start / RATE, source_end_seconds=end / RATE,
                            source_rms_dbfs=db(level), bank_rms_dbfs=db(rms(quantized) / 32767.),
                            gain_db=db(gain), upper_band_rms_ratio=rms(upper) / level))
        bank.append((start, end, quantized))
    return bank, details


def db(value):
    return 20. * math.log10(max(value, 1.e-12))


def main():
    os.umask(0o077)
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

    with tempfile.TemporaryDirectory(prefix='.phrase-source-', dir=PRIVATE_ROOT) as directory:
        mono = Path(directory) / 'mono.wav'
        subprocess.run(['/usr/bin/afconvert', '-f', 'WAVE', '-d', f'LEI16@{RATE}', '-c', '1',
                        '--mix', str(recording), str(mono)], check=True)
        raw = array('f', (sample / 32768. for sample in read_wave(mono)))

    clean = filter_band(raw, 145., high_pass=True)
    spans, floor, rejected = choose_spans(raw, clean)
    bank, details = prepare_bank(clean, spans)
    frames = write_bank(header, bank)
    with recording.open('rb') as source:
        source_hash = hashlib.file_digest(source, 'sha256').hexdigest()
    report.write_text(json.dumps(dict(
        local_only=True, source_sha256=source_hash, source_seconds=len(raw) / RATE,
        sample_rate=RATE, highpass_hz=145, brightness_analysis_hz=1850,
        phrase_count=len(bank), source_coverage_seconds=frames / RATE,
        activity_floor_dbfs=db(floor), rejected_short_blocks=len(rejected),
        bank_peak_dbfs=db(max(abs(value) for _, _, phrase in bank for value in phrase) / 32767.),
        phrases=details, bank_header_sha256=hashlib.sha256(header.read_bytes()).hexdigest(),
    ), indent=2) + '\n')
    print(f'{len(bank)} contiguous phrases, {frames / RATE:.2f} seconds from the private recording')


if __name__ == '__main__':
    main()
