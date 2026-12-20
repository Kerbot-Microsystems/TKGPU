from pathlib import Path
import re,subprocess as sp
src=Path(__file__).with_name('layout5.c').read_text()
head=src.split('#define SIZE')[0]
body=src.split('int main(void){')[1].split('return 0;')[0]
code=head+'''#define SIZE(T) sizeof(T),_Alignof(T)
#define FIELD(T,F) offsetof(T,F),sizeof(((T*)0)->F)
const unsigned int measurements[]={
'''+body.replace(';',',')+'};\n'
Path('matrix.c').write_text(code)
def measure(t,flags):
 sp.run(['zig','cc','-target',t,'-std=c11','-S','-O2',*flags,'matrix.c','-o','matrix.s'],check=True)
 asm=Path('matrix.s').read_text()
 block=re.split(r'^_?measurements:',asm,flags=re.M)[1]
 data=re.findall(r'^\s*\.(?:long|word)\s+(\d+)',block,re.M)
 if len(data)<88:raise RuntimeError((len(data),block[:180]))
 return data[:88]
with open('layout-targets.txt','w') as f:
 for t in ('x86-windows-gnu','x86_64-windows-gnu','aarch64-windows-gnu'):
  a=measure(t,['-Iref','-DSTOCK'])
  b=measure(t,['-Iinclude'])
  print(t,'PASS' if a==b else 'FAIL',a,b,file=f,flush=True)
  if a!=b:raise RuntimeError(t)
  print(t,'44/44')
