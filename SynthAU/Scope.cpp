#include "Scope.h"
namespace {
using namespace juce;
struct ScopeProcessor final : AudioProcessor {
    crawscope::Probe probe;
    ScopeProcessor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                                    .withOutput("Output",AudioChannelSet::stereo(),true)){}
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    double getTailLengthSeconds()const override{return 0;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return {};}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{
        auto out=l.getMainOutputChannelSet();
        return out==l.getMainInputChannelSet()&&(out==AudioChannelSet::mono()||out==AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate,int)override{probe.rate=roundToInt(rate);}
    void releaseResources()override{}
    void processBlock(AudioBuffer<float>& audio,MidiBuffer&)override{probe.capture(audio);}
    void getStateInformation(MemoryBlock& data)override{
        XmlElement xml("CrawfishScope");
        xml.setAttribute("ru",probe.ru.load());xml.setAttribute("trigger",probe.trigger.load());
        xml.setAttribute("time",probe.timeIndex.load());xml.setAttribute("gain",probe.gainIndex.load());
        xml.setAttribute("channel",probe.channel.load());copyXmlToBinary(xml,data);
    }
    void setStateInformation(const void* data,int size)override{
        auto xml=getXmlFromBinary(data,size);
        if(!xml||!xml->hasTagName("CrawfishScope"))return;
        probe.ru=xml->getBoolAttribute("ru");probe.trigger=xml->getBoolAttribute("trigger",true);
        probe.timeIndex=jlimit(0,5,xml->getIntAttribute("time",2));
        probe.gainIndex=jlimit(0,6,xml->getIntAttribute("gain",2));
        probe.channel=jlimit(0,1,xml->getIntAttribute("channel"));
    }
    struct Editor final : AudioProcessorEditor {
        crawscope::Display display;
        Editor(ScopeProcessor& p):AudioProcessorEditor(p),display(p.probe){
            display.changed=[&p]{p.updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));};
            addAndMakeVisible(display);setResizable(true,true);setResizeLimits(550,300,2400,1600);setSize(740,420);
        }
        void resized()override{display.setBounds(getLocalBounds());}
    };
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override{return new Editor(*this);}
};
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new ScopeProcessor();}
