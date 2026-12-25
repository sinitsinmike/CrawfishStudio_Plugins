        if(args.contains("--midi-latency-check")){
            bool ok=true;
            for(int hz:{44100,48000,96000}){
                for(int block:{16,64})for(int mode=0;mode<5;++mode){
                    MidiLatency probe;probe.prepare(hz);
                    std::vector<float> stream(hz);
                    Random rng(123);
                    for(auto& v:stream)v=.0002f*(rng.nextFloat()-.5f);
                    int event=hz/2,returnTime=event+hz*44/1000;
                    int delay=mode==4?120:12;
                    int tap=returnTime-hz*delay/1000;
                    if(mode!=1)stream[tap]+=.08f;
                    if(mode==3)stream[tap-hz/20]+=.08f;
                    probe.process(stream.data(),event);
                    ok&=probe.hit()&&!probe.hit();
                    for(int i=event;i<hz;i+=block){
                        int count=jmin(block,hz-i);
                        probe.process(stream.data()+i,count);
                        for(int j=i;j<i+count&&j+returnTime-event<hz;j++)
                            if(mode!=2)stream[j+returnTime-event]+=.12f*stream[j];
                    }
                    auto result=probe.estimate();
                    ok&=(mode==0||mode==4)?std::abs(result-delay)<.8:result<0;
                    std::printf("%d scenario %d %.2f ms\n",hz,mode,result);
                }
            }
            setApplicationReturnValue(ok?0:1);quit();return;
        }
