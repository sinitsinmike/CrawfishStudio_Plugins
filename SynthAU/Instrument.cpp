#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../CrawSynth.h"
using namespace juce;
#include "DialLearn.h"
#include "Settings.h"
#include "../SynthPanel.h"
#if ENGINE == 4
#include "Scope.h"
#endif

#include "../SynthPatch.inc"
struct Instrument final : AudioProcessor {
    MidiKeyboardState keys;
    DialLearn learn;
    Hardware synth;
#if ENGINE == 4
    crawscope::Probe scope;
#endif
    AudioParameterInt *gain;
    std::array<AudioParameterInt*,PraPatch::count> praControls{};
    Slot patch;
    std::array<AudioParameterInt*,QtPatch::Count> controls{};
    void apply(){
        if(ENGINE==4){
            synth.setup(4,0,0);PraPatch::Values cc;
            for(int i=0;i<PraPatch::count;i++)cc[i]=praControls[i]->get();
            synth.configure(cc);
        }
        else{
            synth.setup(5,0,0);
            auto t=patch.table();
            for(int i=0;i<QtPatch::Count;i++)t.v[i]=controls[i]->get();
            synth.configure(t);
        }
    }
    Instrument():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){
        auto param=[this](String id,String name,int hi,int value){
            auto* p=new AudioParameterInt(ParameterID{id,1},name,0,hi,value);
            addParameter(p);return p;
        };
        patch.mode=ENGINE;
        if(ENGINE==5){
            for(int i=0;i<QtPatch::Count;i++){
                auto& d=QtPatch::params[i];
                controls[i]=new AudioParameterInt(ParameterID{d.id,1},d.name,d.low,d.high,d.initial);
                addParameter(controls[i]);
            }
        }else{
            for(int i=0;i<PraPatch::count;i++){
                auto& d=PraPatch::params[i];
                praControls[i]=param("cc"+String(d.cc),d.label,127,d.initial[0]);
            }
        }
        gain=param("gain","Level (%)",100,65);
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return false;}
    double getTailLengthSeconds()const override{return 5;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return {};}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{
        auto out=l.getMainOutputChannelSet();
        return out==AudioChannelSet::mono()||out==AudioChannelSet::stereo();
    }
    void prepareToPlay(double rate,int)override{
#if ENGINE == 4
        scope.rate=roundToInt(rate);
#endif
        reset();
    }
    void releaseResources()override{}
    void reset()override{synth.reset();}
    void processBlock(AudioBuffer<float>& buffer,MidiBuffer& midi)override{
        ScopedNoDenormals guard;
        if(juce::JUCEApplicationBase::isStandaloneApp())keys.processNextMidiBuffer(midi,0,buffer.getNumSamples(),true);
#if ENGINE == 4
        learn.processPra(*this,midi);
#else
        learn.process(*this,midi);
#endif
        buffer.clear();
        if(!buffer.getNumChannels())return;
        apply();
        float volume=(ENGINE==4?.12f:.006f)*gain->get();
        int cursor=0;
        auto render=[&](int end){
            for(;cursor<end;++cursor){
                float l,r;synth.tick(getSampleRate(),l,r);
                buffer.setSample(0,cursor,std::tanh(volume*(buffer.getNumChannels()==1?(l+r)*.5f:l)));
                if(buffer.getNumChannels()>1)buffer.setSample(1,cursor,std::tanh(volume*r));
            }
        };
        for(auto e:midi){
            render(jlimit(cursor,buffer.getNumSamples(),e.samplePosition));
            if(e.numBytes>=2&&e.numBytes<=3){
                if(auto key=DialLearn::keyOf(e);key&&learn.mapped(key))continue;
                synth.midi(e.data[0],e.data[1],e.numBytes==3?e.data[2]:0);
                if(!synth.engine)apply();
            }
        }
        render(buffer.getNumSamples());midi.clear();
#if ENGINE == 4
        scope.capture(buffer);
#endif
    }
    void getStateInformation(MemoryBlock& dest)override{
        XmlElement xml("Crawfish");
        Slot copy;
        {ScopedLock guard(getCallbackLock());copy=patch;}
        if(ENGINE==4)for(int i=0;i<PraPatch::count;i++)copy.pra.current[i]=praControls[i]->get();
        copy.save(xml);
        for(auto* p:getParameters())xml.setAttribute("p"+String(p->getParameterIndex()),p->getValue());
#if ENGINE == 4
        xml.setAttribute("praScreen",learn.screen.load());
#endif
        learn.write(xml);
        copyXmlToBinary(xml,dest);
    }
    void setStateInformation(const void* data,int bytes)override{
        auto xml=getXmlFromBinary(data,bytes);
        if(!xml||!xml->hasTagName("Crawfish"))return;
        learn.read(*xml);
#if ENGINE == 4
        learn.screen=jlimit(0,17,xml->getIntAttribute("praScreen"));
#endif
        if(ENGINE==4){
            Slot next;
            if(!next.load(*xml))return;
            next.mode=4;
            bool legacy=!xml->hasAttribute("praCurrent");
            if(legacy)next.pra.legacy(jlimit(0,7,roundToInt(7*xml->getDoubleAttribute("p0"))),jlimit(0,128,roundToInt(128*xml->getDoubleAttribute("p1"))));
            for(int i=0;i<PraPatch::count;i++)praControls[i]->setValueNotifyingHost(next.pra.current[i]/127.f);
            gain->setValueNotifyingHost(jlimit(0.f,1.f,float(xml->getDoubleAttribute(legacy?"p2":"p49",.65))));
            ScopedLock lock(getCallbackLock());std::swap(patch,next);return;
        }
        if(ENGINE==5){
            Slot next;
            if(!next.load(*xml))return;
            next.mode=5;
            ScopedLock guard(getCallbackLock());std::swap(patch,next);
            if(!xml->hasAttribute("qtSource")){
                gain->setValueNotifyingHost(jlimit(0.f,1.f,float(xml->getDoubleAttribute("p2",.65))));
                return;
            }
        }
        for(auto* p:getParameters())p->setValueNotifyingHost(jlimit(0.f,1.f,float(xml->getDoubleAttribute("p"+String(p->getParameterIndex()),p->getDefaultValue()))));
    }
    struct Editor : AudioProcessorEditor,Timer {
        SynthPanel panel{ENGINE,true};
        Instrument& inst;
        std::unique_ptr<FileChooser> chooser;
        std::vector<std::unique_ptr<SliderParameterAttachment>> bindings;
        void timerCallback()override{
            Slot copy;
            {ScopedLock guard(inst.getCallbackLock());copy=inst.patch;}
            if(ENGINE==4){
#if ENGINE == 4
                if(panel.page!=inst.learn.screen)panel.showPage(inst.learn.screen.load());
                String caption=inst.learn.follow?"MIDI  /  Per screen":"MIDI  /  Unique CC";
                if(panel.context!=caption){panel.context=caption;panel.repaint();}
#endif
                if(panel.wave.pra.selected!=copy.pra.selected||panel.wave.pra.users!=copy.pra.users){
                    panel.wave.pra.users=copy.pra.users;panel.wave.pra.selected=copy.pra.selected;
                    panel.programs.setSelectedId(copy.pra.selected+1,dontSendNotification);
                    panel.updateWave();
                }
                return;
            }
            if(copy.source!=panel.wave.source||copy.qt.bank!=panel.wave.qt.bank){
                panel.setBank(copy,copy.title);panel.updateWave();
            }
        }
        void choose(){
            chooser=std::make_unique<FileChooser>("Wavetable WAV",File::getSpecialLocation(File::userDesktopDirectory).getChildFile("wav-files"),"*.wav;*.WAV");
            chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe=Component::SafePointer<Editor>(this)](const FileChooser& fc){
                if(!safe||fc.getResults().isEmpty())return;
                auto file=fc.getResult();
                MemoryBlock bytes;Slot next;
                if(file.getSize()>524288||!file.loadFileAsData(bytes)||!next.decode(bytes)){
                    AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"WAV","Mono / stereo, 8–192 kHz, 256–262144 samples, max 512 KiB");return;
                }
                next.title=file.getFileNameWithoutExtension();next.mode=5;next.qt.bank=16;
                auto& s=safe->inst;
                {ScopedLock guard(s.getCallbackLock());std::swap(s.patch,next);}
                safe->timerCallback();s.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
            });
        }
        std::unique_ptr<MidiKeyboardComponent> keyboard;
        DialLearn::UI learnUI{inst,inst.learn};
        Editor(Instrument& s):AudioProcessorEditor(s),inst(s){
            addAndMakeVisible(panel);panel.context="CRAWFISH    /    AU";
            int i=0;
            for(auto* p:s.getParameters()){
                auto& d=panel.dials[i++];d.onValueChange=[this]{panel.updateWave();};
                learnUI.bind(d,*p);
                bindings.push_back(std::make_unique<SliderParameterAttachment>(static_cast<AudioParameterInt&>(*p),d,nullptr));
            }
            if(ENGINE==5){
                panel.load.onClick=[this]{choose();};
                panel.bank.onChange=[this]{
                    panel.updateWave();
                    {ScopedLock guard(inst.getCallbackLock());inst.patch.qt.bank=panel.wave.qt.bank;}
                    inst.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
                };
                panel.bank.setItemEnabled(17,false);timerCallback();startTimerHz(5);
            }
            if(ENGINE==4){
#if ENGINE == 4
                panel.onPage=[this](int page){
                    if(inst.learn.screen.exchange(page)!=page)
                        inst.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
                };
#endif
                panel.onProgram=[this]{
                    {ScopedLock guard(inst.getCallbackLock());inst.patch.pra=panel.wave.pra;}
                    inst.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
                };
                timerCallback();startTimerHz(5);
            }
            panel.updateWave();if(JUCEApplicationBase::isStandaloneApp()){
                panel.context="CRAWFISH    /    MIDI";
                keyboard=std::make_unique<MidiKeyboardComponent>(s.keys,MidiKeyboardComponent::horizontalKeyboard);
                keyboard->setLowestVisibleKey(36);keyboard->setKeyWidth(17);
                addAndMakeVisible(*keyboard);
            }
            finishLayout();
#if ENGINE == 4
            inst.scope.ru=learnUI.ru;
            settings.scopeOpen=[this]{return scopeWindow&&scopeWindow->isVisible();};
            settings.toggleScope=[this]{toggleScope();};
            settings.translateScope=[this]{
                inst.scope.ru=learnUI.ru;
                if(scopeWindow)scopeWindow->refresh();
            };
#endif
        }
#include "Standalone.inc"
#if ENGINE == 4
        struct ScopeWindow final : DocumentWindow {
            crawscope::Display display;
            std::function<void()> closed;
            explicit ScopeWindow(crawscope::Probe& p):DocumentWindow("Crawfish Scope",Colour(0xff111924),closeButton),display(p){
                setUsingNativeTitleBar(true);
                setContentNonOwned(&display,true);
                setResizable(true,false);setResizeLimits(550,330,2400,1600);
                display.changed=[this]{refresh();};
                refresh();
            }
            ~ScopeWindow()override{clearContentComponent();}
            void refresh(){
                display.sync();
                setName(display.tr("Осциллограф","Oscilloscope")+"  /  PRA32-U");
            }
            void closeButtonPressed()override{
                setVisible(false);display.watch(false);if(closed)closed();
            }
            bool keyPressed(const KeyPress& key)override{
                if(key==KeyPress::escapeKey||key==KeyPress('O')){closeButtonPressed();return true;}
                return DocumentWindow::keyPressed(key);
            }
        };
        std::unique_ptr<ScopeWindow> scopeWindow;
        void toggleScope(){
            if(settings.scopeOpen()){scopeWindow->closeButtonPressed();return;}
            if(!scopeWindow){
                scopeWindow=std::make_unique<ScopeWindow>(inst.scope);
                scopeWindow->closed=[this]{settings.menuItemsChanged();};
                scopeWindow->centreAroundComponent(this,740,450);
            }
            scopeWindow->setVisible(true);scopeWindow->toFront(true);
            settings.menuItemsChanged();
        }
#endif
    };
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override{return new Editor(*this);}
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Instrument();}
