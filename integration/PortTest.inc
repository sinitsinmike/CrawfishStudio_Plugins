        if(args.contains("--ports-check")){
            Studio s(true);s.startProject();s.trackCount=2;s.setSize(1100,700);
            auto dir=File::getCurrentWorkingDirectory();
            bool ok=true;
            for(int t=0;t<2;t++){
                auto menu=s.instrumentMenu(t);
                PopupMenu::MenuItemIterator it(menu);
                while(it.next())if(it.getItem().text==s.synthName(4+t))it.getItem().action();
                if(!s.synthPanel||s.slots[t].mode!=4+t){setApplicationReturnValue(1);quit();return;}
                auto& ui=*s.synthPanel;
                if(t){
                    ui.bank.setSelectedId(15,sendNotificationSync);
                    for(auto f:File::getSpecialLocation(File::userDesktopDirectory).getChildFile("wav-files").findChildFiles(File::findFiles,false,"*.WAV")){
                        MemoryBlock bytes;Studio::Slot test;
                        if(!f.loadFileAsData(bytes)||!test.decode(bytes)){ok=false;continue;}
                        test.mode=5;test.qt.bank=16;
                        auto table=test.table();
                        ok&=std::isfinite(table.read(.25,.99));
                    }
                }
                if(t){
                    ui.dials[0].setValue(35,sendNotificationSync);
                    ui.dials[1].setValue(23,sendNotificationSync);
                }else{
                    ui.programs.setSelectedId(2,sendNotificationSync);
                    for(int page=0;page<18;page++){
                        ui.showPage(page);
                        for(int i=0;i<PraPatch::count;i++)ok&=ui.dials[i].isVisible()==(PraPatch::params[i].page==page);
                    }
                    ui.showPage(4);ui.dials[11].setValue(89,sendNotificationSync);
                    ui.write.onClick();ui.programs.setSelectedId(1,sendNotificationSync);
                    ui.programs.setSelectedId(9,sendNotificationSync);
                    ok&=ui.dials[11].getValue()==89;
                }
                FileOutputStream png(dir.getChildFile(s.synthName(4+t)+".png"));png.setPosition(0);png.truncate();
                PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()),png);
                s.hideSynth();
                for(int i=0;i<8;i++){
                    int key=(t?60:48)+std::array<int,8>{0,7,10,12,15,12,7,3}[i];
                    s.notes[t][t*16+i*2][key]=2;
                    s.notes[t][32+4*i][key]=3;
                }
            }
            auto project=dir.getChildFile("PicoDemo.daw");
            ok=s.writeProject(project)&&s.readProject(project);
            for(int t=0;t<2;t++){
                ok&=s.slots[t].mode==4+t&&(t?s.slots[t].qt.v[0]==35&&s.slots[t].qt.bank==14:s.slots[t].pra.selected==8&&s.slots[t].pra.current[11]==89&&s.slots[t].pra.users[0][11]==89);
                s.solo=t;s.running=true;s.position=t*16;
                AudioBuffer<float> b(2,4096);s.renderSources({&b,0,4096});
                float peak=b.getMagnitude(0,4096);
                std::printf("Track %d peak %.5f\n",t,peak);ok&=peak>.0001f;
            }
            s.solo=-1;s.running=false;
            ok&=s.writeMix(dir.getChildFile("PicoDemo.wav"));
            auto file=dir.getChildFile("303.WAV");
            if(file.existsAsFile()){
                MemoryBlock raw; auto& patch=s.slots[1];
                ok&=file.loadFileAsData(raw)&&patch.decode(raw);
                patch.title="303";patch.qt.bank=16;
                auto selfContained=dir.getChildFile("UserWave.daw");
                ok&=s.writeProject(selfContained);
                s.startProject();ok&=s.readProject(selfContained);
                ok&=s.slots[1].qt.bank==16&&s.slots[1].wav&&*s.slots[1].wav==raw;
                s.showSynth(1,5);
                ok&=s.synthPanel->bank.getSelectedId()==17;
                s.solo=1;s.running=true;s.position=16;
                AudioBuffer<float> b(2,4096);s.renderSources({&b,0,4096});
                ok&=b.getMagnitude(0,4096)>.0001f;
                std::printf("User WAV round trip %d, peak %.4f\n",int(ok),b.getMagnitude(0,4096));
            }
            setApplicationReturnValue(ok?0:1);quit();return;
        }
