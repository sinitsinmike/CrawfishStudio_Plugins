import subprocess as sp,shlex,os,sys
a=sys.argv[1]
os.chdir('build/'+a+'-SynthAU')
lines=sp.check_output(['ninja','-t','commands','GranularV2_AU' if 'v2' in sys.argv else 'Granular_AU'],text=True).splitlines()
cmd=shlex.split(next(l for l in lines if ' -c ' in l and l.endswith("Classic.cpp'")))
args=cmd[:cmd.index('-MD')]
libs=shlex.split(next(l for l in lines if ' -bundle ' in l).split('&& cd')[0])
libs=libs[next(i for i,x in enumerate(libs) if x.endswith('SharedCode.a')):]
import wave,struct,math
for name,seconds in [('short',10),('song',200)]:
    with wave.open(name+'.wav','wb') as w:
        w.setparams((2,2,48000,0,'NONE','NONE'))
        buf=b''.join(struct.pack('<hh',int(18000*math.sin(i*.11)),int(19000*math.sin(i*.13))) for i in range(48000))
        for i in range(seconds):w.writeframes(buf)
sp.run(args+['../../SynthAU/TestGranular.cpp','-o','GranularTest']+libs,check=True)
sp.run(['arch','-'+a,'./GranularTest'],check=True)
