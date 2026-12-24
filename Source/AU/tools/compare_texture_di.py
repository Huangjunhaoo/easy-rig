#!/usr/bin/env python3
import argparse
import array
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import wave

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT.parents[1] / 'outputs/Easy-Rig-M4L-0.1.3-AU-0.2.7/Easy Rig.component'
CANDIDATE = ROOT / 'build/EasyRig_artefacts/Release/AU/Easy Rig.component'


def load_float_di(path):
    file = path.read_bytes()
    if file[:4] != b'RIFF' or file[8:12] != b'WAVE':
        raise ValueError('Expected a little-endian RIFF WAVE recording')
    chunks = {}
    offset = 12
    while offset + 8 <= len(file):
        kind, size = struct.unpack_from('<4sI', file, offset)
        offset += 8
        if offset + size > len(file):
            raise ValueError('Truncated WAVE chunk')
        chunks[kind] = file[offset:offset + size]
        offset += size + (size % 2)
    encoding, channels, rate, _, frame_size, bits = struct.unpack_from('<HHIIHH', chunks[b'fmt '])
    if (encoding, channels, frame_size, bits) != (3, 1, 4, 32):
        raise ValueError('Expected the session mono IEEE Float32 DI export')
    source = array.array('f')
    source.frombytes(chunks[b'data'])
    if not source or not all(math.isfinite(x) for x in source):
        raise ValueError('Expected finite DI samples')
    return rate, source


def render(bundle, rate, source, parameters, output):
    env = dict(os.environ, EASY_RIG_PREFS_PATH=str(ROOT / 'checks/texture-di-offset.txt'),
               RIG_PARAMS=json.dumps(parameters))
    env.pop('RIG_STATE_IN', None)
    env.pop('RIG_STATE_OUT', None)
    host = ROOT / 'checks/au_host'
    proc = subprocess.run([str(host), str(bundle), str(rate), '127', '1', '2', '0', 'normal'],
                          input=source.tobytes(), capture_output=True, env=env, timeout=90)
    output.write_bytes(proc.stderr)
    proc.check_returncode()
    audio = array.array('f')
    audio.frombytes(proc.stdout)
    assert len(audio) == len(source) * 2
    assert all(math.isfinite(x) for x in audio)
    return audio


def write_ab(path, rate, a, b, gap=.6):
    # Use a single playback gain for both versions, preserving the level A/B.
    peak = max(max(map(abs, a)), max(map(abs, b)))
    if peak == 0:
        raise ValueError('Unexpected silent comparison')
    gain = .8 / peak
    with wave.open(str(path), 'wb') as out:
        out.setparams((2, 2, rate, 0, 'NONE', 'not compressed'))
        for i, audio in enumerate((a, b)):
            if i:
                out.writeframes(bytes(round(rate * gap) * 4))
            out.writeframes(array.array('h', (round(x * gain * 32767) for x in audio)).tobytes())
    return gain, len(a) / (2 * rate) + round(rate * gap) / rate


def identifier(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('di', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--start', type=float, default=0.)
    parser.add_argument('--duration', type=float, required=True)
    parser.add_argument('--input-peak', type=float)
    parser.add_argument('--texture', type=float, default=8.)
    args = parser.parse_args()
    rate, samples = load_float_di(args.di)
    first, frames = round(args.start * rate), round(args.duration * rate)
    if not (0 <= first < len(samples) and 0 < frames <= len(samples) - first):
        parser.error('Excerpt must fit inside the DI recording')
    if (args.input_peak is not None and not 0 < args.input_peak <= 1) or not 0 < args.texture <= 10:
        parser.error('Invalid input peak or Texture')
    excerpt = samples[first:first + frames]
    input_gain = 1. if args.input_peak is None else args.input_peak / max(map(abs, excerpt))
    # Lead-in lets both engines finish their output fade before the excerpt.
    lead, tail = round(rate * .15), round(rate * .55)
    source = array.array('f', [0.]) * lead
    source.extend(value * input_gain for value in excerpt)
    source.extend(array.array('f', [0.]) * tail)

    args.output.mkdir(parents=True, exist_ok=True)
    parameters = {'Noise': 10, 'Noise Tone': 6, 'Noise Texture': args.texture,
                  'Noise Attack': 1.5, 'Noise Release': 28}
    a, b, a_off, b_off = (render(bundle, rate, source, {**parameters, 'Noise': amount},
                                ROOT / f'checks/texture-di-{name}.log')
                         for bundle, amount, name in ((BASELINE, 10, 'a'), (CANDIDATE, 10, 'b'),
                                                      (BASELINE, 0, 'a-off'), (CANDIDATE, 0, 'b-off')))
    assert a_off.tobytes() == b_off.tobytes(), 'The comparison guitar path differs with Noise=0'
    assert a.tobytes() != b.tobytes(), 'Texture does not change the real-guitar output'
    main_path = args.output / 'Easy-Rig-Texture-Guitar-A-B.wav'
    isolated_path = args.output / 'Easy-Rig-Texture-Noise-Only-A-B.wav'
    gain, b_start = write_ab(main_path, rate, a, b)
    noise_a = array.array('f', (wet - dry for wet, dry in zip(a, a_off)))
    noise_b = array.array('f', (wet - dry for wet, dry in zip(b, b_off)))
    isolated_gain, _ = write_ab(isolated_path, rate, noise_a, noise_b)
    rms = lambda audio: math.sqrt(sum(x * x for x in audio) / len(audio))
    report = {
        'di_file': args.di.name, 'di_sha256': identifier(args.di),
        'di_start_seconds': first / rate, 'di_duration_seconds': frames / rate,
        'source_f32_sha256': hashlib.sha256(source.tobytes()).hexdigest(),
        'sample_rate': rate, 'input_gain_db': 20 * math.log10(input_gain),
        'parameters': {'Reverb': 0, **parameters}, 'A_version': '0.2.7', 'B_version': '0.2.8',
        'A_binary_sha256': identifier(BASELINE / 'Contents/MacOS/Easy Rig'),
        'B_binary_sha256': identifier(CANDIDATE / 'Contents/MacOS/Easy Rig'),
        'B_starts_seconds': b_start, 'A_and_B_noise_off_bit_exact': True,
        'common_mix_playback_gain_db': 20 * math.log10(gain),
        'common_isolated_playback_gain_db': 20 * math.log10(isolated_gain),
        'A_noise_rms': rms(noise_a), 'B_noise_rms': rms(noise_b),
        'files': {p.name: identifier(p) for p in (main_path, isolated_path)},
    }
    (args.output / 'comparison.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
