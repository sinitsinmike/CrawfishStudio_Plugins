#if ENGINE < 4
#include "Classic.cpp"
#else
#include "Instrument.cpp"
#endif
int main(){
    ScopedJuceInitialiser_GUI init;
    Instrument synth;
    synth.setRateAndBufferSizeDetails(48000,512);
    synth.prepareToPlay(48000,512);
    Instrument::Editor editor(synth);
    auto& ui=editor.learnUI;
    if(ui.knobs.size()!=size_t(editor.panel.count))return 1;
    AudioBuffer<float> output(2,512);
    auto send=[&](int ch,int cc,int v){
        MidiBuffer midi;
        midi.addEvent(MidiMessage::controllerEvent(ch,cc,v),0);
        synth.processBlock(output,midi);
    };
    for(auto entry:ui.knobs){
        int index=entry.second;
        auto* param=synth.getParameters()[index];
        ui.pressed=index;ui.arm();
        send(3,20,0);ui.timerCallback();
        if(ui.armed!=-1||param->getValue()!=0)return 2;
        send(4,20,127);if(param->getValue()!=0)return 3;
        send(3,20,127);if(param->getValue()<.999f)return 4;
    }
    int last=ui.knobs.rbegin()->second;
    MemoryBlock state;synth.getStateInformation(state);
    synth.learn.codes[last]=0;
    synth.setStateInformation(state.getData(),int(state.getSize()));
    if(synth.learn.codes[last]!=277)return 5;
    ui.pressed=last;ui.arm();ui.clear.onClick();
    if(synth.learn.codes[last]!=0)return 6;
    std::printf("Engine %d: %zu dials passed\n",ENGINE,ui.knobs.size());
}
