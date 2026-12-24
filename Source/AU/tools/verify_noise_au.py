#!/usr/bin/env python3
import array
import hashlib
import json
import math
import os
import pathlib
import plistlib
import re
import statistics
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
CHECKS = ROOT / 'checks'
BASELINE = ROOT.parents[1] / 'outputs/Easy-Rig-M4L-0.1.3-AU-0.2.7/Easy Rig.component'
LEGACY = ROOT.parents[1] / 'outputs/Easy-Rig-M4L-0.1.3-AU-0.2.6/Easy Rig.component'
OLD = pathlib.Path(os.environ.get('EASY_RIG_BASELINE_AU', str(BASELINE)))
NEW = ROOT / 'build/EasyRig_artefacts/Release/AU/Easy Rig.component'
HOST = CHECKS / 'au_host'
RATES = (44100, 48000, 96000, 192000)
NEW_PARAMETERS = {'Noise Tone': 5, 'Noise Texture': 3, 'Noise Attack': 1.5, 'Noise Release': 28}


def render(bundle, rate, inputs, outputs, source, noise=0, mode='normal', block=127, reverb=0, gate=True,
           parameters=None, state_in=None, state_out=None):
    values = {'Noise': noise, 'NoiseGateActive': int(gate), **(parameters or {})}
    env = {key: value for key, value in os.environ.items() if key not in ('RIG_STATE_IN', 'RIG_STATE_OUT')}
    env.update(EASY_RIG_PREFS_PATH=str(CHECKS / 'noise-au-offset.txt'), RIG_PARAMS=json.dumps(values))
    if state_in:
        env['RIG_STATE_IN'] = str(state_in)
    if state_out:
        env['RIG_STATE_OUT'] = str(state_out)
    result = subprocess.run([str(HOST), str(bundle), str(rate), str(block), str(inputs),
                             str(outputs), str(reverb), mode], input=source.tobytes(),
                            capture_output=True, env=env, timeout=60)
    assert result.returncode == 0, result.stderr.decode()
    output = array.array('f')
    output.frombytes(result.stdout)
    assert len(output) == len(source) // inputs * outputs
    assert all(math.isfinite(v) for v in output)
    ids = dict((name, int(value)) for name, value in re.findall(r'PARAM_ID (.*?) (\d+)', result.stderr.decode()))
    return output, ids


def rms(values):
    return math.sqrt(sum(v * v for v in values) / len(values))


def noise_residual(noise, reference, rate, start, stop):
    return rms(residual_samples(noise, reference, rate, start, stop))


def residual_samples(noise, reference, rate, start, stop):
    begin, end = (round(rate * time) * 2 for time in (start, stop))
    return [noise[i] - reference[i] for i in range(begin, end, 2)]


def steady_guitar(rate, length, on, off, amplitude=.065):
    source = array.array('f')
    for i in range(round(rate * length)):
        time = i / rate
        sample = amplitude * math.sin(math.tau * 110 * (time - on)) if on <= time < off else 0.
        source.extend((sample, sample))
    return source


def brightness(samples):
    # First-difference energy normalised by signal energy, so a level change
    # alone cannot pass the Tone check.
    return rms([b - a for a, b in zip(samples, samples[1:])]) / rms(samples)


def energy_variation(samples, window):
    amplitudes = [rms(samples[start:start + window]) for start in range(0, len(samples) - window, window)]
    return statistics.pstdev(amplitudes) / statistics.mean(amplitudes)


def state_parameters(path):
    blob = plistlib.loads(path.read_bytes())['jucePluginState']
    xml_size = int.from_bytes(blob[4:8], 'little')
    tree = ET.fromstring(blob[8:8 + xml_size])
    return {p.attrib['id']: float(p.attrib['value']) for p in tree.findall('PARAM')}


def guitar_test(rate):
    out = array.array('f')
    for i in range(int(2.6 * rate)):
        time = i / rate
        if .45 <= time < .75:
            amplitude = .01
        elif 1.30 <= time < 1.60:
            amplitude = .10
        elif 2.10 <= time < 2.35:
            amplitude = .04
        else:
            amplitude = .00012
        sample = amplitude * math.sin(math.tau * 110 * time)
        out.extend((sample, sample))
    return out


identity = []
for rate in RATES:
    for inputs, outputs in ((1, 1), (1, 2), (2, 2)):
        x = array.array('f', (.05 * math.sin(math.tau * (110 + 91 * c) * i / rate)
                              for i in range(int(.4 * rate)) for c in range(inputs)))
        old, old_ids = render(OLD, rate, inputs, outputs, x, reverb=3, parameters={'Noise Texture': 10})
        new, new_ids = render(NEW, rate, inputs, outputs, x, reverb=3, parameters={'Noise Texture': 10})
        assert old.tobytes() == new.tobytes(), (rate, inputs, outputs, 'Noise=0 audio changed')
        assert len(old_ids) == len(new_ids) == 21 and old_ids == new_ids
        assert len(set(new_ids.values())) == 21
        identity.append(dict(rate=rate, inputs=inputs, outputs=outputs, bit_exact=True))
        print('PASS Noise=0 bit exact vs 0.2.7', rate, inputs, outputs, flush=True)

levels = []
texture_zero_rates = []
for rate in RATES:
    source = guitar_test(rate)
    flat_parameters = {'Noise Texture': 0}
    old_flat, _ = render(OLD, rate, 2, 2, source, 10, parameters=flat_parameters)
    new_flat, _ = render(NEW, rate, 2, 2, source, 10, parameters=flat_parameters)
    assert old_flat.tobytes() == new_flat.tobytes(), (rate, 'Texture=0 audio changed')
    texture_zero_rates.append(rate)
    print('PASS Texture=0 bit exact vs 0.2.7', rate, flush=True)
    for gate in ((True, False) if rate == 48000 else (True,)):
        base, _ = render(NEW, rate, 2, 2, source, gate=gate)
        textured, _ = render(NEW, rate, 2, 2, source, 10, gate=gate)
        assert textured[::2] == textured[1::2]
        before = noise_residual(textured, base, rate, .1, .4)
        quiet = noise_residual(textured, base, rate, .54, .73)
        after_quiet = noise_residual(textured, base, rate, 1.10, 1.26)
        strong = noise_residual(textured, base, rate, 1.40, 1.58)
        after_strong = noise_residual(textured, base, rate, 1.95, 2.07)
        retrigger = noise_residual(textured, base, rate, 2.18, 2.32)
        assert before == 0 and max(after_quiet, after_strong) < 1e-6
        assert quiet > .0001 and strong > quiet * 4 and retrigger > quiet * 2
        mid, _ = render(NEW, rate, 2, 2, source, 5, gate=gate)
        half = noise_residual(mid, base, rate, 1.40, 1.58)
        assert 0 < half < strong * .5
        case = dict(rate=rate, gate=gate, before=before, low_pick=quiet, high_pick=strong,
                    after_low=after_quiet, after_high=after_strong, retrigger=retrigger, noise5=half)
        levels.append(case)
        print('PASS envelope', json.dumps(case), flush=True)
    muted, _ = render(NEW, rate, 2, 2, source, 10, 'mute')
    assert all(v == 0 for v in muted[int(rate * .02) * 2:])
    bypassed, _ = render(NEW, rate, 2, 2, source, 10, 'bypass')
    assert bypassed == source

rate = 48000
# Remove cabinet bandwidth from the control isolation tests. All the default
# envelope and audition tests still use the cabinet and real NAM model.
clock = steady_guitar(rate, 3.1, .4, 1.6)
neutral = {'Noise Texture': 0, 'IRToggle': 0}
base, _ = render(NEW, rate, 2, 2, clock, parameters=neutral)


def controlled(**params):
    return render(NEW, rate, 2, 2, clock, 10, parameters={**neutral, **params})[0]


dark = controlled(**{'Noise Tone': 0})
bright = controlled(**{'Noise Tone': 10})
flat = controlled()
textured = controlled(**{'Noise Texture': 10})
attack_fast = controlled(**{'Noise Attack': .2})
attack_slow = controlled(**{'Noise Attack': 30})
release_fast = controlled(**{'Noise Release': 8})
release_slow = controlled(**{'Noise Release': 180})
tone_dark = brightness(residual_samples(dark, base, rate, .7, 1.5))
tone_bright = brightness(residual_samples(bright, base, rate, .7, 1.5))
texture_flat = energy_variation(residual_samples(flat, base, rate, .6, 1.55), round(.025 * rate))
texture_grain = energy_variation(residual_samples(textured, base, rate, .6, 1.55), round(.025 * rate))
attack_early_fast = noise_residual(attack_fast, base, rate, .404, .418)
attack_early_slow = noise_residual(attack_slow, base, rate, .404, .418)
release_tail_fast = noise_residual(release_fast, base, rate, 1.77, 1.89)
release_tail_slow = noise_residual(release_slow, base, rate, 1.77, 1.89)
release_late_slow = noise_residual(release_slow, base, rate, 2.8, 3.0)
assert tone_bright > tone_dark * 1.35, (tone_dark, tone_bright)
assert texture_grain > max(texture_flat * 1.4, .075), (texture_flat, texture_grain)
assert attack_early_fast > attack_early_slow * 1.6 > 1e-4, (attack_early_fast, attack_early_slow)
assert release_tail_slow > max(release_tail_fast * 20, 1e-4) and release_late_slow < 1e-6, (
    release_tail_fast, release_tail_slow, release_late_slow)
control_effects = dict(
    tone=dict(dark=tone_dark, bright=tone_bright),
    texture=dict(flat=texture_flat, grain=texture_grain),
    attack=dict(early_fast=attack_early_fast, early_slow=attack_early_slow),
    release=dict(fast_tail=release_tail_fast, slow_tail=release_tail_slow, long_after_silence=release_late_slow))
print('PASS independent AU control effects', json.dumps(control_effects), flush=True)

edited = {'Noise Tone': 2, 'Noise Texture': 8, 'Noise Attack': 11, 'Noise Release': 95}
silent = array.array('f', [0.]) * 512
with tempfile.TemporaryDirectory(prefix='easy-rig-au-state-', dir=CHECKS) as directory:
    folder = pathlib.Path(directory)
    previous, saved, recalled, migrated = [folder / f'{name}.plist' for name in ('old', 'saved', 'recall', 'migration')]
    render(LEGACY, rate, 2, 2, silent, 6, state_out=previous)
    render(NEW, rate, 2, 2, silent, 7, parameters=edited, state_out=saved)
    render(NEW, rate, 2, 2, silent, 1, state_in=saved, state_out=recalled)
    render(NEW, rate, 2, 2, silent, 1, parameters=edited, state_in=previous, state_out=migrated)
    original, round_trip, migration = map(state_parameters, (saved, recalled, migrated))
    expected = {name.replace('Noise ', 'noise'): value for name, value in edited.items()}
    defaults = {name.replace('Noise ', 'noise'): value for name, value in NEW_PARAMETERS.items()}
    for key, value in {**expected, 'noise': 7}.items():
        assert math.isclose(original[key], value, abs_tol=.05) and original[key] == round_trip[key], (
            key, original[key], round_trip[key], value)
    for key, value in {**defaults, 'noise': 6}.items():
        assert math.isclose(migration[key], value, abs_tol=.05), (key, migration[key], value)
print('PASS four Noise controls persisted and missing controls in 0.2.6 state use defaults', flush=True)

report = dict(version='0.2.8', baseline='0.2.7',
              binary_sha256=hashlib.sha256((NEW / 'Contents/MacOS/Easy Rig').read_bytes()).hexdigest(),
              unchanged_parameter_ids=21, bit_exact_cases=identity, texture_zero_rates=texture_zero_rates,
              noise_detail_ids={name: new_ids[name] for name in NEW_PARAMETERS}, control_effects=control_effects,
              actual_au_envelope_cases=levels, mute_bypass_rates=list(RATES),
              state_recall_ok=True, old_state_migration_ok=True)
(CHECKS / 'noise-au-results.json').write_text(json.dumps(report, indent=2) + '\n')

print('PASS 12 Noise=0 null tests, 4 Texture=0 null tests, envelope, mute/bypass, all controls and state recall', flush=True)
