#include "src/third_party/mpc_vst2_abi.h"
#include <cmath>
#include <cstdio>
#include <cstring>
struct Fixture { AEffect effect{};float values[4]={0,.5f,.5f,0}; };
static unsigned writes;
extern "C" unsigned label_fixture_writes(){return writes;}
static Fixture* self(AEffect*p){return static_cast<Fixture*>(p->object);}
static void set(AEffect*p,VstInt32 i,float value){++writes;self(p)->values[i]=value;}
static float get(AEffect*p,VstInt32 i){float value=self(p)->values[i];return i==0?std::round(value*3)/3:i==3?(value>=.5f?1.f:0.f):value;}
static VstIntPtr dispatch(AEffect*p,VstInt32 op,VstInt32 index,VstIntPtr,void*out,float){
 switch(op){
 case effClose:delete self(p);return 1;
 case effGetEffectName:std::strcpy(static_cast<char*>(out),"Label Fixture");return 1;
 case effGetVendorString:std::strcpy(static_cast<char*>(out),"AM Test");return 1;
 case effGetParamName:std::strcpy(static_cast<char*>(out),(const char*[]){"Preset","Freq","Raw","Switch"}[index]);return 1;
 case effGetParameterProperties:if(index==3&&out){auto*properties=static_cast<VstParameterProperties*>(out);*properties={};properties->flags=kVstParameterIsSwitch;return 1;}return 0;
 case effGetParamLabel:std::strcpy(static_cast<char*>(out),index==1?"kHz":"");return 1;
 case effGetParamDisplay:
  if(index==0)std::strcpy(static_cast<char*>(out),(const char*[]){"Soft","Bright","Glass","Bass"}[(unsigned)std::lround(get(p,0)*3)]);
  else if(index==1)std::strcpy(static_cast<char*>(out),"1.5");
  else if(index==3)std::strcpy(static_cast<char*>(out),get(p,3)?"On":"Off");
  return 1;
 default:return 0;
 }
}
static void process(AEffect*,float**in,float**out,VstInt32 n){for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i)out[ch][i]=in[ch][i];}
extern "C" AEffect* VSTPluginMain(audioMasterCallback){
 auto*f=new Fixture;auto&e=f->effect;e.magic=kEffectMagic;e.dispatcher=dispatch;e.setParameter=set;e.getParameter=get;e.numPrograms=1;e.numParams=4;e.numInputs=2;e.numOutputs=2;e.uniqueID=0x414d544c;e.flags=effFlagsCanReplacing;
#ifdef LABEL_FIXTURE_SYNTH
 e.flags|=effFlagsIsSynth;
#endif
 e.object=f;e.processReplacing=process;return &e;
}
