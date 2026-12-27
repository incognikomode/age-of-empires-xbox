"""Turns an assembled 32-bit object file into C: python asm2c.py in.obj out.c prefix
Registers become variables, the stack is a small array, and code addresses become tokens (TOKEN + offset).
Needs 32-bit pointers, which the wasm32 build has."""
import struct, sys
from capstone import *
from capstone.x86 import *
src, out, pre = sys.argv[1:4]; dataend = int(sys.argv[4], 16) if len(sys.argv) > 4 else 0   # plain data at the start of the code section
d = open(src, 'rb').read(); TOKEN = 0x70000000
_, ns, _, symoff, nsym, opt, _ = struct.unpack_from('<HHIIIHH', d, 0); strs = symoff + nsym * 18
secs = []
for i in range(ns):
    o = 20 + opt + i * 40; name = d[o:o+8].rstrip(b'\0').decode(); vs, va, sz, raw, rel, _, nrel, _, ch = struct.unpack_from('<IIIIIIHHI', d, o + 8)
    secs.append(dict(name=name, data=bytearray(d[raw:raw+sz]) if raw else bytearray(sz), rel=[struct.unpack_from('<IIH', d, rel + 10 * k) for k in range(nrel)], code=bool(ch & 0x20)))
syms = {}; i = 0
while i < nsym:
    o = symoff + i * 18; n = d[o:o+8]; n = n.rstrip(b'\0') if n[:4] != b'\0\0\0\0' else d[strs + struct.unpack_from('<I', n, 4)[0]:].split(b'\0', 1)[0]
    v, s, t, c, aux = struct.unpack_from('<IhHBB', d, o + 8); syms[i] = (n.decode(), v, s, c); i += 1 + aux
code = next(i for i, s in enumerate(secs) if s['code'] and s['data']); C = secs[code]
rel = {}   # code offset -> (section, target offset)
for a, s, t in C['rel']:
    n, v, sn, c = syms[s]; add = struct.unpack_from('<i', C['data'], a)[0]; assert sn > 0, n
    rel[a] = (sn - 1, v + add if t == 6 else None); assert t in (6, 20), t
    if t == 20: struct.pack_into('<i', C['data'], a, v + add - a - 4); del rel[a]   # in-section call
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True; md.skipdata = False
pubs = {n: v for n, v, s, c in syms.values() if s - 1 == code and c == 2}
ins = {}; work = list(pubs.values()); targets = set(work); tables = [(a, t) for a, (s, t) in rel.items() if s == code]
END = {X86_INS_JMP, X86_INS_RET}
isdata = lambda t: t < dataend or t in tabs   # an address table starts with an address
tabs = {a for a, _ in tables}
via = {}
def walk():
    while work:
        a = work.pop()
        while a not in ins:
            i = next(md.disasm(bytes(C['data'][a:a+16]), a), None)
            if i is None: raise SystemExit(f'cannot decode {a:x}, came from {via.get(a)}')
            via[a + i.size] = a
            ins[a] = i
            if i.id in END or i.group(CS_GRP_JUMP) or i.id == X86_INS_CALL:
                if i.operands and i.operands[0].type == X86_OP_IMM: t = i.operands[0].imm & 0xffffffff; targets.add(t); work.append(t)
                if i.id == X86_INS_CALL: targets.add(a + i.size)
            for off, op in ((i.disp_offset, 'm'), (i.imm_offset, 'i')):   # an address used as a plain value: code if it isn't data
                if off and a + off in rel and rel[a + off][0] == code and op == 'i' and isdata(rel[a + off][1]) is False: targets.add(rel[a + off][1]); work.append(rel[a + off][1])
            if i.id in END or (i.id == X86_INS_INT3): break
            a += i.size
walk()
# address tables that are not inside an instruction: their entries are jump targets
inside = lambda: {a + k for a, i in ins.items() for k in range(i.size)}
# address tables: start at every address used as a memory operand and take the addresses that follow it
tmap = dict(tables); seen = set()
def scan():
    more = False
    for x, i in list(ins.items()):
        for off in (i.disp_offset, i.imm_offset):
            if off and x + off in rel and rel[x + off][0] == code:
                t = rel[x + off][1]
                if t in ins and off == i.imm_offset: continue
                t0 = t
                while t0 not in tmap and t0 < t + 64 and t >= dataend: t0 += 4
                while t0 in tmap and t0 not in seen: seen.add(t0); targets.add(tmap[t0]); work.append(tmap[t0]); more = True; t0 += 4
    return more
while scan(): walk()
for si, s in enumerate(secs):
    if si != code:
        for a, sy, t in s['rel']:
            n, v, sn, c = syms[sy]
            if sn - 1 == code: x = v + struct.unpack_from('<i', s['data'], a)[0]; targets.add(x); work.append(x)
walk()
while scan(): walk()
used = inside()
R32 = {X86_REG_EAX: 'eax', X86_REG_EBX: 'ebx', X86_REG_ECX: 'ecx', X86_REG_EDX: 'edx', X86_REG_ESI: 'esi', X86_REG_EDI: 'edi', X86_REG_EBP: 'ebp', X86_REG_ESP: 'esp'}
R16 = {X86_REG_AX: 'eax', X86_REG_BX: 'ebx', X86_REG_CX: 'ecx', X86_REG_DX: 'edx', X86_REG_SI: 'esi', X86_REG_DI: 'edi', X86_REG_BP: 'ebp'}
RL = {X86_REG_AL: 'eax', X86_REG_BL: 'ebx', X86_REG_CL: 'ecx', X86_REG_DL: 'edx'}; RH = {X86_REG_AH: 'eax', X86_REG_BH: 'ebx', X86_REG_CH: 'ecx', X86_REG_DH: 'edx'}
def secaddr(s, t): return f'(U)(sec{s}+{t})' if t >= 0 else f'((U)sec{s}-{-t})'
def val(a, off, v):   # immediate that may be an address
    if off and a + off in rel:
        s, t = rel[a + off]
        return f'0x{TOKEN + t:x}u' if s == code and t in ins else secaddr(s, t)
    return f'0x{v & 0xffffffff:x}u'
def ea(i, m):
    p = []
    if m.base: p.append(R32[m.base])
    if m.index: p.append(R32[m.index] + (f'*{m.scale}' if m.scale > 1 else ''))
    if i.disp_offset and i.address + i.disp_offset in rel: p.append(secaddr(*rel[i.address + i.disp_offset]))
    elif m.disp or not p: p.append(f'0x{m.disp & 0xffffffff:x}u')
    return '+'.join(p)
def get(i, o):
    if o.type == X86_OP_IMM: return val(i.address, i.imm_offset, o.imm) if o.size == 4 else f'0x{o.imm & (1 << 8 * o.size) - 1:x}u'
    if o.type == X86_OP_MEM: return f'M{o.size * 8}({ea(i, o.mem)})'
    r = o.reg
    return R32.get(r) or (f'(U)(uint16_t){R16[r]}' if r in R16 else f'(U)(uint8_t){RL[r]}' if r in RL else f'(U)(uint8_t)({RH[r]}>>8)')
def put(i, o, v):
    if o.type == X86_OP_MEM: return f'M{o.size * 8}({ea(i, o.mem)})={v};'
    r = o.reg
    if r in R32: return f'{R32[r]}={v};'
    if r in R16: return f'{R16[r]}=({R16[r]}&0xffff0000u)|(({v})&0xffffu);'
    if r in RL: return f'{RL[r]}=({RL[r]}&0xffffff00u)|(({v})&0xffu);'
    return f'{RH[r]}=({RH[r]}&0xffff00ffu)|((({v})&0xffu)<<8);'
CC = dict(je='zf', jne='!zf', jb='cf', jae='!cf', ja='!cf&&!zf', jbe='cf||zf', js='sf', jns='!sf', jl='sf!=of', jge='sf==of', jg='!zf&&sf==of', jle='zf||sf!=of', jo='of', jno='!of')
SETS = 'add sub cmp and or xor test inc dec shl shr sar neg adc sbb'.split(); KEEPC = ('inc', 'dec')
order = sorted(ins)
def flags_needed(a):   # look forward along straight-line code
    i = ins[a]; a += i.size
    for _ in range(40):
        i = ins.get(a)
        if i is None: return True
        m = i.mnemonic
        if m in CC or m in ('adc', 'sbb', 'rcl', 'loopne', 'cmc', 'ret', 'call'): return True
        if m == 'jmp':
            if i.operands[0].type != X86_OP_IMM: return False
            a = i.operands[0].imm; continue
        if m in SETS and m not in KEEPC and m not in ('shl', 'shr', 'sar'): return False
        a += i.size
    return True
def emit(i):
    m = i.mnemonic; o = i.operands; a = i.address; nxt = a + i.size; L = lambda t: f'goto L{t & 0xffffffff:x};'
    if m in CC: return f'if({CC[m]}) {L(o[0].imm)}'
    if m == 'jmp': return L(o[0].imm) if o[0].type == X86_OP_IMM else f'pc={get(i, o[0])}; goto dispatch;'
    if m == 'call': return f'esp-=4; M32(esp)=0x{TOKEN + nxt:x}u; ' + (L(o[0].imm) if o[0].type == X86_OP_IMM else f'pc={get(i, o[0])}; goto dispatch;')
    if m == 'ret': return f'pc=M32(esp); esp+={4 + (o[0].imm if o else 0)}; goto dispatch;'
    if m == 'jecxz': return f'if(!ecx) {L(o[0].imm)}'
    if m == 'loopne': return f'if(--ecx && !zf) {L(o[0].imm)}'
    if m == 'loop': return f'if(--ecx) {L(o[0].imm)}'
    if m == 'nop': return ';'
    if m == 'int3': return '__builtin_trap();'
    if m in ('cld',): return ';'
    if m == 'stc': return 'cf=1;'
    if m == 'clc': return 'cf=0;'
    if m == 'cmc': return 'cf=!cf;'
    if m == 'push': return f't={get(i, o[0])}; esp-=4; M32(esp)=t;'
    if m == 'pop': return f't=M32(esp); esp+=4; ' + put(i, o[0], 't')
    if m in ('pushal', 'popal'):
        rs = ['eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi']
        return ('t=esp; ' + ' '.join(f'esp-=4; M32(esp)={"t" if r == "esp" else r};' for r in rs)) if m == 'pushal' else ' '.join((f'{r}=M32(esp); ' if r != 'esp' else '') + 'esp+=4;' for r in rs[::-1])
    if m == 'mov': return put(i, o[0], get(i, o[1]))
    if m == 'movzx': return put(i, o[0], get(i, o[1]))
    if m == 'movsx': return put(i, o[0], f'(U)(int32_t)(int{o[1].size * 8}_t){get(i, o[1])}')
    if m == 'lea': return put(i, o[0], ea(i, o[1].mem))
    if m == 'xchg': return f't={get(i, o[0])}; u={get(i, o[1])}; ' + (put(i, o[0], 'u') + put(i, o[1], 't') if o[0].type != X86_OP_MEM else put(i, o[0], 'u') + put(i, o[1], 't'))
    if m == 'bswap': r = R32[o[0].reg]; return f'{r}=__builtin_bswap32({r});'
    if m == 'not': return put(i, o[0], f'~{get(i, o[0])}')
    if m.startswith('rep ') and m[4:] in ('stosd', 'stosb', 'movsd', 'movsb'):
        k = 4 if m.endswith('d') else 1
        return f'for(;ecx;ecx--){{M{k * 8}(edi)={"eax" if "stos" in m else f"M{k * 8}(esi)"}; edi+={k};' + ('' if 'stos' in m else f' esi+={k};') + '}'
    if m in ('stosd', 'stosb', 'movsd', 'movsb'):
        k = 4 if m.endswith('d') else 1; return f'M{k * 8}(edi)={"eax" if "stos" in m else f"M{k * 8}(esi)"}; edi+={k};' + ('' if 'stos' in m else f' esi+={k};')
    if m in ('lodsd', 'lodsb'): k = 4 if m[-1] == 'd' else 1; return (f'eax=M32(esi);' if k == 4 else 'eax=(eax&0xffffff00u)|M8(esi);') + f' esi+={k};'
    b = o[0].size * 8; f = flags_needed(a); mask = {8: '0xffu', 16: '0xffffu', 32: '0xffffffffu'}[b]; top = f'0x{1 << b - 1:x}u'
    x = f't={get(i, o[0])}; '; zs = f' zf=!r; sf=(r&{top})!=0;'
    if m in ('add', 'adc'):
        c = '+cf' if m == 'adc' else ''; s = x + f'u={get(i, o[1])}; {{uint64_t q=(uint64_t)t+u{c}; r=(U)q&{mask};' + (f' cf=(q>>{b})&1; of=((t^r)&(u^r)&{top})!=0;{zs}' if f else '') + '} ' + put(i, o[0], 'r'); return s
    if m in ('sub', 'cmp', 'sbb'):
        c = '+cf' if m == 'sbb' else ''; s = x + f'u={get(i, o[1])}; r=(t-(u{c}))&{mask};' + (f' of=((t^u)&(t^r)&{top})!=0; cf=(uint64_t)t<(uint64_t)u{c};{zs}' if f else ''); return s + (' ' + put(i, o[0], 'r') if m != 'cmp' else '')
    if m in ('and', 'or', 'xor', 'test'):
        op = {'and': '&', 'or': '|', 'xor': '^', 'test': '&'}[m]; s = x + f'u={get(i, o[1])}; r=t{op}u;' + (f' cf=of=0;{zs}' if f else ''); return s + (' ' + put(i, o[0], 'r') if m != 'test' else '')
    if m in ('inc', 'dec'):
        op = '+' if m == 'inc' else '-'; ov = f'0x{1 << b - 1:x}u' if m == 'inc' else f'0x{(1 << b - 1) - 1:x}u'
        return x + f'r=(t{op}1)&{mask};' + (f' of=r=={ov};{zs}' if f else '') + ' ' + put(i, o[0], 'r')
    if m == 'neg': return x + f'r=(0-t)&{mask};' + (f' cf=t!=0; of=r=={top};{zs}' if f else '') + ' ' + put(i, o[0], 'r')
    if m in ('shl', 'shr', 'sar'):
        n = get(i, o[1]) if len(o) > 1 else '1'
        e = {'shl': f'(U)((uint64_t)t<<u)&{mask}', 'shr': 't>>u', 'sar': f'(U)((int32_t)(int{b}_t)t>>u)&{mask}'}[m]
        c = {'shl': f'((uint64_t)t<<u>>{b})&1', 'shr': '(t>>(u-1))&1', 'sar': f'((int32_t)(int{b}_t)t>>(u-1))&1'}[m]
        return x + f'u=({n})&31; if(u){{r={e};' + (f' cf={c};{zs}' if f else '') + ' ' + put(i, o[0], 'r') + '}'
    if m == 'rcl' and i.size and (len(o) == 1 or o[1].imm == 1): return x + f'r=((t<<1)|cf)&{mask}; cf=(t&{top})!=0; ' + put(i, o[0], 'r')
    raise SystemExit(f'{a:x}: unsupported {m} {i.op_str}')
w = []; p = w.append
p(f'/* Generated by port/tools/asm2c.py, do not edit. */\n#include <stdint.h>\ntypedef uint32_t U;\ntypedef struct __attribute__((packed)) {{uint32_t v;}} U4; typedef struct __attribute__((packed)) {{uint16_t v;}} U2;\n#define M32(a) (((U4*)(U)(a))->v)\n#define M16(a) (((U2*)(U)(a))->v)\n#define M8(a) (*(uint8_t*)(U)(a))\n')
for si, s in enumerate(secs):
    if s['name'].startswith(('.debug', '.drectve')) or not s['data']: continue
    p(f'static _Alignas(16) uint8_t sec{si}[{len(s["data"])}]={{' + ','.join(map(str, s['data'])) + '};')
p('static const uint32_t fix[][3]={')   # section, offset, target section or 255 for a code token; the addend is already in the data
fixes = []; ptr = {}
for si, s in enumerate(secs):
    if s['name'].startswith(('.debug', '.drectve')): continue
    for a, sy, t in s['rel']:
        if si == code and a in used or t != 6: continue
        n, v, sn, c = syms[sy]; tgt = v + struct.unpack_from('<i', s['data'], a)[0]; fixes.append((si, a, 255 if sn - 1 == code and tgt in ins else sn - 1, tgt))
w[-1] = ''; allsec = [si for si, s in enumerate(secs) if s['data'] and not s['name'].startswith(('.debug', '.drectve'))]
p('static const struct {uint8_t s,k; uint32_t a,t;} fix[]={' + ','.join(f'{{{s},{k},{a},{t}}}' for s, a, k, t in fixes) + (',' if fixes else '') + '{254,0,0,0}};')
p('static void setup(void){static int done; if(done) return; done=1; uint8_t* base[]={' + ','.join(f'sec{k}' if k in allsec else '0' for k in range(len(secs))) + f'}}; for(int n=0;fix[n].s!=254;n++) M32(base[fix[n].s]+fix[n].a)=fix[n].k==255?0x{TOKEN:x}u+fix[n].t:(U)base[fix[n].k]+fix[n].t;}}')
p(f'static uint32_t stack[4096];\nU {pre}_run(U pc,const U* args,int n){{\nU eax=0,ebx=0,ecx=0,edx=0,esi=0,edi=0,ebp=0,esp,t,u,r=0; int cf=0,zf=0,sf=0,of=0; static int depth;\nsetup(); esp=(U)(stack+(depth?1024:4000)); depth++; for(int k=n;k--;){{esp-=4; M32(esp)=args[k];}} esp-=4; M32(esp)=0;\ndispatch: switch(pc){{\ncase 0: depth--; return eax;')
for t in sorted(targets): p(f'case 0x{TOKEN + t:x}u: goto L{t:x};')
p('default: __builtin_trap();}')
prev = None
for a in order:
    i = ins[a]
    if prev is not None and prev != a and order: pass
    p((f'L{a:x}: ' if a in targets else '') + emit(i) + (f' goto L{a + i.size:x};' if False else ''))
    prev = a + i.size
    if prev not in ins and i.id not in END: p('__builtin_trap();')
p('}')
for n, v in pubs.items(): p(f'const U {pre}_at{n}=0x{TOKEN + v:x}u;')
open(out, 'w').write('\n'.join(w) + '\n'); print(out, len(ins), 'instructions', len(targets), 'targets', pubs)
