import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const local=f=>fs.readFileSync(new URL(f,import.meta.url),'utf8');
const p=JSON.parse(local('ECRig.maxpat')).patcher;
const boxes=Object.fromEntries(p.boxes.map(({box:b})=>[b.id,b]));
const names=JSON.parse(local("tuner-test.mjs").match(/const names=(\[.*?\]);/)[1]);
const links=p.lines.map(({patchline:l})=>l.source.join(':')+'>'+l.destination.join(':'));
const effects=['Swell','Noise','Whisper'];
for(const label of effects){
 const id='rig_'+label.toLowerCase(), b=boxes[id],v=b.saved_attribute_attributes.valueof;
 assert.equal(b.parameter_enable,1);assert.equal(b.presentation,1);assert.equal(v.parameter_invisible,0);
 assert.equal(b.maxclass,label==='Swell'?'live.text':'live.dial');
 assert.equal(v.parameter_longname,'ECRig '+label);assert.equal(v.parameter_shortname,label);
 assert.equal(v.parameter_mmin,0);assert.equal(v.parameter_mmax,label==='Swell'?1:10);
 assert.equal(p.parameters[id][0],v.parameter_longname);
 assert(p.parameters.parameterbanks[0].parameters.includes(v.parameter_longname));
 assert(links.includes(id+':0>'+id+'_msg:0'));assert(links.includes(id+'_msg:0>rig_bridge:0'));
}
function run(order){
 let sent=[],shown={};
 const c={arrayfromargs:a=>Array.from(a),outlet:(i,a)=>sent.push(a),patcher:{getnamed:id=>({message:(key,v)=>{if(key==='set')shown[id]=v;}})}};
 vm.createContext(c);vm.runInContext(local('ecrig_bridge.js'),c);
 c.noise(10);c.whisper(10);c.swell(1);assert.equal(sent.length,0);
 c.paramvalue(-4,order.length);order.forEach(n=>c.paramname(n));assert(c.ready);
 assert(sent.every(a=>['get','params'].includes(a[0])));sent=[];
 for(const label of effects){
  const k=label.toLowerCase(),index=order.indexOf(label)+1;
  for(let cc=0;cc<=127;cc++){
   const normalized=label==='Swell'?Number(cc>=64):cc/127;
   const target=label==='Swell'?normalized:10*normalized;
   c[k](target);
   if(sent.length){const [key,value]=sent.pop();assert.equal(key,label);assert(Math.abs(value-normalized)<1e-6);}
   else assert(label==='Swell'&&cc!==0&&cc!==64);
   c.paramvalue(index,normalized);assert.equal(sent.length,0);
   assert(Math.abs(c.fxValues[k]-target)<.00051);
  }
  c.paramvalue(index,0);assert.equal(shown['rig_'+k],0);assert.equal(sent.length,0);
 }
}
run(names);run([...names].reverse());
console.log('PASS: 3 visible Live parameters, 2 AU orders, 128 control steps each, no feedback writes');
