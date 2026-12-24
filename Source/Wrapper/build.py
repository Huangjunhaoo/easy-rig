# SPDX-License-Identifier: AGPL-3.0-only
import json,struct,time,pathlib
ROOT=pathlib.Path(__file__).resolve().parent
BUILD=ROOT/'build'
BUILD.mkdir(exist_ok=True)
p=json.loads((ROOT/'src/ECRig.maxpat').read_text())['patcher']
def archive(path,patcher,assets):
 def chunk(tag,data):return tag+struct.pack('>I',len(data)+8)+data
 files=[(path.name,'JSON',(json.dumps({'patcher':patcher},ensure_ascii=True,indent=2)+'\n').encode()+b'\0')]+assets
 payload=b'';entries=b''
 for name,kind,data in files:
  data+=b'\0'*(-len(data)%4);offset=16+len(payload);payload+=data
  fn=name.encode()+b'\0';fn+=b'\0'*(-len(fn)%4)
  e=b''.join([chunk(b'type',kind.encode()),chunk(b'fnam',fn),chunk(b'sz32',struct.pack('>I',len(data))),chunk(b'of32',struct.pack('>I',offset)),chunk(b'vers',struct.pack('>I',0)),chunk(b'flag',struct.pack('>I',17)),chunk(b'mdat',struct.pack('>I',int(time.time())+2082844800))])
  entries+=chunk(b'dire',e)
 arc=b'mx@c'+struct.pack('>III',16,0,16+len(payload))+payload+chunk(b'dlst',entries)
 path.write_bytes(b'ampf'+struct.pack('<I',4)+b'aaaameta'+struct.pack('<II',4,0)+b'ptch'+struct.pack('<I',len(arc))+arc)
# Max z-order is front to back: keep native controls above the jsui canvas.
p['boxes'].sort(key=lambda b: b['box']['id']=='rig_display')
for entry in p['boxes']:
 b=entry['box']
 if b.get('presentation') and b['maxclass']!='jsui':
  for key in list(b):
   if 'color' in key:b.setdefault('saved_attribute_attributes',{})[key]={'expression':''}
def build():
 (BUILD/'ECRig.maxpat').write_text(json.dumps({'patcher':p},indent=2))
 archive(BUILD/'ECRig.amxd',p,[(n,'TEXT',(ROOT/'src'/n).read_text().encode('ascii','backslashreplace')+b'\0') for n in ['ecrig_bridge.js','ecrig_tuner_ui.js']])
 print('ECRig 0.1.5 • 380x169 • ECAmp AU')
if __name__=='__main__':build()
