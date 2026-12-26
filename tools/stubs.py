import re,sys
n=sorted(set(re.findall(r"undefined reference to `([^']+)'",open(sys.argv[1]).read())))
o=[]
for i,s in enumerate(n):
    q='"%s"'%s
    if s.startswith(('lbl_','_wpdcb','_game','_current')):o+=['.bss','.balign 32',f'.globl {q}',f'{q}: .zero 4096']
    else:o+=['.data',f'L{i}n: .asciz "{s}"','.balign 4','.text',f'.globl {q}',f'{q}:',f' subq $8,%rsp',f' leaq L{i}n(%rip),%rdi',' call demo_missing',' addq $8,%rsp',' xorl %eax,%eax',' xorps %xmm0,%xmm0',' ret']
open(sys.argv[2],'w').write('\n'.join(o)+'\n');print(len(n),'placeholders')
