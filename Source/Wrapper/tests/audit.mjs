import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const file=f=>fs.readFileSync(new URL(f,import.meta.url),'utf8');
const names=JSON.parse(file('../src/tuner-test.mjs').match(/const names=(\[.*?\]);/)[1]);
const p=JSON.parse(file('../build/ECRig.maxpat')).patcher;
const p0=JSON.parse(file('../../ecrig-014/src/ECRig.maxpat')).patcher;
assert.deepEqual(p0.parameters,p.parameters);assert.deepEqual(p0.lines,p.lines);
let ids=['rig_noise','rig_whisper','rig_swell','rig_amp'];
let bs=p.boxes.map(b=>b.box).filter(b=>b.presentation&&b.id!=='rig_display').sort((a,b)=>a.presentation_rect[0]-b.presentation_rect[0]);
let top=bs.filter(b=>b.presentation_rect[1]<34);
assert.deepEqual(top.map(b=>b.id),ids);
for(const [i,b] of bs.entries()){
 const [x,y,w,h]=b.presentation_rect;
 assert(x>=0&&x+w<=380&&y>=0&&y+h<=169);
 if(b.maxclass==='live.dial') assert(w===24&&h===24);
 for(const o of bs.slice(i+1)){
 const [a,c,d,e]=o.presentation_rect;
 assert(x+w<=a||x>=a+d||y+h<=c||y>=c+e);
 }
}
const frozen=file('frozen-runtime-assets/ecrig_bridge.js');
function build(sr){
 let frequency=110;
 const env={jsarguments:['bridge','tone'],arrayfromargs:a=>Array.from(a),outlet:()=>{},patcher:{getnamed:()=>({message:()=>{}})},Buffer:class{framecount(){return sr}length(){return 1000}peek(ch,start,n){return Array.from({length:n},(_,i)=>.1*Math.sin(2*Math.PI*frequency*(i+start)/sr))}}};
 vm.createContext(env);vm.runInContext(frozen,env);env.paramvalue(-4,names.length);names.forEach(n=>env.paramname(n));
 return (m,phase)=>{frequency=440*Math.pow(2,(m-69)/12);env.invalidatePitch();env.analyse(phase);return {midi:m,hz:frequency,read:env.hz,err:env.hz?1200*Math.log2(env.hz/frequency):null}};
}
let measurements={};
for(const sr of [44100,48000,96000]){
 const f=build(sr);let rows=[];
 for(let m=40;m<=88;m++)rows.push(f(m,.32+(m%7)*.05));
 measurements[sr]=rows;
 const strings=rows.filter(r=>[40,45,50,55,59,64].includes(r.midi));
 console.log(sr,'maxOpenStringError',Math.max(...strings.map(r=>Math.abs(r.err))),'errors above 3 cent',rows.filter(r=>r.err==null||Math.abs(r.err)>=3).map(r=>r.midi),'max',Math.max(...rows.map(r=>Math.abs(r.err))));
}
fs.writeFileSync(new URL('pitch-sweep.json',import.meta.url),JSON.stringify(measurements,null,2));
console.log('Layout, parameter names, patch cords PASS');
