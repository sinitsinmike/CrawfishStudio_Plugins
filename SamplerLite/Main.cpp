#include <juce_audio_utils/juce_audio_utils.h>
#include "sfizz.hpp"
#include "MidiLatency.h"
void requestMicrophone(std::function<void(bool)>);
using namespace juce;

class Player final : public AudioAppComponent, private Timer {
    MidiKeyboardState keys;
    MidiKeyboardComponent keyboard{keys, MidiKeyboardComponent::horizontalKeyboard};
    MidiMessageCollector input;
    MidiBuffer events;
    AudioBuffer<float> stereo;
    std::unique_ptr<sfz::Sfizz> synth;
    std::unique_ptr<FileChooser> chooser;
    TextButton load{"Load SFZ..."}, settings{"Audio / MIDI"}, stop{"Panic"};
    Label title, patch, status, volume;
    Slider gain;
    std::atomic<float> level{0.65f};
    std::atomic<bool> silence{false};
    std::atomic<unsigned> failures{0};
    double rate=48000;
    int block=512;
    void configure(sfz::Sfizz& s) {
        s.setSampleRate(float(rate));
        s.setSamplesPerBlock(block);
    }
    #include "Latency.inc"
    void timerCallback() override {
        if(measuring)return pollTest();
        auto* d=deviceManager.getCurrentAudioDevice();
        String info=d ? d->getName()+"   /   "+String(int(d->getCurrentSampleRate()))+" Hz   /   "+
            String(d->getCurrentBufferSizeSamples())+" samples   /   CPU "+String(deviceManager.getCpuUsage()*100,1)+"%" : "Select an audio output in Audio / MIDI";
        if(auto n=failures.load()) info+="   /   Missing samples: "+String(n);
        status.setText(info,dontSendNotification);
    }
public:
    explicit Player(bool test) {
        for(Component* c:std::initializer_list<Component*>{&title,&patch,&status,&volume,&load,&settings,&stop,&keyboard,&gain})
            addAndMakeVisible(c);
        title.setText("Crawfish Sampler Lite",dontSendNotification);
        title.setFont(FontOptions(22,Font::bold));
        title.setColour(Label::textColourId,Colour(0xff66e6c3));
        patch.setFont(FontOptions(18,Font::bold));
        patch.setText("Load an SFZ instrument",dontSendNotification);
        status.setColour(Label::textColourId,Colour(0xffb6c7d5));
        load.setColour(TextButton::buttonColourId,Colour(0xff166755));
        volume.setText("Volume",dontSendNotification);
        gain.setRange(0,100,1); gain.setValue(65,dontSendNotification);
        gain.setTextValueSuffix("%");gain.setTextBoxStyle(Slider::TextBoxRight,false,56,26);
        gain.onValueChange=[this]{level=float(gain.getValue()/100);};
        keyboard.setLowestVisibleKey(36);
        load.onClick=[this]{
            chooser=std::make_unique<FileChooser>("Select SFZ",File::getSpecialLocation(File::userDesktopDirectory),"*.sfz");
            chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
                [this](const FileChooser& fc){auto f=fc.getResult();if(f.existsAsFile())open(f);});
        };
        settings.onClick=[this]{
            DialogWindow::LaunchOptions o;
            auto* panel=new AudioDeviceSelectorComponent(deviceManager,0,0,1,2,true,false,true,false);
            panel->setSize(560,440);o.content.setOwned(panel);o.dialogTitle="Audio / MIDI";
            o.dialogBackgroundColour=Colour(0xff212730);o.componentToCentreAround=this;
            o.launchAsync();
        };
        stop.onClick=[this]{keys.reset();silence=true;};
        addAndMakeVisible(latency);latency.onClick=[this]{toggleTest();};
        setSize(800,300);
        if(!test){
            setAudioChannels(0,2);
            for(auto& m:MidiInput::getAvailableDevices())deviceManager.setMidiInputDeviceEnabled(m.identifier,true);
            deviceManager.addMidiInputDeviceCallback({},&input);
            startTimerHz(3);
        }
    }
    ~Player() override {
        stopTimer();deviceManager.removeMidiInputDeviceCallback({},&input);shutdownAudio();
    }
    bool open(const File& f) {
        auto next=std::make_unique<sfz::Sfizz>();
        next->setNumVoices(64);
        if(!next->loadSfzFile(f.getFullPathName().toStdString())||!next->getNumRegions()){
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"SFZ load failed",f.getFileName());
            return false;
        }
        patch.setText(f.getFileNameWithoutExtension()+"   /   "+String(next->getNumRegions())+" regions",dontSendNotification);
        keys.reset();
        const ScopedLock lock(deviceManager.getAudioCallbackLock());
        configure(*next);synth.swap(next);failures=0;
        return true;
    }
    void prepareToPlay(int n,double sr) override {
        rate=sr;block=jmax(1,n);input.reset(sr);events.ensureSize(8192);stereo.setSize(2,block);
        if(synth)configure(*synth);
    }
    void releaseResources() override {}
    void getNextAudioBlock(const AudioSourceChannelInfo& out) override {
        if(measuring)return renderTest(out);
        out.clearActiveBufferRegion();
        for(int offset=0;offset<out.numSamples;offset+=block){
            int n=jmin(block,out.numSamples-offset);
            events.clear();input.removeNextBlockOfMessages(events,n);
            keys.processNextMidiBuffer(events,0,n,true);
            if(!synth)continue;
            for(auto e:events){
                auto m=e.getMessage();int t=e.samplePosition;
                if(m.isNoteOn())synth->noteOn(t,m.getNoteNumber(),m.getVelocity());
                else if(m.isNoteOff())synth->noteOff(t,m.getNoteNumber(),m.getVelocity());
                else if(m.isController())synth->cc(t,m.getControllerNumber(),m.getControllerValue());
                else if(m.isPitchWheel())synth->pitchWheel(t,m.getPitchWheelValue()-8192);
            }
            if(silence.exchange(false))synth->allSoundOff();
            float* channels[]={stereo.getWritePointer(0),stereo.getWritePointer(1)};
            synth->renderBlock(channels,n,1);
            failures=synth->getNumFailedSampleLoads();
            int count=out.buffer->getNumChannels();
            if(count)for(int c=0;c<2;c++)out.buffer->addFrom(c%count,out.startSample+offset,channels[c],n,level.load()*(count==1?0.5f:1.f));
        }
    }
    bool check(const File& f){
        prepareToPlay(64,48000);if(!open(f))return false;
        keys.noteOn(1,69,0.8f);AudioBuffer<float> audio(2,64);
        float peak=0;
        for(int i=0;i<750;i++){getNextAudioBlock({&audio,0,64});peak=jmax(peak,audio.getMagnitude(0,64));}
        printf("Peak %f, errors %u\n",peak,failures.load());return peak>0 && !failures.load();
    }
    void paint(Graphics& g) override {g.fillAll(Colour(0xff161d26));}
    void resized() override {
        auto area=getLocalBounds().reduced(16);
        auto top=area.removeFromTop(35);settings.setBounds(top.removeFromRight(126));
        stop.setBounds(top.removeFromRight(84).reduced(6,0));latency.setBounds(top.removeFromRight(154));title.setBounds(top);
        area.removeFromTop(14);auto row=area.removeFromTop(36);
        load.setBounds(row.removeFromLeft(118));gain.setBounds(row.removeFromRight(185));
        volume.setBounds(row.removeFromRight(65));patch.setBounds(row.reduced(7,0));
        status.setBounds(area.removeFromTop(40));keyboard.setBounds(area);
    }
};
class App final : public JUCEApplication {
    struct Window final : DocumentWindow {
        Window():DocumentWindow("Crawfish Sampler Lite B73",Colour(0xff161d26),allButtons){
            setUsingNativeTitleBar(true);setContentOwned(new Player(false),true);
            setResizable(true,false);setResizeLimits(670,255,1800,640);
            centreWithSize(800,300);setVisible(true);
        }
        void closeButtonPressed() override { JUCEApplication::quit(); }
    };
    std::unique_ptr<Window> window;
    const String getApplicationName() override{return "Crawfish Sampler Lite";}
    const String getApplicationVersion() override{return "0.1.0";}
    void initialise(const String& args) override {
        #include "MidiLatencyTests.inc"
        if(args.startsWith("--check ")){
            Player p(true);setApplicationReturnValue(p.check(File(args.substring(8).unquoted()))?0:1);quit();return;
        }
        window=std::make_unique<Window>();
    }
    void shutdown() override {window.reset();}
};
START_JUCE_APPLICATION(App)
