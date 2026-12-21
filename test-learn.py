import subprocess as sp,shlex,os,sys,concurrent.futures
a=sys.argv[1]
os.chdir('build/'+a+'-SynthAU')
def test(target):
    lines=sp.check_output(['ninja','-t','commands',target+'_AU'],text=True).splitlines()
    cmd=shlex.split(next(l for l in lines if ' -c ' in l and l.endswith(("Classic.cpp'","Instrument.cpp'"))))
    args=cmd[:cmd.index('-MD')]
    libs=shlex.split(next(l for l in lines if ' -bundle ' in l).split('&& cd')[0])
    libs=libs[next(i for i,x in enumerate(libs) if x.endswith('SharedCode.a')):]
    exe='Learn'+target
    sp.run(args+['-O0','../../SynthAU/TestLearn.cpp','-o',exe]+libs,check=True)
    sp.run(['arch','-'+a,'./'+exe],check=True)
with concurrent.futures.ThreadPoolExecutor(3) as pool:
    list(pool.map(test,['Analog','Wavetable','Granular','GranularV2','PRA32U','PicoSynth']))
