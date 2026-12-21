#ifdef GRANULAR_V2
        LearnButton full{"Full screen"};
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
            settings.fullscreen=full.onClick;
            addAndMakeVisible(settings);
            setSize(baseWidth,baseHeight+(keyboard?106:32));
        }
        void paint(Graphics& g)override{g.fillAll(Colour(0xff10161d));}
        void resized()override{
            settings.setBounds(getWidth()-(keyboard?260:140),2,136,26);
            if(!keyboard){panel.setBounds(getLocalBounds().withTrimmedTop(32));return;}
            if(!baseWidth)return;
            auto r=getLocalBounds();
            full.setBounds(r.removeFromTop(30).removeFromRight(120).reduced(4,2));
            auto h=jlimit(50,160,r.getHeight()/6);
            keyboard->setBounds(r.removeFromBottom(h));
            keyboard->setKeyWidth(jmax(12.f,getWidth()/38.f));
            float scale=jmin(float(r.getWidth())/baseWidth,float(r.getHeight())/baseHeight);
            panel.setBounds(0,0,baseWidth,baseHeight);
            panel.setTransform(AffineTransform::scale(scale).translated((getWidth()-baseWidth*scale)*.5f,30+(r.getHeight()-baseHeight*scale)*.5f));
        }
