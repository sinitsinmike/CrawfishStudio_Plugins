    struct Slot : CrawSynth {
        static constexpr int maxBytes=32*1024*1024;
        static constexpr int maxFrames=16*1024*1024;
        String title;
        std::shared_ptr<const MemoryBlock> wav;
        void factoryWave(){
            auto wave=std::make_shared<Sample>();
            for(int i=0;i<16384;i++){
                double p=MathConstants<double>::twoPi*i/256, x=i/16384.;
                wave->data.push_back(float(.6*sin(p)+.25*sin(2*p+x*5)+.15*x*sin(7*p)));
            }
            source=wave;title="Factory / Tide";
        }
        bool decode(const MemoryBlock& bytes){
            if(bytes.getSize()>maxBytes)return false;
            WavAudioFormat format;
            std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(new MemoryInputStream(bytes,false),true));
            if(!reader){
                AiffAudioFormat aiff;
                reader.reset(aiff.createReaderFor(new MemoryInputStream(bytes,false),true));
            }
            if(!reader||reader->lengthInSamples<256||reader->lengthInSamples>maxFrames||
               reader->numChannels<1||reader->numChannels>2||!(reader->sampleRate>=8000&&reader->sampleRate<=192000))return false;
            int n=int(reader->lengthInSamples);
            auto s=std::make_shared<Sample>();
            s->hz=reader->sampleRate;
            s->data.reserve(n);
            AudioBuffer<float> b(2,8192);
            for(int offset=0;offset<n;offset+=8192){
                int frames=jmin(8192,n-offset);
                if(!reader->read(&b,0,frames,offset,true,true))return false;
                for(int i=0;i<frames;++i){
                    float v=(b.getSample(0,i)+b.getSample(int(reader->numChannels)-1,i))*.5f;
                    if(!std::isfinite(v))return false;
                    s->data.push_back(jlimit(-1.f,1.f,v));
                }
            }
            source=s;wav=std::make_shared<MemoryBlock>(bytes);
            return true;
        }
        void save(XmlElement& row)const{
            if(!mode&&!wav)return;
            row.setAttribute("engine",mode);
            row.setAttribute("attackMs",attackMs);row.setAttribute("decayMs",decayMs);
            row.setAttribute("sustainPct",sustainPct);row.setAttribute("releaseMs",releaseMs);
            row.setAttribute("osc1Tune",firstTune);
            row.setAttribute("subTune",subTune);
            for(int i=0;i<3;i++)row.setAttribute("waveform"+String(i),shape[i]);
            row.setAttribute("synthParams",String(frame)+" "+String(detune)+" "+String(width)+" "+String(position)+" "+String(scan)+" "+String(duration)+" "+String(spread));
            if(source&&!wav)row.setAttribute("factoryWave",true);
            if(wav){
                row.setAttribute("waveName",title);
                row.setAttribute("waveData",Base64::toBase64(wav->getData(),wav->getSize()));
            }
        }
        bool load(const XmlElement& row){
            mode=row.getIntAttribute("engine");
            if(!isPositiveAndBelow(mode,4))return false;
            if(row.hasAttribute("waveData")){
                MemoryOutputStream bytes;
                auto data=row.getStringAttribute("waveData");
                if(data.length()>4*((maxBytes+2)/3)||!Base64::convertFromBase64(bytes,data)||!decode(bytes.getMemoryBlock()))return false;
                title=row.getStringAttribute("waveName").substring(0,80);
            }
            if(!source&&row.getBoolAttribute("factoryWave"))factoryWave();
            if(mode>=Table&&!source)return false;
            attackMs=jlimit(1,2000,row.getIntAttribute("attackMs",6));
            decayMs=jlimit(1,3000,row.getIntAttribute("decayMs",180));
            sustainPct=jlimit(0,100,row.getIntAttribute("sustainPct",100));
            releaseMs=jlimit(5,4000,row.getIntAttribute("releaseMs",25));
            firstTune=jlimit(-50,50,row.getIntAttribute("osc1Tune"));
            subTune=jlimit(-50,50,row.getIntAttribute("subTune"));
            for(int i=0;i<3;i++)shape[i]=jlimit(0,3,row.getIntAttribute("waveform"+String(i),shape[i]));
            auto p=StringArray::fromTokens(row.getStringAttribute("synthParams")," ","");
            if(p.size()==7){
                frame=jlimit(64,2048,p[0].getIntValue());
                detune=jlimit(-50,50,p[1].getIntValue());
                width=jlimit(10,90,p[2].getIntValue());
                position=jlimit(0,100,p[3].getIntValue());
                scan=jlimit(0,16,p[4].getIntValue());
                duration=jlimit(10,500,p[5].getIntValue());
                spread=jlimit(0,100,p[6].getIntValue());
            }
            return !source||frame<=int(source->data.size());
        }
    };
