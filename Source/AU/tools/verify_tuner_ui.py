#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Create real AU editor captures and check measured tuner cents at three pitches."""
import array, json, math, os, pathlib, subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
CHECKS = ROOT / 'checks'
BUNDLE = ROOT / 'build/EasyRig_artefacts/Release/AU/Easy Rig.component'
records = []
for label, cent in [('center', 0), ('flat', -15), ('sharp', 15), ('silence', None)]:
    frequency = 110 * 2 ** ((cent or 0) / 1200)
    signal = array.array('f', (.1 * math.sin(2 * math.pi * frequency * i / 48000)
                              if cent is not None else 0 for i in range(24000)))
    picture = CHECKS / ('actual-au-panel-022.png' if label == 'center'
                        else f'actual-au-{label}-022.png')
    env = {**os.environ, 'EASY_RIG_PREFS_PATH': str(CHECKS / 'ui-offset-022.txt'),
           'RIG_PARAMS': '{"Offset":0}'}
    args = [str(CHECKS / 'au_host'), str(BUNDLE), '48000', '128', '1', '2', '3']
    run = subprocess.run(args + ['ui', str(picture)], input=signal.tobytes(),
                         capture_output=True, env=env, timeout=30)
    (CHECKS / f'actual-au-ui-{label}-022.log').write_bytes(run.stderr)
    assert run.returncode == 0, run.stderr.decode()
    if cent is not None:
        run = subprocess.run(args + ['offset'], input=signal.tobytes(),
                             capture_output=True, env=env, timeout=30)
        assert run.returncode == 0, run.stderr.decode()
        (CHECKS / f'tuner-measure-{label}-022.log').write_bytes(run.stderr)
        line = next(s for s in run.stderr.decode().splitlines()
                    if s.startswith('OFFSET_RESULT'))
        measured = float(line.split()[-1])
        assert abs(measured - cent) < .5, (cent, measured)
        records.append(dict(case=label, target_cents=cent, measured_cents=measured))
    print('PASS actual AU Cocoa', label, flush=True)
(CHECKS / 'tuner-visual-022.json').write_text(json.dumps(records, indent=2) + '\n')
