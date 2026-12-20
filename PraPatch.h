#pragma once
#include <array>
#include <cstdint>
// Generated from PRA32-U 2.2.2 control panel and factory program tables.
struct PraPatch {
    struct Param {int page,cc;const char* label;uint8_t initial[8];};
    static constexpr const char* pages[]={"Voice","Osc 1","Osc 2","Mixer","Filter A","Filter B","EG A","EG B","EG C","Amp A","Amp B","LFO A","LFO B","LFO C","Breath","Chorus","Delay","Perform"};
    static constexpr Param params[]={
        {0,14,"Voice Mode",{127,0,0,0,75,127,0,0}},
        {0,5,"Portamento",{0,0,0,0,0,0,0,0}},
        {0,57,"Pitch Bend Range",{12,12,12,12,12,12,12,12}},
        {1,102,"Osc 1 Wave",{127,127,127,127,127,127,127,0}},
        {1,19,"Osc 1 Shape",{0,0,0,0,0,0,0,0}},
        {1,20,"Osc 1 Morph",{64,64,64,64,64,0,0,0}},
        {2,104,"Osc 2 Wave",{0,0,0,0,0,0,0,0}},
        {2,85,"Osc 2 Coarse",{64,64,64,64,64,64,64,64}},
        {2,76,"Osc 2 Pitch",{109,72,72,72,72,72,72,72}},
        {3,21,"Mixer Osc Mix",{64,64,64,64,64,64,64,0}},
        {3,23,"Mixer Noise/Sub",{127,64,64,64,127,127,64,64}},
        {4,74,"Filter Cutoff",{115,115,91,103,55,115,67,127}},
        {4,71,"Filter Resonance",{64,0,32,32,64,64,32,0}},
        {4,24,"Filter EG Amt",{64,64,88,16,112,64,64,64}},
        {5,26,"Filter Key Track",{64,64,64,64,64,64,64,0}},
        {5,78,"Filter Mode",{0,0,0,0,0,0,0,0}},
        {6,73,"EG Attack",{0,64,48,96,0,0,0,0}},
        {6,75,"EG Decay",{0,0,80,96,96,0,100,0}},
        {6,30,"EG Sustain",{127,127,0,0,0,127,0,127}},
        {7,72,"EG Release",{0,64,0,0,0,0,0,0}},
        {7,28,"EG Amp Mod",{127,127,0,0,127,127,127,0}},
        {7,29,"Release = Decay",{0,0,0,0,127,0,0,0}},
        {8,91,"EG Osc Amt",{64,64,72,64,64,64,96,64}},
        {8,89,"EG Osc Dst",{0,0,64,0,0,0,127,0}},
        {8,62,"EG Velo Sens",{0,0,0,0,0,0,0,0}},
        {9,52,"Amp Attack",{0,0,0,0,0,0,0,0}},
        {9,53,"Amp Decay",{0,0,0,0,0,0,0,0}},
        {9,54,"Amp Sustain",{127,127,127,127,127,127,127,127}},
        {10,55,"Amp Release",{0,0,0,0,0,0,0,0}},
        {10,15,"Amp Gain",{90,90,90,90,90,90,127,90}},
        {10,63,"Amp Velo Sens",{0,0,0,0,0,0,0,0}},
        {11,12,"LFO Wave",{0,0,0,0,0,0,0,0}},
        {11,3,"LFO Rate",{80,80,80,80,80,80,80,80}},
        {11,17,"LFO Depth",{0,0,0,0,0,127,0,0}},
        {12,56,"LFO Fade Time",{0,0,0,0,0,0,0,0}},
        {13,13,"LFO Osc Amt",{96,96,64,64,64,96,64,64}},
        {13,103,"LFO Osc Dst",{0,0,0,0,0,127,0,0}},
        {13,25,"LFO Filter Amt",{64,64,88,88,88,64,88,64}},
        {14,60,"Breath Filter Amt",{64,64,64,64,64,64,64,64}},
        {14,61,"Breath Amp Mod",{0,0,0,0,0,0,0,0}},
        {15,27,"Chorus Mix",{64,127,127,127,64,64,127,0}},
        {15,58,"Chorus Rate",{64,64,64,64,64,64,64,64}},
        {15,59,"Chorus Depth",{64,64,64,64,64,64,64,64}},
        {16,92,"Delay Feedback",{64,64,64,64,64,64,64,0}},
        {16,90,"Delay Time",{93,93,93,93,93,93,93,93}},
        {16,35,"Delay Mode",{127,127,127,127,127,127,127,127}},
        {17,1,"Modulation",{0}},
        {17,2,"Breath",{0}},
        {17,64,"Sustain",{0}},
    };
    static constexpr int count=sizeof(params)/sizeof(Param);
    using Values=std::array<uint8_t,count>;
    Values current{};
    std::array<Values,8> users{};
    int selected=0;
    static Values factory(int n){
        Values a{};
        for(int i=0;i<count;i++)a[i]=params[i].initial[n];
        return a;
    }
    PraPatch(){for(int i=0;i<8;i++)users[i]=factory(i);current=users[0];}
    void recall(int n){selected=n;current=n<8?factory(n):users[n-8];}
    void store(int n){users[n]=current;selected=n+8;}
    void legacy(int n,int amount){
        recall(n%8);
        if(amount)for(int i=0;i<count;i++)if(params[i].cc==74)current[i]=amount-1;
    }
};
