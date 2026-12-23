#!/usr/bin/env python3
"""Builds the factory bank from the two hand-written tables next to this file.

The tables hold original parameter choices made from the preset descriptions in the
published PCM 90 / Dual Rvb guides. No parameter data was taken from the hardware.
Usage: python3 Tools/make_presets.py      (writes Presets/ and Source/Core/FactoryPresets.cpp)
"""
import math, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ALG = {'CH':'Concert Hall','RH':'Random Hall','PL':'Rich Plate','AM':'Ambience','CR':'Chamber/Room','CC':'Chamber/Chamber','C>R':'Chamber>Room2',
       'CI':'Chamber/Inverse','II':'Inverse/Inverse','IR':'Inverse/Room2','RR':'Room2/Room2','I>C':'Inverse>Chamber','R>C':'Room2>Chamber','I>R':'Inverse>Room2','MX':'Matrix Chamber'}
BANK = {'L0':('Big Lush','Halls Plates Ambient Modulated'),'P0':('Halls','Orchestral Vocal Live_Sound Instrument Custom'),'P1':('Rooms','Instrument Vocal Live_Sound Drums/Perc Custom'),
        'P2':('Plates','Instrument Vocal Live_Sound Drums/Perc Custom'),'P3':('Post','Indoor_Small Indoor_Large Outdoor Spatial Custom'),
        'P4':('Splits','Mono Stereo Live_Sound Instrument Custom'),'X0':('Dual Studio','Environments Instruments Vocal Drums/Perc Custom'),
        'X1':('Dual Live','Acoustic Electric Vocal Drums/Perc Custom'),'X2':('Dual Post','Small_Spaces Medium_Spaces Large_Spaces Cool_Places Custom'),
        'X3':('Surround','Small_Spaces Large_Spaces Unnatural_FX Custom Clean_Slate')}
MAX = dict(MidRt=63,Size=144,RtHC=48,HighCut=15,Shape=255,Spread=255,PreDelay=465,LowRt=9,Diffusion=100,OutLvl=15,InLvl=15,RvbOut=15,Spin=50,Duration=112,LowSlope=32,MidSlope=32,Crossover=60)
TONE = {'dull':(1.2,2.2,1.0),'dark':(2.3,4.6,1.5),'warm':(3.6,7.5,1.2),'neu':(5.5,11,1.0),'bri':(9,16,1.0),'vbri':(14,None,.8)}
LOW = [.2,.4,.6,.8,1,1.2,1.5,2,3,4]
clamp = lambda x, a, b: max(a, min(b, x))
logscale = lambda f, n: n if f is None else clamp(n * math.log(f * 1000 / 100) / math.log(200), 0, n)
fbk = lambda pct: 15 + 15 * pct / 97.0
hz2raw = lambda h: clamp(100 * h, 0, 1000)
# The tables use one simple level scale, 3 dB per step (15 = 0 dB); these convert it to the hardware ranges.
old_db = lambda x: -3.0 * (15 - x)
def outlvl(x): return 0 if x <= 0 or old_db(x) < -24 else 1 + (24 + old_db(x)) * 14 / 24
def inlvl(x): return 0 if x <= 0 or old_db(x) < -13 else clamp(1 + (7.2 + old_db(x)) * 14 / 12.2, 1, 15)
def rvblvl(x): return 0 if x <= 0 or old_db(x) < -24 else 25 + old_db(x)
SINGLE = ('CH', 'RH', 'PL', 'AM')
dropped = []

class P:
    def __init__(s): s.v, s.beat, s.patch, s.fixed, s.labels, s.desc, s.side = {}, {}, [], set(), {}, {}, []
    def add(s, src, dst, lo, mid, hi, ref): s.patch.append((src, dst, lo, mid, hi, ref))

def machine(p, u, text, alg):
    names = ALG[alg].replace('>', '/').split('/')
    kind = names[0 if u == 'A' else -1]
    if alg == 'MX': kind = 'Chamber' if u == 'A' else 'Surround'
    d = {}; v = {}
    for t in text.split():
        num = lambda k: float(re.fullmatch(k + r'(-?[\d.]+)', t).group(1)) if re.fullmatch(k + r'(-?[\d.]+)', t) else None
        if t in TONE: hc, cut, lo = TONE[t]; v['RtHC'] = logscale(hc, 48); v['HighCut'] = logscale(cut, 15); d['lo'] = lo; d['tone'] = t; continue
        if t == 'hcF': v['RtHC'] = 48; continue
        if t == 'cutF': v['HighCut'] = 15; continue
        m = re.fullmatch(r'(eb|rb|e|r)([\d.]+)/([\d.]+)/(-?[\d.]+)', t)
        if m:
            k, a, b, c = m.group(1), *map(float, m.groups()[1:])
            if alg in SINGLE and (alg == 'AM' or alg != 'PL' and k[0] == 'e'):
                p.side.append((k, a, b, c)); continue             # placed by finish_single()
            if kind in ('Room', 'Room2') and k[0] == 'r': dropped.append(f'{t} ({kind} has no reflections)'); continue
            row = 'Echo' if k[0] == 'e' else 'Reflect'
            ms = [x * 500 if k[-1] == 'b' else x for x in (a, b)]
            for side, x, bt in zip('LR', ms, (a, b)):
                v[f'{row}.Dly{side}'] = clamp(x / 2, 0, 400 if kind == 'Inverse' else 600)
                if k[-1] == 'b' and bt > 0: p.beat[f'{u}.{row}.Dly{side}'] = bt
                v[f'{row}.Fbk{side}' if row == 'Echo' else f'{row}.Lvl{side}'] = fbk(c) if row == 'Echo' else c
            if row == 'Echo' and c == 0: pass
            continue
        for k, f in (('dur', lambda x: ('Duration', (x - 20) * 112 / 980)), ('spin', lambda x: ('Spin', x)), ('rate', lambda x: ('Rate', x)), ('rng', lambda x: ('Range', x)),
                     ('rvb', lambda x: ('RvbOut', x)), ('out', lambda x: ('OutLvl', outlvl(x))), ('cut', lambda x: ('HighCut', logscale(x, 15))), ('hc', lambda x: ('RtHC', logscale(x, 48))),
                     ('sh', lambda x: ('Shape', x * 2.55)), ('sp', lambda x: ('Spread', x * 2.55)), ('pd', lambda x: ('PreDelay', x * .465)), ('ls', lambda x: ('LowSlope', 16 + x)),
                     ('ms', lambda x: ('MidSlope', 16 + x)), ('x', lambda x: ('Crossover', 7.5 * math.log2(x / 50))), ('d', lambda x: ('Diffusion', x))):
            x = num(k)
            if x is not None: n, y = f(x); v[n] = y; break
        else:
            if (x := num('sl')) is not None: v['LowSlope'] = v['MidSlope'] = 16 + x
            elif (x := num('lo')) is not None: d['lo'] = x
            elif (x := num('rt')) is not None: d['rt'] = x
            elif (x := num('s')) is not None: d['s'] = x; v['Size'] = (x - 4) * 2
            elif t.startswith('route'): p.v['InRouting'] = int(t[5:]); p.fixed.add('route')
            else: raise ValueError(f'token {t!r}')
    if 'dur' in text and kind == 'Inverse': d['dur'] = v['Duration'] * 980 / 112 + 20
    if 'RvbOut' in v:
        if alg in SINGLE: p.v['RvbOutLvl'] = rvblvl(v.pop('RvbOut'))
        elif kind == 'Room':                                       # no Rvb Out here: keep the echoes, make the tank tiny
            v.pop('RvbOut'); d['rt'] = .06; d['s'] = 4; v['Size'] = 0; v['Diffusion'] = 25; d['delayonly'] = True
        else: v['RvbOut'] = outlvl(v['RvbOut'])
    if kind == 'Ambience':
        v['MidRt'] = 63 * math.log(max(d.get('rt', .5), .05) / .05) / math.log(200)
        for k in ('RtHC', 'LowRt', 'Shape', 'Spread', 'Crossover', 'Link'): v.pop(k, None)
    elif kind == 'Rich Plate':
        p.v['Attack'] = 100 - v.pop('Shape', 50) / 2.55
    if kind == 'Concert Hall' and 'Spin' in v: p.v['Chorus'] = v.pop('Spin')
    if kind in ('Random Hall', 'Ambience'): p.v['Wander'] = clamp(d.get('s', 34) * .26, 1, 10) * 5
    if kind not in ('Inverse', 'Ambience') and 'rt' in d:
        s = d.get('s', 34.0); rt = d['rt']
        link = rt < .30; v['Link'] = int(link)                   # short tails need Link, which scales time with size
        v['MidRt'] = 63 * math.log((rt * 38 / s if link else rt) / .292) / math.log(32.49 / .292)
        if v['MidRt'] < 0: v['MidRt'] = 0
        if 'lo' in d:
            i = max(j for j in range(10) if LOW[j] <= d['lo']); v['LowRt'] = i + (0 if i == 9 else (d['lo'] - LOW[i]) / (LOW[i + 1] - LOW[i]))
    skip = {'Inverse': ('Size','Spread','Spin','Link','MidRt','LowRt','RvbOut','Echo.'), 'Room2': ('Reflect.',), 'Room': ('Reflect.',), 'Surround': ('RvbOut','Echo.','Reflect.')}.get(kind, ())
    for k, x in v.items():
        if any(k.startswith(q) for q in skip):
            if k in ('Size','Spread'): continue
            sys.exit(f'{u}.{k} is not available in {kind}: {text}')
        p.v[f'{u}.{k}'] = clamp(x, 0, MAX.get(k, 1e9))
    p.desc[u] = (kind, d)

def finish_single(p, alg):
    """Puts the remaining delay voices where the algorithm has them."""
    for k, a, b, c in p.side:
        beat = k.endswith('b'); ms = [x * 500 if beat else x for x in (a, b)]
        if alg in ('RH', 'PL') and k[0] in 'ey':
            for s_, x, bt in zip('LR', ms, (a, b)):
                p.v['Delay.Dly' + s_] = clamp(x / 2, 0, 600)
                if beat: p.beat['Delay.Dly' + s_] = bt
                if k[0] == 'e': p.v['Delay.Fbk' + s_] = c; p.v.setdefault('Delay.Lvl' + s_, 10)
                else: p.v['Delay.Lvl' + s_] = c
        elif alg == 'CH' and k[0] in 'ey':
            if 'A.Reflect.LvlL' in p.v: dropped.append(f'{k}{a:g}/{b:g} (Concert Hall has no feedback delay)'); continue
            for s_, x, bt in zip('LR', ms, (a, b)):
                p.v['A.Reflect.Dly' + s_] = clamp(x / 2, 0, 600); p.v['A.Reflect.Lvl' + s_] = c if k[0] == 'y' else 11
                if beat: p.beat['A.Reflect.Dly' + s_] = bt
        elif alg == 'AM' and k[0] == 'y':
            p.v['DryDly'] = clamp((ms[0] + ms[1]) / 2 * .465, 0, 465); p.v['DryDlyMix'] = 100 * 2 / math.pi * math.atan(10 ** (old_db(c) / 20))
            if beat: p.beat['DryDly'] = (a + b) / 2
        else: dropped.append(f'{k}{a:g}/{b:g} on {alg}')

def extras(p, text, alg):
    for t in text.split():
        k, _, r = t.partition(':')
        if k == 'set': n, x = r.split('='); p.v[n] = float(x)
        elif m := re.fullmatch(r'(dl|ow|iw|beq|mix|route)(-?[\d.]+)', t):
            n, x = m.group(1), float(m.group(2))
            key, val = {'dl':('DecayLvl', max(1, 25 + x)),'ow':('OutWidth', x),'iw':('InWidth', x),'beq':('SpEQ.Gain', min(60, 5 * x)),'mix':('Mix', x),'route':('InRouting', x)}[n]
            if n == 'dl' and alg != 'AM' or n == 'beq' and alg != 'CH' or n == 'iw' and alg == 'RH' or n in ('ow', 'iw') and alg not in SINGLE: dropped.append(f'{t} on {alg}'); continue
            p.v[key] = val
            if n == 'beq': p.v['SpEQ.BassBoost'] = round(x * .3)
            if n == 'route': p.fixed.add('route')
        elif m := re.fullmatch(r'(yb?)([\d.]+)/([\d.]+)/([\d.]+)', t):
            if alg not in SINGLE:                                  # Chamber/Room: reflections of the Chamber
                for s_, x in zip('LR', map(float, m.groups()[1:3])):
                    p.v['A.Reflect.Dly' + s_] = clamp(x * 250 if m.group(1) == 'yb' else x / 2, 0, 600); p.v['A.Reflect.Lvl' + s_] = float(m.group(4))
                    if m.group(1) == 'yb': p.beat['A.Reflect.Dly' + s_] = x
            else: p.side.append((m.group(1), *map(float, m.groups()[1:])))
        elif k in ('lfo1','lfo2'):
            rate, *rest = r.split(':'); n = k.upper()
            if rate[0] == 'b': b = float(rate[1:]); p.beat[n + '.Rate'] = b; p.v[n + '.Rate'] = hz2raw(2 / b)
            else: p.v[n + '.Rate'] = hz2raw(float(rate))
            if rest: p.v[n + '.Shape'] = int(rest[0])
        elif k in ('sw1','sw2'):
            rate, *rest = r.split(':'); n = k.capitalize()
            if rate[0] == 'b': b = float(rate[1:]); p.beat[n + '.Rate'] = b; p.v[n + '.Rate'] = hz2raw(2 / b)
            else: p.v[n + '.Rate'] = hz2raw(float(rate))
            if rest: p.v[n + '.PWidth'] = float(rest[0]) - 1
            p.v[n + '.Mode'] = 1
            if len(rest) > 1: p.v[n + '.TSrc'] = SRC.index('MonoLvl'); p.v[n + '.TLvl'] = 90
        elif k == 'ar':
            a, b = map(float, r.split(':')); p.v['AR.Attack'], p.v['AR.Release'] = (500 * math.sqrt(x / 10000) for x in (a, b)); p.v['AR.Mode'] = 2
        elif k in ('comp','exp'):
            if alg != 'CH': dropped.append(f'{t} on {alg}'); continue
            th, ra = map(float, r.split(':')); n = k.capitalize(); p.v[n + '.Ratio'] = clamp((ra - 1) * 2, 0, 20)
            p.v[n + '.Thresh'] = 60 + (min(th + 20, -8) if n == 'Comp' else th); p.v[n + '.Gain'] = 18 if n == 'Comp' else 60
        elif k == 'p':
            m = re.fullmatch(r'(\w+)>([\w.]+):(-?[\d.]+),(-?[\d.]+),(-?[\d.]+)', r); src, dst = m.group(1), m.group(2); lo, mid, hi = map(float, m.groups()[2:])
            conv = outlvl if dst.endswith('.OutLvl') else inlvl if dst.endswith('.InLvl') else None
            if conv: lo, mid, hi = map(conv, (lo, mid, hi))
            if src in ('LFO1','LFO2') or src[:-1] in ('Sine', 'Cosine', 'Square', 'Sawtooth', 'Pulse', 'Triangle', 'Random'): ref, base = .5, mid
            elif src == 'Tempo': ref = 80 / 360; base = lo + (mid - lo) * 2 * ref
            else: ref, base = 0, lo
            p.v[dst] = base; p.fixed.add(dst); p.add(src, dst, lo, mid, hi, ref)
        else: raise ValueError(f'extra {t!r}')

def macro(p, src, spec, units, alg):
    names, _, label = spec.partition(':')
    get = lambda k, d=0: p.v.get(k, d)
    def around(k, down, up, mx, d=0):
        b = get(k, d); p.add(src, k, clamp(b - down, 0, mx), b, clamp(b + up, 0, mx), .5)
    single = alg in SINGLE
    remap = {'AM': dict(Live='HighCut', RtHC='HighCut', Shape='DecayLvl', Spread='Size', LowRt='DecayLvl', Fbk='DecayLvl', Refl='DryLvl', ReflDly='DryDly', EchoDly='DryDly', Contour='HighCut'),
             'PL': dict(Shape='AttackRev', DecayLvl='RvbOut'), 'RH': dict(EchoDly='DryDly', DecayLvl='RvbOut'),
             'CH': dict(DryLvl='Refl', DryDly='ReflDly', EchoDly='ReflDly', Fbk='Refl', Spin='Chorus', DecayLvl='RvbOut'), 'CR': dict(DryLvl='Refl', DryDly='ReflDly')}.get(alg, {})
    done = set()
    for n in names.split('+'):
        n, _, only = n.partition('@'); neg = n.endswith('-'); n = n.rstrip('-'); n = remap.get(n, n)
        if n in done: continue
        done.add(n); us = [only] if only else units
        start = len(p.patch)
        for u in us:
            kind = p.desc[u][0]; inv = kind == 'Inverse'; q = u + '.'
            if n in ('Decay','DecayRev'):
                if inv: around(q+'Duration', 25, 40, 112, 25)
                else: around(q+'MidRt', 14, 16, 63, 26)
            elif n == 'DecayFull': p.add(src, q+'MidRt', 0, get(q+'MidRt'), 63, .5)
            elif n == 'Size': around(q+('Duration' if inv else 'Size'), 34, 52, 112 if inv else 144, 60)
            elif n == 'Live': around(q+'RtHC', 18, 14, 48, 36); around(q+'HighCut', 4, 4, 15, 13.3)
            elif n == 'HighCut': around(q+'HighCut', 8, 8, 15, 13.3)
            elif n == 'RtHC': around(q+'RtHC', 22, 16, 48, 36)
            elif n == 'LowRt': (None if inv else around(q+'LowRt', 5, 5, 9, 4))
            elif n in ('PreDelay','Pre'): around(q+'PreDelay', 60, 80, 465, 10)
            elif n == 'Diff': around(q+'Diffusion', 80, 60, 100, 80)
            elif n == 'Shape': around(q+'Shape', 130, 130, 255, 70)
            elif n == 'Spread': around(q+'Spread', 130, 130, 255, 80)
            elif n == 'Spin': around(q+'Spin', 40, 40, 50, 24)
            elif n == 'Xover': around(q+'Crossover', 14, 14, 60, 25)
            elif n == 'Refl' and kind not in ('Room','Room2','Surround'): p.v[q+'Reflect.MstrLvl'] = 60; p.add(src, q+'Reflect.MstrLvl', 0, 60, 100, .5)
            elif n == 'ReflDly' and kind not in ('Room','Room2','Surround'): around(q+'Reflect.MstrDly', 70, 90, 200, 100)
            elif n == 'EchoDly' and kind not in ('Inverse','Surround','Random Hall','Concert Hall','Ambience'): around(q+'Echo.MstrDly', 70, 90, 200, 100)
            elif n in ('Fbk',) and kind not in ('Inverse','Surround','Random Hall'): p.v[q+'Echo.MstrFbk'] = 75; p.add(src, q+'Echo.MstrFbk', 0, 75, 100, .5)
            elif n in ('EchoFbk','FbkUp') and kind not in ('Inverse','Surround'):
                b = get(q+'Echo.FbkL', 15); [p.add(src, q+'Echo.Fbk'+s, 15, b, 28, .5) for s in 'LR']
            elif n == 'RvbOut' and single: b = min(get('RvbOutLvl', 25), 19); p.v['RvbOutLvl'] = b; p.add(src, 'RvbOutLvl', 0, b, 25, .5)
            elif n == 'Fbk' and alg == 'RH': p.v['Delay.MstrFbk'] = 75; p.add(src, 'Delay.MstrFbk', 0, 75, 100, .5)
            elif n == 'RvbOut' and kind not in ('Room2','Inverse','Surround'): b = min(get(q+'RvbOut', 15), 10.8); p.v[q+'RvbOut'] = b; p.add(src, q+'RvbOut', 0, b, 15, .5)
            elif n in ('Out','In'): b = min(get(q+n+'Lvl', 15), 10.8 if n == 'Out' else 9.26); p.v[q+n+'Lvl'] = get(q+n+'Lvl', 15) if q+n+'Lvl' in p.fixed else b; p.add(src, q+n+'Lvl', 0, b, 15 if n == 'Out' else 13, .5)
            elif n == 'Duration': (around(q+'Duration', 45, 60, 112, 25) if inv else None)
            elif n == 'Slope': (around(q+'LowSlope', 10, 10, 32, 16), around(q+'MidSlope', 10, 10, 32, 16))
            elif n == 'LowSlope': (around(q+'LowSlope', 8, 8, 32, 16) if inv else None)
            elif n == 'Infinite': p.add(src, q+'Infinite', 0, 0, 1, .5)
        if n in ('Blend','Fade') and set(units) == {'A','B'}:
            for q, c in (('A', (15, 11.5, 0)), ('B', (0, 11.5, 15))):
                if neg: c = c[::-1]
                if n == 'Fade': c = (15, 15, 8) if q == 'A' else (0, 9, 15)
                if q+'.OutLvl' not in p.fixed: p.v[q+'.OutLvl'] = c[1]
                p.add(src, q+'.OutLvl', *c, .5)
        elif n == 'FbkX': p.v['A.Echo.MstrFbk'] = p.v['B.Echo.MstrFbk'] = 60; p.add(src, 'A.Echo.MstrFbk', 100, 60, 10, .5); p.add(src, 'B.Echo.MstrFbk', 10, 60, 100, .5)
        elif n in ('Width','InOutWidth'):
            b = get('OutWidth', 45); p.add(src, 'OutWidth', 0, b, b + 45, .5)
            if n == 'InOutWidth' and alg != 'RH': b = get('InWidth', 45); p.add(src, 'InWidth', 90, b, 0, .5)
        elif n == 'DecayLvl': b = min(get('DecayLvl', 25), 21); p.v['DecayLvl'] = b; p.add(src, 'DecayLvl', 0, b, 25, .5)
        elif n == 'AttackRev': b = get('Attack', 80); p.add(src, 'Attack', 100, b, 0, .5)
        elif n == 'Chorus': around('Chorus', 40, 40, 50, 18)
        elif n == 'DryLvl' and alg == 'AM': b = clamp(get('DryDlyMix', 0), 15, 70); p.v['DryDlyMix'] = b; p.add(src, 'DryDlyMix', 0, b, 100, .5)
        elif n == 'DryLvl': p.v['Delay.MstrLvl'] = 60; p.add(src, 'Delay.MstrLvl', 0, 60, 100, .5)
        elif n == 'DryDly' and alg == 'AM': around('DryDly', 100, 150, 465, 0)
        elif n == 'DryDly': p.add(src, 'Delay.MstrDly', 20, 100, 200, .5)
        elif n == 'DryPan': p.add(src, 'Delay.LvlL', 14, get('Delay.LvlL'), 0, .5); p.add(src, 'Delay.LvlR', 0, get('Delay.LvlR'), 14, .5)
        elif n == 'LFO1': b = get('LFO1.Rate', 60); p.add(src, 'LFO1.Rate', b * .1, b, min(1000, b * 5), .5)
        elif n == 'LFO2': b = get('LFO2.Rate', 100); p.add(src, 'LFO2.Rate', b * .1, b, min(1000, b * 5), .5)
        elif n == 'LFO1Depth': p.v['LFO1.Depth'] = 70; p.add(src, 'LFO1.Depth', 0, 70, 100, .5)
        elif n == 'SwRate': b = get('Sw1.Rate'); p.add(src, 'Sw1.Rate', b * .15, b, min(1000, b * 5), .5)
        elif n == 'SwPW': around('Sw1.PWidth', 40, 40, 98, 49)
        elif n == 'Tempo': p.add(src, 'Tempo', 60, 120, 200, .5)
        elif n == 'Release': around('AR.Release', 60, 110, 500, 113); (around('Exp.Thresh', 14, 14, 60) if 'Exp.Thresh' in p.v else None)
        elif n == 'Comp': around('Comp.Ratio', 18, 10, 20)
        elif n == 'CompExp': p.add(src, 'Comp.Ratio', 18, get('Comp.Ratio'), 0, .5); p.add(src, 'Exp.Ratio', 0, get('Exp.Ratio'), 14, .5)
        elif n == 'Contour':
            for u in us: around(u+'.LowRt', 4, 4, 9, 4); around(u+'.RtHC', 10, 10, 48, 36)
        elif n == 'Mix': around('Mix', 30, 70, 100, 30)
        elif n == 'InvDelay':
            for s in 'LR': p.v['A.Reflect.Dly'+s] = 375; p.add(src, 'A.Reflect.Dly'+s, 250, 375, 500, .5)
            p.v['B.Duration'] = (750 - 20) * 112 / 980; p.add(src, 'B.Duration', *[(x - 20) * 112 / 980 for x in (500, 750, 1000)], .5)
        if len(p.patch) == start: dropped.append(f'macro {n} in {spec}')
        if neg and n != 'Blend':
            p.patch[start:] = [(a, b, h, m, l, r) for a, b, l, m, h, r in p.patch[start:]]
    pretty = {'HighCut':'High Cut','RtHC':'Rt HC','PreDelay':'Pre Delay','DecayLvl':'Decay Lvl','Diff':'Diffusion','Live':'Liveness','Width':'Out Width'}
    if not any(x[0] == src for x in p.patch): sys.exit(f'{spec}: nothing to control on {alg}')
    first = names.split('+')[0].split('@')[0].rstrip('-')
    p.labels[src] = label or pretty.get(first, first)

def describe(p):
    out = []
    for u in ('A','B'):
        if u not in p.desc or p.v.get(u+'.OutLvl', 15) == 0 and not any(x[1] == u+'.OutLvl' for x in p.patch): continue
        kind, d = p.desc[u]; tone = {'dull':'dull','dark':'dark','warm':'warm','neu':'neutral','bri':'bright','vbri':'very bright'}.get(d.get('tone'), 'neutral')
        t = f"{tone} {kind.lower()}"
        t += f", {d['dur']:.0f} ms" if 'dur' in d else f", {d['s']:.0f} m, {d.get('rt', 0):.2g} s" if 's' in d else ''
        if d.get('delayonly') or p.v.get(u+'.RvbOut', 15) == 0 or p.v.get('RvbOutLvl', 25) == 0: t = 'delay lines only'
        elif u+'.Echo.FbkL' in p.v or p.v.get('Delay.FbkL') or p.v.get('Delay.LvlL'): t += ', echoes'
        elif u+'.Reflect.LvlL' in p.v: t += ', reflections'
        out.append((u + ': ' if len(p.desc) > 1 else '') + t)
    if p.beat: out.append('tempo-locked')
    return '; '.join(out) + '.'

def build(rows, dual):
    kw = {}
    res = []
    for line in rows:
        f = line.rstrip('\n').split('|')
        if dual:
            ref, name, alg, a, b, *r = f; ex = r[0] if len(r) == 2 else ''; mac = r[-1]
        else:
            ref, name, alg, ab, col5, mac = f; assert ref[0] == 'L' or alg == next(CODE[k] for k in CODE if k in KEYS[ref]), ref; a = ab; b, _, ex = (col5.partition(';') if alg == 'CR' else ('', '', col5))
            if alg != 'CR': ex = col5
        p = P(); machine(p, 'A', a, alg)
        if b: machine(p, 'B', b, alg)
        extras(p, ex, alg); finish_single(p, alg); units = ['A','B'] if b else ['A']
        if mac != '-':
            for part in mac.split(';'):
                m = re.fullmatch(r'C([1-4])=(.*)', part)
                macro(p, 'Custom' + m.group(1) if m else 'Adjust', m.group(2) if m else part, units, alg)
        for x in dropped: notes.append(f'{ref} {name}: {x}')
        dropped.clear()
        bank, rows_ = BANK[ref[:2]]; row = int(ref[3]); cat = rows_.split()[row].replace('_', ' ')
        words = [bank, cat] + ([] if dual else KEYS[ref]) + [d.get('tone', '') for _, d in p.desc.values()]
        sz = p.desc['A'][1].get('s', 0); words.append('Small' if 0 < sz < 13 else 'Large' if sz > 40 else 'Medium' if sz else 'Gated')
        words = [{'vbri':'Bright','bri':'Bright','neu':'Natural','dark':'Dark','warm':'Warm','dull':'Dark'}.get(w, w) for w in words]
        if p.beat: words.append('Tempo')
        if dual:
            words += KEYS.get((ref), [])
            if 'route' not in p.fixed: p.v['InRouting'] = 0 if 'Mono' in KEYS.get(ref, []) and '>' not in alg else 2
        o = ['[preset]', 'name=' + name, 'ref=' + ref, 'bank=' + bank, 'category=' + cat, 'keywords=' + ', '.join(dict.fromkeys(w for w in words if w)), 'desc=' + describe(p),
             'adjust=' + p.labels.get('Adjust', 'ADJUST')]
        o += [f'custom{i}={p.labels[f"Custom{i}"]}' for i in range(1, 5) if f'Custom{i}' in p.labels]
        o.append('algorithm=' + ALG[alg])
        fmt = lambda x: f'{x:.3f}'.rstrip('0').rstrip('.') if x % 1 else str(int(x))
        o += [f'{k}={fmt(x)}' for k, x in p.v.items()] + [f'beat.{k}={x:g}' for k, x in p.beat.items()]
        if len(p.patch) > 16: sys.exit(f'{ref}: {len(p.patch)} patches')
        o += [f'patch={s}>{d} {fmt(l)} {fmt(m)} {fmt(h)} {r:.4g}' for s, d, l, m, h, r in p.patch]
        res.append('\n'.join(o) + '\n')
    return res

# Keyword assignments printed in the two user guides. For the internal bank they also name the algorithm.
KEYS = {}; notes = []
CODE = {'RandomHall':'RH','Cncrt Hall':'CH','Ambience':'AM','Plate':'PL','Splits':'CR'}
SRC = 'None LFO1 LFO2 EnvL EnvR EnvLR AREnv Latch Sw1 Sw2 Delay SHold Sine1 Cosine1 Square1 Sawtooth1 Pulse1 Triangle1 Random1 Sine2 Cosine2 Square2 Sawtooth2 Pulse2 Triangle2 Random2 Sw1&2 MonoLvl'.split()
for l in (x for n in ('dual_keywords.txt', 'internal_keywords.txt') for x in open(os.path.join(ROOT, 'Tools', n), encoding='utf-8')): r, k = l.rstrip('\n').split('|'); KEYS[r] = k.split(',')

T = os.path.join(ROOT, 'Tools'); read = lambda n: open(os.path.join(T, n), encoding='utf-8').readlines()
lush = read('presets_lush.txt')                                   # original programs, not based on the hardware
for l in lush: KEYS[l[:6]] = ['Lush', 'Long', 'Modulated']
allp = build(read('presets_internal.txt'), False) + build(read('presets_dual.txt'), True)
allp += build([l for l in lush if '>' not in l.split('|')[2]], False) + build([l for l in lush if '>' in l.split('|')[2]], True)
open(os.path.join(ROOT, 'Presets', 'Factory.a90'), 'w', encoding='utf-8', newline='\n').write('# Atrium 90 factory bank. Generated by Tools/make_presets.py.\n' + '\n'.join(allp))
with open(os.path.join(ROOT, 'Source', 'Core', 'FactoryPresets.cpp'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('// Generated by Tools/make_presets.py. Edit the tables in Tools/ instead.\n#include "Preset.h"\n\nnamespace a90\n{\nstatic const char* const kFactory[] {\n')
    for x in allp: f.write('R"a90(' + x + ')a90",\n')
    f.write('};\nconst std::vector<Preset>& factoryPresets()\n{\n    static const std::vector<Preset> v = [] {\n        std::vector<Preset> r;\n        for (const char* t : kFactory) { Preset p; if (parsePreset (t, p)) { p.factory = true; r.push_back (std::move (p)); } }\n        return r;\n    }();\n    return v;\n}\n} // namespace a90\n')
with open(os.path.join(ROOT, 'docs', 'PRESETI.md'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('# Programi\n\nOznaka je mjesto u dokumentaciji čiji je opis poslužio kao polazište. Banka Big Lush (oznake L0) je potpuno nova.\n'); last = None
    for x in allp:
        d = dict(l.split('=', 1) for l in x.strip().split('\n')[1:] if not l.startswith('patch'))
        if d['bank'] != last: last = d['bank']; f.write(f'\n## {last}\n\n| Oznaka | Ime | Algoritam | ADJUST | Opis |\n|---|---|---|---|---|\n')
        f.write(f"| {d['ref']} | {d['name']} | {d['algorithm']} | {d['adjust']} | {d['desc']} |\n")
print(len(allp), 'presets'); print('\n'.join(notes))
