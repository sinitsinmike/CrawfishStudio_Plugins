#include "Classic.cpp"
int main(){
    ScopedJuceInitialiser_GUI init;
    Instrument synth;
    synth.setRateAndBufferSizeDetails(48000,512);
    synth.prepareToPlay(48000,512);
    Instrument::SamplePreview ui(synth);
    auto dir=File::getCurrentWorkingDirectory();
    ui.setSize(760,456);
    ui.open(dir.getChildFile("short.wav"));
    if(ui.isVisible()||synth.patch.source->data.size()!=480000)return 1;
    auto original=synth.patch.source;
    ui.open(dir.getChildFile("song.wav"));
    if(!ui.isVisible()||ui.end!=10||ui.total!=200)return 2;
    for(int i=0;i<200&&!ui.thumb.isFullyLoaded();++i)Thread::sleep(10);
    FileOutputStream png(dir.getChildFile("Preview.png"));
    png.setPosition(0);png.truncate();
    PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()),png);
    ui.start=11;ui.end=11.01;
    if(!ui.load(false,true))return 3;
    AudioBuffer<float> output(2,512);MidiBuffer midi;
    synth.processBlock(output,midi);
    if(output.getMagnitude(0,512)<.01||synth.previewPlaying)return 4;
    synth.previewLoop=true;
    if(!ui.load(false,true))return 5;
    synth.processBlock(output,midi);
    if(!synth.previewPlaying)return 6;
    ui.dismiss();
    if(synth.previewPlaying||synth.patch.source!=original)return 7;
    ui.open(dir.getChildFile("song.wav"));
    ui.start=13;ui.end=38;
    if(!ui.load(false,false)||synth.patch.source->data.size()!=1200000)return 8;
    MemoryBlock state;synth.getStateInformation(state);
    synth.setStateInformation(state.getData(),int(state.getSize()));
    if(synth.patch.source->data.size()!=1200000)return 9;
    ui.open(dir.getChildFile("song.wav"));
    if(!ui.load(true,false)||synth.patch.source->data.size()!=9600000)return 10;
#ifdef GRANULAR_V2
    Instrument::Editor editor(synth);
    auto& panel=editor.panel;
    auto mouse=[&](int x,int start){
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(x,120),
            ModifierKeys::leftButtonModifier,1,0,0,0,0,&panel,&panel,Time::getCurrentTime(),
            Point<float>(start,120),Time::getCurrentTime(),1,x!=start);
    };
    panel.tabs[1].onClick();
    panel.mouseDown(mouse(234,234));
    panel.mouseDrag(mouse(450,234));
    if(synth.snapshotZones().count)return 11;
    panel.mouseUp(mouse(450,234));
    if(panel.a!=250000||panel.b!=500000)return 12;
    panel.mouseDown(mouse(450,450));panel.mouseUp(mouse(666,450));
    panel.mouseDown(mouse(400,400));panel.mouseUp(mouse(508,400));
    if(panel.a!=375000||panel.b!=875000)return 13;
    panel.all.onClick();
    if(synth.snapshotZones().count!=2)return 14;
    panel.flags[2].onClick();
    if(synth.snapshotZones().count!=1)return 15;
    midi.addEvent(MidiMessage::noteOn(1,60,.9f),0);
    synth.processBlock(output,midi);
    if(output.getMagnitude(0,512)<.0001f)return 16;
    panel.flags[2].onClick();
    synth.getStateInformation(state);panel.clear.onClick();
    synth.setStateInformation(state.getData(),int(state.getSize()));
    panel.timerCallback();
    if(panel.a!=375000||panel.b!=875000||synth.snapshotZones().count!=2)return 17;
    for(auto& flag:panel.flags){
        flag.onClick();
        if(!flag.getToggleState())return 18;
    }
    panel.tabs[0].onClick();
    for(auto& flag:panel.flags)if(flag.getToggleState())return 19;
    panel.tabs[1].onClick();
    for(auto& flag:panel.flags)if(!flag.getToggleState())return 20;
    synth.reset();
    auto send=[&](MidiMessage msg){
        midi.addEvent(msg,0);synth.processBlock(output,midi);
    };
    auto pad=MidiMessage::noteOn(2,42,.9f);
    auto cc=[](int v){return MidiMessage::controllerEvent(3,18,v);};
    auto mute=synth.zones[1][Instrument::Mute];
    panel.flags[1].onLearn();
    send(pad);
    if(!mute->get()||synth.learn.target!=-1)return 21;
    send(MidiMessage::noteOff(2,42));
    send(pad);
    if(mute->get()||synth.voices.front().key!=-1)return 22;
    send(MidiMessage::noteOff(2,42));
    panel.all.onLearn();
    send(cc(127));send(cc(0));
    if(!synth.layer->get())return 23;
    send(cc(127));send(cc(90));send(cc(0));
    if(synth.layer->get())return 24;
    panel.tabs[0].onLearn();
    auto select=MidiMessage::noteOn(2,41,.8f);
    send(select);send(MidiMessage::noteOff(2,41));send(select);
    if(synth.selected->get()!=1)return 25;
    send(pad);
    if(!mute->get()||synth.zones[0][Instrument::Mute]->get())return 26;
    auto gain=synth.gain;
    synth.learn.target=gain->getParameterIndex();
    send(MidiMessage::controllerEvent(1,70,127));
    send(MidiMessage::controllerEvent(1,70,0));
    if(gain->get()!=0)return 27;
    synth.getStateInformation(state);
    for(auto& c:synth.learn.codes)c=0;
    synth.setStateInformation(state.getData(),int(state.getSize()));
    send(cc(127));send(cc(0));send(pad);
    send(MidiMessage::controllerEvent(1,70,127));
    if(!synth.layer->get()||mute->get()||gain->get()!=100)return 28;
    panel.all.onLearn();editor.learnUI.clear.onClick();
    send(cc(127));send(cc(0));
    if(!synth.layer->get())return 29;
    panel.tabs[1].onClick();panel.flags[1].onClick();
    synth.reset();
    for(int i=0;i<2;i++){
        auto z=synth.zones[i];
        *z[Instrument::Solo]=0;*z[Instrument::Mute]=0;
        *z[Instrument::Spread]=65;*z[Instrument::Position]=50;
        *z[Instrument::Size]=100;*z[Instrument::Density]=40;
    }
    *synth.layer=1;
    ui.open(dir.getChildFile("short.wav"));
    editor.timerCallback();
    synth.watchGrains=true;
    send(MidiMessage::noteOn(1,65,.8f));
    for(int i=0;i<12;i++)synth.processBlock(output,midi);
    panel.readGrains();panel.timerCallback();
    if(panel.frame.count!=1||panel.frame.mix.count!=2)return 30;
    int marks=0;
    for(int i=0;i<2;i++){
        auto note=panel.frame.notes[0];
        panel.frame.mix.zones[i].grains(note.age,note.hz,[&](double,double){++marks;});
    }
    if(marks!=8)return 31;
    FileOutputStream shot(dir.getChildFile("V2.png"));
    shot.setPosition(0);shot.truncate();
    PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()),shot);
    Image surface(Image::ARGB,900,604,true);
    Graphics graphics(surface);
    double start=Time::getMillisecondCounterHiRes();
    for(int i=0;i<240;i++)panel.paintGrains(graphics);
    std::printf("8 marks: %.4f ms/frame (software overlay)\n",(Time::getMillisecondCounterHiRes()-start)/240);
    AudioBuffer<float> small(2,64);
    auto bench=[&](bool enabled){
        synth.reset();synth.watchGrains=enabled;
        for(int key=60;key<64;key++)midi.addEvent(MidiMessage::noteOn(1,key,.75f),0);
        double time=Time::getMillisecondCounterHiRes();
        for(int i=0;i<750;i++)synth.processBlock(small,midi);
        return Time::getMillisecondCounterHiRes()-time;
    };
    double off=0,on=0;
    bench(false);bench(true);
    for(int i=0;i<6;i++){
        if(i%2){on+=bench(true);off+=bench(false);}
        else{off+=bench(false);on+=bench(true);}
    }
    auto reference=small;
    bench(true);
    for(int c=0;c<2;c++)for(int k=0;k<64;k++)
        if(reference.getSample(c,k)!=small.getSample(c,k))return 32;
    std::printf("4 voices x 2 zones 48k/64 audio ms per second: off %.3f, on %.3f\n",off/6,on/6);
    synth.reset();synth.processBlock(small,midi);panel.readGrains();
    if(panel.frame.count)return 33;
    if(synth.playNote!=60||editor.settings.noteLabel(60)!="C4")return 34;
    editor.settings.menuItemSelected(14,1);
    if(!editor.keyboard||!editor.keyboard->isVisible())return 35;
    editor.play.onClick();
    synth.processBlock(output,midi);
    if(!synth.voices.back().down||output.getMagnitude(0,512)<.00001f)return 36;
    editor.settings.menuItemSelected(369,2);
    synth.processBlock(output,midi);editor.timerCallback();
    if(synth.voices.back().hz!=440||!editor.play.getButtonText().contains("A4"))return 37;
    FileOutputStream shot59(dir.getChildFile("Play.png"));
    shot59.setPosition(0);shot59.truncate();
    PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()),shot59);
    editor.stop.onClick();synth.processBlock(output,midi);
    if(synth.voices.back().key!=-1)return 38;
    synth.keys.noteOn(1,65,.8f);synth.processBlock(output,midi);
    if(synth.voices[0].key!=65)return 39;
    synth.keys.noteOff(1,65,0.f);synth.processBlock(output,midi);
    editor.settings.menuItemSelected(14,1);
    if(editor.keyboard)return 40;
    editor.settings.menuItemSelected(1000+DialLearn::Play,2);
    send(MidiMessage::noteOn(3,33,.9f));editor.learnUI.timerCallback();
    if(synth.audition)return 41;
    send(MidiMessage::noteOff(3,33));send(MidiMessage::noteOn(3,33,.9f));
    if(!synth.audition)return 42;
    synth.getStateInformation(state);synth.playNote=60;
    synth.setStateInformation(state.getData(),int(state.getSize()));
    if(synth.playNote!=69||synth.learn.codes[DialLearn::Play]!=2338)return 43;
#endif
    std::puts("Granular preview checks passed");
}
