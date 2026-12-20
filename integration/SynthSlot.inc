    #include "SynthPatch.inc"
    Slot slots[limit];
    std::unique_ptr<FileChooser> synthChooser;
    double trackTone(int t,double age,double freq)const{
        return slots[t].mode?slots[t].render(age,freq,rate):tone(instrument[t],age,freq);
    }
    void setSlot(int t,Slot patch){
        if(t>=trackCount||audioRows[t].enabled)return;
        {
            SpinLock::ScopedLockType guard(lock);
            if(font){clearChannel(t);clearChannel(t+limit);}
            for(auto& v:voices)if(v.track==t)v={};
            if(hardware[t].engine)hardware[t].reset();
            std::swap(slots[t],patch);
        }
        if(t==panelTrack)hideSynth();
        dirty=true;repaint();menuItemsChanged();
    }
    void chooseSynth(int t,int mode){
        auto folder=File::getSpecialLocation(File::userDesktopDirectory).getChildFile("wav-files");
        synthChooser=std::make_unique<FileChooser>("WAV / 512 KiB",folder,"*.wav;*.WAV");
        synthChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
            [safe=Component::SafePointer<Studio>(this),t,mode](const FileChooser& fc){
                if(!safe||fc.getURLResults().isEmpty()||t>=safe->trackCount)return;
                auto f=selectedInput(fc);
                Slot patch=safe->slots[t];
                MemoryBlock bytes;
                if(f.getSize()>512*1024||!f.loadFileAsData(bytes)||!patch.decode(bytes)){
                    AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"WAV","Mono / stereo / 8-192 kHz / 256-262144 samples / max 512 KiB");
                    return;
                }
                if(mode==5)patch.qt.bank=16;
                patch.mode=mode;patch.title=f.getFileNameWithoutExtension();
                if(patch.frame>int(patch.source->data.size()))patch.frame=256;
                safe->setSlot(t,patch);safe->showSynth(t,mode);
            });
    }
    PopupMenu instrumentMenu(int t){
        PopupMenu menu;
        auto patch=slots[t];
        Component::SafePointer<Studio> safe(this);
        menu.addSectionHeader(tr("Инструмент MIDI","MIDI instrument")+"  "+String(t+1));
        if(font)menu.addSubMenu("SF2 / "+presets[programs[t]],programList(t));
        else for(int i=0;i<4;++i)
            menu.addItem(names[i],true,!patch.mode&&instrument[t]==i,[safe,t,i]{
                if(!safe)return;
                {SpinLock::ScopedLockType guard(safe->lock);safe->instrument[t]=i;}
                auto p=safe->slots[t];p.mode=0;safe->setSlot(t,p);
            });
        for(int m=1;m<=5;m++){
            menu.addItem(synthName(m),true,patch.mode==m,[safe,t,m]{
                if(!safe)return;
                auto next=safe->slots[t];
                if(next.mode!=m){
                    if(m>1&&m<4&&!next.source)next.factoryWave();
                    next.preset=next.amount=0;next.mode=m;safe->setSlot(t,next);
                }
                safe->showSynth(t,m);
            });
        }
        return menu;
    }
    std::unique_ptr<SynthPanel> synthPanel;
    int panelTrack=-1;
    static String synthName(int m){return m==4?"PRA32-U":m==5?"WavetableSynth":m==1?"Analog":m==2?"Wavetable":"Granular";}
    int synthTarget(int mode)const{
        if(!audioRows[selected].enabled&&slots[selected].mode==mode)return selected;
        for(int t=0;t<trackCount;t++)if(!audioRows[t].enabled&&slots[t].mode==mode)return t;
        return audioRows[selected].enabled?-1:selected;
    }
    void placeSynth(){
        auto room=getLocalBounds().withTrimmedTop(68);
        synthPanel->setBounds(room.withSizeKeepingCentre(jmin(660,room.getWidth()),jmin(synthPanel->mode>=4?454:324,room.getHeight())));
    }
    void hideSynth(){
        if(synthPanel&&synthPanel->isVisible()){
            synthPanel->setVisible(false);panelTrack=-1;menuItemsChanged();
        }
    }
    void showSynth(int t,int mode){
        if(!isPositiveAndBelow(t,trackCount)||audioRows[t].enabled)return;
        auto draft=slots[t];
        bool attached=draft.mode==mode;
        if(!attached)draft.preset=draft.amount=0;draft.mode=mode;
        if(mode>1&&mode<4&&!draft.source)draft.factoryWave();
        panelTrack=t;
        synthPanel=std::make_unique<SynthPanel>(mode,false);
        auto& ui=*synthPanel;
        ui.context=tr("Дорожка ","Track ")+String(t+1);
        ui.close.onClick=[this]{hideSynth();};
        ui.load.setButtonText(tr("Открыть WAV","Load WAV"));
        ui.load.onClick=[this,t,mode]{chooseSynth(t,mode);};
        ui.load.setEnabled(attached);
        ui.assign.setButtonText(tr("Назначить","Assign"));
        ui.assign.setVisible(!attached);
        ui.assign.onClick=[this,t,mode,draft]()mutable{
            static_cast<CrawSynth&>(draft)=synthPanel->wave;
            setSlot(t,draft);
            synthPanel->assign.setVisible(false);synthPanel->load.setEnabled(true);
            panelTrack=t;synthPanel->setVisible(true);synthPanel->resized();menuItemsChanged();
        };
        ui.sample=draft.title;ui.wave=draft;
        int values[50]={mode==1?draft.detune:draft.position,mode==1?draft.width:mode==2?draft.scan:draft.duration,
                      mode==2?roundToInt(std::log2(draft.frame)):draft.spread};
        if(mode==4){ui.loadPra(draft.pra);std::copy(draft.pra.current.begin(),draft.pra.current.end(),values);}
        if(mode==5){
            ui.setBank(draft,draft.title);
            std::copy(draft.qt.v.begin(),draft.qt.v.end(),values);
        }
        if(mode==2)ui.dials[2].setRange(6,jmin(11,int(std::log2(draft.source->data.size()))),1);
        for(int i=0;i<ui.count;i++){
            auto& dial=ui.dials[i];
            dial.setValue(values[i],dontSendNotification);
            dial.onValueChange=[this,t,mode]{
                auto& panel=*synthPanel;
                panel.updateWave();
                if(panel.assign.isVisible()||slots[t].mode!=mode)return;
                SpinLock::ScopedLockType guard(lock);
                static_cast<CrawSynth&>(slots[t])=panel.wave;
                dirty=true;
            };
        }
        if(mode==4)ui.onProgram=ui.dials[0].onValueChange;
        if(mode==5)ui.bank.onChange=ui.dials[0].onValueChange;
        ui.updateWave();addAndMakeVisible(ui);placeSynth();ui.resized();ui.toFront(false);menuItemsChanged();
    }
