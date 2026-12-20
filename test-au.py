import subprocess as sp,shlex,os,sys
a=sys.argv[1]
os.chdir('build/'+a+'-SynthAU')
lines=sp.check_output(['ninja','-t','commands','PicoSynth_AU'],text=True).splitlines()
cmd=shlex.split(next(l for l in lines if ' -c ' in l and l.endswith("Instrument.cpp'")))
args=cmd[:cmd.index('-MD')]
libs=shlex.split(next(l for l in lines if ' -bundle ' in l).split('&& cd')[0])
libs=libs[next(i for i,x in enumerate(libs) if x.endswith('SharedCode.a')):]
sp.run(args+['../../SynthAU/TestWave.cpp','-o','WaveTest']+libs,check=True)
sp.run(['arch','-'+a,'./WaveTest'],check=True)
