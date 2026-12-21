#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../classic/CrawSynth.h"
using namespace juce;
#ifdef GRANULAR_V2
#include "LearnButton.h"
using PanelButton=LearnButton;
#else
using PanelButton=TextButton;
#endif
#include "DialLearn.h"
#include "Settings.h"
#include "../classic/SynthPanel.h"
namespace {
#include "../classic/SynthPatch.inc"

struct Instrument final : AudioProcessor {
#ifdef GRANULAR_V2
    #include "Zones.inc"
#endif
    MidiKeyboardState keys;
    DialLearn learn;
    Slot patch;
#if ENGINE == 3
    std::shared_ptr<const CrawSynth::Sample> preview;
    std::atomic<bool> previewPlaying{false},previewLoop{false};
    std::atomic<float> previewProgress{0};
    double previewFrame=0;
    #include "SamplePreview.inc"
#endif
    AudioParameterInt *gain,*attack,*release,*a,*b,*c=nullptr;
    AudioParameterInt *decay,*sustain;
    AudioParameterInt *firstTune=nullptr,*subTune=nullptr;
    AudioParameterChoice* shape[3]{};
    struct Voice { int key=-1; double age=0,hz=0; float velocity=0,env=0; bool down=false; double elapsed=0; float atOff=0; };
#ifndef GRANULAR_V2
    std::array<Voice,24> voices{};
#else
    // The last slot belongs to the local transport, outside the MIDI note range.
    std::array<Voice,25> voices{};
    std::atomic<bool> audition{false};
    std::atomic<int> playNote{60};
    // Single producer, single UI reader. Drop a frame rather than wait for the reader.
    struct GrainFrame {
        Mix mix;
        struct Note {double age,hz;};
        Note notes[25];
        int count=0,frames=0;
    } displayFrame{};
    enum FrameState { Empty,Writing,Ready,Reading };
    static_assert(std::atomic<FrameState>::is_always_lock_free);
    std::atomic<FrameState> frameState{Empty};
    std::atomic<bool> watchGrains{false};
    void publishGrains(const Mix& mix,double rate){
        if(!watchGrains.load(std::memory_order_relaxed))return;
        auto state=frameState.load();
        if(state==Reading||!frameState.compare_exchange_strong(state,Writing))return;
        auto& frame=displayFrame;
        frame.count=0;
        frame.frames=patch.source?int(patch.source->data.size()):0;
        for(auto& v:voices)if(v.key>=0&&v.env>0)
            frame.notes[frame.count++]={jmax(0.,v.age-1/rate),v.hz};
        if(frame.count)frame.mix=mix;
        frameState.store(Ready);
    }
#endif
    Instrument():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){
        auto param=[this](String id,String name,int lo,int hi,int value){
            auto* p=new AudioParameterInt(ParameterID{id,1},name,lo,hi,value);
            addParameter(p);return p;
        };
        gain=param("gain","Level (%)",0,100,65);
        attack=param("attack","Attack (ms)",1,2000,6);
        release=param("release","Release (ms)",5,4000,140);
        patch.mode=ENGINE;
#ifdef GRANULAR_V2
        initZones(param);patch.factoryWave();
#else
        if(ENGINE==1){
            a=param("detune","OSC 2 Tune (ct)",-50,50,7);
            b=param("pulse","Pulse width (%)",10,90,50);
            firstTune=param("firstTune","OSC 1 Tune (ct)",-50,50,0);
            subTune=param("subTune","SUB Tune (ct)",-50,50,0);
            for(int i=0;i<3;i++){
                shape[i]=new AudioParameterChoice(ParameterID{"shape"+String(i),1},
                    SynthPanel::oscLabel(i)+" Wave",StringArray{"Saw","Pulse","Sine","Triangle"},i);
                addParameter(shape[i]);
            }
        }else{
            a=param("position","Position (%)",0,100,25);
            if(ENGINE==2){
                b=param("scan","Scan (1/8 per second)",0,16,2);
                c=param("frame","Frame (2^n samples)",6,11,8);
            }else{
                b=param("duration","Grain (ms)",10,500,80);
                c=param("spread","Spread (%)",0,100,20);
            }
            patch.factoryWave();
        }
#endif
        decay=param("decay","Decay (ms)",1,3000,180);
        sustain=param("sustain","Sustain (%)",0,100,100);
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return false;}
    double getTailLengthSeconds()const override{return 4;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return {};}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{
        auto out=l.getMainOutputChannelSet();
        return out==AudioChannelSet::mono()||out==AudioChannelSet::stereo();
    }
    void prepareToPlay(double,int)override{reset();}
    void releaseResources()override{}
    void reset()override{
        voices={};
#ifdef GRANULAR_V2
        audition=false;
#endif
    }
    void processBlock(AudioBuffer<float>& buffer,MidiBuffer& midi)override{
        ScopedNoDenormals guard;
#ifdef GRANULAR_V2
        keys.processNextMidiBuffer(midi,0,buffer.getNumSamples(),true);
        processLearn(midi);
        auto& local=voices.back();
        if(audition){
            auto pitch=MidiMessage::getMidiNoteInHertz(playNote.load());
            if(!local.down||local.hz!=pitch)local={128,0,pitch,.8f,0,true};
        }else local.down=false;
#else
        if(juce::JUCEApplicationBase::isStandaloneApp())keys.processNextMidiBuffer(midi,0,buffer.getNumSamples(),true);
        learn.process(*this,midi);
#endif
        buffer.clear();
        if(!buffer.getNumChannels())return;
        const double rate=getSampleRate();
#ifdef GRANULAR_V2
        const auto mix=snapshotZones();
#else
        if(ENGINE==1){
            patch.firstTune=firstTune->get();patch.detune=a->get();patch.subTune=subTune->get();patch.width=b->get();
            for(int i=0;i<3;i++)patch.shape[i]=shape[i]->getIndex();
        }
        else{
            patch.position=a->get();
            if(ENGINE==2){patch.scan=b->get();patch.frame=1<<c->get();
                while(patch.frame>int(patch.source->data.size()))patch.frame/=2;
            }else{patch.duration=b->get();patch.spread=c->get();}
        }
#endif
        patch.attackMs=attack->get();patch.decayMs=decay->get();
        patch.sustainPct=sustain->get();patch.releaseMs=release->get();
        float volume=.0018f*gain->get();
        auto* out=buffer.getWritePointer(0);
        int cursor=0;
        auto render=[&](int end){
            for(auto& v:voices)if(v.key>=0){
                for(int i=cursor;i<end;i++){
                    if(v.down)v.env=float(patch.heldLevel(v.age+1/rate));
                    else{
                        if(v.elapsed==0)v.atOff=v.env;
                        v.elapsed+=1/rate;
#ifdef GRANULAR_V2
                        if(v.key==128)v.env=v.atOff*float(1-v.elapsed/.008);
                        else
#endif
                        v.env=float(patch.releasedLevel(v.atOff,v.elapsed));
                        if(v.env<=0){v={};break;}
                    }
#ifdef GRANULAR_V2
                    float l=0,r=0;
                    for(int z=0;z<mix.count;++z){
                        auto& zone=mix.zones[z];
                        float value=zone.sample(*patch.source,v.age,v.hz)*volume*v.velocity*v.env;
                        l+=zone.left*value;r+=zone.right*value;
                    }
                    if(buffer.getNumChannels()==1)out[i]+=.5f*(l+r);
                    else{out[i]+=l;buffer.addSample(1,i,r);}
#else
                    out[i]+=volume*v.velocity*v.env*float(patch.render(v.age,v.hz,rate));
#endif
                    v.age+=1/rate;
                }
            }
            cursor=end;
        };
        for(auto event:midi){
            render(jlimit(cursor,buffer.getNumSamples(),event.samplePosition));
            if(event.numBytes>3)continue;
            auto m=event.getMessage();
            if(m.isAllSoundOff()){reset();continue;}
            if(m.isAllNotesOff()){for(auto& v:voices)if(v.key!=128)v.down=false;continue;}
            if(!m.isNoteOnOrOff())continue;
            int key=m.getNoteNumber();
#ifdef GRANULAR_V2
            if(m.isNoteOn()&&learn.mapped(2049+128*(m.getChannel()-1)+key))continue;
#endif
            for(auto& v:voices)if(v.key==key)v.down=false;
            if(m.isNoteOn()){
                auto* pick=&voices.front();
                for(auto& v:voices){
#ifdef GRANULAR_V2
                    if(&v==&voices.back())break;
#endif
                    if(v.key<0){pick=&v;break;}
                    if(v.env<pick->env||(v.env==pick->env&&v.age>pick->age))pick=&v;
                }
                *pick={key,0,MidiMessage::getMidiNoteInHertz(key),m.getFloatVelocity(),0,true};
            }
        }
        render(buffer.getNumSamples());
#ifdef GRANULAR_V2
        publishGrains(mix,rate);
        for(int ch=0;ch<buffer.getNumChannels();++ch){
            auto* samples=buffer.getWritePointer(ch);
            for(int i=0;i<buffer.getNumSamples();++i)samples[i]=std::tanh(samples[i]);
        }
#else
        for(int i=0;i<buffer.getNumSamples();++i)out[i]=std::tanh(out[i]);
        if(buffer.getNumChannels()>1)buffer.copyFrom(1,0,buffer,0,0,buffer.getNumSamples());
#endif
       #if ENGINE == 3
        if(previewPlaying&&preview&&rate>0){
            const auto& data=preview->data;
            for(int i=0;i<buffer.getNumSamples();++i){
                if(previewFrame>=data.size()){
                    if(!previewLoop){previewPlaying=false;break;}
                    previewFrame-=data.size();
                }
                size_t k=size_t(previewFrame);
                float v=data[k]+float(previewFrame-k)*(data[std::min(k+1,data.size()-1)]-data[k]);
                for(int c=0;c<buffer.getNumChannels();++c)
                    buffer.setSample(c,i,jlimit(-1.f,1.f,buffer.getSample(c,i)+.65f*v));
                previewFrame+=preview->hz/rate;
            }
            previewProgress=float(previewFrame/data.size());
        }
       #endif
        midi.clear();
    }
    void getStateInformation(MemoryBlock& dest)override{
        XmlElement xml("Crawfish");
#ifdef GRANULAR_V2
        xml.setAttribute("playNote",playNote.load());
#endif
        if(ENGINE==1)xml.setAttribute("oscVersion",2);
        Slot snapshot;
        {ScopedLock guard(getCallbackLock());snapshot=patch;}
        if(snapshot.wav)snapshot.save(xml);
        for(auto* p:getParameters())xml.setAttribute("p"+String(p->getParameterIndex()),p->getValue());
        learn.write(xml);
        copyXmlToBinary(xml,dest);
    }
    void setStateInformation(const void* data,int bytes)override{
        auto xml=getXmlFromBinary(data,bytes);
        if(!xml||!xml->hasTagName("Crawfish"))return;
#ifdef GRANULAR_V2
        playNote=jlimit(0,127,xml->getIntAttribute("playNote",60));
#endif
        learn.read(*xml);
        Slot next;
        if(!next.load(*xml))return;
        next.mode=ENGINE;
        if(ENGINE!=1&&!next.source)next.factoryWave();
        // Previous OSC 2 detune was normalised over 0..50 cents.
        if(ENGINE==1&&xml->getIntAttribute("oscVersion")<2&&xml->hasAttribute("p3"))
            xml->setAttribute("p3",.5+.5*xml->getDoubleAttribute("p3"));
        for(auto* p:getParameters())p->setValueNotifyingHost(jlimit(0.f,1.f,float(xml->getDoubleAttribute("p"+String(p->getParameterIndex()),p->getDefaultValue()))));
        ScopedLock guard(getCallbackLock());std::swap(next,patch);
    }
#ifdef GRANULAR_V2
    #include "ZonePanel.inc"
#endif
    struct Editor : AudioProcessorEditor,Timer {
        Instrument& synth;
#ifdef GRANULAR_V2
        ZonePanel panel{synth};
#else
        SynthPanel panel{ENGINE,true};
        std::vector<std::unique_ptr<SliderParameterAttachment>> bindings;
        std::vector<std::unique_ptr<ComboBoxParameterAttachment>> waveBindings;
#endif
        std::unique_ptr<FileChooser> chooser;
        std::unique_ptr<MidiKeyboardComponent> keyboard;
       #if ENGINE == 3
        std::unique_ptr<SamplePreview> importPanel;
       #endif
        DialLearn::UI learnUI{synth,synth.learn};
        Editor(Instrument& s):AudioProcessorEditor(s),synth(s){
            addAndMakeVisible(panel);
#ifdef GRANULAR_V2
            panel.connect(learnUI);
#else
            panel.context="CRAWFISH    /    AU";
            int index=0;
            if(ENGINE==1)for(int i=0;i<3;i++){
                auto& box=panel.shapes[i];
                box.onChange=[this]{panel.updateWave();};
                waveBindings.push_back(std::make_unique<ComboBoxParameterAttachment>(*s.shape[i],box,nullptr));
            }
            for(auto* p:{s.firstTune,s.a,s.subTune,s.b,s.c,s.attack,s.decay,s.sustain,s.release,s.gain})if(p){
                auto& d=panel.dials[index++];
                d.onValueChange=[this]{panel.updateWave();};
                learnUI.bind(d,*p);
                bindings.push_back(std::make_unique<SliderParameterAttachment>(*p,d,nullptr));
            }
           #if ENGINE == 3
            panel.load.setButtonText("Load Sample");
           #endif
#endif
            panel.load.onClick=[this]{choose();};
            timerCallback();panel.updateWave();startTimerHz(5);
            if(JUCEApplicationBase::isStandaloneApp()){
                panel.context="CRAWFISH    /    MIDI";
                keyboard=std::make_unique<MidiKeyboardComponent>(s.keys,MidiKeyboardComponent::horizontalKeyboard);
                keyboard->setLowestVisibleKey(36);keyboard->setKeyWidth(17);
                addAndMakeVisible(*keyboard);
            }
            finishLayout();
#ifdef GRANULAR_V2
            if(settings.standalone)learnUI.bindButton(full,DialLearn::Full);
            learnUI.bindButton(play,DialLearn::Play);
            learnUI.bindButton(stop,DialLearn::Stop);
            synth.learn.editorOpen=true;
            startTimerHz(30);
#endif
        }
#ifdef GRANULAR_V2
        ~Editor()override{synth.audition=false;synth.learn.editorOpen=false;synth.learn.pending=0;}
        void dispatchButtons(){
            auto bits=synth.learn.pending.exchange(0);
            if(!bits)return;
            auto run=[&](int id,LearnButton& b){
                if((bits&(1u<<(id-DialLearn::Fit)))&&b.isEnabled())b.triggerClick();
            };
            if(importPanel&&importPanel->isVisible()){
                int id=DialLearn::Preview;
                for(auto b:importPanel->controls())run(id++,*b);
                return;
            }
            panel.timerCallback();
            run(DialLearn::Fit,panel.fit);run(DialLearn::Draw,panel.draw);
            run(DialLearn::Clear,panel.clear);run(DialLearn::Load,panel.load);
            if(settings.standalone)run(DialLearn::Full,full);
        }
#endif
        void timerCallback()override{
#ifdef GRANULAR_V2
            if(displayPitch!=synth.playNote.load()){
                displayPitch=synth.playNote;
                play.setButtonText(String::fromUTF8("▶ Play  ")+SynthSettings::noteLabel(displayPitch));
            }
            play.setToggleState(synth.audition,dontSendNotification);
            dispatchButtons();
#endif
            Slot current;
            {ScopedLock guard(synth.getCallbackLock());current=synth.patch;}
            if(panel.wave.source!=current.source){
                panel.wave.source=current.source;panel.sample=current.title;panel.updateWave();
            }
        }
#include "Standalone.inc"
        void choose(){
            chooser=std::make_unique<FileChooser>("Load WAV / AIF / AIFF",File::getSpecialLocation(File::userDesktopDirectory).getChildFile("wav-files"),"*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF");
            chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe=Component::SafePointer<Editor>(this)](const FileChooser& fc){
                if(!safe||fc.getResults().isEmpty())return;
                auto f=fc.getResult();
               #if ENGINE == 3
                safe->importPanel=std::make_unique<SamplePreview>(safe->synth);
                auto& ui=*safe->importPanel;
                safe->panel.addChildComponent(ui);
                ui.setBounds(safe->panel.getLocalBounds().withSizeKeepingCentre(760,456));
#ifdef GRANULAR_V2
                int id=DialLearn::Preview;
                for(auto b:ui.controls())safe->learnUI.bindButton(*b,id++);
#endif
                ui.open(f);
                return;
               #endif
                Slot next;
                MemoryBlock bytes;
                if(f.getSize()>Slot::maxBytes||!f.loadFileAsData(bytes)||!next.decode(bytes)){
                    AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"WAV / AIFF","Mono / stereo / 8-192 kHz / 256-16777216 frames / max 32 MiB");
                    return;
                }
                next.mode=ENGINE;next.title=f.getFileNameWithoutExtension();
                auto& s=safe->synth;
                {ScopedLock guard(s.getCallbackLock());std::swap(next,s.patch);}
                s.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
            });
        }
    };
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override{return new Editor(*this);}
};
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Instrument();}
