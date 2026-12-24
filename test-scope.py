import subprocess as sp,shlex,os,sys
a=sys.argv[1]
os.chdir('build/'+a+'-SynthAU')
lines=sp.check_output(['ninja','-t','commands','Scope_AU'],text=True).splitlines()
cmd=shlex.split(next(l for l in lines if ' -c ' in l and l.endswith("Scope.cpp'")))
args=cmd[:cmd.index('-MD')]
libs=shlex.split(next(l for l in lines if ' -bundle ' in l).split('&& cd')[0])
libs=libs[next(i for i,x in enumerate(libs) if x.endswith('SharedCode.a')):]
sp.run(args+['../../SynthAU/TestScope.cpp','-o','ScopeTest']+libs,check=True)
sp.run(['arch','-'+a,'./ScopeTest'],check=True)
