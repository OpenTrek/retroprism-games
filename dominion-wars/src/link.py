"""Link only the verified NA retail build. Original sections stay on the owner's PC."""
import pathlib, hashlib, struct, sys, re
path=pathlib.Path(sys.argv[1])
data=path.read_bytes()
if hashlib.sha256(data).hexdigest()!='62eb159f40ce580308130dd223abf12a1ef9a00c2bd93b76abeff1fc1044cb25':
    raise SystemExit('Se requiere la edición 1.01 USA del CD')
def word(p): return struct.unpack_from('<I',data,p)[0]
def string(p):return data[p:data.index(b'\0',p)].decode('ascii')
imports={}
for pos in range(0xb8e50,0xb8f2c,20):
    dll=string(word(pos+12)).split('.')[0]
    p=word(pos); slot=word(pos+16)
    while word(p):
        k=word(p)
        name=dll+'_'+str(k&65535) if k>>31 else string(k+2)
        imports[slot]=name
        p+=4;slot+=4
if len(sys.argv)==2:
    print(' '.join(imports.values()))
    raise SystemExit
argc={}
for line in pathlib.Path(sys.argv[2]).read_text().splitlines():
    if not line:continue
    n,*names=line.split()
    for name in names:argc[name]=int(n)
asm=open('retail.S','w')
def emit(*args):print(*args,file=asm)
def block(offset,size):
    if size:emit('.incbin "'+str(path)+'",',offset,',',size)
emit('.section .dwtext,"ax",@progbits')
block(0x1000,0xb6000)
emit('.section .dwconst,"a",@progbits')
pos=0xb7000
api=[]
for p,key in sorted(imports.items()):
    block(pos,p-pos)
    emit('.long thunk%d'%len(api))
    api.append(key)
    pos=p+4
block(pos,0xba000-pos)
emit('.section .dwstate,"aw",@progbits')
block(0xba000,0x2c000)
emit('.section .dwzero,"aw",@nobits\n.skip 0x5cb000')
emit('.section .dwres,"a",@progbits')
block(0xe6000,0x1000)
emit('.text')
for i,name in enumerate(api):
    n=int(name.split('@')[1])//4 if '@' in name else argc.get(name,-1)
    if n<0:raise ValueError(name)
    emit(f'thunk{i}: push %esp; push ${i}; call platform; add $8,%esp; ret ${max(n,0)*4}')
with open('api.h','w') as o:
    print('static const char *symbols[] = {',file=o)
    for name in api:print(f'"{name}",',file=o)
    print('};',file=o)
    print('enum {',file=o)
    for name in api:print('id_'+name.split('@')[0]+',',file=o)
    print('};',file=o)
emit('.section .note.GNU-stack,"",@progbits')
# Number of words on the stack including the COM receiver.
# Las dos últimas tablas corresponden a IDirectSound y a IDirectSoundBuffer.
for k,counts in enumerate(["3111454355132322222134343113","311226463343322232232223152123322623222354221","311333335541","311322243112223246222333333368226866633442","311222532323422422237","311332","311223","31141823","311322","31142331222","311234222238422222151"]):
    handler="sound" if k>=9 else "graphics"
    emit(f'.section .rodata\n.global table{k}\ntable{k}:')
    for j,n in enumerate(counts):emit(f'.long method{k}_{j}')
    emit('.text')
    for j,n in enumerate(counts):
        emit(f'method{k}_{j}: push %esp; push ${k*100+j}; call {handler}; add $8,%esp; ret ${int(n)*4}')
