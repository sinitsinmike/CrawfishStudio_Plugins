    TextButton latency{"MIDI Latency Test"};
    MidiLatency probe;
    AudioDeviceManager::AudioDeviceSetup saved;
    std::atomic<bool> measuring{false};
    std::vector<double> times;
    int rejected=0;
    double deadline=0;
    String config;
    void notice(String msg){
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"MIDI Latency Test",msg);
    }
    void controls(bool enable){
        for(auto* b:{&settings,&load,&stop})b->setEnabled(enable);
        keyboard.setEnabled(enable);
        latency.setButtonText(enable?"MIDI Latency Test":"Cancel test");
    }
    void beginTest(){
        auto* type=deviceManager.getCurrentDeviceTypeObject();
        if(!type)return notice("Select an output in Audio / MIDI.");
        type->scanForDevices();
        auto names=type->getDeviceNames(true);
        if(names.isEmpty())return notice("No microphone available.");
        saved=deviceManager.getAudioDeviceSetup();
        auto setup=saved;
        setup.inputDeviceName=names[jmax(0,type->getDefaultDeviceIndex(true))];
        setup.useDefaultInputChannels=false;setup.inputChannels.clear();setup.inputChannels.setBit(0);
        auto error=deviceManager.setAudioDeviceSetup(setup,false);
        auto* device=deviceManager.getCurrentAudioDevice();
        if(error.isNotEmpty()||!device||device->getActiveInputChannels().isZero()||rate<8000){
            deviceManager.setAudioDeviceSetup(saved,false);
            return notice("Cannot open microphone. "+error);
        }
        controls(false);keys.reset();times.clear();rejected=0;
        deadline=Time::getMillisecondCounterHiRes()+60000;
        config=setup.inputDeviceName+" / "+device->getName()+"\n"+String(int(device->getCurrentSampleRate()))+" Hz / "+String(device->getCurrentBufferSizeSamples())+" samples";
        const ScopedLock lock(deviceManager.getAudioCallbackLock());
        if(synth)synth->allSoundOff();
        probe.prepare(roundToInt(rate));measuring=true;
    }
    void finishTest(bool cancel){
        {const ScopedLock lock(deviceManager.getAudioCallbackLock());
         measuring=false;probe.phase=MidiLatency::idle;probe.ring.clear();}
        auto err=deviceManager.setAudioDeviceSetup(saved,false);
        controls(true);keys.reset();
        if(err.isNotEmpty())return notice("Check Audio / MIDI. "+err);
        if(cancel)return;
        String msg=config+"\nAccepted "+String(int(times.size()))+"/10   Rejected "+String(rejected);
        if(times.size()>=3){
            std::sort(times.begin(),times.end());double sum=0;for(auto t:times)sum+=t;
            auto ms=[](double v){return String(v,1)+" ms";};
            msg+="\nMean "+ms(sum/times.size())+"\nMin "+ms(times.front())+"   Max "+ms(times.back())
                +"\nSpread "+ms(times.back()-times.front())+"\nKey noise to reference tone, excluding sample attack.";
        }else msg+="\nToo few clear hits. Move the keyboard closer to the mic and check speaker volume.";
        notice(msg);
    }
    void pollTest(){
        auto* device=deviceManager.getCurrentAudioDevice();
        if(!device||device->getCurrentSampleRate()!=probe.hz||device->getActiveInputChannels().isZero()){
            finishTest(true);return notice("Audio device changed. Repeat the test.");
        }
        if(probe.phase==MidiLatency::complete){
            double ms=probe.estimate();
            if(ms>0)times.push_back(ms);else ++rejected;
            probe.count=0;probe.phase=MidiLatency::warmup;
        }
        if(times.size()==10||Time::getMillisecondCounterHiRes()>deadline)return finishTest(false);
        status.setText(String(probe.phase==MidiLatency::ready?"Press one MIDI key":"Wait...")+"     "+String(int(times.size()))+"/10    Rejected: "+String(rejected),dontSendNotification);
    }
    void toggleTest(){
        if(measuring)return finishTest(true);
        bool found=false;
        for(auto& m:MidiInput::getAvailableDevices())found|=deviceManager.isMidiInputDeviceEnabled(m.identifier);
        if(!found)return notice("Connect a MIDI keyboard and enable its input in Audio / MIDI.");
        if(level.load()==0)return notice("Raise Volume before testing.");
        latency.setEnabled(false);
        requestMicrophone([safe=Component::SafePointer<Player>(this)](bool allowed){
            if(!safe)return;
            safe->latency.setEnabled(true);
            if(allowed)safe->beginTest();else safe->notice("Allow microphone access in macOS Privacy settings.");
        });
    }
    void renderTest(const AudioSourceChannelInfo& out){
        events.clear();input.removeNextBlockOfMessages(events,out.numSamples);
        for(auto e:events)if(e.getMessage().isNoteOn())probe.hit();
        auto* io=out.buffer->getWritePointer(0,out.startSample);
        probe.process(io,out.numSamples);
        FloatVectorOperations::multiply(io,level.load(),out.numSamples);
        for(int c=1;c<out.buffer->getNumChannels();++c)out.buffer->copyFrom(c,out.startSample,io,out.numSamples);
    }
