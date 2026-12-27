"""Writes slightly edited local copies of a few Windows SDK headers to build/sdk (never committed): the wasm compiler cannot take x86 inline assembly."""
import os, re
kit = r'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0'; os.makedirs('build/sdk', exist_ok=True)
s = open(kit + r'\um\winnt.h', encoding='latin1').read()
s = re.sub(r'__asm\s*\{[^}]*\}', 'return 0;', s); s = re.sub(r'__asm int 0x2c', '', s)
s = s.replace('EXCEPTION_DISPOSITION\n', 'int\n'); open('build/sdk/winnt.h', 'w', encoding='latin1').write(s)
s = open(kit + r'\shared\rpcndr.h', encoding='latin1').read(); open('build/sdk/rpcndr.h', 'w', encoding='latin1').write(s.replace('typedef unsigned int     size_t;', ''))
s = open(kit + r'\um\winsock.h', encoding='latin1').read(); s = re.sub(r'struct timeval \{.*?\};', '', s, flags=re.S); s = re.sub(r'typedef struct fd_set FD_SET;', '', s); open('build/sdk/winsock.h', 'w', encoding='latin1').write(s)
s = open(kit + r'\um\mmeapi.h', encoding='latin1').read()
s = s.replace('} DUMMYSTRUCTNAME;', '};').replace('} DUMMYSTRUCTNAME1;', '};').replace('} DUMMYSTRUCTNAME2;', '};').replace('} DUMMYUNIONNAME;', '};'); open('build/sdk/mmeapi.h', 'w', encoding='latin1').write(s)
s = open(kit + r'\um\mmeapi.h', encoding='latin1').read()
s = open('build/sdk/mmeapi.h', encoding='latin1').read(); open('build/sdk/mmeapi.h', 'w', encoding='latin1').write(s)
