// SPDX-License-Identifier: AGPL-3.0-only
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioToolbox/AUCocoaUIView.h>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
static void need(OSStatus status,const char* label){if(status){fprintf(stderr,"FAIL %s: %d\n",label,int(status));exit(1);}}
static void truth(bool value,const char* label){if(!value){fprintf(stderr,"FAIL %s\n",label);exit(2);}}
struct Source {std::vector<float> data;unsigned pos=0,channels=2;};
static OSStatus pull(void* ctx,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 n,AudioBufferList* dest){
    auto& s=*static_cast<Source*>(ctx);
    for(unsigned c=0;c<dest->mNumberBuffers;++c){auto* d=static_cast<float*>(dest->mBuffers[c].mData);
        for(unsigned i=0;i<n;++i)d[i]=s.data[(s.pos+i)*s.channels+c];}
    return noErr;
}
int main(int argc,char**argv){@autoreleasepool{
    if(argc<8){fprintf(stderr,"usage: au_host component rate block inputs outputs reverb mode(normal/bypass/state/automate/reset)\n");return 1;}
    if(std::string(argv[7])=="ui"){
        [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    }
    NSBundle* bundle=[NSBundle bundleWithPath:@(argv[1])];truth([bundle load],"load bundle");
    NSDictionary* spec=[bundle.infoDictionary[@"AudioComponents"] firstObject];
    auto cf=CFBundleGetBundleWithIdentifier((__bridge CFStringRef)bundle.bundleIdentifier);
    auto factory=(AudioComponentFactoryFunction)CFBundleGetFunctionPointerForName(cf,(__bridge CFStringRef)spec[@"factoryFunction"]);
    truth(factory!=nullptr,"AU factory");
    auto desc=AudioComponentDescription{'aufx','ERg1','ChCk',0,0};
    auto component=AudioComponentRegister(&desc,(__bridge CFStringRef)spec[@"name"],[spec[@"version"] unsignedIntValue],factory);
    truth(component!=nullptr,"register");
    AudioUnit au=nullptr;need(AudioComponentInstanceNew(component,&au),"instantiate");
    const int sr=atoi(argv[2]),bs=atoi(argv[3]),inputs=atoi(argv[4]),outputs=atoi(argv[5]);
    const float level=atof(argv[6]);const std::string mode=argv[7];
    UInt32 max=UInt32(bs);need(AudioUnitSetProperty(au,kAudioUnitProperty_MaximumFramesPerSlice,0,0,&max,sizeof(max)),"max block");
    for(auto scope:{kAudioUnitScope_Input,kAudioUnitScope_Output}){
        auto fmt=AudioStreamBasicDescription{Float64(sr),kAudioFormatLinearPCM,
          kAudioFormatFlagIsFloat|kAudioFormatFlagIsNonInterleaved|kAudioFormatFlagsNativeEndian|kAudioFormatFlagIsPacked,
          4,1,4,UInt32(scope==kAudioUnitScope_Input?inputs:outputs),32,0};
        need(AudioUnitSetProperty(au,kAudioUnitProperty_StreamFormat,scope,0,&fmt,sizeof(fmt)),"format");
    }
    UInt32 bytes=0;need(AudioUnitGetPropertyInfo(au,kAudioUnitProperty_ParameterList,0,0,&bytes,nullptr),"parameter list");
    const auto parameterCount = bytes / sizeof(AudioUnitParameterID);
    truth(parameterCount == 16 || parameterCount == 17 || parameterCount == 21 || parameterCount == 22 || parameterCount == 28,
          "expected Easy Rig parameter count");
    std::vector<AudioUnitParameterID> ids(parameterCount);
    need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterList,0,0,ids.data(),&bytes),"parameter IDs");
    AudioUnitParameterID id=0,muteID=0;
    for(auto candidate:ids){
        AudioUnitParameterInfo pi{};bytes=sizeof(pi);
        need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterInfo,0,candidate,&pi,&bytes),"parameter name");
        NSString* name=pi.cfNameString?(__bridge NSString*)pi.cfNameString:@(pi.name);
        if([name isEqualToString:@"Reverb"])id=candidate;
        if([name isEqualToString:@"Tuner mute"])muteID=candidate;
        fprintf(stderr,"PARAM_ID %s %u\n",name.UTF8String,unsigned(candidate));
        fprintf(stderr,"PARAM_META %u %.9g %.9g %.9g %u\n",unsigned(candidate),pi.minValue,pi.maxValue,pi.defaultValue,unsigned(pi.flags));
        if(pi.cfNameString&&(pi.flags&kAudioUnitParameterFlag_CFNameRelease))CFRelease(pi.cfNameString);
    }
    AudioUnitParameterInfo info{};bytes=sizeof(info);need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterInfo,0,id,&info,&bytes),"parameter info");
    NSString* name=info.cfNameString?(__bridge NSString*)info.cfNameString:@(info.name);
    fprintf(stderr,"AU parameter %s min %.6f max %.6f default %.6f\n",name.UTF8String,info.minValue,info.maxValue,info.defaultValue);
    truth([name isEqualToString:@"Reverb"]&&info.minValue==0&&(info.maxValue==1||info.maxValue==10),"Reverb range");
    const float unit=info.maxValue/10.f;
    if(info.cfNameString&&(info.flags&kAudioUnitParameterFlag_CFNameRelease))CFRelease(info.cfNameString);
    need(AudioUnitSetParameter(au,id,0,0,level*unit,0),"set Reverb");
    if(const char* json=getenv("RIG_PARAMS")){
        NSDictionary* values=[NSJSONSerialization JSONObjectWithData:[@(json) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        truth([values isKindOfClass:NSDictionary.class], "RIG_PARAMS is a dictionary");
        NSDictionary* ranges=@{
            @"Input":@[@(-20),@20], @"Threshold":@[@(-100),@0], @"Bass":@[@0,@10],
            @"Middle":@[@0,@10], @"Treble":@[@0,@10], @"Output":@[@(-40),@40],
            @"InputCalibrationLevel":@[@(-60),@60], @"Reverb":@[@0,@10], @"Noise":@[@0,@10],
            @"Noise Tone":@[@0,@10], @"Noise Texture":@[@0,@10],
            @"Noise Attack":@[@0.2,@30], @"Noise Release":@[@8,@180], @"Whisper":@[@0,@10],
            @"OutputMode":@[@0,@2], @"Offset":@[@0,@4]
        };
        NSUInteger applied = 0;
        for(auto candidate:ids){AudioUnitParameterInfo pi{};bytes=sizeof(pi);need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterInfo,0,candidate,&pi,&bytes),"override info");NSString* name=pi.cfNameString?(__bridge NSString*)pi.cfNameString:@(pi.name);
            if(values[name]){NSArray* range=ranges[name];double lo=range?[range[0] doubleValue]:0,hi=range?[range[1] doubleValue]:1;float v=pi.minValue+(pi.maxValue-pi.minValue)*float(([values[name] doubleValue]-lo)/(hi-lo));need(AudioUnitSetParameter(au,candidate,0,0,v,0),"override parameter");++applied;}
            if(pi.cfNameString&&(pi.flags&kAudioUnitParameterFlag_CFNameRelease))CFRelease(pi.cfNameString);
        }
        truth(applied == values.count, "all requested parameter names found");
    }
    if (const char* inPath = getenv("RIG_STATE_IN")) {
        NSData* data = [NSData dataWithContentsOfFile:@(inPath)];
        truth(data != nil, "read state fixture");
        NSObject* plist = [NSPropertyListSerialization propertyListWithData:data options:0 format:nil error:nil];
        truth(plist != nil, "decode state fixture");
        CFPropertyListRef property = (__bridge CFPropertyListRef)plist;
        need(AudioUnitSetProperty(au, kAudioUnitProperty_ClassInfo, 0, 0, &property, sizeof(property)),
             "recall state fixture");
    }
    if (const char* outPath = getenv("RIG_STATE_OUT")) {
        CFPropertyListRef property = nullptr;
        bytes = sizeof(property);
        need(AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, 0, 0, &property, &bytes),
             "capture state fixture");
        NSData* data = [NSPropertyListSerialization dataWithPropertyList:(__bridge NSObject*)property
                                                                  format:NSPropertyListBinaryFormat_v1_0 options:0 error:nil];
        CFRelease(property);
        truth(data != nil && [data writeToFile:@(outPath) atomically:YES], "write state fixture");
    }
    Float32 textValue=level*unit;
    AudioUnitParameterStringFromValue text{id,&textValue,nullptr};bytes=sizeof(text);
    need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterStringFromValue,0,0,&text,&bytes),"parameter display string");
    truth(text.outString&&std::abs([(__bridge NSString*)text.outString floatValue]-level)<.002,"host display 0-10");
    CFRelease(text.outString);
    if(mode=="state"){
        CFPropertyListRef state=nullptr;bytes=sizeof(state);
        need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&bytes),"save state");
        AudioUnit second=nullptr;need(AudioComponentInstanceNew(component,&second),"second instance");
        float v=0;need(AudioUnitGetParameter(second,id,0,0,&v),"second default");truth(std::abs(v-3*unit)<.002,"default 3");
        need(AudioUnitSetParameter(au,id,0,0,1,0),"mutate first");
        need(AudioUnitGetParameter(second,id,0,0,&v),"independent second");truth(std::abs(v-3*unit)<.002,"instance independence");
        need(AudioUnitSetProperty(second,kAudioUnitProperty_ClassInfo,0,0,&state,sizeof(state)),"load second state");
        need(AudioUnitGetParameter(second,id,0,0,&v),"restored value");truth(std::abs(v-level*unit)<.002,"recall level");
        need(AudioUnitSetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,sizeof(state)),"restore original");
        CFRelease(state);AudioComponentInstanceDispose(second);
    }
    if(mode=="legacy"){
        CFPropertyListRef state=nullptr;bytes=sizeof(state);need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&bytes),"legacy state base");
        NSMutableDictionary* dict=[(__bridge NSDictionary*)state mutableCopy];CFRelease(state);NSData* data=dict[@"jucePluginState"];
        NSString* xml=[NSString stringWithUTF8String:(const char*)data.bytes+8];
        NSXMLDocument* document=[[NSXMLDocument alloc]initWithXMLString:xml options:0 error:nil];NSXMLElement* root=document.rootElement;
        [root removeAttributeForName:@"version"];[root addAttribute:[NSXMLNode attributeWithName:@"version" stringValue:@"1"]];
        for(NSXMLNode* node in [root.children copy])if([node isKindOfClass:NSXMLElement.class]){auto* child=(NSXMLElement*)node;NSString* key=[child attributeForName:@"id"].stringValue;if(![key isEqual:@"reverb"]&&![key isEqual:@"tunerMute"])[child detach];}
        NSData* changed=[document XMLDataWithOptions:0];std::vector<unsigned char> blob(8+changed.length+1,0);memcpy(blob.data(),data.bytes,4);uint32_t length=uint32_t(changed.length);memcpy(blob.data()+4,&length,4);memcpy(blob.data()+8,changed.bytes,changed.length);dict[@"jucePluginState"]=[NSData dataWithBytes:blob.data() length:blob.size()];
        CFPropertyListRef old=(__bridge CFPropertyListRef)dict;need(AudioUnitSetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&old,sizeof(old)),"load v0.1.0 state");
    }
    Source src;src.channels=unsigned(inputs);float tmp[1024];size_t got;
    while((got=fread(tmp,sizeof(float),1024,stdin)))src.data.insert(src.data.end(),tmp,tmp+got);
    truth(!src.data.empty()&&src.data.size()%inputs==0,"input frames");
    AURenderCallbackStruct cb{pull,&src};need(AudioUnitSetProperty(au,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&cb,sizeof(cb)),"callback");
    need(AudioUnitInitialize(au),"initialize");
    // Wait for the asynchronous loader, checking an informational state field.
    // This happens only in this offline host, never in an audio callback.
    bool loaded=false;
    for(int attempt=0;attempt<6000;++attempt){
        CFPropertyListRef state=nullptr;bytes=sizeof(state);
        need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&bytes),"loader state");
        NSData* data=((__bridge NSDictionary*)state)[@"jucePluginState"];
        std::string xml((const char*)data.bytes,data.length);
        loaded=xml.find("engineReady=\"1\"")!=std::string::npos;
        CFRelease(state);if(loaded)break;
        [NSThread sleepForTimeInterval:.005];
    }
    truth(loaded,"actual NAM and IR loaded");
    if(mode=="mute")need(AudioUnitSetParameter(au,muteID,0,0,1,0),"tuner mute");
    if(mode=="bypass"){UInt32 on=1;need(AudioUnitSetProperty(au,kAudioUnitProperty_BypassEffect,0,0,&on,sizeof(on)),"bypass");}
    Float64 latency=1,tail=0;bytes=sizeof(latency);
    need(AudioUnitGetProperty(au,kAudioUnitProperty_Latency,0,0,&latency,&bytes),"latency");truth(latency>=0&&latency<256,"reported resampler latency");
    fprintf(stderr,"LATENCY_SAMPLES %.8f\n",latency*sr);
    bytes=sizeof(tail);need(AudioUnitGetProperty(au,kAudioUnitProperty_TailTime,0,0,&tail,&bytes),"tail");truth(tail>=8,"reported tail");
    std::vector<float> left(size_t(bs),0),right(size_t(bs),0),inter(size_t(bs*outputs),0);
    struct Out {UInt32 count;AudioBuffer b[2];};const size_t frames=src.data.size()/inputs;
    for(size_t pos=0;pos<frames;pos+=bs){
        src.pos=unsigned(pos);auto n=unsigned(std::min(size_t(bs),frames-pos));
        if((mode=="toggle"||mode=="enter") && (pos==32768||pos==32768+720000)){
            UInt32 on=pos==32768?1:0;
            need(AudioUnitSetProperty(au,kAudioUnitProperty_BypassEffect,0,0,&on,sizeof(on)),"toggle");
        }
        if(mode=="resetnow"&&pos==32768)need(AudioUnitReset(au,0,0),"reset now");
        if(mode=="resetwait"&&pos==32768){need(AudioUnitReset(au,0,0),"reset wait");[NSThread sleepForTimeInterval:.4];}
        if(mode=="automate")need(AudioUnitSetParameter(au,id,0,0,pos<frames/2?10.f*unit:0.f,0),"automate");
        if(mode=="reset"&&pos>=frames/2&&pos<size_t(frames/2+bs))need(AudioUnitReset(au,0,0),"reset");
        Out output{UInt32(outputs),{{1,n*4,left.data()},{1,n*4,right.data()}}};
        AudioTimeStamp ts{};ts.mSampleTime=Float64(pos);ts.mFlags=kAudioTimeStampSampleTimeValid;AudioUnitRenderActionFlags flags=0;
        need(AudioUnitRender(au,&flags,&ts,0,n,(AudioBufferList*)&output),"render");
        for(unsigned i=0;i<n;++i){inter[i*outputs]=left[i];if(outputs>1)inter[i*outputs+1]=right[i];}
        truth(fwrite(inter.data(),4,n*outputs,stdout)==n*outputs,"output");
    }
    if(mode=="offset"){
        [NSThread sleepForTimeInterval:.15];CFPropertyListRef snapshot=nullptr;bytes=sizeof(snapshot);
        need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&snapshot,&bytes),"tuner state");
        NSData* data=((__bridge NSDictionary*)snapshot)[@"jucePluginState"];std::string xml((const char*)data.bytes,data.length);
        auto value=[&](const char* name){std::string prefix=std::string(name)+"=\"";auto pos=xml.find(prefix);return pos==std::string::npos?NAN:strtod(xml.c_str()+pos+prefix.size(),nullptr);};
        fprintf(stderr,"OFFSET_RESULT hz %.9f cents %.9f\n",value("tunerHz"),value("tunerCents"));CFRelease(snapshot);
    }
    if(mode=="ui")[NSThread sleepForTimeInterval:.12];
    if(mode=="ui"){@autoreleasepool{
        truth(argc>8,"UI screenshot output");
        bytes=0;need(AudioUnitGetPropertyInfo(au,kAudioUnitProperty_CocoaUI,0,0,&bytes,nullptr),"Cocoa UI size");
        std::vector<uint64_t> storage((bytes+7)/8);
        auto* viewInfo=reinterpret_cast<AudioUnitCocoaViewInfo*>(storage.data());
        need(AudioUnitGetProperty(au,kAudioUnitProperty_CocoaUI,0,0,viewInfo,&bytes),"Cocoa UI info");
        NSBundle* uiBundle=[NSBundle bundleWithURL:(__bridge NSURL*)viewInfo->mCocoaAUViewBundleLocation];
        truth([uiBundle load],"load Cocoa UI bundle");
        Class klass=[uiBundle classNamed:(__bridge NSString*)viewInfo->mCocoaAUViewClass[0]];
        NSObject<AUCocoaUIBase>* viewFactory=[[klass alloc]init];truth(viewFactory!=nil,"view factory");
        NSView* view=[viewFactory uiViewForAudioUnit:au withSize:NSMakeSize(560,370)];
        truth(view!=nil&&view.frame.size.width==560&&view.frame.size.height==370,"actual AU editor");
        NSWindow* window=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,560,370) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed=NO;
        window.contentView=view;
        [[NSRunLoop currentRunLoop]runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.1]];
        [view layoutSubtreeIfNeeded];[view display];
        auto rep=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
        NSData* png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        truth([png writeToFile:@(argv[8]) atomically:YES],"actual AU panel screenshot");
        window.contentView=nil;[window close];
        CFRelease(viewInfo->mCocoaAUViewBundleLocation);
        const unsigned count=unsigned((bytes-sizeof(CFURLRef))/sizeof(CFStringRef));
        for(unsigned i=0;i<count;++i)CFRelease(viewInfo->mCocoaAUViewClass[i]);
        fprintf(stderr,"PASS actual AU Cocoa editor creation/render 560x370\n");
    }}
    need(AudioUnitUninitialize(au),"uninitialize");need(AudioComponentInstanceDispose(au),"dispose");
    fprintf(stderr,"PASS: actual AU render %.0fHz %d->%d block%d Reverb%.3f %s %zu frames, %zu parameters, latency %.0f tail %.0f\n",double(sr),inputs,outputs,bs,level,mode.c_str(),frames,parameterCount,latency,tail);
    return 0;
}}
