import sys
from capstone import *
from capstone.mos65xx import *
import os; rom=open(os.environ['IRONSWORD_ROM'],'rb').read()[16:]
md=Cs(CS_ARCH_MOS65XX,CS_MODE_LITTLE_ENDIAN|CS_MODE_MOS65XX_6502)
def dis(b,a,e):
    k=rom[b*0x8000:(b+1)*0x8000]
    while a<e:
        g=list(md.disasm(k[a-0x8000:a-0x8000+3],a,1))
        if not g: print('%04X  .db %02X'%(a,k[a-0x8000])); a+=1; continue
        i=g[0]; print('%04X  %-9s%s %s'%(a,i.bytes.hex(),i.mnemonic,i.op_str)); a+=i.size
if __name__=='__main__': dis(int(sys.argv[1]),int(sys.argv[2],16),int(sys.argv[3],16))
