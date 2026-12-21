#ifdef GRANULAR_V2
        int displayPitch=-1;
        LearnButton full{"Full screen"},play{"Play"},stop{"Stop"};
        void showKeys(bool visible){
            settings.keyboardVisible=visible;
            if(visible){
                if(!keyboard){
                    keyboard=std::make_unique<MidiKeyboardComponent>(synth.keys,MidiKeyboardComponent::horizontalKeyboard);
                    keyboard->setLowestVisibleKey(36);
                    addAndMakeVisible(*keyboard);
                }
            }else keyboard.reset();
            if(!settings.standalone)setSize(baseWidth,baseHeight+32+(visible?104:0));
            resized();
        }
#else
        TextButton full{"Full screen"};
#endif
        SynthSettings settings{learnUI,*this};
        int baseWidth=0,baseHeight=0;
        void finishLayout(){
            baseWidth=panel.getWidth();baseHeight=panel.getHeight();
            if(keyboard){
                setResizable(true,false);
                setResizeLimits(440,300,12000,9000);
                full.onClick=[this]{
                    if(auto* w=findParentComponentOfClass<ResizableWindow>()){
                        w->setFullScreen(!w->isFullScreen());
                        full.setButtonText(w->isFullScreen()?"Window":"Full screen");
                    }
                };
                addAndMakeVisible(full);
            }
#ifdef GRANULAR_V2
            settings.keyboardVisible=keyboard!=nullptr;
            settings.toggleKeyboard=[this]{showKeys(!settings.keyboardVisible);};
            settings.pitch=&synth.playNote;
            stop.setButtonText(String::fromUTF8("■  Stop"));
            play.setColour(TextButton::buttonOnColourId,Colour(0xff55e4b4));
            play.setColour(TextButton::textColourOnId,Colour(0xff101320));
            play.onClick=[this]{synth.audition=true;play.setToggleState(true,dontSendNotification);};
            stop.onClick=[this]{synth.audition=false;play.setToggleState(false,dontSendNotification);};
            addAndMakeVisible(play);addAndMakeVisible(stop);
#endif
            settings.fullscreen=full.onClick;
            addAndMakeVisible(settings);
            setSize(baseWidth,baseHeight+(keyboard?106:32));
        }
        void paint(Graphics& g)override{g.fillAll(Colour(0xff10161d));}
        void resized()override{
#ifdef GRANULAR_V2
            play.setBounds(4,2,98,26);stop.setBounds(106,2,68,26);
            settings.setBounds(getWidth()-(settings.standalone?260:140),2,136,26);
            if(!settings.standalone){
                auto area=getLocalBounds().withTrimmedTop(32);
                if(keyboard){keyboard->setBounds(area.removeFromBottom(104));keyboard->setKeyWidth(22);}
                panel.setBounds(area);return;
            }
#else
            settings.setBounds(getWidth()-(keyboard?260:140),2,136,26);
            if(!keyboard){panel.setBounds(getLocalBounds().withTrimmedTop(32));return;}
#endif
            if(!baseWidth)return;
            auto r=getLocalBounds();
            full.setBounds(r.removeFromTop(30).removeFromRight(120).reduced(4,2));
            auto h=jlimit(50,160,r.getHeight()/6);
            if(keyboard){
                keyboard->setBounds(r.removeFromBottom(h));
                keyboard->setKeyWidth(jmax(12.f,getWidth()/38.f));
            }
            float scale=jmin(float(r.getWidth())/baseWidth,float(r.getHeight())/baseHeight);
            panel.setBounds(0,0,baseWidth,baseHeight);
            panel.setTransform(AffineTransform::scale(scale).translated((getWidth()-baseWidth*scale)*.5f,30+(r.getHeight()-baseHeight*scale)*.5f));
        }
