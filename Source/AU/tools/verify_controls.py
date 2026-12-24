#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
import array,hashlib,json,math,os,pathlib,re,subprocess
ROOT=pathlib.Path(__file__).resolve().parents[1]
COMP=ROOT/'build/EasyRig_artefacts/Release/AU/Easy Rig.component'
CHECKS=ROOT/'checks'
ENV={**os.environ,'EASY_RIG_PREFS_PATH':str(CHECKS/'control-test-offset.txt')}
records=[]
def floats(data):
 a=array.array('f');a.frombytes(data);return a

def render(x,values,gateway=False,mode='normal'):
 env={**ENV,'RIG_PARAMS':json.dumps(values)}
 cmd=[str(CHECKS/'gateway_render'),'48000','128'] if gateway else [str(CHECKS/'au_host'),str(COMP),'48000','128','1','2','0',mode]
 p=subprocess.run(cmd,input=x.tobytes(),capture_output=True,env=env,timeout=35)
 assert p.returncode==0,p.stderr.decode(errors='replace')
 y=floats(p.stdout);assert len(y)==len(x)*2 and all(math.isfinite(v) for v in y)
 return y,p.stderr.decode(errors='replace')

def stats(a,b,start=4800):
 a=a[start*2::2];b=b[start*2::2];aa=sum(v*v for v in a);bb=sum(v*v for v in b);dot=sum(x*y for x,y in zip(a,b));err=sum((x-y)**2 for x,y in zip(a,b));
 return dict(correlation=dot/math.sqrt(aa*bb) if aa*bb else 1,relative_error_db=10*math.log10(max(err/aa,1e-30)) if aa else 0,best_scalar_to_gateway=dot/bb if bb else 1,rms_ratio_db=10*math.log10(bb/aa) if aa*bb else 0)

x=array.array('f',(.016*math.sin(2*math.pi*82.4*i/48000)+.009*math.sin(2*math.pi*425*i/48000)+.006*math.sin(2*math.pi*1800*i/48000) for i in range(48000)))
base={'NoiseGateActive':0,'ToneStack':0,'OutputMode':0}
base_y,_=render(x,base)
profiles=[('raw',{}),('input+6',{'Input':6}),('input-6',{'Input':-6}),('output+6',{'Output':6}),('output-6',{'Output':-6}),('bass0',{'ToneStack':1,'Bass':0}),('bass10',{'ToneStack':1,'Bass':10}),('middle0',{'ToneStack':1,'Middle':0}),('middle10',{'ToneStack':1,'Middle':10}),('treble0',{'ToneStack':1,'Treble':0}),('treble10',{'ToneStack':1,'Treble':10}),('cab-off',{'IRToggle':0}),('normalized',{'OutputMode':1}),('calibration-missing',{'CalibrateInput':1,'InputCalibrationLevel':36,'OutputMode':2})]
for name,changes in profiles:
 values={**base,**changes};y,_=render(x,values);g,_=render(x,values,True);comparison=stats(g,y)
 assert comparison['correlation']>.97,(name,comparison)
 assert abs(comparison['rms_ratio_db'])<.4,(name,comparison)
 if name.startswith('output'):
  expected=changes['Output'];actual=stats(base_y,y)['rms_ratio_db'];assert abs(actual-expected)<.001
 if name in ['bass0','bass10','middle0','middle10','treble0','treble10','cab-off','input+6','input-6']:
  assert max(abs(a-b) for a,b in zip(base_y[9600:],y[9600:]))>1e-4,name
 records.append(dict(test=name,parameters=values,gateway_comparison=comparison,passed=True));print('PASS',name,comparison,flush=True)
# Gate lowers the amplified noise after the played segment, without gating the tuner input.
noise=array.array('f',((.05*math.sin(2*math.pi*110*i/48000)) if 4800<i<19200 else .00001*math.sin(i*.71) for i in range(96000)))
off,_=render(noise,base);on,_=render(noise,{**base,'NoiseGateActive':1,'Threshold':-35})
a=sum(v*v for v in off[-48000:]);b=sum(v*v for v in on[-48000:]);reduction=10*math.log10(max(b/a,1e-30));assert reduction<-30,reduction
records.append(dict(test='gate-sustained-noise',noise_reduction_db=reduction,passed=True));print('PASS gate reduction',reduction,flush=True)
# Exact user table; six physical strings correspond to MIDI 40,45,50,55,59,64.
rows=[[0,0,0,0,0,0],[-2.3,0,0,-.4,-2.1,-2.3],[0,0,0,-4,-2,0],[0,0,0,-5,0,0],[-12,-10,-8,-4,-6,-3]]
midis=[40,45,50,55,59,64]
for preset,row in enumerate(rows):
 for midi,offset in zip(midis,row):
  hz=440*2**((midi-69)/12+offset/1200)
  tone=array.array('f',(.04*math.sin(2*math.pi*hz*i/48000) for i in range(24000)))
  y,log=render(tone,{'Offset':preset},mode='offset')
  match=re.search(r'OFFSET_RESULT hz ([\d.eE+-]+) cents ([\d.eE+-]+)',log);assert match,log
  observed,cents=map(float,match.groups());assert abs(cents)<1,(preset,midi,observed,cents)
  records.append(dict(test='actual-AU-offset',preset=preset,midi=midi,requested_cent=offset,target_hz=hz,observed_hz=observed,cent_error=cents,passed=True))
 print('PASS actual AU Offset preset',preset,'all six strings',flush=True)
# Offset affects only display: audio remains identical across these menu choices.
tone=array.array('f',(.03*math.sin(2*math.pi*110*i/48000) for i in range(24000)))
plain,_=render(tone,{'Offset':0});sweet,_=render(tone,{'Offset':4});assert plain.tobytes()==sweet.tobytes()
records.append(dict(test='Offset-does-not-alter-audio',passed=True))
report=dict(version='0.2.1',binary_sha256=hashlib.sha256((COMP/'Contents/MacOS/Easy Rig').read_bytes()).hexdigest(),gateway_reference='Installed Gateway 1.0.1, fresh AU instance, same Legacy NAM/IR and parameters',records=records)
(CHECKS/'controls-offset-results.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS Gateway control responses; 30 actual AU compensated targets; Offset audio unchanged',flush=True)
