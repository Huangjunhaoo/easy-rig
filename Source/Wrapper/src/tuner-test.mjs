import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const ROOT=path.resolve(path.dirname(fileURLToPath(import.meta.url)));
const results=[];
function check(name,fn){fn();results.push({name,pass:true});}
let clock=1000,display=null;
const names=["Tuner mute", "Reverb", "Bass", "ToneStack", "IRToggle", "Slim", "Input", "CalibrateInput", "InputCalibrationLevel", "OutputMode", "NoiseGateActive", "Middle", "Output", "Treble", "Threshold", "Offset", "Noise", "Noise Attack", "Noise Texture", "Noise Tone", "Noise Release", "Whisper", "Attack Decay Blend", "Attack Decay Decay", "Attack Decay Sensitivity", "Attack Decay Attack", "Attack Decay Volume", "Swell"];
const controls={},reads=[];
const c={Math,Number,String,isFinite,Date:{now:()=>clock},jsarguments:['bridge','isolated-buffer'],arrayfromargs:a=>Array.from(a),outlet:()=>{},
 Buffer:class {framecount(){return 48000}length(){return 1000}peek(ch,start,n){reads.push({start,n});const v=Array.from({length:n},(_,i)=>.1*Math.sin(2*Math.PI*110*(start+i)/48000));return n===1?v[0]:v;}},
 patcher:{getnamed:name=>({message:(...a)=>{if(name==='rig_display')display=a;else controls[name]=a;}})}};
vm.createContext(c);vm.runInContext(fs.readFileSync(path.join(ROOT,'ecrig_bridge.js'),'utf8'),c);
c.paramvalue(-4,28);for(const n of names)c.paramname(n);
check('repeated complete parameter enumeration retains IDs and updates both controls',()=>{
 for(let i=0;i<3;i++){for(const n of names)c.paramname(n);assert.equal(c.ids.offset,16);assert.equal(c.ids.mute,1);c.paramvalue(1,1);c.paramvalue(16,.75);assert.equal(c.mute,1);assert.equal(c.preset,3);assert.equal(c.parameterNames.length,28);}
});
check('partial enumeration does not arm controls',()=>{c.paramvalue(-4,17);c.paramname('Tuner mute');c.paramname('Offset');assert.equal(c.armed,false);c.offset(0);assert.equal(c.preset,3);for(let i=2;i<17;i++)c.paramname('Other '+i);assert.equal(c.armed,true);});
c.paramvalue(-4,28);for(const n of names)c.paramname(n);
check('actual circular data, one-sample first span, still estimates A2',()=>{c.analyse(8319/48000);assert.equal(reads[0].n,1);assert.ok(Math.abs(c.hz-110)<.1);});
check('stopped record phase expires the visible pitch',()=>{clock+=500;c.analyse(8319/48000);c.tick();assert.equal(display[4],0);});
check('new record phase resumes after DSP restart',()=>{c.analyse(9500/48000);assert.equal(display[4],1);});
check('James Taylor flat E2 remains E2 across standard semitone boundary',()=>{c.paramvalue(16,1);c.pitch(440*2**((40-69)/12-51/1200));assert.equal(c.note,'E2');assert.ok(Math.abs(c.cents+39)<1e-7);});
const table=[[0,0,0,0,0,0],[-2.3,0,0,-.4,-2.1,-2.3],[0,0,0,-4,-2,0],[0,0,0,-5,0,0],[-12,-10,-8,-4,-6,-3]],strings=[40,45,50,55,59,64];
check('all compensated targets and note boundaries agree with independent frequency search',()=>{
 for(let p=0;p<5;p++)for(let midi=27;midi<90;midi++)for(let delta=-60;delta<=60;delta+=3){
  const hz=440*2**((midi-69)/12+delta/1200),actual=c.tuningTarget(hz,p);
  let expected=null;
  for(let n=20;n<100;n++){const j=strings.indexOf(n),offset=j<0?0:table[p][j],cents=1200*Math.log2(hz/(440*2**((n-69)/12+offset/1200)));
   if(!expected||Math.abs(cents)<Math.abs(expected.cents)-1e-7)expected={midi:n,cents};}
  assert.ok(Math.abs(actual.cents)<=Math.abs(expected.cents)+1e-7);assert.ok(Number.isFinite(actual.cents));
 }
});
check('invalid control/phase inputs do not poison state',()=>{const before=[c.preset,c.mute];c.offset(NaN);c.muting(NaN);assert.deepEqual([c.preset,c.mute],before);c.analyse(NaN);assert.equal(display[4],0);});
const report={checks:results.length,failures:[],results};console.log(JSON.stringify(report,null,2));
