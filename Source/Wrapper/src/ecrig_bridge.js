// SPDX-License-Identifier: AGPL-3.0-only
// AU is authoritative for persisted state and last-used Offset. No startup
// parameter writes: restored AU state is queried before arming UI changes.
autowatch=0; inlets=1; outlets=2;
var offsets=[[0,0,0,0,0,0],[-2.3,0,0,-.4,-2.1,-2.3],[0,0,0,-4,-2,0],[0,0,0,-5,0,0],[-12,-10,-8,-4,-6,-3]];
var strings=[40,45,50,55,59,64], names=["C","C\u266f","D","D\u266f","E","F","F\u266f","G","G\u266f","A","A\u266f","B"];
var preset=0, mute=0, ready=false, armed=false, hz=0, lastPitch=0, ticks=0;
var ids={offset:0,mute:0}, nameIndex=0, parameterCount=0, namesRead=0, parameterNames=[], note="\u2014", cents=0;
var audioBuffer=null,analysisMs=0,maxAnalysisMs=0,analysisRate=0,liveReady=false,lastPhase=-1,analysisSamples=0,analysisRMS=0,audioRunning=true;
function invalidatePitch(){hz=0;lastPitch=0;draw();}
function audio_state(v){audioRunning=Number(v)>0;lastPhase=-1;if(!audioRunning)invalidatePitch();}
// The AU's original YIN-style estimator, translated from Pitch.h. Buffer reads
// and analysis run in Max's low-priority scheduler, never in its audio callback.
function analyse(phase){
    if(!audioRunning)return;
    phase=Number(phase);
    if(!isFinite(phase)||phase<0||phase>1){invalidatePitch();return;}
    // A stopped DSP engine can keep snapshot~ reporting its last position.
    // Re-reading that old frame must not keep renewing a valid pitch forever.
    if(phase===lastPhase)return;
    lastPhase=phase;
    if(!audioBuffer)audioBuffer=new Buffer(jsarguments[1]);
    var frames=audioBuffer.framecount(),length=audioBuffer.length();if(frames<4096||!length)return;
    var sr=frames*1000/length;analysisRate=sr;var stride=Math.max(1,Math.round(sr/12000)),n=2048,countSamples=n*stride;
    if(countSamples+128>frames)return;
    var start=(Math.floor(Number(phase)*frames)-128-countSamples+frames*2)%frames;
    var countA=Math.min(countSamples,frames-start),value=audioBuffer.peek(1,start,countA);
    // Buffer.peek can return a scalar for one sample. Normalise each span
    // before joining across the circular buffer boundary.
    var raw=typeof value==="number"?[value]:Array.prototype.slice.call(value||[]);
    if(countA<countSamples){value=audioBuffer.peek(1,0,countSamples-countA);raw=raw.concat(typeof value==="number"?[value]:Array.prototype.slice.call(value||[]));}
    analysisSamples=raw.length;
    if(raw.length!==countSamples){invalidatePitch();return;}
    var begin=Date.now(),x=[],mean=0,energy=0,i,lag;
    for(i=0;i<n;i++){x[i]=raw[i*stride];mean+=x[i];}mean/=n;
    for(i=0;i<n;i++)energy+=(x[i]-mean)*(x[i]-mean);
    analysisRMS=Math.sqrt(energy/n);
    if(!isFinite(energy)||Math.sqrt(energy/n)<1e-4){invalidatePitch();return;}
    var rate=sr/stride,lo=Math.max(2,Math.floor(rate/1400)),hi=Math.min(512,Math.floor(rate/35),Math.floor(n/3)),count=n-hi,d=[0],sum=0;
    for(lag=1;lag<=hi;lag++){
        var diff=0;for(i=0;i<count;i++){var v=x[i]-x[i+lag];diff+=v*v;}sum+=diff;d[lag]=sum>1e-20?diff*lag/sum:1;
    }
    var best=0;
    for(lag=lo;lag<hi;lag++)if(d[lag]<.12){while(lag+1<hi&&d[lag+1]<d[lag])lag++;best=lag;break;}
    if(best){var a=d[best-1],b=d[best],c=d[best+1],den=a-2*b+c,period=best;
        if(Math.abs(den)>1e-15)period+=Math.max(-.5,Math.min(.5,.5*(a-c)/den));
        // The normalised minimum is biased for short periods. Refine the
        // display on the raw squared difference near a multiple of the
        // candidate period. Keep open guitar strings on the original path.
        if(rate/period>400){
            var cycles=Math.max(1,Math.floor(80/period));
            var pos=Math.round(period*cycles),center=pos,lowest=Infinity;
            var costs=[],j,k,error,delta;
            for(j=-2;j<=2;j++){
                error=0;
                for(k=0;k<count;k++){
                    delta=x[k]-x[k+pos+j]; error+=delta*delta;
                }
                costs[j+2]=error;
                if(error<lowest){lowest=error;center=pos+j;}
            }
            var idx=center-pos+2;
            if(idx>0 && idx<4){
                var curvature=costs[idx-1]-2*costs[idx]+costs[idx+1];
                var phaseAdjust=curvature>1e-15 ? .5*(costs[idx-1]-costs[idx+1])/curvature:0;
                var refined=(center+phaseAdjust)/cycles;
                if(Math.abs(refined-period)<.25 && rate/refined<=1400)period=refined;
            }
        }
        if(1-b>.8)pitch(rate/period);
    }else{hz=0;lastPitch=0;draw();}
    analysisMs=Date.now()-begin;maxAnalysisMs=Math.max(maxAnalysisMs,analysisMs);
}
function named(name){return this.patcher.getnamed(name);}
function send(){outlet(0,arrayfromargs(arguments));}
function tuningTarget(f,pr){
    var base=Math.round(69+12*Math.log(f/440)/Math.LN2),best=null;
    // Keep the equal-tempered tie preference, then compare neighbouring
    // compensated targets rather than classifying the unadjusted pitch first.
    var candidates=[base,base-1,base+1];
    for(var j=0;j<candidates.length;j++){
        var midi=candidates[j],offset=0;
        for(var i=0;i<6;i++)if(strings[i]===midi)offset=offsets[pr][i];
        var c=1200*Math.log(f/(440*Math.pow(2,(midi-69)/12+offset/1200)))/Math.LN2;
        if(!best||Math.abs(c)<Math.abs(best.cents)-1e-9)best={midi:midi,cents:c};
    }
    return best;
}
function draw(){
    var valid=ready&&hz>=35&&hz<=1400&&(Date.now()-lastPitch<400);
    note="\u2014";cents=0;
    if(valid){var target=tuningTarget(hz,preset),midi=target.midi;
        cents=target.cents;
        note=names[(midi%12+12)%12]+(Math.floor(midi/12)-1);
    }
    var panel=named("rig_display");if(panel)panel.message("display",hz,cents,note,valid?1:0,ready?1:0,mute,fxValues.noise,fxValues.whisper);
}
function pitch(f){f=Number(f);if(isFinite(f)&&f>=35&&f<=1400){hz=f;lastPitch=Date.now();draw();}}
function offset(v){if(!armed||!isFinite(Number(v)))return;preset=Math.max(0,Math.min(4,Math.round(v)));send("Offset",preset/4);draw();}
function muting(v){if(!armed||!isFinite(Number(v)))return;mute=v?1:0;send("Tuner mute",mute);draw();}
// Values on the Live controls are in panel units. vst~ uses 0..1.
var fxNames={swell:"Swell",noise:"Noise",whisper:"Whisper"};
var fxValues={swell:0,noise:0,whisper:0};
var fxLast={},updating=false;
function writeFx(key,v){
    if(!armed||updating||!ids[key]||!isFinite(Number(v)))return;
    var amount=key==="swell"?(Number(v)>=.5?1:0):Math.min(10,Math.max(0,Number(v)));
    fxValues[key]=amount;
    if(fxLast[key]!==amount){
        fxLast[key]=amount;
        send(fxNames[key],key==="swell"?amount:amount/10);
    }
    draw();
}
function swell(v){writeFx("swell",v);}
function noise(v){writeFx("noise",v);}
function whisper(v){writeFx("whisper",v);}
function readFx(key,v){
    if(!isFinite(v))return;
    var amount=key==="swell"?(v>=.5?1:0):Math.round(Math.min(1,Math.max(0,v))*10000)/1000;
    // A silent restore of the Live controls can happen after the AU has
    // already been queried. Reconcile the actual position, not just our cache.
    var control=named("rig_"+key), changed=fxLast[key]!==amount;
    var actual=control && typeof control.getvalueof==="function"?Number(control.getvalueof()):NaN;
    fxLast[key]=amount;fxValues[key]=amount;
    if(control && (!isFinite(actual) ? changed : Math.abs(actual-amount)>.00051)){
        updating=true;
        try{control.message("set",amount);}finally{updating=false;}
    }
    if(changed)draw();
}
function pollFx(){
    for(var k in fxNames)if(ids[k])send("get",fxNames[k]);
}
function amp(){send("open");}
function live_ready(){liveReady=true;send("get",-10);}
function paramname(){
    var a=arrayfromargs(arguments), index, label;
    // vst~ params emits one symbol per parameter, in host order. Audio Units
    // may sort their hashed IDs, so that order differs from processor source.
    if(typeof a[0]==="number"){index=Number(a.shift());label=a.join(" ");}
    else {
        if(parameterCount>0&&nameIndex>=parameterCount){nameIndex=0;namesRead=0;parameterNames=[];ids={offset:0,mute:0};}
        index=++nameIndex;label=a.join(" ");
    }
    if(index<1||index>parameterCount||!isFinite(index))return;
    if(!parameterNames[index-1])namesRead++;
    parameterNames[index-1]=label;
    if(label==="Offset")ids.offset=index;
    if(label==="Tuner mute")ids.mute=index;
    for(var key in fxNames)if(label===fxNames[key])ids[key]=index;
    if(namesRead===parameterCount&&ids.offset>0&&ids.mute>0){
        ready=true;armed=true;fxLast={};pollFx();send("get","Offset");send("get","Tuner mute");draw();
    }
}
function paramvalue(index,value){
    if(index===-4){
        var count=Number(value);
        if(!isFinite(count)||count<1||Math.floor(count)!==count){ready=false;armed=false;parameterCount=0;ids={offset:0,mute:0};}
        else if(!armed||count!==parameterCount){parameterCount=count;nameIndex=0;namesRead=0;parameterNames=[];ids={offset:0,mute:0};ready=false;armed=false;send("params");}
        draw();return;
    }
    if(index===-10){if(liveReady)outlet(1,"latency",Math.max(0,Math.round(value)));return;}
    if(!ready||!armed||index<1||!isFinite(Number(value)))return;
    for(var key in fxNames)if(index===ids[key]){readFx(key,Number(value));return;}
    if(index===ids.offset){preset=Math.max(0,Math.min(4,Math.round(Number(value)*4)));var o=named("rig_offset");if(o)o.message("set",preset);draw();}
    if(index===ids.mute){mute=Number(value)>.5?1:0;var b=named("rig_mute");if(b)b.message("set",mute);draw();}
}
function tick(){
    ticks++;
    if(ready && ticks%2===0)pollFx();
    if(ticks%5===1){send("get",-4);if(ready){send("get","Offset");send("get","Tuner mute");send("get",-10);}}
    draw();
}
function loadbang(){draw();}
// Read-only diagnostic hook for isolated Max runtime tests.
function diagnostic(){outlet(1,"diagnostic",JSON.stringify({fx:fxValues,ready:ready,armed:armed,preset:preset,mute:mute,hz:hz,cents:cents,note:note,valid:ready&&hz>=35&&Date.now()-lastPitch<400,ids:ids,parameter_names:parameterNames,analysis_rate:analysisRate,analysis_ms:analysisMs,max_analysis_ms:maxAnalysisMs,last_phase:lastPhase,analysis_samples:analysisSamples,analysis_rms:analysisRMS}));}
