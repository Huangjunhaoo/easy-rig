// Gateway audio reference using only its public Audio Unit state/parameter APIs.
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include "../src/Defaults.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
static void need(OSStatus s,const char* label){if(s){fprintf(stderr,"%s %d\n",label,int(s));exit(1);}}
struct Input{std::vector<float> x;size_t pos=0;};
static OSStatus pull(void* ctx,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 n,AudioBufferList* b){auto& in=*static_cast<Input*>(ctx);for(UInt32 c=0;c<b->mNumberBuffers;++c)std::copy_n(in.x.data()+in.pos,n,(float*)b->mBuffers[c].mData);return 0;}
int main(int argc,char**argv){@autoreleasepool{
 if(argc<3)return 1;double sr=atof(argv[1]);int bs=atoi(argv[2]);
 AudioComponentDescription d{'aufx','72RG','AAMa',0,0};auto component=AudioComponentFindNext(nullptr,&d);if(!component)return 2;
 AudioUnit au=nullptr;need(AudioComponentInstanceNew(component,&au),"instantiate Gateway");
 UInt32 bytes=sizeof(CFPropertyListRef);CFPropertyListRef state=nullptr;need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&bytes),"Gateway state");
 NSMutableDictionary* dict=[(__bridge NSDictionary*)state mutableCopy];CFRelease(state);
 std::vector<unsigned char> blob;
 auto append=[&](const void* p,size_t n){const auto* b=(const unsigned char*)p;blob.insert(blob.end(),b,b+n);};
 auto str=[&](const char* s){uint32_t n=uint32_t(strlen(s));append(&n,4);append(s,n);};
 str("###NeuralAmpModeler###");str("1.0.1");str(rig::defaultNAM);str(rig::defaultIR);
 double params[]={0,-80,5,5,5,0,1,1,1,0,12,1,0};
 const char* names[]={"Input","Threshold","Bass","Middle","Treble","Output","NoiseGateActive","ToneStack","IRToggle","CalibrateInput","InputCalibrationLevel","OutputMode","Slim"};
 NSDictionary* override=@{};if(const char* p=getenv("RIG_PARAMS")){NSData* data=[@(p) dataUsingEncoding:NSUTF8StringEncoding];override=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];}
 for(int i=0;i<13;++i)if(override[@(names[i])])params[i]=[override[@(names[i])] doubleValue];
 append(params,sizeof(params));dict[@"data"]=[NSData dataWithBytes:blob.data() length:blob.size()];
 CFPropertyListRef updated=(__bridge CFPropertyListRef)dict;need(AudioUnitSetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&updated,sizeof(updated)),"load specified NAM/IR into Gateway");
 UInt32 maximum=bs;need(AudioUnitSetProperty(au,kAudioUnitProperty_MaximumFramesPerSlice,0,0,&maximum,4),"max block");
 for(auto scope:{kAudioUnitScope_Input,kAudioUnitScope_Output}){
  AudioStreamBasicDescription f{sr,kAudioFormatLinearPCM,kAudioFormatFlagIsFloat|kAudioFormatFlagIsNonInterleaved|kAudioFormatFlagIsPacked,4,1,4,UInt32(scope==kAudioUnitScope_Input?1:2),32,0};
  need(AudioUnitSetProperty(au,kAudioUnitProperty_StreamFormat,scope,0,&f,sizeof(f)),"format");}
 Input source;float tmp[1024];size_t got;while((got=fread(tmp,4,1024,stdin)))source.x.insert(source.x.end(),tmp,tmp+got);
 AURenderCallbackStruct cb{pull,&source};need(AudioUnitSetProperty(au,kAudioUnitProperty_SetRenderCallback,1,0,&cb,sizeof(cb)),"callback");need(AudioUnitInitialize(au),"initialize");
 std::vector<float> l(size_t(bs),0),r(size_t(bs),0),out(size_t(bs*2),0);
 struct Dest{UInt32 count;AudioBuffer b[2];};
 for(size_t pos=0;pos<source.x.size();pos+=bs){source.pos=pos;UInt32 n=UInt32(std::min(size_t(bs),source.x.size()-pos));Dest dest{2,{{1,n*4,l.data()},{1,n*4,r.data()}}};AudioTimeStamp time{};time.mSampleTime=pos;time.mFlags=kAudioTimeStampSampleTimeValid;AudioUnitRenderActionFlags flags=0;
  need(AudioUnitRender(au,&flags,&time,0,n,(AudioBufferList*)&dest),"Gateway render");for(UInt32 i=0;i<n;++i){out[2*i]=l[i];out[2*i+1]=r[i];}fwrite(out.data(),4,n*2,stdout);}
 AudioUnitUninitialize(au);AudioComponentInstanceDispose(au);fprintf(stderr,"Gateway 1.0.1 actual NAM/IR reference %zu frames\n",source.x.size());return 0;
}}
