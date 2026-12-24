#pragma once
void (*crawfishDevices)()=nullptr;

struct SynthSettings final : TextButton,MenuBarModel,private KeyListener {
    DialLearn::UI& ui;
    AudioProcessorEditor& editor;
    bool standalone;
    std::unique_ptr<FileChooser> chooser;
    std::function<void()> fullscreen;
#if ENGINE == 4
    std::function<void()> toggleScope;
    std::function<bool()> scopeOpen;
    std::function<void()> translateScope;
#endif
#ifdef GRANULAR_V2
    std::function<void()> toggleKeyboard;
    bool keyboardVisible=false;
    std::atomic<int>* pitch=nullptr;
    static String noteLabel(int n){return MidiMessage::getMidiNoteName(n,true,true,4);}
#endif
    using Safe=Component::SafePointer<SynthSettings>;
    String tr(const char* ru,const char* en)const{return String::fromUTF8(ui.ru?ru:en);}
    static File preference(){return DialLearn::folder().getChildFile("language.txt");}
    SynthSettings(DialLearn::UI& u,AudioProcessorEditor& e):ui(u),editor(e),standalone(JUCEApplicationBase::isStandaloneApp()){
        if(preference().existsAsFile())ui.ru=preference().loadFileAsString().trim()=="ru";
        translate();
        onClick=[this]{popup();};
        if(standalone){
            editor.addKeyListener(this);
            MenuBarModel::setMacMainMenu(this);
        }
    }
    ~SynthSettings()override{
        if(standalone){
            editor.removeKeyListener(this);
            if(MenuBarModel::getMacMainMenu()==this)MenuBarModel::setMacMainMenu(nullptr);
        }
    }
    void translate(){
        setButtonText(String::fromUTF8("⚙  ")+tr("Настройки","Settings"));
        ui.cancel.setButtonText(tr("Отмена","Cancel"));ui.clear.setButtonText(tr("Отвязать","Unlearn"));
        menuItemsChanged();
    }
    bool keyPressed(const KeyPress& k,Component*)override{
#if ENGINE == 4
        if(k.getModifiers().getRawFlags()==0&&k.getKeyCode()=='O'&&toggleScope){toggleScope();return true;}
#endif
        if(k.getModifiers().isCommandDown()&&k.getKeyCode()==','){popup();return true;}
        return false;
    }
    void popup(){
        getMenuForIndex(2,{}).showMenuAsync(PopupMenu::Options().withTargetComponent(this),
            [safe=Safe(this)](int n){if(safe&&n)safe->menuItemSelected(n,2);});
    }
    StringArray getMenuBarNames()override{
        return {tr("Файл","File"),tr("Вид","View"),tr("Настройки","Settings"),tr("Справка","Help")};
    }
    String name(int id)const{
#ifdef GRANULAR_V2
        if(id==DialLearn::Play)return "Play";
        if(id==DialLearn::Stop)return "Stop";
        if(id>=DialLearn::Shared)return tr("Выбранная зона / ","Selected / ")+DialLearn::sharedName(id);
        if(id>=DialLearn::Tab){
            if(id<DialLearn::Layer)return tr("Зона ","Zone ")+String(id-DialLearn::Tab+1);
            if(id==DialLearn::Layer)return "Layer";
            if(id<DialLearn::Fit){
                int n=id-DialLearn::Flag;
                return "Z"+String(n/3+1)+" "+StringArray{"Reverse grain","Mute","Solo"}[n%3];
            }
            return StringArray{"Fit","Draw","Clear","Load Sample","Full screen","Preview Play",
                "Preview Stop","Preview Loop","Preview Cancel","Load Entire File","Load Selection"}[id-DialLearn::Fit];
        }
#endif
#if ENGINE == 4
        if(ui.map.follow&&id==DialLearn::Level)return tr("Ручка 4   /   Level","Knob 4   /   Level");
        if(id>=DialLearn::Shared){
            int param=DialLearn::destination(id,ui.map.screen);
            String knob=tr("Ручка ","Knob ")+String(id-DialLearn::Shared+1);
            return knob+"   /   "+(param<0?tr("Свободна","Unused"):String(PraPatch::params[param].label));
        }
#endif
        for(auto& k:ui.knobs)if(k.second==id)return ui.owner.getParameters()[id]->getName(48);
        return {};
    }
    PopupMenu assignments(bool mappedOnly){
        PopupMenu list;
        for(int row=0;row<int(ui.map.codes.size());++row){
            int id=row;
#if ENGINE == 4
            if(ui.map.follow&&row>=DialLearn::Level)
                id=row==DialLearn::Slots-1?DialLearn::Level:row+1;
#endif
#if defined(GRANULAR_V2) || ENGINE == 4
            if(!DialLearn::enabled(id,ui.map.follow))continue;
#endif
            int code=ui.map.codes[id]-1;
            if(mappedOnly&&code<0)continue;
            String label=name(id);
            if(label.isEmpty())continue;
            if(code>=0)label+="    Ch "+String(code%2048/128+1)+(code>=2048?" Note ":" CC ")+String(code%128);
            if(mappedOnly){
                PopupMenu sub;
                sub.addItem(1000+id,tr("Назначить заново","Relearn"));
                sub.addItem(2000+id,tr("Отвязать","Unlearn"));
                list.addSubMenu(label,sub);
            }else list.addItem(1000+id,label);
        }
        if(!list.getNumItems())list.addItem(999,tr("Нет назначений","No assignments"),false);
        return list;
    }
    void files(PopupMenu& m){
        m.addItem(1,tr("Сохранить привязки…","Save MIDI Map…"));
        m.addItem(2,tr("Загрузить привязки…","Load MIDI Map…"));
        m.addItem(3,tr("Папка профилей","Show MIDI Maps Folder"));
    }
    PopupMenu getMenuForIndex(int index,const String&)override{
        PopupMenu m;
        if(index==0){files(m);return m;}
        if(index==1){
#if ENGINE == 4
            m.addItem(15,tr("Осциллограф","Oscilloscope"),true,scopeOpen&&scopeOpen());
#endif
#ifdef GRANULAR_V2
            m.addItem(14,tr("Виртуальная клавиатура","Virtual Keyboard"),true,keyboardVisible);
#endif
            if(standalone)m.addItem(4,tr("Полный экран","Toggle Full Screen"));
            return m;
        }
        if(index==3){m.addItem(5,tr("Как назначить MIDI","MIDI Learn Guide"));return m;}
        if(standalone){
            m.addItem(6,tr("Аудио и MIDI-устройства…","Audio & MIDI Devices…"),crawfishDevices!=nullptr);
            m.addSeparator();
        }
#if ENGINE == 4 || defined(GRANULAR_V2)
        m.addSubMenu(tr("Вид","View"),getMenuForIndex(1,{}));
#endif
#ifdef GRANULAR_V2
        if(pitch){
            PopupMenu notes;
            int current=pitch->load();
            for(int first=0;first<128;first+=12){
                PopupMenu octave;
                int last=jmin(first+11,127);
                for(int k=first;k<=last;k++)
                    octave.addItem(300+k,noteLabel(k)+"   (MIDI "+String(k)+")",true,k==current);
                notes.addSubMenu(noteLabel(first)+" - "+noteLabel(last),octave,true,Image(),current>=first&&current<=last);
            }
            m.addSubMenu(tr("Нота Play","Play Note")+"   "+noteLabel(current),notes);
        }
        PopupMenu mode;
        mode.addItem(12,tr("Каждая зона отдельно","Per Zone"),true,!ui.map.follow);
        mode.addItem(13,tr("Следовать за выбранной зоной","Follow Selected Zone"),true,ui.map.follow);
        m.addSubMenu(tr("Режим MIDI","MIDI Mode"),mode);
#endif
#if ENGINE == 4
        PopupMenu mode;
        mode.addItem(13,tr("Ручки текущей вкладки","Knobs per Screen"),true,ui.map.follow);
        mode.addItem(12,tr("Свой MIDI CC для каждой ручки","Unique MIDI CC per Knob"),true,!ui.map.follow);
        m.addSubMenu(tr("Режим MIDI","MIDI Mode"),mode);
#endif
        m.addSubMenu(tr("MIDI-обучение","MIDI Learn"),assignments(false));
        m.addSubMenu(tr("Назначения MIDI","MIDI Mapping"),assignments(true));
        m.addSeparator();files(m);
        m.addItem(7,tr("Использовать по умолчанию","Set as Default"));
        m.addItem(8,tr("Загрузить профиль по умолчанию","Load Default"),DialLearn::defaults().existsAsFile());
        m.addItem(9,tr("Очистить привязки…","Clear MIDI Map…"));
        PopupMenu lang;lang.addItem(10,String::fromUTF8("Русский"),true,ui.ru);lang.addItem(11,"English",true,!ui.ru);
        m.addSeparator();m.addSubMenu(tr("Язык меню","Menu Language"),lang);
        return m;
    }
    void message(String text){
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,JucePlugin_Name,text);
    }
    void transfer(File f,bool save){
        ui.finish();
        if(save){
            if(!ui.map.saveProfile(f))message(tr("Ошибка сохранения","Save failed"));
            else message(tr("Профиль сохранён\n","Profile saved\n")+f.getFullPathName());
        }else if(!ui.map.loadProfile(f))message(tr("Неверный профиль для этого инструмента","Invalid profile for this instrument"));
        else ui.finish();
    }
    void menuItemSelected(int id,int)override{
        auto folder=DialLearn::folder();
#if ENGINE == 4
        if(id==15&&toggleScope){toggleScope();return;}
#endif
#ifdef GRANULAR_V2
        if(id>=300&&id<=427&&pitch){
            pitch->store(id-300);
            ui.owner.updateHostDisplay(AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
            menuItemsChanged();return;
        }
        if(id==14&&toggleKeyboard){toggleKeyboard();menuItemsChanged();return;}
        if(id==12||id==13){
            ui.finish();
            auto* selected=static_cast<AudioParameterInt*>(ui.owner.getParameters()[DialLearn::Selected]);
            ui.map.selectMode(id==13,selected->get()-1);
            ui.finish();menuItemsChanged();return;
        }
#endif
#if ENGINE == 4
        if(id==12||id==13){
            ui.map.selectMode(id==13);
            ui.finish();menuItemsChanged();return;
        }
#endif
        if(id>=2000){ui.map.codes[id-2000]=0;ui.finish();return;}
        if(id>=1000){
            ui.finish();ui.pressed=id-1000;
            ui.arm(ui.pressed>=ui.owner.getParameters().size()?name(ui.pressed):String());return;
        }
        if(id==1||id==2||id==3){
            if(folder.createDirectory().failed()){message(tr("Нет доступа к папке","Cannot open folder"));return;}
            if(id==3){folder.startAsProcess();return;}
            bool save=id==1;
            chooser=std::make_unique<FileChooser>(save?"Save MIDI Map":"Load MIDI Map",save?folder.getChildFile("Controller.midimap"):folder,"*.midimap");
            chooser->launchAsync(FileBrowserComponent::canSelectFiles|(save?
                FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode),
                [safe=Safe(this),save](const FileChooser& fc){
                    if(safe&&fc.getResults().size()){
                        auto file=fc.getResult();
                        safe->transfer(save?file.withFileExtension("midimap"):file,save);
                    }
                });
        }
        if(id==4&&fullscreen)fullscreen();
        if(id==5)message(tr("Удерживайте ручку 3 секунды и поверните регулятор MIDI CC. Правый клик открывает обучение сразу.",
                             "Hold a dial for 3 seconds and move a MIDI CC control. Right-click for instant learning."));
        if(id==6&&crawfishDevices)crawfishDevices();
        if(id==7||id==8)transfer(DialLearn::defaults(),id==7);
        if(id==9)AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"MIDI",
            tr("Очистить назначения этого экземпляра?","Clear mappings for this instance?"),tr("Очистить","Clear"),tr("Отмена","Cancel"),nullptr,
            ModalCallbackFunction::create([safe=Safe(this)](int ok){
                if(ok&&safe){
                    auto& map=safe->ui.map;
                    for(int i=0;i<int(map.codes.size());i++){
#if defined(GRANULAR_V2) || ENGINE == 4
                        if(!DialLearn::enabled(i,map.follow))continue;
#endif
                        map.codes[i]=0;
                    }
                    safe->ui.finish();
                }
            }));
        if(id==10||id==11){
            ui.ru=id==10;translate();
#if ENGINE == 4
            if(translateScope)translateScope();
#endif
            if(folder.createDirectory().failed()||!preference().replaceWithText(ui.ru?"ru":"en"))
                message(tr("Не удалось сохранить язык","Cannot save language"));
        }
    }
};
