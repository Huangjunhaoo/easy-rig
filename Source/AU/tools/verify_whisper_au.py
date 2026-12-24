#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Check Whisper in the actual AU and render an isolated listening excerpt."""

import array
import hashlib
import json
import math
import os
from pathlib import Path
import plistlib
import re
import subprocess
import tempfile
import wave
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
CHECKS = ROOT / 'checks'
PREVIOUS = ROOT.parents[1] / 'outputs/Easy-Rig-M4L-0.1.3-AU-0.2.9/Easy Rig.component'
LEGACY = ROOT.parents[1] / 'outputs/Easy-Rig-M4L-0.1.3-AU-0.2.8/Easy Rig.component'
CANDIDATE = ROOT / 'build/EasyRig_artefacts/Release/AU/Easy Rig.component'
HOST = CHECKS / 'au_host'
RATES = (44100, 48000, 96000, 192000)


def render(bundle, source, *, rate=48000, inputs=2, outputs=2, mode='normal',
           reverb=0, parameters=None, state_in=None, state_out=None):
    env = dict(os.environ, EASY_RIG_PREFS_PATH=str(CHECKS / 'whisper-au-offset.txt'),
               RIG_PARAMS=json.dumps(parameters or {}))
    for key, path in (('RIG_STATE_IN', state_in), ('RIG_STATE_OUT', state_out)):
        env.pop(key, None)
        if path is not None:
            env[key] = str(path)
    result = subprocess.run([str(HOST), str(bundle), str(rate), '127', str(inputs),
                             str(outputs), str(reverb), mode], input=source.tobytes(),
                            capture_output=True, env=env, timeout=90)
    stderr = result.stderr.decode()
    if result.returncode != 0:
        raise RuntimeError(stderr)
    output = array.array('f')
    output.frombytes(result.stdout)
    assert len(output) == len(source) // inputs * outputs
    assert all(math.isfinite(sample) for sample in output)
    ids = {name: int(identifier) for name, identifier in re.findall(r'PARAM_ID (.*?) (\d+)', stderr)}
    return output, ids


def test_signal(rate, channels):
    samples = array.array('f')
    for frame in range(round(rate * .48)):
        seconds = frame / rate
        onset = 1. if seconds < .25 else .5
        for channel in range(channels):
            note = math.sin(math.tau * (110 + 91 * channel) * seconds)
            harmonic = .23 * math.sin(math.tau * 660 * seconds)
            samples.append(.06 * onset * (note + harmonic))
    return samples


def sha256(path):
    with path.open('rb') as data:
        return hashlib.file_digest(data, 'sha256').hexdigest()


def dbfs(amplitude):
    return 20 * math.log10(max(amplitude, 1e-20))


def phrase_metrics(samples, rate):
    mag = math.sqrt(sum(sample * sample for sample in samples) / len(samples))
    peak = max(abs(sample) for sample in samples)
    block_frames = round(.02 * rate)
    block_size = block_frames * 2
    floor = 10 ** (-90 / 20)
    frames = []
    for start in range(0, len(samples) - block_size + 1, block_size):
        block = samples[start:start + block_size]
        frames.append(sum(sample * sample for sample in block) / block_size >= floor * floor)
    assert any(frames), 'Silence throughout with Whisper enabled'

    # Group nearby sibilants as a phrase while keeping the actual audio gaps.
    active = [index for index, is_active in enumerate(frames) if is_active]
    segments = [[active[0], active[0] + 1]]
    for index in active[1:]:
        if index - segments[-1][1] > 15:
            segments.append([index, index + 1])
        else:
            segments[-1][1] = index + 1
    seconds = block_frames / rate
    gaps = [(right[0] - left[1]) * seconds for left, right in zip(segments, segments[1:])]
    active_energy = sum(sample * sample for start, end in segments
                        for sample in samples[start * block_size:end * block_size])
    active_rms = math.sqrt(active_energy / sum((end - start) * block_size for start, end in segments))
    return dict(rms_dbfs=dbfs(mag), peak_dbfs=dbfs(peak), phrase_rms_dbfs=dbfs(active_rms),
                phrase_count=len(segments), fraction_over_floor=len(active) / len(frames),
                floor_dbfs=-90, longest_internal_gap_seconds=max(gaps, default=0),
                phrases_seconds=[[round(start * seconds, 2), round(end * seconds, 2)]
                                 for start, end in segments])


def parameters_in_state(path):
    data = plistlib.loads(path.read_bytes())['jucePluginState']
    xml_size = int.from_bytes(data[4:8], 'little')
    tree = ET.fromstring(data[8:8 + xml_size])
    return {child.attrib['id']: float(child.attrib['value']) for child in tree.findall('PARAM')}


def main():
    CHECKS.mkdir(exist_ok=True)
    identity = []
    for rate in RATES:
        for inputs, outputs in ((1, 1), (1, 2), (2, 2)):
            source = test_signal(rate, inputs)
            noise = {'Noise': 6, 'Noise Texture': 8}
            previous, previous_ids = render(PREVIOUS, source, rate=rate, inputs=inputs,
                                            outputs=outputs, reverb=3, parameters=noise)
            candidate, ids = render(CANDIDATE, source, rate=rate, inputs=inputs, outputs=outputs,
                                    reverb=3, parameters={**noise, 'Whisper': 0})
            assert previous.tobytes() == candidate.tobytes(), (rate, inputs, outputs, 'Whisper=0 changed guitar/Noise audio')
            assert len(previous_ids) == len(ids) == len(set(ids.values())) == 22
            assert ids == previous_ids
            identity.append(dict(rate=rate, inputs=inputs, outputs=outputs, noise_level=6, noise_texture=8))
            print(f'PASS bit-exact with Whisper=0, active Noise | {rate} Hz {inputs}→{outputs}', flush=True)

    rate = 48000
    duration = 30
    silence = array.array('f', [0.]) * (duration * rate * 2)
    reference, _ = render(CANDIDATE, silence)
    density = []
    for amount in (2.5, 6, 10):
        mix, _ = render(CANDIDATE, silence, parameters={'Whisper': amount})
        layer = array.array('f', (wet - base for wet, base in zip(mix, reference)))
        metrics = {'amount': amount, **phrase_metrics(layer, rate)}
        assert metrics['phrase_count'] >= 2, metrics
        assert metrics['fraction_over_floor'] < .5, metrics
        assert metrics['longest_internal_gap_seconds'] >= .6, metrics
        assert metrics['peak_dbfs'] < -20, metrics
        density.append(metrics)
        print('PASS intermittent whisper over silent input', json.dumps(metrics), flush=True)
    assert all(a['rms_dbfs'] < b['rms_dbfs'] for a, b in zip(density, density[1:])), density
    assert density[-1]['phrase_count'] >= density[0]['phrase_count'], density

    audition_input = silence[:rate * 2 * 20]
    previous_voice, _ = render(PREVIOUS, audition_input, parameters={'Whisper': 7})
    audition, _ = render(CANDIDATE, audition_input, parameters={'Whisper': 7})
    assert previous_voice.tobytes() != audition.tobytes()

    fader_input = silence[:rate * 2 * 3]
    unity, _ = render(CANDIDATE, fader_input, parameters={'Whisper': 7})
    attenuated, _ = render(CANDIDATE, fader_input, parameters={'Whisper': 7, 'Output': -12})
    ratio = math.sqrt(sum(x * x for x in attenuated) / sum(x * x for x in unity))
    output_change = dbfs(ratio)
    assert abs(output_change + 12) < .01, output_change
    print(f'PASS Whisper follows Output ({output_change:+.2f} dB)', flush=True)

    muted, _ = render(CANDIDATE, silence[:rate * 2 * 5], mode='mute', parameters={'Whisper': 10})
    assert all(sample == 0 for sample in muted[rate // 25:]), 'Whisper leaks through sustained mute'
    source = test_signal(rate, 2)
    bypassed, _ = render(CANDIDATE, source, mode='bypass', parameters={'Whisper': 10})
    assert bypassed.tobytes() == source.tobytes(), 'Whisper leaks into bypass output'
    print('PASS mute and bit-exact bypass', flush=True)

    with tempfile.TemporaryDirectory(prefix='whisper-state-', dir=CHECKS) as directory:
        folder = Path(directory)
        previous_path, legacy_path, default_path, active_path, recalled_path, migrated_path, previous_recall = (
            folder / f'{name}.plist' for name in ('previous', 'legacy', 'default', 'active', 'recalled', 'migrated', 'previous-recall'))
        silent = silence[:512]
        render(PREVIOUS, silent, parameters={'Whisper': 4.2}, state_out=previous_path)
        render(LEGACY, silent, state_out=legacy_path)
        render(CANDIDATE, silent, state_out=default_path)
        render(CANDIDATE, silent, parameters={'Whisper': 6.4}, state_out=active_path)
        render(CANDIDATE, silent, parameters={'Whisper': 1}, state_in=active_path, state_out=recalled_path)
        render(CANDIDATE, silent, parameters={'Whisper': 9}, state_in=legacy_path, state_out=migrated_path)
        render(CANDIDATE, silent, parameters={'Whisper': 9}, state_in=previous_path, state_out=previous_recall)
        default_amount = parameters_in_state(default_path)['whisper']
        active_amount = parameters_in_state(active_path)['whisper']
        assert default_amount == 0
        assert math.isclose(active_amount, 6.4, abs_tol=.002)
        assert parameters_in_state(recalled_path)['whisper'] == active_amount
        assert parameters_in_state(migrated_path)['whisper'] == 0
        assert math.isclose(parameters_in_state(previous_recall)['whisper'], 4.2, abs_tol=.002)
    print('PASS Whisper starts at 0, retains 0.2.9 project setting, and loads 0.2.8 with Whisper off', flush=True)

    # Keep the actual cadence and use a fixed gain across the complete clip.
    # This is a listening aid for a deliberately quiet layer, rendered in the AU.
    audition_amount = 7
    audition_seconds = 20
    peak = max(abs(sample) for sample in audition)
    assert 0 < peak < .1
    gain = min(.35 / peak, 10 ** (42 / 20))
    audio_path = CHECKS / 'Easy-Rig-Whisper-Audition.wav'
    with wave.open(str(audio_path), 'wb') as file:
        file.setparams((2, 2, rate, 0, 'NONE', 'not compressed'))
        file.writeframes(array.array('h', (round(sample * gain * 32767) for sample in audition)).tobytes())

    report = dict(version='0.2.10', baseline='0.2.9', binary_sha256=sha256(CANDIDATE / 'Contents/MacOS/Easy Rig'),
                  retained_parameter_ids=22, whisper_parameter_id=ids['Whisper'],
                  previous_voice_differs=True, previous_whisper_amount_recalled=True,
                  bit_exact_whisper_off_cases=identity, density_rate=rate, density_length_seconds=duration,
                  density=density, whisper_output_fader_change_db=output_change,
                  mute_passed=True, bypass_bit_exact=True, default_amount=default_amount,
                  saved_amount=active_amount, recall_passed=True, migration_passed=True,
                  audition=dict(file=audio_path.name, sha256=sha256(audio_path), length_seconds=audition_seconds,
                                sample_rate=rate, amount=audition_amount, input='digital silence',
                                plugin_peak_dbfs=dbfs(peak), playback_gain_db=dbfs(gain)))
    (CHECKS / 'whisper-au-results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS silence-input AU audition rendered, fixed playback gain {dbfs(gain):+.1f} dB', flush=True)


if __name__ == '__main__':
    main()
