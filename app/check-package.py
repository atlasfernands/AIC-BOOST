"""Check PE32+ headers, resources and byte identity without running Windows binaries."""
import hashlib
from pathlib import Path
import struct
import os
os.chdir(Path(__file__).resolve().parent)
def verify(path):
 b=Path(path).read_bytes()
 def unpack(t,offset):return struct.unpack_from("<"+t,b,offset)
 def word(o):return unpack("H",o)[0]
 def num(o):return unpack("I",o)[0]
 e=num(60)
 assert b[:2]==b"MZ" and b[e:e+4]==b"PE\0\0" and word(e+4)==0x8664
 opt=e+24
 assert word(opt)==0x20b and word(opt+68)==2 and word(opt+70)&0x160==0x160
 sections=opt+word(e+20)
 def raw(rva,length=1):
  for i in range(word(e+6)):
   va,size,start=unpack("III",sections+40*i+12)
   if va<=rva and rva+length<=va+size and start+size<=len(b):return start+rva-va
  raise ValueError("RVA inválido")
 base=raw(num(opt+128))
 res={}
 def visit(pos,names):
  assert len(names)<3
  for i in range(word(pos+12)+word(pos+14)):
   name,off=unpack("II",pos+16+8*i)
   if off>>31:visit(base+(off&0x7fffffff),names+(name,))
   else:
    ptr,size=unpack("II",base+off)
    start=raw(ptr,size)
    assert len(names)==2 and names not in res
    res[names]=b[start:start+size]
 visit(base,())
 assert (14,101) in res and (16,1) in res and "0.7.3.0".encode("utf-16le") in res[16,1]
 assert b'asInvoker' in res[24,1] and b'uiAccess="false"' in res[24,1]
 assert num(opt+144)==0 and num(opt+148)==0
 print("PE x64 GUI 0.7.3, manifesto asInvoker, sem assinatura |",path,"|",len(b),"bytes | SHA-256",hashlib.sha256(b).hexdigest())
 return res
setup=verify('out/AIC-Boost-0.7.3-Setup-x64.exe')
files=['out/AIC-Boost.exe','out/Desinstalar.exe','LEIA-ME.txt','AIC-Arena.html','AIC-Voz.html','Cadencia.html','LOADINGMAP-Laboratorio.html','Avisos/MinGW-w64.txt','Avisos/LLVM.txt']
for f in files[:2]:verify(f)
assert {n for t,n in setup if t==10}==set(range(501,510))
for i,f in enumerate(files,501):
 assert setup[10,i]==Path(f).read_bytes(),f
 print("OK",i,f,len(setup[10,i]),"bytes")
print("9 de 9 recursos idênticos aos arquivos do build.")

version = "0.7.3"
title = ("AIC Boost " + version + "\0").encode("utf-16le")
assert title in Path("out/AIC-Boost.exe").read_bytes(), "Pasta esperada pelo FastMap diverge da versão"
assert title in Path(f"out/AIC-Boost-{version}-Setup-x64.exe").read_bytes(), "Pasta do instalador diverge"
assert b'version="0.7.3.0"' in setup[24,1], "Versão do manifesto diverge"
assert 'd/InstallTitle' in Path("netwin.hpp").read_text() and 'title=aic::InstallTitle' in Path("setup.cpp").read_text()
print("Instalador e FastMap usam a mesma pasta Windows da versão.")
