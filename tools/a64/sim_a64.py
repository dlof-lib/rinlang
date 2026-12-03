#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
sim_a64.py — فحص تفاضلي لخلفية AArch64 في rc-jit بلا جهاز arm64.

الفكرة: المولِّد (rin_rcjit_a64.h) يعمل على أي مضيف. tools/test_rcjit.cpp (-DRIN_RCJIT_A64_CORPUS) يكتب الكود المولَّد لكل وحدة
اختبار مع النتائج المرجعية من accel::run. هذا السكربت:
  1) يتحقق من ترميز كل تعليمة يصدرها المشفّر بمقارنة تفكيك llvm-mc بالنص المقصود (enc.txt).
  2) يفكّك كل الكود بـ llvm-mc (مفكِّك مستقل عن المولِّد) ثم **ينفّذ التعليمات المفكَّكة** بمحاكٍ صغير (ما يلزم فقط)،
     ويقارن النتيجة/قرار BAIL/المخرجات بتّياً بالمرجع.
  3) يفرض عقد AAPCS64 عند الخروج (sp، x19، x29، d8..d15 لم تتغيّر) ويُتلف (poison) السجلات caller-saved بعد كل نداء مساعد،
     فيكشف أي سجل مثبَّت لم يُحفظ/يُعاد تحميله.

الاستعمال:  python3 sim_a64.py <corpus_dir> [--llvm-mc llvm-mc]
"""
import ctypes
import ctypes.util
import json
import math
import struct
from fractions import Fraction
import subprocess
import sys

MASK = (1 << 64) - 1
POISON_X = 0xBADC0FFEE0DDF00D
POISON_D = 0x40FEEDFACECAFE00          # عدد عادي غير NaN: يُظهر الخلل بدل أن يخفيه التساوي NaN≡NaN
ARGS_BASE, IN_BASE, OUT_BASE, RET_BASE = 0x100000, 0x200000, 0x300000, 0x400000
STACK_TOP = 0x7FF00000


def f2b(x):
    return struct.unpack('<Q', struct.pack('<d', x))[0]


def b2f(b):
    return struct.unpack('<d', struct.pack('<Q', b & MASK))[0]


def same(a, b):
    fa, fb = b2f(a), b2f(b)
    if fa != fa and fb != fb:
        return True
    return a == b


# ----------------------------------------------------------------------------------------------------------------
# تفكيك
# ----------------------------------------------------------------------------------------------------------------
def disasm_words(data, llvm_mc):
    txt = ' '.join('0x%02x' % b for b in data)
    r = subprocess.run([llvm_mc, '--disassemble', '--triple=aarch64'], input=txt, capture_output=True, text=True)
    if r.stderr.strip():
        print('llvm-mc stderr:', r.stderr[:500])
        sys.exit(3)
    lines = []
    for ln in r.stdout.splitlines():
        ln = ' '.join(ln.split('//')[0].split())
        if not ln or ln.startswith('.'):
            continue
        lines.append(ln)
    return lines


def norm(s):
    return ' '.join(s.replace('\t', ' ').split())


def check_encodings(d, llvm_mc):
    bad = 0
    rows = [ln.rstrip('\n').split('\t') for ln in open(d + '/enc.txt', encoding='utf-8')]
    words = b''.join(struct.pack('<I', int(h, 16)) for h, _ in rows)
    out = disasm_words(words, llvm_mc)
    if len(out) != len(rows):
        print('encoding check: disassembly count mismatch', len(out), len(rows))
        return False
    for (h, want), got in zip(rows, out):
        if norm(got) != norm(want):
            print('ENC MISMATCH %s: want "%s" got "%s"' % (h, want, got))
            bad += 1
    print('encoding check: %d instructions, %d mismatches' % (len(rows), bad))
    return bad == 0


# ----------------------------------------------------------------------------------------------------------------
# محاكي AArch64 (الجزء المستعمل)
# ----------------------------------------------------------------------------------------------------------------
class Sim:
    def __init__(self, pow_addr, mod_addr):
        self.pow_addr, self.mod_addr = pow_addr, mod_addr
        self.x = [0] * 32
        self.sp = 0
        self.d = [0] * 32
        self.n = self.z = self.c = self.v = 0
        self.mem = {}

    # ---- تحليل نص التعليمة إلى (handler, operands) ----
    @staticmethod
    def split_ops(s):
        out, depth, cur = [], 0, ''
        for ch in s:
            if ch == '[':
                depth += 1
            elif ch == ']':
                depth -= 1
            if ch == ',' and depth == 0:
                out.append(cur.strip())
                cur = ''
            else:
                cur += ch
        if cur.strip():
            out.append(cur.strip())
        return out

    @staticmethod
    def reg(s):
        s = s.strip()
        if s == 'sp':
            return ('sp', 31)
        if s == 'xzr':
            return ('x', 31)
        if s == 'wzr':
            return ('w', 31)
        return (s[0], int(s[1:]))

    @staticmethod
    def imm(s):
        s = s.strip()
        assert s.startswith('#'), s
        s = s[1:]
        return float(s) if ('.' in s and not s.startswith('0x')) else int(s, 0)

    def parse_mem(self, ops):
        """يعيد (base_reg, offset, mode) حيث mode ∈ off/pre/post"""
        first = ops[0]
        post = len(ops) > 1
        pre = first.endswith('!')
        inner = first.rstrip('!')
        assert inner.startswith('[') and inner.endswith(']'), first
        parts = [p.strip() for p in inner[1:-1].split(',')]
        base = self.reg(parts[0])
        off = self.imm(parts[1]) if len(parts) > 1 else 0
        if post:
            return base, self.imm(ops[1]), 'post'
        return base, off, 'pre' if pre else 'off'

    def rx(self, r):
        k, n = r
        if k == 'sp':
            return self.sp
        if n == 31:
            return 0
        return self.x[n] & (MASK if k == 'x' else 0xFFFFFFFF)

    def wx(self, r, v):
        k, n = r
        if k == 'sp':
            self.sp = v & MASK
        elif n != 31:
            self.x[n] = v & (MASK if k == 'x' else 0xFFFFFFFF)

    def cond(self, cc):
        n, z, c, v = self.n, self.z, self.c, self.v
        return {
            'eq': z, 'ne': not z, 'cs': c, 'hs': c, 'cc': not c, 'lo': not c, 'mi': n, 'pl': not n, 'vs': v, 'vc': not v,
            'hi': c and not z, 'ls': (not c) or z, 'ge': n == v, 'lt': n != v, 'gt': (not z) and n == v, 'le': z or n != v,
        }[cc]

    def set_sub_flags(self, a, b, bits=64):
        m = (1 << bits) - 1
        a &= m
        b &= m
        r = (a - b) & m
        sign = 1 << (bits - 1)
        self.n = 1 if r & sign else 0
        self.z = 1 if r == 0 else 0
        self.c = 1 if a >= b else 0
        sa, sb = a & sign != 0, b & sign != 0
        sr = r & sign != 0
        self.v = 1 if (sa != sb and sr != sa) else 0

    def load(self, addr):
        return self.mem.get(addr, POISON_X)

    def decode(self, line):
        mn, _, rest = line.partition(' ')
        ops = self.split_ops(rest)
        S = self
        reg, imm = self.reg, self.imm

        def fd(i):
            return int(ops[i][1:])

        if mn == 'ldr' or mn == 'str':
            rt = reg(ops[0])
            base, off, mode = self.parse_mem(ops[1:])
            isd = rt[0] == 'd'
            isld = mn == 'ldr'

            def h(S, rt=rt, base=base, off=off, mode=mode, isd=isd, isld=isld):
                a = S.rx(base)
                if mode == 'pre':
                    a = (a + off) & MASK
                    S.wx(base, a)
                elif mode == 'off':
                    a = (a + off) & MASK
                assert a % 8 == 0, 'unaligned access %x' % a
                if isld:
                    v = S.load(a)
                    if isd:
                        S.d[rt[1]] = v
                    else:
                        S.wx(rt, v)
                else:
                    S.mem[a] = S.d[rt[1]] if isd else S.rx(rt)
                if mode == 'post':
                    S.wx(base, (S.rx(base) + off) & MASK)
            return h
        if mn in ('stp', 'ldp'):
            r1, r2 = reg(ops[0]), reg(ops[1])
            base, off, mode = self.parse_mem(ops[2:])

            def h(S, r1=r1, r2=r2, base=base, off=off, mode=mode, ld=(mn == 'ldp')):
                a = S.rx(base)
                if mode == 'pre':
                    a = (a + off) & MASK
                    S.wx(base, a)
                elif mode == 'off':
                    a = (a + off) & MASK
                if ld:
                    S.wx(r1, S.load(a))
                    S.wx(r2, S.load(a + 8))
                else:
                    S.mem[a] = S.rx(r1)
                    S.mem[a + 8] = S.rx(r2)
                if mode == 'post':
                    S.wx(base, (S.rx(base) + off) & MASK)
            return h
        if mn in ('add', 'sub'):
            rd, rn = reg(ops[0]), reg(ops[1])
            v = imm(ops[2])
            if len(ops) > 3:
                assert ops[3] == 'lsl #12', ops[3]
                v <<= 12
            sgn = 1 if mn == 'add' else -1
            return lambda S, rd=rd, rn=rn, v=v, sgn=sgn: S.wx(rd, S.rx(rn) + sgn * v)
        if mn == 'mov':
            rd = reg(ops[0])
            if ops[1].startswith('#'):
                v = imm(ops[1]) & MASK
                return lambda S, rd=rd, v=v: S.wx(rd, v)
            rm = reg(ops[1])
            return lambda S, rd=rd, rm=rm: S.wx(rd, S.rx(rm))
        if mn == 'movk':
            rd, v = reg(ops[0]), imm(ops[1])
            sh = int(ops[2].split('#')[1]) if len(ops) > 2 else 0

            def h(S, rd=rd, v=v, sh=sh):
                cur = S.rx(rd)
                S.wx(rd, (cur & ~(0xFFFF << sh) & MASK) | (v << sh))
            return h
        if mn == 'fmov':
            rd, rs = reg(ops[0]), reg(ops[1])
            if rd[0] == 'd' and rs[0] == 'd':
                return lambda S, a=rd[1], b=rs[1]: S.d.__setitem__(a, S.d[b])
            if rd[0] == 'd':
                return lambda S, a=rd[1], rs=rs: S.d.__setitem__(a, S.rx(rs))
            return lambda S, rd=rd, b=rs[1]: S.wx(rd, S.d[b])
        if mn in ('fadd', 'fsub', 'fmul', 'fdiv'):
            a, b, c = fd(0), fd(1), fd(2)
            op = {'fadd': lambda x, y: x + y, 'fsub': lambda x, y: x - y, 'fmul': lambda x, y: x * y,
                  'fdiv': lambda x, y: x / y}[mn]

            def h(S, a=a, b=b, c=c, op=op):
                S.d[a] = f2b(op(b2f(S.d[b]), b2f(S.d[c])))
            return h
        if mn in ('fneg', 'fabs'):
            a, b = fd(0), fd(1)
            if mn == 'fneg':
                return lambda S, a=a, b=b: S.d.__setitem__(a, S.d[b] ^ (1 << 63))
            return lambda S, a=a, b=b: S.d.__setitem__(a, S.d[b] & ~(1 << 63) & MASK)
        if mn == 'fsqrt':
            a, b = fd(0), fd(1)

            def h(S, a=a, b=b):
                S.d[a] = f2b(math.sqrt(b2f(S.d[b])))   # سالب ⇒ ValueError ⇒ فشل: يجب ألا نصل إليه (BAIL قبلها)
            return h
        if mn in ('frintm', 'frintp', 'frinta'):
            a, b = fd(0), fd(1)

            def h(S, a=a, b=b, mn=mn):
                x = b2f(S.d[b])
                if x != x or x in (math.inf, -math.inf):
                    S.d[a] = f2b(x)
                    return
                if mn == 'frintm':
                    r = float(math.floor(x))
                elif mn == 'frintp':
                    r = float(math.ceil(x))
                else:   # نصف بعيداً عن الصفر
                    fl = math.floor(x)
                    diff = Fraction(x) - fl   # دقيق (x - fl بالفاصلة العائمة قد يُقرَّب فيُغيّر التعادل)
                    if diff > Fraction(1, 2) or (diff == Fraction(1, 2) and x > 0):
                        r = float(fl + 1)
                    else:
                        r = float(fl)
                if r == 0:
                    r = math.copysign(0.0, x)
                S.d[a] = f2b(r)
            return h
        if mn == 'fcmp':
            a = fd(0)
            if ops[1].startswith('#'):
                def h(S, a=a):
                    S.fcmp(b2f(S.d[a]), 0.0)
            else:
                b = fd(1)

                def h(S, a=a, b=b):
                    S.fcmp(b2f(S.d[a]), b2f(S.d[b]))
            return h
        if mn == 'fcsel':
            a, b, c, cc = fd(0), fd(1), fd(2), ops[3]
            return lambda S, a=a, b=b, c=c, cc=cc: S.d.__setitem__(a, S.d[b] if S.cond(cc) else S.d[c])
        if mn == 'fcvtzs':
            rd, b = reg(ops[0]), fd(1)

            def h(S, rd=rd, b=b):
                x = b2f(S.d[b])
                if x != x:
                    v = 0
                elif x >= 9.223372036854775807e18:
                    v = (1 << 63) - 1
                elif x <= -9.223372036854775808e18:
                    v = -(1 << 63)
                else:
                    v = int(x)
                S.wx(rd, v & MASK)
            return h
        if mn in ('scvtf', 'ucvtf'):
            a, rs = fd(0), reg(ops[1])

            def h(S, a=a, rs=rs, mn=mn):
                v = S.rx(rs)
                if mn == 'scvtf' and v >> 63:
                    v -= 1 << 64
                S.d[a] = f2b(float(v))
            return h
        if mn == 'cset':
            rd, cc = reg(ops[0]), ops[1]
            return lambda S, rd=rd, cc=cc: S.wx(rd, 1 if S.cond(cc) else 0)
        if mn == 'cmp':
            rn = reg(ops[0])
            if ops[1].startswith('#'):
                v = imm(ops[1])
                return lambda S, rn=rn, v=v: S.set_sub_flags(S.rx(rn), v)
            rm = reg(ops[1])
            return lambda S, rn=rn, rm=rm: S.set_sub_flags(S.rx(rn), S.rx(rm))
        if mn == 'csel':
            rd, rn, rm, cc = reg(ops[0]), reg(ops[1]), reg(ops[2]), ops[3]
            return lambda S, rd=rd, rn=rn, rm=rm, cc=cc: S.wx(rd, S.rx(rn) if S.cond(cc) else S.rx(rm))
        if mn == 'lsr':
            rd, rn, v = reg(ops[0]), reg(ops[1]), imm(ops[2])
            return lambda S, rd=rd, rn=rn, v=v: S.wx(rd, S.rx(rn) >> v)
        if mn == 'udiv':
            rd, rn, rm = reg(ops[0]), reg(ops[1]), reg(ops[2])
            return lambda S, rd=rd, rn=rn, rm=rm: S.wx(rd, (S.rx(rn) // S.rx(rm)) if S.rx(rm) else 0)
        if mn == 'msub':
            rd, rn, rm, ra = reg(ops[0]), reg(ops[1]), reg(ops[2]), reg(ops[3])
            return lambda S, rd=rd, rn=rn, rm=rm, ra=ra: S.wx(rd, S.rx(ra) - S.rx(rn) * S.rx(rm))
        # --- تدفق التحكم: يعيد pc الجديد (نسبي بالكلمات) أو None ---
        if mn == 'b':
            t = imm(ops[0]) // 4
            return ('b', t)
        if mn.startswith('b.'):
            return ('bc', mn[2:], imm(ops[0]) // 4)
        if mn == 'bl':
            return ('bl', imm(ops[0]) // 4)
        if mn == 'blr':
            return ('blr', reg(ops[0]))
        if mn == 'cbnz':
            return ('cbnz', reg(ops[0]), imm(ops[1]) // 4)
        if mn == 'ret':
            return ('ret',)
        raise NotImplementedError('mnemonic not simulated: ' + line)

    def fcmp(self, a, b):
        if a != a or b != b:
            self.n, self.z, self.c, self.v = 0, 0, 1, 1
        elif a == b:
            self.n, self.z, self.c, self.v = 0, 1, 1, 0
        elif a < b:
            self.n, self.z, self.c, self.v = 1, 0, 0, 0
        else:
            self.n, self.z, self.c, self.v = 0, 0, 1, 0

    def call_helper(self):
        a, b = b2f(self.d[0]), b2f(self.d[1])
        addr = self.x[16]
        if addr == self.pow_addr:
            r = LIBM_POW(a, b)
        elif addr == self.mod_addr:
            r = fast_mod(a, b)
        else:
            raise RuntimeError('blr to unknown address %x' % addr)
        for i in range(18):
            self.x[i] = POISON_X
        for i in list(range(0, 8)) + list(range(16, 32)):
            self.d[i] = POISON_D
        self.d[0] = f2b(r)


_libm = ctypes.CDLL(ctypes.util.find_library('m') or 'libm.so.6')
_libm.pow.restype = ctypes.c_double
_libm.pow.argtypes = [ctypes.c_double, ctypes.c_double]
_libm.fmod.restype = ctypes.c_double
_libm.fmod.argtypes = [ctypes.c_double, ctypes.c_double]
LIBM_POW = _libm.pow   # نفس libm التي يستعملها h_pow/h_mod في المرجع


def fast_mod(a, b):
    if a > 0 and a < 9007199254740992.0 and b > 0 and b < 9007199254740992.0:
        if a < 4294967296.0 and b < 4294967296.0:
            ua, ub = int(a), int(b)
            if float(ua) == a and float(ub) == b:
                return float(ua % ub)
        ia, ib = int(a), int(b)
        if float(ia) == a and float(ib) == b:
            return float(ia % ib)
    return _libm.fmod(a, b)


# ----------------------------------------------------------------------------------------------------------------
def run_vector(S, prog, entry, vec, sentinels):
    S.mem = {}
    S.x = [POISON_X] * 32
    S.d = [POISON_D] * 32
    for i, v in enumerate(sentinels['d8_15']):
        S.d[8 + i] = v
    S.x[19], S.x[29] = sentinels['x19'], sentinels['x29']
    S.sp = STACK_TOP
    for i, h in enumerate(vec['a']):
        S.mem[ARGS_BASE + 8 * i] = int(h, 16)
    for i, h in enumerate(vec['i']):
        S.mem[IN_BASE + 8 * i] = int(h, 16)
    for i in range(64):
        S.mem[OUT_BASE + 8 * i] = 0
    S.mem[RET_BASE] = 0
    S.x[0], S.x[1], S.x[2], S.x[3], S.x[4] = ARGS_BASE, IN_BASE, vec['l'] & MASK, RET_BASE, OUT_BASE
    S.x[30] = (1 << 62)   # عنوان عودة وهمي ⇒ نهاية التنفيذ
    pc = entry
    steps = 0
    while True:
        steps += 1
        if steps > 3_000_000:
            raise RuntimeError('step limit')
        h = prog[pc]
        if isinstance(h, tuple):
            k = h[0]
            if k == 'b':
                pc += h[1]
            elif k == 'bc':
                pc += h[2] if S.cond(h[1]) else 1
            elif k == 'cbnz':
                pc += h[2] if S.rx(h[1]) != 0 else 1
            elif k == 'bl':
                S.x[30] = pc + 1
                pc += h[1]
            elif k == 'blr':
                S.call_helper()
                pc += 1
            elif k == 'ret':
                if S.x[30] == (1 << 62):
                    break
                pc = S.x[30]
        else:
            h(S)
            pc += 1
    # عقد ABI
    if S.sp != STACK_TOP or S.x[19] != sentinels['x19'] or S.x[29] != sentinels['x29'] or \
            [S.d[8 + i] for i in range(8)] != sentinels['d8_15']:
        raise RuntimeError('ABI violation: sp=%x x19=%x x29=%x' % (S.sp, S.x[19], S.x[29]))
    ok = (S.x[0] & 0xFFFFFFFF) != 0
    ret = S.mem[RET_BASE] if ok else 0
    outs = [S.mem[OUT_BASE + 8 * i] for i in range(len(vec['o']))] if ok else []
    return ok, ret, outs, steps


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    d = sys.argv[1]
    llvm_mc = 'llvm-mc'
    if '--llvm-mc' in sys.argv:
        llvm_mc = sys.argv[sys.argv.index('--llvm-mc') + 1]
    ok_enc = check_encodings(d, llvm_mc)

    meta = json.load(open(d + '/meta.json'))
    mods = [json.loads(l) for l in open(d + '/modules.jsonl')]
    data = open(d + '/corpus.bin', 'rb').read()
    lines = disasm_words(data, llvm_mc)
    if len(lines) * 4 != len(data):
        print('disassembly size mismatch: %d insns vs %d bytes' % (len(lines), len(data)))
        return 3
    S = Sim(meta['pow'], meta['mod'])
    prog = []
    for ln in lines:
        prog.append(S.decode(ln))
    print('decoded %d instructions' % len(prog))

    sentinels = {'d8_15': [0x4000000000000000 + i * 0x1111 for i in range(8)], 'x19': 0x1919191919191919, 'x29': 0x2929292929292929}
    fails = 0
    nvec = 0
    nbail = 0
    steps_total = 0
    for ln in open(d + '/vectors.jsonl'):
        vec = json.loads(ln)
        m = mods[vec['m']]
        entry = m['off'] // 4
        nvec += 1
        try:
            ok, ret, outs, st = run_vector(S, prog, entry, vec, sentinels)
        except Exception as e:   # noqa
            fails += 1
            if fails <= 15:
                print('FAIL (exception) module %d vec %s: %r' % (vec['m'], ln.strip()[:300], e))
            continue
        steps_total += st
        want_ok = bool(vec['ok'])
        nbail += not want_ok
        bad = None
        if ok != want_ok:
            bad = 'bail mismatch: sim ok=%s ref ok=%s' % (ok, want_ok)
        elif ok:
            if not same(ret, int(vec['r'], 16)):
                bad = 'ret %.17g vs ref %.17g' % (b2f(ret), b2f(int(vec['r'], 16)))
            else:
                for i, (o, w) in enumerate(zip(outs, vec['o'])):
                    if not same(o, int(w, 16)):
                        bad = 'out[%d] %.17g vs ref %.17g' % (i, b2f(o), b2f(int(w, 16)))
                        break
        if bad:
            fails += 1
            if fails <= 15:
                print('FAIL module %d: %s\n   vec: %s' % (vec['m'], bad, ln.strip()[:400]))
    print('simulated %d vectors over %d modules (%d reference bails, %d steps): %s' %
          (nvec, len(mods), nbail, steps_total, 'ALL BIT-EXACT' if not fails else '%d FAILURES' % fails))
    return 0 if (fails == 0 and ok_enc) else 1


if __name__ == '__main__':
    sys.exit(main())
