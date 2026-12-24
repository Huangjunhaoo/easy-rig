#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include <vector>
#include <cstdio>
int main(){@autoreleasepool{
 AudioComponentDescription d{'aufx','72RG','AAMa',0,0};auto c=AudioComponentFindNext(nullptr,&d);if(!c)return 1;
 AudioUnit au=nullptr;if(AudioComponentInstanceNew(c,&au))return 2;
 UInt32 n=0;if(AudioUnitGetPropertyInfo(au,kAudioUnitProperty_ParameterList,0,0,&n,nullptr))return 3;
 std::vector<AudioUnitParameterID> ids(n/4);AudioUnitGetProperty(au,kAudioUnitProperty_ParameterList,0,0,ids.data(),&n);
 for(auto id:ids){AudioUnitParameterInfo p{};n=sizeof(p);if(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterInfo,0,id,&p,&n))continue;
  NSString* name=p.cfNameString?(__bridge NSString*)p.cfNameString:@(p.name);float v=0;AudioUnitGetParameter(au,id,0,0,&v);
  printf("%u | %s | min %.6f max %.6f default %.6f current %.6f\n",id,name.UTF8String,p.minValue,p.maxValue,p.defaultValue,v);
  CFArrayRef values=nullptr;n=sizeof(values);if(!AudioUnitGetProperty(au,kAudioUnitProperty_ParameterValueStrings,0,id,&values,&n)&&values){printf(" choices: %s\n",[(__bridge NSArray*)values description].UTF8String);CFRelease(values);}
  if(p.cfNameString&&(p.flags&kAudioUnitParameterFlag_CFNameRelease))CFRelease(p.cfNameString);
 }
 CFPropertyListRef state=nullptr;n=sizeof(state);
 if(!AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&n)){
  NSDictionary* dict=(__bridge NSDictionary*)state;
  printf("State keys: %s\n",dict.allKeys.description.UTF8String);
  for(NSString* key in dict){id value=dict[key];if([value isKindOfClass:NSData.class]){
   NSData* bytes=value;printf("Data key %s bytes %lu prefix ",key.UTF8String,(unsigned long)bytes.length);
   const unsigned char* raw=(const unsigned char*)bytes.bytes;for(size_t i=0;i<std::min(size_t(bytes.length),size_t(160));++i)printf("%02x",raw[i]);puts("");
  }}
  NSData* data=[NSPropertyListSerialization dataWithPropertyList:dict format:NSPropertyListBinaryFormat_v1_0 options:0 error:nil];
  [data writeToFile:@"work/easy-rig/checks/gateway-default-state.plist" atomically:YES];CFRelease(state);
 }
 AudioComponentInstanceDispose(au);return 0;
}}
