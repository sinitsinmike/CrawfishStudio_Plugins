#include "Hardware.h"
#include <optional>
#include <cmath>
#include <cstdio>
#include <cstring>
#define __not_in_flash_func(func) (func)
#define PRA32_U_MIDI_CH 0
typedef signed char boolean;
#include "pra/pra32-u-common.h"
#include "pra/pra32-u-synth.h"
#include "QtWave.inc"
struct Hardware::Core {
    PRA32_U_Synth pra;
    QtVoiceBank qt;
    PraPatch::Values previous{};bool configured=false;
    double phase=1;
    float l=0,r=0,prevL=0,prevR=0;
    Core()=default;
};
Hardware::Hardware():core(new Core()){core->pra.initialize();}
Hardware::~Hardware()=default;
void Hardware::reset(){
    core->~Core();
    new(core.get()) Core(); core->pra.initialize();
    held.reset();engine=0;program=control=-1;
}
void Hardware::configure(const QtTable& t){core->qt.configure(t);}
void Hardware::configure(const PraPatch::Values& v){
    for(int i=0;i<PraPatch::count;i++)
        if(!core->configured||core->previous[i]!=v[i])core->pra.control_change(PraPatch::params[i].cc,v[i]);
    core->previous=v;core->configured=true;
}
void Hardware::setup(int mode,int preset,int amount){
    if(engine && mode!=engine)reset();
    engine=mode;
    if(mode==5)return;
    if(program!=preset){
        program=preset;
        midi(0xc0,preset,0);
        control=-1;
    }
    if(amount!=control){
        control=amount;
        if(amount)midi(0xb0,74,amount-1);
        else core->pra.program_change(program);
    }
}
void Hardware::midi(int status,int a,int b){
    if(a<0||a>127||b<0||b>127)return;
    int cmd=status&240;
    if(cmd==144&&!b)cmd=128;
    if(cmd==144||cmd==128)held[a]=cmd==144;
    if(cmd==176&&(a==120||a==123)){
        for(int i=0;i<128;i++)if(held[i])midi(128,i,0);
        if(a==120)reset();
        return;
    }
    if(engine==5){core->qt.midi(cmd,a,b);return;}
    auto& p=core->pra;
    switch(cmd){
        case 144:p.note_on(a,b);break;
        case 128:p.note_off(a);break;
        case 176:p.control_change(a,b);break;
        case 192:p.program_change(a%16);break;
        case 224:p.pitch_bend(a,b);break;
    }
}
void Hardware::tick(double rate,float& l,float& r){
    auto& c=*core;
    if(engine==5){l=r=c.qt.tick(rate);return;}
    while(c.phase>=1){
        c.prevL=c.l;c.prevR=c.r;
        if(engine==4){
            int16_t right=0;
            c.l=c.pra.process(right)/32768.f;c.r=right/32768.f;
        }
        c.phase-=1;
    }
    l=c.prevL+(c.l-c.prevL)*c.phase;r=c.prevR+(c.r-c.prevR)*c.phase;
    c.phase+=48000./rate;
}

// Fixed C4 probe for the editor. Keep the live synth and patch untouched.
void Hardware::oscPreview(const PraPatch::Values& values,int page,float (&samples)[601]){
    PRA32_U_Osc osc;
    PRA32_U_NoiseGen noise;
    for(int i=0;i<PraPatch::count;i++){
        if(PraPatch::params[i].page!=page)continue;
        switch(PraPatch::params[i].cc){
            case 102:osc.set_osc_waveform<0>(values[i]);break;
            case 19:osc.set_osc1_shape_control(values[i]);break;
            case 20:osc.set_osc1_morph_control(values[i]);break;
            case 104:osc.set_osc_waveform<1>(values[i]);break;
            case 85:osc.set_osc2_pitch(values[i]);break;
            case 76:osc.set_osc2_detune(values[i]);break;
        }
    }
    osc.set_mixer_sub_osc_control(64);
    osc.set_mixer_osc_mix(page==1?0:127);
    osc.note_on<0>(60);
    // Allow smoothed mix, shape, morph and table changes to settle.
    constexpr int warmup=8192;
    for(int n=0;n<warmup+601;++n){
        auto random=noise.process();
        if((n&3)==0){
            osc.process_at_low_rate_a<0>(0,0);
            osc.process_at_low_rate_b(uint8_t(n>>2),random);
        }
        auto v=osc.process<0>(random);
        if(n>=warmup)samples[n-warmup]=v/32768.f;
    }
}
