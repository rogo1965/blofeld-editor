# Generates BlofeldDefs.h from Edisyn's Waldorf Blofeld editors (Apache-2.0, Sean Luke).
import re, sys
sys.path.insert(0, '/home/claude/gen')
from extract import extract
D = '/home/claude/ext/edisyn/edisyn/synth/waldorfblofeld/'
choiceArrays = {}
def carr(lst):
    t = tuple(x.strip() for x in lst)
    if t not in choiceArrays: choiceArrays[t] = 'kC%d' % len(choiceArrays)
    return choiceArrays[t]
rows = {'S': [], 'M': []}
def add(model, key, label, tab, sec, kind, enc='Plain', raw=-1, bit=0, width=1, inv=0, mn=0, mx=127, off=0, choices=None):
    if kind == 'Choice': mn, mx = 0, len(choices) - 1
    if kind == 'Bool': mn, mx = 0, 1
    rows[model].append(dict(key=key, label=label.strip(), tab=tab, sec=sec, kind=kind, enc=enc, raw=raw, bit=bit, width=width,
                            inv=inv, mn=mn, mx=mx, off=off, ch=carr(choices) if choices else None, nch=len(choices) if choices else 0))
def num(k):
    m = re.search(r'\d+', k); return m.group(0) if m else ''
def lab(d): return (re.sub(r'\s+\d+\s*$', '', d['label'].strip()) + (' ' + d['extra'] if d.get('extra') else '')).strip()
def params(java):
    src = open(D + java).read()
    m = re.search(r'allParameters\s*=\s*new\s+String\[[^\]]*\]\s*\{(.*?)\};', src, re.S)
    return re.findall(r'"([^"]*)"', m.group(1)), src
def find(defs, k): return next((x for x in defs if re.match(x['rx'], k)), None)

# ---------------- SINGLE (sound) ----------------
names, src = params('WaldorfBlofeld.java')
defs, arrs = extract(D + 'WaldorfBlofeld.java')
def stab(k):
    if re.match(r'osc\dlevel|osc\dbalance|noise|ringmod', k): return ('Osc', 'Mixer')
    if re.match(r'oscpitch|oscglide|oscallocation|unisono', k): return ('Osc', 'Pitch / Glide / Voices')
    if re.match(r'osc\d', k): return ('Osc', 'Osc ' + num(k))
    if k == 'filterrouting': return ('Filter', 'Routing')
    if k.startswith('filter'): return ('Filter', 'Filter ' + num(k))
    if k.startswith('amplifier'): return ('Filter', 'Amplifier')
    if k.startswith('effect'): return ('FX', 'Effect ' + k[6])
    if k.startswith('lfo'): return ('LFO', 'LFO ' + num(k))
    if k.startswith('envelope'):
        n = num(k); return ('Env', 'Env %s%s' % (n, {'1': ' (Filter)', '2': ' (Amp)'}.get(n, '')))
    if k.startswith('modifier'): return ('Mod', 'Modifier ' + num(k))
    if k.startswith('modulation'): return ('Mod', 'Slot ' + num(k))
    if k.startswith('arpeggiator'): return ('Arp', 'Arpeggiator')
    if k == 'category': return ('Osc', 'Patch')
    return ('Osc', 'Other')
OCT = arrs['OSCILLATOR_OCTAVES']
for i, n in enumerate(names):
    if n in ('-', 'name'): continue
    keys = [k.strip() for k in n.split(',')]
    m = re.match(r'arp(\d\d)step', keys[0])
    if m:
        s = m.group(1)
        add('S', 'arp%sstep' % s, 'Step', 'Arp Steps', 'Step ' + str(int(s)), 'Choice', 'Bits', raw=i, bit=4, width=3, choices=arrs['ARPEGGIATOR_PATTERN_STEPS'])
        add('S', 'arp%sglide' % s, 'Glide', 'Arp Steps', 'Step ' + str(int(s)), 'Bool', 'Bits', raw=i, bit=3)
        add('S', 'arp%saccent' % s, 'Accent', 'Arp Steps', 'Step ' + str(int(s)), 'Int', 'Bits', raw=i, bit=0, width=3, mn=0, mx=7)
        continue
    m = re.match(r'arp(\d\d)timing', keys[0])
    if m:
        s = m.group(1)
        add('S', 'arp%stiming' % s, 'Timing', 'Arp Steps', 'Step ' + str(int(s)), 'Int', 'Bits', raw=i, bit=0, width=3, mn=0, mx=7)
        add('S', 'arp%slength' % s, 'Length', 'Arp Steps', 'Step ' + str(int(s)), 'Int', 'Bits', raw=i, bit=4, width=3, mn=0, mx=7)
        continue
    if keys[0] == 'oscallocation':
        add('S', 'oscallocation', 'Allocation', *stab('oscallocation'), 'Choice', 'Bits', raw=i, bit=0, width=1, choices=['Poly', 'Mono'])
        d = find(defs, 'unisono')
        add('S', 'unisono', 'Unisono', *stab('unisono'), 'Int', 'Bits', raw=i, bit=4, width=3, mn=0, mx=d['max'] if d else 5)
        continue
    m = re.match(r'envelope(\d)mode', keys[0])
    if m:
        e = m.group(1)
        add('S', 'envelope%smode' % e, 'Mode', *stab(keys[0]), 'Choice', 'Bits', raw=i, bit=0, width=3, choices=arrs['ENVELOPE_TYPES'])
        add('S', 'envelope%strigger' % e, 'Single Trigger', *stab(keys[0]), 'Bool', 'Bits', raw=i, bit=5)
        continue
    k = keys[0]
    tab, sec = stab(k)
    if re.match(r'osc\doctave', k): add('S', k, 'Octave', tab, sec, 'Choice', 'Octave', raw=i, choices=OCT); continue
    if re.match(r'osc\dshape', k):
        add('S', k, 'Wave', tab, sec, 'Choice', raw=i, choices=arrs['WAVES_SHORT' if k == 'osc3shape' else 'WAVES_LONG']); continue
    m = re.match(r'effect(\d)parameter(\d+)', k)
    if m:   # labels depend on the effect type: the UI relabels / hides these
        add('S', k, 'Param ' + m.group(2), tab, sec, 'Int', raw=i, mn=0, mx=127); continue
    if k == 'effect1type': add('S', k, 'Type', tab, sec, 'Choice', raw=i, choices=arrs['EFFECTS_SHORT']); continue
    if k == 'effect2type': add('S', k, 'Type', tab, sec, 'Choice', raw=i, choices=arrs['EFFECTS_LONG']); continue
    if k == 'arpeggiatorpatternlength': add('S', k, 'Pattern Length', tab, sec, 'Int', raw=i, mn=0, mx=15); continue
    d = find(defs, k)
    if d is None: print('skip', i, k); continue
    L = lab(d)
    if d['kind'] == 'choice' and d.get('choices'): add('S', k, L, tab, sec, 'Choice', raw=i, choices=d['choices'])
    elif d['kind'] == 'bool': add('S', k, L, tab, sec, 'Bool', raw=i, inv=1 if d.get('flip') else 0)
    else: add('S', k, L, tab, sec, 'Int', raw=i, mn=d['min'], mx=d['max'], off=d['off'] or 0)

# ---------------- MULTI ----------------
names, src = params('WaldorfBlofeldMulti.java')
defs, arrs2 = extract(D + 'WaldorfBlofeldMulti.java')
def mtab(k):
    m = re.match(r'inst(\d+)', k)
    if m:
        p = int(m.group(1)); return ('Multi %s' % ('1-8' if p <= 8 else '9-16'), 'Part %d' % p)
    return ('Multi 1-8', 'Multi')
for i, n in enumerate(names):
    if n in ('-', 'name'): continue
    k = n.strip()
    tab, sec = mtab(k)
    m = re.match(r'inst(\d+)abits', k)
    if m:
        p = m.group(1)
        for b, kk, l, inv in [(6, 'status', 'Play', 1), (2, 'local', 'Local', 0), (1, 'usb', 'USB', 0), (0, 'midi', 'MIDI', 0)]:
            add('M', 'inst' + p + kk, l, tab, sec, 'Bool', 'Bits', raw=i, bit=b, inv=inv)
        continue
    m = re.match(r'inst(\d+)bbits', k)
    if m:
        p = m.group(1)
        for b, kk, l in [(5, 'progchange', 'Prg Change'), (4, 'edits', 'Edits'), (3, 'sustain', 'Sustain'), (2, 'pressure', 'Pressure'), (1, 'modwheel', 'Mod Wheel'), (0, 'bend', 'Pitch Bend')]:
            add('M', 'inst' + p + kk, l, tab, sec, 'Bool', 'Bits', raw=i, bit=b)
        continue
    d = find(defs, k)
    if d is None: print('mskip', i, k); continue
    L = lab(d)
    if d['kind'] == 'choice' and d.get('choices'): add('M', k, L, tab, sec, 'Choice', raw=i, choices=d['choices'])
    elif d['kind'] == 'bool': add('M', k, L, tab, sec, 'Bool', raw=i, inv=1 if d.get('flip') else 0)
    else: add('M', k, L, tab, sec, 'Int', raw=i, mn=d['min'], mx=d['max'], off=d['off'] or 0)

def cs(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
o = ['// GENERATED by tools/gen_blofeld.py from Edisyn (Apache-2.0, Sean Luke) Waldorf Blofeld editors. Do not edit by hand.',
     '#pragma once', '#include "BlofeldTypes.h"', 'namespace blofeld {']
for t, nm in choiceArrays.items():
    o.append('static const char* const %s[] = { %s };' % (nm, ', '.join(cs(x) for x in t)))
for m, arr in [('S', 'kSingleDefs'), ('M', 'kMultiDefs')]:
    o.append('static const Def %s[] = {' % arr)
    for r in rows[m]:
        o.append('    { %s, %s, %s, %s, Kind::%s, Enc::%s, %d, %d, %d, %d, %d, %d, %d, %s, %d },' % (
            cs(r['key']), cs(r['label']), cs(r['tab']), cs(r['sec']), r['kind'], r['enc'], r['raw'], r['bit'], r['width'], r['inv'],
            r['mn'], r['mx'], r['off'], r['ch'] or 'nullptr', r['nch']))
    o.append('};')
    o.append('static constexpr int %sCount = (int) (sizeof (%s) / sizeof (%s[0]));' % (arr, arr, arr))
o.append('}')
open(sys.argv[1], 'w').write('\n'.join(o) + '\n')
print({k: len(v) for k, v in rows.items()})
