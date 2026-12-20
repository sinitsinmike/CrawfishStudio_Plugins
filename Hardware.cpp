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
