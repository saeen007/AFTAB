#!/usr/bin/env python3
# Writes factory.h: AFTAB's built-in sounds (bank 1, slots 2..32; slot 1 stays INIT, the startup sound).
# Knob values are 0..100 as on the screens. Filter: Hz = 30 * 2^(0.09 * cutoff).  Time: s = base + (v/100)^2 * 12.
# LFO rate: Hz = 0.1 * 2^(0.08 * rate); filter depth 100 = +-3 octaves; pitch depth 100 = +-2 semitones.
import sys
BASS, LEAD, ARP, SYNTH, PLUCK, PAD, MISC = range(7)
LP12, LP18, LP24, LP6, HP12, HP24, BP12, BP24, NOTCH = range(9)
TRI, SQR, SAW, RSAW, RND, NOISE = range(6)
D = dict(saw=100, sqr=0, sub=0, noi=0, cut=65, res=10, mix=100, env=60, a=0, d=15, s=40, r=15, trg=0, ag=0,
         lrate=35, lwave=TRI, lsync=0, lmode=0, lflt=0, lpit=0, pwm=0, psrc=0, subo=0, pw=0, ft=LP12,
         poly=0, leg=0, gl=0, det=30, dl=(0, 9, 9, 35, 0), rv=(0, 30, 0), ch=0, ds=(0, 30, 50))
def P(name, tag, **k):
    d = dict(D); d.update(k); d['name'] = name; d['tag'] = tag; return d
# psrc: 0 off, 1 LFO, 4 ENV.  poly: 0 mono, 1 poly 4, 2 unison.  dl = (type 0-3, time L, time R, feedback, send); 9 = 1/4, 12 = 1/8 (1/4 = 9, 1/8 = 12, 1/16 = 15)
# rv = (type 0 off 1 plate 2 hall, size, send); ds = (type 0-4, drive, mix)
S = [
 P("DREAMWAVE", PAD, saw=100, cut=46, res=8, env=58, a=50, d=55, s=85, r=60, ft=LP24, poly=2, det=60, ch=1, lflt=18, lrate=20, dl=(1, 9, 12, 40, 25), rv=(2, 70, 40)),
 P("NEON PAD", PAD, saw=100, sqr=40, cut=58, res=15, env=60, a=35, d=45, s=80, r=50, poly=2, det=50, ch=1, lpit=3, lrate=40, dl=(1, 12, 15, 35, 25), rv=(2, 55, 35)),
 P("HOUSE LEAD", LEAD, saw=100, sqr=50, cut=60, res=25, env=68, d=26, s=55, r=16, ft=LP24, leg=1, gl=8, ch=1, dl=(1, 12, 15, 35, 30), rv=(1, 35, 18)),
 P("SAW HOOK", LEAD, saw=100, sub=30, cut=55, res=30, env=72, d=22, s=40, r=12, ft=LP24, leg=1, gl=14, dl=(1, 9, 12, 40, 30), rv=(1, 30, 15)),
 P("TECHNO STAB", SYNTH, saw=100, sqr=30, cut=40, res=40, env=78, d=14, s=0, r=8, ft=LP24, poly=1, dl=(1, 12, 12, 45, 35), rv=(1, 30, 15)),
 P("HYPNO LEAD", LEAD, saw=100, cut=36, res=55, env=82, d=18, s=20, r=10, ft=LP24, leg=1, gl=16, lflt=15, lrate=45, dl=(1, 12, 15, 50, 30)),
 P("JUNGLE STAB", SYNTH, saw=100, sqr=50, cut=48, res=25, env=70, d=18, s=0, r=12, poly=1, ch=1, dl=(1, 9, 12, 55, 40), rv=(1, 40, 25)),
 P("NEURO LEAD", LEAD, saw=100, sqr=40, cut=42, res=45, env=60, d=30, s=70, r=14, ft=LP24, leg=1, lflt=55, lrate=60, ds=(2, 45, 45)),
 P("CLASSIC LEAD", LEAD, saw=100, sqr=30, cut=58, res=20, env=60, a=2, d=30, s=70, r=14, ft=LP24, leg=1, gl=10, lpit=12, lrate=71, dl=(1, 9, 12, 30, 20)),
 P("PWM LEAD", LEAD, sqr=100, cut=62, res=15, env=55, d=35, s=70, r=14, pwm=60, psrc=1, lrate=45, dl=(1, 9, 9, 35, 25)),
 P("SYNC LEAD", LEAD, saw=100, sqr=60, cut=66, res=25, env=55, d=30, s=70, r=14, lpit=10, lrate=71, dl=(1, 9, 12, 30, 25), rv=(1, 35, 15)),
 P("SOLO MONO", LEAD, saw=100, sub=30, cut=54, res=30, env=62, a=1, d=28, s=60, r=16, leg=1, gl=20),
 P("BRASS LEAD", LEAD, saw=100, sqr=40, cut=40, res=10, env=75, a=12, d=24, s=70, r=12, poly=1),
 P("SQUARE LEAD", LEAD, sqr=100, cut=70, res=5, env=40, d=30, s=80, r=14, ch=1, rv=(1, 30, 12)),
 P("ARP PLUCK", ARP, saw=100, sqr=40, cut=36, res=30, env=75, d=16, s=0, r=12, poly=1, dl=(1, 12, 12, 35, 25)),
 P("ARP SEQ", ARP, sqr=100, sub=30, cut=30, res=45, env=80, d=12, s=0, r=8, ft=LP24, dl=(1, 15, 15, 40, 25)),
 P("SUPER SAW", SYNTH, saw=100, cut=70, res=5, env=50, a=2, d=40, s=80, r=20, poly=2, det=70, ch=1, rv=(2, 40, 20)),
 P("POLY SYNTH", SYNTH, saw=80, sqr=40, cut=52, res=12, env=58, a=3, d=36, s=60, r=18, poly=1, ch=1),
 P("WARM KEYS", PLUCK, saw=40, sqr=60, cut=48, res=5, env=55, d=30, s=20, r=22, poly=1, ch=1),
 P("PLUCK", PLUCK, saw=100, cut=34, res=20, env=80, d=14, s=0, r=14, poly=1),
 P("MARIMBA", PLUCK, sqr=100, sub=30, cut=30, res=40, env=85, d=12, s=0, r=10, poly=1),
 P("KOTO", PLUCK, saw=80, cut=38, res=35, env=82, d=18, s=0, r=16, poly=1, dl=(1, 9, 12, 30, 20)),
 P("BELL KEY", PLUCK, sqr=80, cut=80, res=50, env=50, d=32, s=0, r=30, ft=BP12, poly=1, rv=(1, 40, 25)),
 P("WARM PAD", PAD, saw=100, sqr=50, cut=44, res=8, env=58, a=40, d=50, s=85, r=45, poly=1, ch=1, rv=(2, 55, 30)),
 P("STRING PAD", PAD, saw=100, cut=50, res=5, env=55, a=38, d=45, s=85, r=42, poly=1, ch=1, rv=(2, 50, 25)),
 P("PWM PAD", PAD, sqr=100, saw=20, cut=48, res=10, env=55, a=35, d=45, s=80, r=40, pwm=55, psrc=1, lrate=28, poly=1, ch=1, rv=(2, 50, 28)),
 P("AIR PAD", PAD, saw=40, noi=25, cut=55, res=15, env=50, a=55, d=50, s=85, r=55, ft=BP12, poly=1, rv=(2, 70, 40)),
 P("DARK PAD", PAD, saw=100, sub=40, cut=36, res=15, env=60, a=45, d=55, s=80, r=50, ft=LP24, poly=1, dl=(1, 9, 12, 35, 20), rv=(2, 60, 30)),
 P("RISER", MISC, noi=100, saw=30, cut=20, res=55, env=95, a=70, d=60, s=100, r=40, ft=LP24, rv=(2, 55, 30)),
 P("SH NOISE", MISC, noi=100, cut=52, res=20, env=70, d=20, s=0, r=14),
]
assert len(S) <= 31, len(S)
OB = [
 P("ACID SQUEAL", BASS, saw=100, cut=36, res=70, env=78, d=22, s=10, r=10, ft=LP24, leg=1, gl=18),
 P("SUB THUMP", BASS, saw=30, sub=100, cut=34, res=0, env=58, d=20, s=60, r=12, ft=LP24),
 P("SH BASS", BASS, saw=80, sqr=50, sub=60, cut=40, res=25, env=70, d=25, s=40, r=10, pwm=30, psrc=1, lrate=45),
 P("FAT UNISON", BASS, saw=100, sub=40, cut=45, res=15, env=65, d=30, s=50, r=12, ft=LP24, poly=2, det=40),
 P("ROLLER", BASS, saw=70, sqr=40, sub=50, cut=38, res=30, env=70, d=14, s=0, r=8, ft=LP18),
 P("WOBBLE", BASS, saw=100, sub=50, cut=40, res=40, env=50, d=30, s=70, r=12, lflt=45, lrate=60, ft=LP24),
 P("PULSE BASS", BASS, sqr=100, sub=40, cut=42, res=10, env=55, d=22, s=50, r=10, pwm=40, psrc=1, lrate=40),
 P("DEEP MONO", BASS, saw=60, sqr=40, sub=80, cut=30, res=5, env=50, d=30, s=80, r=14, ft=LP24, leg=1, gl=12),
 P("MIN SUB", BASS, saw=0, sub=100, cut=28, res=0, env=50, d=22, s=0, r=10, ft=LP24),
 P("LONG SUB", BASS, saw=15, sub=100, cut=28, res=0, env=50, d=30, s=85, r=16, ft=LP24, leg=1, gl=10),
 P("DUB BASS", BASS, saw=60, sqr=30, sub=70, cut=34, res=20, env=65, d=22, s=30, r=12, ft=LP24, dl=(1, 9, 12, 45, 25)),
 P("ROLLING", BASS, saw=80, sub=60, cut=32, res=25, env=70, d=14, s=0, r=8, ft=LP24),
]

M = [
 P("SUNSET PAD", PAD, saw=70, sqr=50, sub=30, cut=40, res=10, env=55, a=55, d=60, s=85, r=65, ft=LP24, poly=1, ch=1, dl=(1, 9, 9, 45, 30), rv=(2, 75, 45)),
 P("TAPE PAD", PAD, saw=100, sqr=60, cut=34, res=5, env=52, a=40, d=55, s=85, r=60, ft=LP24, poly=1, ch=1, lpit=4, lrate=25, lflt=10, dl=(1, 12, 12, 50, 30), rv=(1, 55, 35), ds=(1, 30, 25)),
 P("PLUCK LEAD", LEAD, saw=80, sqr=40, cut=44, res=30, env=78, d=16, s=0, r=14, poly=1, ch=1, dl=(1, 12, 12, 45, 35), rv=(1, 35, 20)),
 P("LIQUID PAD", PAD, saw=60, sqr=40, cut=50, res=12, env=55, a=45, d=55, s=85, r=60, poly=1, ch=1, dl=(1, 15, 15, 35, 20), rv=(2, 70, 40)),
 P("DUB STAB", PLUCK, saw=70, sqr=30, cut=40, res=25, env=70, d=18, s=0, r=14, poly=1, dl=(1, 9, 12, 55, 40), rv=(1, 30, 15)),
 P("MIN BLIP", PLUCK, saw=0, sqr=100, cut=46, res=30, env=80, d=8, s=0, r=6, dl=(1, 12, 15, 40, 25)),
 P("TECH CHORD", SYNTH, saw=100, sqr=30, cut=44, res=25, env=65, d=20, s=0, r=12, poly=1, ft=LP24, dl=(1, 9, 12, 50, 40), rv=(1, 35, 18)),
 P("SOFT PLUCK", PLUCK, saw=40, sqr=60, cut=38, res=15, env=60, d=14, s=0, r=18, poly=1, dl=(1, 12, 12, 35, 25)),
 P("HAZE PAD", PAD, saw=60, sqr=40, cut=40, res=10, env=52, a=45, d=50, s=85, r=55, ft=LP24, poly=1, ch=1, rv=(2, 65, 38)),
 P("GLASS PAD", PAD, saw=0, sqr=100, cut=52, res=20, env=52, a=42, d=50, s=80, r=50, poly=1, pwm=50, psrc=1, lrate=20, rv=(2, 70, 40)),
 P("CLICK", MISC, saw=0, noi=55, cut=72, res=45, env=60, d=3, s=0, r=3, ft=BP12),
 P("HAT NOISE", MISC, saw=0, noi=100, cut=78, res=20, env=50, d=6, s=0, r=4, ft=HP24),
 P("AIR TEXTURE", MISC, saw=0, noi=100, cut=58, res=35, env=60, a=60, d=55, s=90, r=55, ft=BP12, rv=(2, 70, 45)),
]
assert len(M) <= 32
def chk(d):
    for k in ('saw','sqr','sub','noi','cut','res','mix','env','a','d','s','r','lrate','lflt','lpit','pwm','pw','gl','det'): assert 0 <= d[k] <= 100, (d['name'], k)
    assert len(d['name']) <= 16
    return d
def emit(name, n, lst):
    o = ["#define N%s %d" % (name, len(lst)), "static const Fact %s[N%s] = {" % (name, name)]
    for d in map(chk, lst):
        v = [d['tag'], '{%d,%d,%d,%d}' % (d['saw'], d['sqr'], d['sub'], d['noi']), d['cut'], d['res'], d['mix'], d['env'],
             '{%d,%d,%d,%d}' % (d['a'], d['d'], d['s'], d['r']), d['trg'], d['ag'], d['lrate'], d['lwave'], d['lsync'], d['lmode'], d['lflt'], d['lpit'],
             d['pwm'], d['psrc'], d['subo'], d['pw'], d['ft'], d['poly'], d['leg'], d['gl'], d['det'],
             '{%d,%d,%d,%d,%d}' % d['dl'], '{%d,%d,%d}' % d['rv'], d['ch'], '{%d,%d,%d}' % d['ds']]
        o.append('    {"%s", %s},' % (d['name'], ', '.join(str(x) for x in v)))
    o.append("};")
    return o
out = ["/* factory.h: written by tools/make_factory.py; do not edit by hand. */", "#define NFACT %d" % len(S),
       "typedef struct { const char *name; uint8_t tag, lv[4], cut, res, mix, env, adsr[4], trg, ag, lrate, lwave, lsync, lmode, lflt, lpit, pwm, psrc, subo, pw, ft, poly, leg, gl, det, dl[5], rv[3], ch, ds[3]; } Fact;",
       "static const Fact FACT[NFACT] = {"]
for d in map(chk, S):
    v = [d['tag'], '{%d,%d,%d,%d}' % (d['saw'], d['sqr'], d['sub'], d['noi']), d['cut'], d['res'], d['mix'], d['env'],
         '{%d,%d,%d,%d}' % (d['a'], d['d'], d['s'], d['r']), d['trg'], d['ag'], d['lrate'], d['lwave'], d['lsync'], d['lmode'], d['lflt'], d['lpit'],
         d['pwm'], d['psrc'], d['subo'], d['pw'], d['ft'], d['poly'], d['leg'], d['gl'], d['det'],
         '{%d,%d,%d,%d,%d}' % d['dl'], '{%d,%d,%d}' % d['rv'], d['ch'], '{%d,%d,%d}' % d['ds']]
    out.append('    {"%s", %s},' % (d['name'], ', '.join(str(x) for x in v)))
out.append("};")
out += emit('FACT2', 0, M)
out += emit('FACTOLD', 0, OB)
open(sys.argv[1] if len(sys.argv) > 1 else 'factory.h', 'w').write('\n'.join(out) + '\n')
print(len(S), 'sounds')
