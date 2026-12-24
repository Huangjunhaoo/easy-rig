#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Build private whisper excerpts with new syllable order and natural breath contours."""

import argparse
from array import array
import hashlib
import json
import math
import os
from pathlib import Path
import random
import statistics
import subprocess
import tempfile

from make_breath_whisper import PRIVATE_ROOT, filter_band, private_destination, rms
from make_phrase_whisper import HOP, choose_spans, db
from make_private_whisper import write_bank
from make_whisper_voice_data import RATE, read_wave


MIN_FRAGMENT = round(.13 * RATE)
MAX_FRAGMENT = round(.25 * RATE)
MIN_SOURCE_GAP = round(.47 * RATE)
DURATIONS = (.68, .89, .77, .86, .61, .78, .84, .88, .94, .74, .66, .81)


def energy_prefix(samples):
    result = [0.]
    for sample in samples:
        result.append(result[-1] + sample * sample)
    return result


def window_rms(power, start, end):
    return math.sqrt(max(0., (power[end] - power[start]) / (end - start)))


def fragment_lengths(total, overlap, count, rng):
    remaining = total + (count - 1) * overlap
    lengths = []
    for left in range(count - 1, 0, -1):
        low = max(MIN_FRAGMENT, remaining - left * MAX_FRAGMENT)
        high = min(MAX_FRAGMENT, remaining - left * MIN_FRAGMENT)
        center = remaining // (left + 1)
        extent = round(.046 * RATE)
        chosen = rng.randint(max(low, center - extent), min(high, center + extent))
        lengths.append(chosen)
        remaining -= chosen
    lengths.append(remaining)
    return lengths


def choose_fragment(power, spans, length, floor, previous, excluded, use_count, recent, rng):
    options = []
    for label, (left, right) in enumerate(spans):
        if label in excluded:
            continue
        for start in range(left, right - length + 1, round(.011 * RATE)):
            end = start + length
            if previous is not None:
                before, after = previous
                if start < after + MIN_SOURCE_GAP and end > before - MIN_SOURCE_GAP:
                    continue
            center = window_rms(power, start + length // 5, end - length // 5)
            if center < 1.85 * floor:
                continue
            rim = min(round(.020 * RATE), length // 5)
            edges = .5 * (window_rms(power, start, start + rim)
                          + window_rms(power, end - rim, end))
            novelty = min([1.] + [abs(start - seen) / (.11 * RATE) for seen in recent[label]])
            speech = min(1.4, math.log(center / (1.85 * floor)))
            score = .40 * speech - .30 * min(2., edges / center) + .66 * novelty
            score += rng.uniform(0., .30) - .23 * use_count[label]
            options.append((score, label, start, end))
    if not options:
        raise ValueError('The take lacks separated articulation for this phrase.')
    _, label, start, end = max(options)
    return label, start, end


def overlap_add(parts, overlap):
    joined = list(parts[0])
    for phrase in parts[1:]:
        start = len(joined) - overlap
        for index in range(overlap):
            angle = .5 * math.pi * index / (overlap - 1)
            joined[start + index] = (math.cos(angle) * joined[start + index]
                                     + math.sin(angle) * phrase[index])
        joined.extend(phrase[overlap:])
    return joined


def shape_contour(joined, template):
    # Morph only the broad amplitude trajectory. Retain the donor transients.
    edited = energy_prefix(joined)
    guide = energy_prefix(template)
    baseline = rms(joined)
    guide_level = rms(template)
    length = len(joined)
    radius = round(.045 * RATE)
    attack, release = round(.022 * RATE), round(.049 * RATE)
    for frame, sample in enumerate(joined):
        template_frame = int(frame * (len(template) - 1) / (length - 1))
        wanted = window_rms(guide, max(0, template_frame - radius),
                            min(len(template), template_frame + radius)) * baseline / guide_level
        own = window_rms(edited, max(0, frame - radius), min(length, frame + radius))
        balance = min(1.75, max(.30, (wanted / max(own, .17 * baseline)) ** .69))
        fade = min(1., frame / attack, (length - 1 - frame) / release)
        joined[frame] = sample * balance * (.5 - .5 * math.cos(math.pi * fade))
    return joined


def build_bank(clean, spans, floor, *, durations=DURATIONS, seed=0x52534947):
    rng = random.Random(seed)
    power = energy_prefix(clean)
    spans = [(span.start * HOP, span.end * HOP) for span in spans]
    order = list(range(len(spans)))
    rng.shuffle(order)
    use_count = [0] * len(spans)
    recent = [[] for _ in spans]
    phrases = []
    for index, seconds in enumerate(durations):
        template_index = order[index % len(order)]
        template_start, template_end = spans[template_index]
        template = clean[template_start:template_end]
        fragment_count = 4 if seconds < .79 else 5
        overlap = round(rng.uniform(.028, .034) * RATE)
        lengths = fragment_lengths(round(seconds * RATE), overlap, fragment_count, rng)
        use = {template_index}
        parts, donors = [], []
        last = None
        template_rms = rms(template)
        for length in lengths:
            label, start, end = choose_fragment(power, spans, length, floor, last, use,
                                                use_count, recent, rng)
            voice = clean[start:end]
            gain = min(1.9, max(.55, (template_rms / rms(voice)) ** .48))
            parts.append([sample * gain for sample in voice])
            donors.append((start / RATE, end / RATE))
            use.add(label)
            use_count[label] += 1
            recent[label].append(start)
            last = (start, end)
        joined = shape_contour(overlap_add(parts, overlap), template)
        phrases.append((template_start, template_end, joined, donors, overlap))

    bank, details = [], []
    reference = statistics.median(rms(phrase) for _, _, phrase, _, _ in phrases)
    for start, end, phrase, fragments, overlap in phrases:
        balance = min(1.63, max(.62, (reference / rms(phrase)) ** .61))
        gain = min(.069 * balance / reference, .58 / max(map(abs, phrase)))
        quantized = [round(sample * gain * 32767.) for sample in phrase]
        bank.append((start, end, quantized))
        details.append(dict(contour_source_seconds=[start / RATE, end / RATE],
                            fragments_source_seconds=fragments,
                            duration_seconds=len(phrase) / RATE,
                            overlap_ms=overlap * 1000. / RATE,
                            rms_dbfs=db(rms(quantized) / 32767.)))
    return bank, details, use_count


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

    with tempfile.TemporaryDirectory(prefix='.obscured-source-', dir=PRIVATE_ROOT) as directory:
        mono = Path(directory) / 'mono.wav'
        subprocess.run(['/usr/bin/afconvert', '-f', 'WAVE', '-d', f'LEI16@{RATE}', '-c', '1',
                        '--mix', str(recording), str(mono)], check=True)
        raw = array('f', (sample / 32768. for sample in read_wave(mono)))

    filtered = filter_band(raw, 200., high_pass=True)
    spans, floor, rejected = choose_spans(raw, filtered)
    bank, phrases, use_count = build_bank(filtered, spans, floor)
    frames = write_bank(header, bank)
    with recording.open('rb') as stream:
        source_hash = hashlib.file_digest(stream, 'sha256').hexdigest()
    report.write_text(json.dumps(dict(
        local_only=True, source_sha256=source_hash, source_seconds=len(raw) / RATE, sample_rate=RATE,
        highpass_hz=200, minimum_source_gap_seconds=MIN_SOURCE_GAP / RATE,
        analysis_excluded_blocks=len(rejected), donor_window_use_count=use_count,
        phrase_count=len(bank), bank_seconds=frames / RATE,
        bank_peak_dbfs=db(max(abs(value) for _, _, phrase in bank for value in phrase) / 32767.),
        phrases=phrases, bank_header_sha256=hashlib.sha256(header.read_bytes()).hexdigest(),
    ), indent=2) + '\n')
    print(f'{len(bank)} reordered whispers, {frames / RATE:.2f} seconds of private PCM')


if __name__ == '__main__':
    main()
