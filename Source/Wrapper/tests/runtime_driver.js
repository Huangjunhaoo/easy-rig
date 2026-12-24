autowatch=0;inlets=1;outlets=0;
var state=null, results=[], raw={},step=0,deadline=0,started=0,task=null,peak=0,oldDSP=0;
function o(n){return this.patcher.getnamed(n);}
function check(name,pass,actual){results.push({name:name,pass:!!pass,actual:actual});}
function diagnostic(s){state=JSON.parse(s);}
function dspstate(v){oldDSP=v;}
function latency(v){}
function level(v){peak=Math.max(peak,Math.abs(v));}
function levelright(v){level(v);}
function params(index,value){if(state&&index>0)raw[state.parameter_names[index-1]]=Number(value);}
function loadbang(){started=Date.now();task=new Task(run,this);task.interval=50;task.repeat();}
function saveReport(fatal){
 var f=new File(REPORTPATH,'write','TEXT');f.eof=0;
 var s=JSON.stringify({fatal:fatal||null,checks:results.length,failures:results.filter(function(r){return !r.pass;}),results:results,final:state,raw:raw},null,2);
 for(var i=0;i<s.length;i+=4096)f.writestring(s.substr(i,4096));f.close();
}
function near(a,b){return Math.abs(a-b)<.0002;}
function assertGroup(tag,s,n,w){
 var keys=['Swell','Noise','Whisper'],expected=[s,n,w];
 for(var i=0;i<3;i++){
  var k=keys[i],key=k.toLowerCase(),control=Number(o('rig_'+key).getvalueof()),au=raw[k],goal=expected[i];
  check(tag+' '+k,near(au,goal/(i?10:1))&&near(control,goal)&&near(state.fx[key],goal),{control:control,au:au,panel:state.fx[key],goal:goal});
 }
}
function panel(s,n,w){o('rig_swell').message('int',s);o('rig_noise').message('float',n);o('rig_whisper').message('float',w);}
function plugin(s,n,w){var au=o('rig_au');au.message('Swell',s);au.message('Noise',n/10);au.message('Whisper',w/10);}
function next(ms){step++;deadline=Date.now()+ms;}
var tones=[82.406889,110,329.627557,659.255114,880,987.766603,1174.659072,1318.510228,110], pos=0;
function read(label){
 var a={control:[],au:[],display:[],ready:state.ready};
 var keys=["Swell","Noise","Whisper"];
 for(var i=0;i<3;i++){var k=keys[i];a.control.push(Number(o("rig_"+k.toLowerCase()).getvalueof()));a.au.push(raw[k]);a.display.push(state.fx[k.toLowerCase()]);}
 check(label,near(a.control[0],a.au[0])&&near(a.control[1],10*a.au[1])&&near(a.control[2],10*a.au[2]),a);
}
function run(){try{
 o('rig_bridge').message('diagnostic');
 if(step===0){if(!state||!state.ready){if(Date.now()-started>20000)throw new Error('AU not ready');return;}
   o('test_dsp_query').message('bang');o('test_dsp').message('int',1);next(1500);return;}
 if(Date.now()<deadline)return;
 if(step===1){
   check('enumerated ECAmp',state.parameter_names.length===28,state.parameter_names);
   check('audio peak',peak>0,peak);check('tuner A2',state.valid&&state.note==='A2'&&Math.abs(state.hz-110)<1,state.hz);
   assertGroup('initial',0,0,0);panel(1,2.53,6.85);next(650);return;}
 if(step===2){assertGroup('ECRig to AU',1,2.53,6.85);plugin(0,7.33,1.12);next(550);return;}
 if(step===3){assertGroup('AU to ECRig',0,7.33,1.12);panel(1,10,10);next(600);return;}
 if(step===4){assertGroup('maximum',1,10,10);o('rig_au').message('params');o('rig_au').message('params');next(350);return;}
 if(step===5){assertGroup('repeat parameter list',1,10,10);panel(0,0,0);next(450);return;}
 if(step===6){assertGroup('zero',0,0,0);o('rig_mute').message('int',1);next(400);return;}
 if(step===7){check('Tune / Mute',state.mute===1&&state.valid,state.mute);o('rig_mute').message('int',0);next(400);return;}
 if(step===8){check('unmute',state.mute===0,state.mute);plugin(0,3.13,1.45);next(700);return;}
 if(step===9){read("AU to wrapper");
 // Emulate a late, silent restore of the outer native Live parameters
 o("rig_swell").message("set",1);o("rig_noise").message("set",8);o("rig_whisper").message("set",6);next(1250);return;}
 if(step===10){read("silent controls restore + 1.25 s");o("rig_au").message("params");next(550);return;}
 if(step===11){read("after re-enumeration");panel(0,0,0);o("test_cycle").message("float",tones[0]);next(750);return;}
 if(step===12){
 var target=tones[pos],corrected=1200*Math.log(state.hz/target)/Math.LN2;
 check("pitch "+target,state.valid&&Math.abs(corrected)<3,{hz:state.hz,centsError:corrected,displayCents:state.cents,note:state.note,sr:state.analysis_rate});
 pos++;if(pos<tones.length){o("test_cycle").message("float",tones[pos]);deadline=Date.now()+600;return;}
 next(300);return;}
 if(step===13){read("end");o('test_dsp').message('int',oldDSP);task.cancel();saveReport();return;}
 }catch(e){task.cancel();o('test_dsp').message('int',oldDSP);saveReport(String(e));}}
