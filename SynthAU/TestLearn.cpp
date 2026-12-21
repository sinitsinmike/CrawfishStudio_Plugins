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
#ifdef GRANULAR_V2
    if(ui.knobs.size()!=69)return 1;
#else
    if(ui.knobs.size()!=size_t(editor.panel.count))return 1;
#endif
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
    auto& settings=editor.settings;
    if(settings.getMenuBarNames().size()!=4||settings.getMenuForIndex(2,{}).getNumItems()<6)return 7;
    settings.menuItemSelected(1000+last,2);
    send(1,42,64);ui.timerCallback();
    if(synth.learn.codes[last]!=43)return 8;
#ifdef GRANULAR_V2
    settings.menuItemSelected(1000+DialLearn::Layer,2);
    MidiBuffer hit;hit.addEvent(MidiMessage::noteOn(1,62,.9f),0);
    synth.processBlock(output,hit);ui.timerCallback();
    if(synth.learn.codes[DialLearn::Layer]!=2111)return 9;
#endif
    TemporaryFile temp(".midimap");
    if(!synth.learn.saveProfile(temp.getFile()))return 10;
    settings.menuItemSelected(2000+last,2);
    if(synth.learn.codes[last])return 11;
    DialLearn restored;
    if(!restored.loadProfile(temp.getFile())||restored.codes[last]!=43)return 12;
#ifdef GRANULAR_V2
    if(restored.codes[DialLearn::Layer]!=2111)return 13;
#endif
    auto xml=XmlDocument::parse(temp.getFile());
    xml->setAttribute("instrument","Wrong synth");
    if(!xml->writeTo(temp.getFile())||restored.loadProfile(temp.getFile())||restored.codes[last]!=43)return 14;
#ifdef GRANULAR_V2
    for(auto& code:synth.learn.codes)code=0;
    auto pos=[&](int z){return synth.zones[z][Instrument::Position];};
    auto teach=[&](int id,int cc){
        settings.menuItemSelected(1000+id,2);send(1,cc,127);ui.timerCallback();
    };
    teach(pos(0)->getParameterIndex(),21);
    teach(synth.attack->getParameterIndex(),22);
    settings.menuItemSelected(13,2);
    if(!synth.learn.follow||synth.learn.codes[DialLearn::Shared]!=22)return 15;
    if(!synth.learn.saveProfile(temp.getFile())||!restored.loadProfile(temp.getFile()))return 26;
    *synth.layer=1;
    for(int i=0;i<8;i++){
        *synth.selected=i+1;
        send(1,21,0);if(pos(i)->get()!=0)return 16;
        send(1,21,127);if(pos(i)->get()!=100)return 17;
    }
    editor.panel.timerCallback();
    teach(pos(7)->getParameterIndex(),23);
    editor.panel.flags[1].onLearn();
    send(1,24,127);send(1,24,0);ui.timerCallback();
    *synth.selected=3;
    send(1,24,127);send(1,24,0);
    if(!synth.zones[2][Instrument::Mute]->get()||synth.zones[7][Instrument::Mute]->get())return 18;
    send(1,23,0);send(1,22,0);
    if(pos(2)->get()!=0||pos(0)->get()!=100||synth.attack->get()!=1)return 19;
    if(!synth.learn.saveProfile(temp.getFile())||!restored.loadProfile(temp.getFile())||
       !restored.follow||restored.codes[DialLearn::Shared]!=24)return 20;
    synth.getStateInformation(state);
    settings.menuItemSelected(12,2);
    send(1,21,0);send(1,23,127);
    if(pos(0)->get()!=0||pos(2)->get()!=0)return 21;
    synth.setStateInformation(state.getData(),int(state.getSize()));
    if(!synth.learn.follow)return 22;
    send(1,23,127);if(pos(2)->get()!=100)return 23;
    settings.menuItemSelected(12,2);
    settings.menuItemSelected(13,2);
    if(synth.learn.codes[DialLearn::Shared]!=24)return 24;
    if(!synth.learn.saveProfile(temp.getFile())||!restored.loadProfile(temp.getFile()))return 25;
#endif
    std::printf("Engine %d: %zu dials passed\n",ENGINE,ui.knobs.size());
}
