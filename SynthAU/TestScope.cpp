#include "Scope.cpp"
int main(){
    ScopedJuceInitialiser_GUI init;
    ScopeProcessor processor;
    processor.prepareToPlay(48000,512);
    ScopeProcessor::Editor editor(processor);
    auto& ui=editor.display;
    ui.watch(true);
    auto& p=processor.probe;
    MidiBuffer midi;
    for(int channels:{1,2}){
        AudioBuffer<float> data(channels,512);
        for(int block=0;block<90;++block){
            for(int i=0;i<512;++i){
                float x=((block*512+i)%240)/240.f;
                data.setSample(0,i,.75f*std::sin(6.283185f*x)+.15f*std::sin(18.84956f*x));
                if(channels==2)data.setSample(1,i,x-.5f);
            }
            auto before=data;
            processor.processBlock(data,midi);
            for(int ch=0;ch<channels;++ch)
                if(std::memcmp(before.getReadPointer(ch),data.getReadPointer(ch),512*sizeof(float)))return 1;
            ui.pull();
            if(ui.at(1,-1)!=data.getSample(channels-1,511))return 2;
        }
    }
    if(ui.available!=ui.length)return 3;
    int start=ui.firstSample(0,960);
    if(ui.at(0,start-1)>0||ui.at(0,start)<=0)return 4;
    for(bool russian:{true,false}){
        p.ru=russian;ui.sync();
        FileOutputStream png(File::getCurrentWorkingDirectory().getChildFile(russian?"ScopeRU.png":"ScopeEN.png"));
        png.setPosition(0);png.truncate();
        PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()),png);
    }
    ui.freeze.onClick();
    int last=ui.cursor;
    AudioBuffer<float> silence(2,512);silence.clear();
    processor.processBlock(silence,midi);ui.pull();
    if(ui.cursor!=last||p.watching)return 5;
    ui.freeze.onClick();processor.processBlock(silence,midi);ui.pull();
    if(ui.cursor==last)return 6;
    p.ru=true;p.gainIndex=4;p.timeIndex=5;p.channel=1;p.trigger=false;
    MemoryBlock state;processor.getStateInformation(state);
    ScopeProcessor other;other.setStateInformation(state.getData(),int(state.getSize()));
    if(!other.probe.ru||other.probe.gainIndex!=4||other.probe.timeIndex!=5||other.probe.channel!=1||other.probe.trigger)return 7;
    std::puts("Scope mono/stereo pass-through, trigger, FIFO wrap, freeze and state passed");
}
