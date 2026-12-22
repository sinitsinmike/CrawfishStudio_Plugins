#pragma once
#include "QtWave.h"
#include "PraPatch.h"
#include <memory>
#include <bitset>
struct Hardware {
    struct Core;
    std::unique_ptr<Core> core;
    Hardware();
    ~Hardware();
    void reset();
    static void oscPreview(const PraPatch::Values&,int page,float (&samples)[601]);
    int engine=0,program=-1,control=-1;
    std::bitset<128> held;
    void setup(int mode,int preset,int amount);
    void configure(const QtTable&);
    void configure(const PraPatch::Values&);
    void midi(int status,int a,int b);
    void tick(double rate,float& l,float& r);
};
