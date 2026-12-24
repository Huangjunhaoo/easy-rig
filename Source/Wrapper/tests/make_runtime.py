#!/usr/bin/env python3
import copy,json,pathlib,struct
ROOT=pathlib.Path(__file__).resolve().parents[1]
# Read and test the actual frozen payload, including ASCII-escaped JS assets.
arc=(ROOT/'build/ECRig.amxd').read_bytes()[32:]
directory=struct.unpack('>I',arc[12:16])[0];pos=directory+8;files={}
while pos<len(arc):
    size=struct.unpack('>I',arc[pos+4:pos+8])[0];entry=arc[pos+8:pos+size];fields={};i=0
    while i<len(entry):
        length=struct.unpack('>I',entry[i+4:i+8])[0];fields[entry[i:i+4]]=entry[i+8:i+length];i+=length
    name=fields[b'fnam'].rstrip(b'\0').decode();offset=struct.unpack('>I',fields[b'of32'])[0];length=struct.unpack('>I',fields[b'sz32'])[0]
    files[name]=arc[offset:offset+length].rstrip(b'\0');pos+=size
p=json.loads(files['ECRig.amxd'])['patcher']
p['openrect']=[100,100,410,245]
assets=ROOT/'tests/frozen-runtime-assets';assets.mkdir(exist_ok=True)
for name in ['ecrig_bridge.js','ecrig_tuner_ui.js']:(assets/name).write_bytes(files[name])
# Live's host initialization/latency setter is not exercised in standalone Max.
live_only={'rig_thisdevice','rig_live_ready','rig_latency_route','rig_latency_change','rig_latency_msg'}
p['boxes']=[b for b in p['boxes'] if b['box']['id'] not in live_only]
p['lines']=[l for l in p['lines'] if l['patchline']['source'][0] not in live_only and l['patchline']['destination'][0] not in live_only]
# Preserve the actual GUI, AU, tuner and audio graph. Only substitute a synthetic
# source and file sink for Live's audio input/output. Never connect a dac~.
for item in p['boxes']:
 b=item['box']
 if b['id']=='rig_in':b.update(text='*~ 0.1',numinlets=2,numoutlets=1,varname='test_gain');b['id']='test_gain'
 if b['id']=='rig_out':b.update(text='sfrecord~ 2',numinlets=2,numoutlets=1)
 if b['id']=='rig_bridge':b['text']='v8 '+str(assets/'ecrig_bridge.js')+' #0_rig_pitch'
 if b['id']=='rig_display':b['filename']=str(assets/'ecrig_tuner_ui.js')
for line in p['lines']:
 s=line['patchline']['source']
 if s[0]=='rig_in':s[0]='test_gain';s[1]=0
def obj(name,text,nout=1):p['boxes'].append({'box':dict(id=name,varname=name,maxclass='newobj',text=text,patching_rect=[20,650+len(p['boxes'])*25,230,22],numinlets=1,numoutlets=nout)})
def wire(a,b,so=0,ti=0):p['lines'].append({'patchline':dict(source=[a,so],destination=[b,ti])})
obj('test_cycle','cycle~ 110');wire('test_cycle','test_gain')
obj('test_dsp','adstatus switch',2);obj('test_dsp_query','adstatus switch',2)
obj('test_dsp_pre','prepend dspstate');wire('test_dsp_query','test_dsp_pre',1)
script=(ROOT/'tests/runtime_driver.js').read_text().replace('REPORTPATH',json.dumps(str(ROOT/'tests/runtime-results.json')))
(ROOT/'tests/runtime.js').write_text(script);obj('test_driver','js '+str(ROOT/'tests/runtime.js'),0)
obj('test_param_pre','prepend params');wire('rig_au','test_param_pre',3);wire('test_param_pre','test_driver')
wire('rig_bridge','test_driver',1);wire('test_dsp_pre','test_driver')
obj('test_peak','peakamp~ 50');obj('test_peakright','peakamp~ 50')
obj('test_level','prepend level');obj('test_levelright','prepend levelright')
wire('rig_au','test_peak',0);wire('rig_au','test_peakright',1)
wire('test_peak','test_level');wire('test_peakright','test_levelright')
wire('test_level','test_driver');wire('test_levelright','test_driver')
(ROOT/'tests/Runtime.maxpat').write_text(json.dumps({'patcher':p},indent=2))
print(ROOT/'tests/Runtime.maxpat')
