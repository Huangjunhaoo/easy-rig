#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Independent Apple AudioUnitRender checks; Python standard library only."""
import array
import hashlib
import json
import math
import pathlib
import random
import subprocess
import time
import wave

ROOT = pathlib.Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "build/EasyRig_artefacts/Release/AU/Easy Rig.component"
CHECKS = ROOT / "checks"
records = []

def samples(raw):
    out = array.array("f")
    out.frombytes(raw)
    return out

def host(data, sr=48000, bs=128, ins=2, outs=2, level=5, mode="normal"):
    args = [str(CHECKS / "au_host"), str(COMPONENT), str(sr), str(bs), str(ins), str(outs), str(level), mode]
    t = time.monotonic()
    p = subprocess.run(args, input=data.tobytes(), capture_output=True)
    with (CHECKS / "au-host.log").open("a") as log:
        log.write(p.stderr.decode())
    assert p.returncode == 0, p.stderr.decode()
    y = samples(p.stdout)
    assert len(y) == len(data) // ins * outs
    assert all(math.isfinite(v) for v in y)
    return y, time.monotonic() - t

def fixture(sr, channels, seconds=.7):
    rng = random.Random(671)
    out = array.array("f")
    for i in range(int(sr * seconds)):
        t = i / sr
        for c in range(channels):
            x = (.13*math.sin(2*math.pi*(173+211*c)*t) + .03*rng.uniform(-1, 1)) if t < .3 else 0.
            if i == 0:
                x += .3
            if i == 20:
                x = -0.
            out.append(x)
    return out

def dry_expected(x, ins, outs):
    if ins == outs:
        return x
    return array.array("f", (v for v in x for _ in range(outs)))

def save_wav(path, data, sr, channels):
    with wave.open(str(path), "wb") as f:
        f.setnchannels(channels)
        f.setsampwidth(2)
        f.setframerate(sr)
        f.writeframes(array.array("h", (round(max(-1., min(1., v))*32767) for v in data)).tobytes())

def main():
    (CHECKS / "au-host.log").write_text("")
    # AU wrapper vs independently compiled engine, using the real private assets.
    for sr in [44100, 48000, 96000, 192000]:
        for ins, outs in [(1, 1), (1, 2), (2, 2)]:
            x = fixture(sr, ins)
            for level in [0, 10]:
                p = subprocess.run([str(ROOT/"build/rig_render"), str(sr), str(level)], input=(x if ins==1 else array.array("f",(.5*x[2*i]+.5*x[2*i+1] for i in range(len(x)//2)))).tobytes(), capture_output=True, check=True)
                stereo_ref = samples(p.stdout)
                ref = stereo_ref if outs==2 else array.array("f",stereo_ref[::2])
                for bs in [32, 127, 512, 2048]:
                    y, elapsed = host(x, sr, bs, ins, outs, level)
                    error = max(abs(a-b) for a,b in zip(y, ref))
                    assert error < 8e-5, (sr, ins, outs, bs, level, error)

                    records.append(dict(test="matrix", rate=sr, inputs=ins, outputs=outs, block=bs, reverb=level, core_max_error=error, elapsed_s=elapsed))
            print(f"PASS AU {sr} {ins}->{outs}: four block sizes; 0 and 10 match real engine", flush=True)
    x = fixture(48000, 2, 2.4)
    bypass, _ = host(x, level=10, mode="bypass")
    assert bypass.tobytes() == x.tobytes()
    normal, _ = host(x, level=7.3)
    restored, _ = host(x, level=7.3, mode="state")
    assert normal.tobytes() == restored.tobytes()
    automated, _ = host(x, level=10, mode="automate")
    # Halfway point rounded up to host block, plus the documented 25ms ramp.
    start = (math.ceil((len(x)//4)/128)*128 + 1300 + 24000)*2
    zero_chain,_=host(x,level=0)
    assert max(abs(a-b) for a,b in zip(automated[start:],zero_chain[start:]))<8e-5
    records.append(dict(test="bypass/state/two-instances/automation-zero", passed=True))
    muted,_ = host(x, level=5, mode="mute")
    assert all(v == 0 for v in muted[2000:])
    records.append(dict(test="tuner-mute",passed=True))
    # Mono guitar NAM: stereo inputs are averaged before the whole chain.
    mono=fixture(48000,1,1)
    stereo=array.array("f",(v for x0 in mono for v in (x0,x0)))
    m,_=host(mono,ins=1,outs=2,level=5)
    st,_=host(stereo,ins=2,outs=2,level=5)
    assert max(abs(a-b) for a,b in zip(m,st))<1e-6
    assert all(m[2*i]==m[2*i+1] for i in range(len(mono)))
    records.append(dict(test="mono-guitar/dual-mono-IR/stereo-input-average",passed=True))
    # Independent official NAM + IR reference at 48k, excluding the 15ms load fade.
    ref_input=fixture(48000,1,1)
    p=subprocess.run([str(ROOT/"build/rig_render"),"48000","0","nam-ir-only"],input=ref_input.tobytes(),capture_output=True,check=True)
    reference=samples(p.stdout)
    import os
    previous=os.environ.get("RIG_PARAMS")
    os.environ["RIG_PARAMS"]=json.dumps({"NoiseGateActive":0,"ToneStack":0,"OutputMode":0})
    dry_chain,_=host(ref_input,ins=1,outs=2,level=0)
    if previous is None:os.environ.pop("RIG_PARAMS",None)
    else:os.environ["RIG_PARAMS"]=previous
    # Match Gateway's 5Hz DC blocker and -18dB WAV cabinet reference level.
    alpha=1/(1+2*math.pi*5/48000);prev_x=[0.,0.];prev_y=[0.,0.]
    for i in range(len(reference)//2):
        for c in range(2):
            x0=reference[2*i+c];y0=alpha*(prev_y[c]+x0-prev_x[c]);prev_x[c]=x0;prev_y[c]=y0;reference[2*i+c]=y0*10**(-18/20)
    reference_error=max(abs(a-b) for a,b in zip(reference[9600:],dry_chain[9600:]))
    assert reference_error<2e-6,reference_error
    records.append(dict(test="Reverb0-raw-vs-NAM-IR-with-Gateway-trim-and-DC",max_error=reference_error,passed=True))
    # Process the synthetic demo through the actual AU as an extra deliverable.
    with wave.open(str(CHECKS/"synthetic-pluck-dry.wav"), "rb") as f:
        values=array.array("h");values.frombytes(f.readframes(f.getnframes()))
        demo=array.array("f", (v/32768 for v in values))
    for level in [3,5,10]:
        rendered,_=host(demo,ins=1,outs=1,level=level)
        save_wav(CHECKS/f"actual-au-synthetic-pluck-reverb-{level}.wav",rendered,48000,1)
    # Thirty seconds of actual NAM/IR processing, not a hardware latency test.
    long_x=array.array("f", [0.])*48000*30
    for i in range(48000):
        long_x[i]=float(.2*math.sin(i*.037))
    long_y, elapsed=host(long_x,ins=1,outs=1,level=10,bs=128)
    assert max(abs(v) for v in long_y) < 5
    residual=max(abs(v) for v in long_y[-48000:])
    assert residual < 1e-3
    records.append(dict(test="30s-offline-stream", elapsed_s=elapsed, residual_peak=residual, passed=True))
    digest=hashlib.sha256((COMPONENT/"Contents/MacOS/Easy Rig").read_bytes()).hexdigest()
    report=dict(version="0.2.1", architecture="arm64", au_binary_sha256=digest, matrix_cases=sum(r["test"]=="matrix" for r in records), records=records,
                limitations=["No Fender/AB763 hardware measurement or listening match", "Not a claim of bit-exact Gateway equivalence", "No Ableton Live project playback acceptance", "Offline AU rendering does not test audio hardware or live device latency"])
    (CHECKS/"au-results.json").write_text(json.dumps(report,indent=2)+"\n")
    print(f"PASS: {report['matrix_cases']} actual NAM/IR AU matrix cases; bypass/state/automation/mute/routing/official-reference/30s",flush=True)

if __name__ == "__main__":
    main()
