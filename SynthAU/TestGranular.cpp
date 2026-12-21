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
    std::puts("Granular preview checks passed");
}
