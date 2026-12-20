from pathlib import Path
import subprocess as s
def probe(name,flags):
 exe=Path(name+'.exe').resolve()
 s.run(['gcc','-std=c11',*flags,str(Path(__file__).with_name('layout5.c')),'-o',str(exe)],check=True)
 return s.check_output([str(exe)],text=True).splitlines()
a=probe('reference_layout',['-Iref','-DSTOCK'])
b=probe('gpu_layout',['-Iinclude'])
Path('layouts.txt').write_text('\n'.join(f'{x} | {y}' for x,y in zip(a,b))+'\n')
print(len(a),[(x,y) for x,y in zip(a,b) if x!=y])
if a!=b:raise SystemExit(1)
