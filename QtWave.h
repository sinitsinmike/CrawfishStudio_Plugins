#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>
// macOS implementation of qtpy_synth / circuitpython/examples/wavesynth.
struct QtPatch {
    enum {Mix,Depth,Tune,Speed,Frame,Filter,Cutoff,Q,Attack,Count};
    struct Param {const char *id,*name,*unit;int low,high,initial;};
    static constexpr Param params[Count]={
        {"mix","Wave Mix"," %",0,100,25},{"depth","LFO depth"," %",0,100,23},
        {"tune","Detune","",0,100,10},{"speed","LFO rate"," Hz",1,100,5},
        {"length","Frame","",6,11,8},{"type","Filter","",0,3,1},
        {"cutoff","Cutoff"," Hz",100,8000,6500},{"res","Q","",5,25,12},
        {"env","Filter attack"," ms",0,1000,100}};
    static constexpr const char* names[]={"SAW / TRI","SAW / SQU","SAW / SIN","SQU / SIN","303","ADDITIVE","AKVF_GRA","ANALOG_W","BRAIDS01","BRAIDS02","BRAIDS03","BRAIDS04","MICROW02","PLAITS01","PLAITS02","PLAITS03","User WAV"};
    int bank=14;
    std::array<int,Count> v{};
    QtPatch(){for(int i=0;i<Count;i++)v[i]=params[i].initial;}
};
struct QtTable:QtPatch {
    const float* data=nullptr;
    int size=0,used=0;
    int length()const{return bank==16&&data?std::min(size,1<<v[Frame]):256;}
    int frames()const{
        if(bank<4)return 2;
        if(bank==16&&data){
            int n=length();
            return std::max(1,std::min(size/n,(used+n-1)/n));
        }
        // The original 303, BRAIDS03 and BRAIDS04 banks end in zero-filled cycles.
        return bank==4?22:bank==10?56:bank==11?55:64;
    }
    double read(double phase,double mix)const;
};
struct QtVoiceBank {
    struct Voice {int key=-1;bool down=false;double hz=0,a=0,b=0,age=0,amp=0,velocity=0,ic1=0,ic2=0;};
    std::array<Voice,32> voices{};
    QtTable table;
    double phase=0,bend=1;
    int ccMix=-1,ccDepth=-1,ccCut=-1;
    void configure(const QtTable&);
    void midi(int cmd,int key,int val);
    float tick(double rate);
};
