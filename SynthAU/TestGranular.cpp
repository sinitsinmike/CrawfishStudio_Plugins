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
    FileOutputStream shot(dir.getChildFile("V2.png"));
    shot.setPosition(0);shot.truncate();
    PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()),shot);
#endif
    std::puts("Granular preview checks passed");
}
