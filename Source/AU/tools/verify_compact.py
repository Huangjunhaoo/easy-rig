#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
import array,hashlib,json,math,os,pathlib,subprocess
ROOT=pathlib.Path(__file__).resolve().parents[1]
CHECKS=ROOT/'checks';CURRENT=ROOT/'build/EasyRig_artefacts/Release/AU/Easy Rig.component'
OLD=ROOT.parents[1]/'outputs/Easy-Rig-0.2.2/Easy Rig.component'
BASE=ROOT.parents[1]/'outputs/Easy-Rig-0.2.2/Source'
for filename in ['Engine.cpp','Engine.h','GatewayControls.h','Spring.h','Pitch.h']:
 assert (ROOT/'src'/filename).read_bytes()==(BASE/'src'/filename).read_bytes(),filename
old=(BASE/'src/Processor.cpp').read_text();new=(ROOT/'src/Processor.cpp').read_text()
for begin,end in [('void EasyRigProcessor::render(', 'void EasyRigProcessor::processBlock('),('void EasyRigProcessor::run()', 'void EasyRigProcessor::render(')]:
 assert old[old.index(begin):old.index(end)]==new[new.index(begin):new.index(end)]
records=[]
for sr in [44100,48000,96000,192000]:
 for ins,outs in [(1,1),(1,2),(2,2)]:
  x=array.array('f')
  for i in range(int(sr*.45)):
   for c in range(ins):x.append(.035*math.sin(2*math.pi*(110+c*91)*i/sr)*math.exp(-2*i/sr))
  ys=[]
  for exe,bundle in [('au_host_022',OLD),('au_host',CURRENT)]:
   p=subprocess.run([str(CHECKS/exe),str(bundle),str(sr),'127',str(ins),str(outs),'5','normal'],input=x.tobytes(),capture_output=True,env={**os.environ,'EASY_RIG_PREFS_PATH':str(CHECKS/'compact-test-offset.txt')},timeout=30)
   assert p.returncode==0,p.stderr.decode();y=array.array('f');y.frombytes(p.stdout);assert len(y)==len(x)//ins*outs;assert all(math.isfinite(v) for v in y);ys.append(y)
  error=max(abs(a-b) for a,b in zip(*ys));assert ys[0].tobytes()==ys[1].tobytes(),(sr,ins,outs,error)
  records.append(dict(rate=sr,inputs=ins,outputs=outs,max_sample_error=error,bit_exact=True));print('PASS 0.2.2 vs 0.2.3',sr,ins,outs,'bit-exact',flush=True)
report=dict(version='0.2.3',binary_sha256=hashlib.sha256((CURRENT/'Contents/MacOS/Easy Rig').read_bytes()).hexdigest(),dsp_sources_and_render_thread_unchanged=True,audio_cases=records)
(CHECKS/'bugfix-023-results.json').write_text(json.dumps(report,indent=2)+'\n')
