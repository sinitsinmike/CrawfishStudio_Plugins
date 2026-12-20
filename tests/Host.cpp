#include <AudioToolbox/AudioToolbox.h>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstdlib>
static void check(OSStatus s){if(s){printf("OSStatus %d\n",int(s));exit(2);}}
int main(){
 for(UInt32 code:{'CfPu','CfPi'}){
  AudioComponentDescription desc{'aumu',code,'Crwf',0,0};
  auto component=AudioComponentFindNext(nullptr,&desc);
  if(!component)return 3;
  for(double rate:{44100.,48000.,96000.}){
   AudioUnit au=nullptr;
   check(AudioComponentInstanceNew(component,&au));
   AudioStreamBasicDescription format{rate,kAudioFormatLinearPCM,kAudioFormatFlagsNativeFloatPacked|kAudioFormatFlagIsNonInterleaved,4,1,4,2,32,0};
   check(AudioUnitSetProperty(au,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,0,&format,sizeof format));
   check(AudioUnitInitialize(au));
   AudioTimeStamp time{};time.mFlags=kAudioTimeStampSampleTimeValid;
   float samples[2][256]{};
   struct {UInt32 count;AudioBuffer b[2];} list{2,{{1,1024,samples[0]},{1,1024,samples[1]}}};
   double power=0;
   for(int k=0;k<200;k++){
    if(k==0||k==120)check(MusicDeviceMIDIEvent(au,k?128:144,60,100,0));
    AudioUnitRenderActionFlags flags=0;
    check(AudioUnitRender(au,&flags,&time,0,256,(AudioBufferList*)&list));
    for(auto& b:list.b)for(int i=0;i<256;i++){auto x=((float*)b.mData)[i];power+=x*x;}
    time.mSampleTime+=256;
   }
   printf("%08x %.0f Hz RMS %.6f\n",code,rate,sqrt(power/102400));
   if(!std::isfinite(power)||power<.01)return 4;
   check(AudioUnitUninitialize(au));check(AudioComponentInstanceDispose(au));
  }
 }
}
