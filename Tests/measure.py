#!/usr/bin/env python3
"""Impulse-response measurements through the C interface (numpy + scipy needed)."""
import ctypes, math, os, sys
import numpy as np
from scipy.signal import butter, sosfilt
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def lib(path=None):
    for n in ([path] if path else [os.path.join(root, 'build', x) for x in ('libatrium90.so', 'libatrium90.dylib', 'atrium90.dll', 'Release/atrium90.dll')]):
        if os.path.exists(n):
            L = ctypes.CDLL(n); break
    else: sys.exit('build the project first')
    L.a90_create.restype = ctypes.c_void_p; L.a90_create.argtypes = [ctypes.c_double]
    d = np.ctypeslib.ndpointer(np.float64, flags='C')
    L.a90_process_f64.argtypes = [ctypes.c_void_p, d, d, d, d, ctypes.c_int]
    L.a90_set_param.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_double]; L.a90_param_index.argtypes = [ctypes.c_char_p]
    L.a90_load_preset.argtypes = [ctypes.c_void_p, ctypes.c_int]; L.a90_load_preset_text.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
    for f in ('a90_reset', 'a90_destroy'): getattr(L, f).argtypes = [ctypes.c_void_p]
    for f in ('a90_preset_name', 'a90_preset_info', 'a90_param_id', 'a90_algorithm_name'): getattr(L, f).restype = ctypes.c_char_p
    return L
class Engine:
    def __init__(s, L, sr=48000): s.L, s.sr, s.h = L, sr, L.a90_create(sr)
    def __del__(s): s.L.a90_destroy(s.h)
    def set(s, k, v): s.L.a90_set_param(s.h, s.L.a90_param_index(k.encode()), v)
    def text(s, t, wet=True):
        assert s.L.a90_load_preset_text(s.h, t.encode()); s.L.a90_reset(s.h)
        if wet: s.set('Mix', 100); s.L.a90_reset(s.h)
    def run(s, l, r=None, block=512):
        l = np.ascontiguousarray(l, dtype=float); r = l.copy() if r is None else np.ascontiguousarray(r, dtype=float); a, b = np.zeros_like(l), np.zeros_like(l)
        for i in range(0, len(l), block): s.L.a90_process_f64(s.h, l[i:i+block], r[i:i+block], a[i:i+block], b[i:i+block], len(l[i:i+block]))
        return a, b
def rt60(x, sr, lo=-8, hi=-38):
    e = np.cumsum(x[::-1] ** 2)[::-1]; db = 10 * np.log10(e / e[0] + 1e-30); i, j = np.argmax(db < lo), np.argmax(db < hi)
    return -60 / np.polyfit(np.arange(i, j) / sr, db[i:j], 1)[0] if j > i + 10 else float('nan')
def band(x, sr, f): return sosfilt(butter(4, [f / 1.414, min(f * 1.414, sr * .49)], 'band', fs=sr, output='sos'), x)
if __name__ == '__main__':
    L = lib(sys.argv[1] if len(sys.argv) > 1 else None); sr = 48000
    print(f"{'algorithm':16s} size target |  RT 125   500   1k    4k   8k | energy dB  corr  t10 ms  peak/rms(late)")
    for name in ('Random Hall', 'Ambience', 'Rich Plate', 'Concert Hall', 'Chamber/Chamber', 'Room2/Room2'):
        for size, rt in ((12, .8), (34, 2.0), (70, 5.0)):
            raw = 63 * math.log(rt / .292) / math.log(32.49 / .292)
            e = Engine(L, sr); e.text(f'algorithm={name}\nA.Size={(size-4)*2}\nA.MidRt={63 * math.log(rt / .05) / math.log(200) if name == "Ambience" else raw}\nA.LowRt=4\nA.RtHC=36.3\nA.HighCut=15\nB.OutLvl=0\nA.Range=12\nInRouting=2\nA.PreDelay=0')
            x = np.zeros(int(sr * (rt * 1.6 + .5))); x[0] = 1; l, r = e.run(x)
            rts = [rt60(band(l, sr, f), sr) for f in (125, 500, 1000, 4000, 8000)]
            en = 10 * np.log10(np.sum(l ** 2 + r ** 2) / 2 / 1); late = slice(int(.3 * rt * sr), int(.6 * rt * sr))
            c = np.corrcoef(l[late], r[late])[0, 1]; cum = np.cumsum(l ** 2); t10 = np.argmax(cum > .1 * cum[-1]) / sr * 1000
            seg = l[late] * np.exp(6.91 / rt * np.arange(late.stop - late.start) / sr); cr = np.max(np.abs(seg)) / np.sqrt(np.mean(seg ** 2))
            print(f'{name:16s} {size:3d}  {rt:4.1f}  | ' + ' '.join(f'{v:5.2f}' for v in rts) + f' | {en:6.1f}  {c:+.2f}  {t10:6.1f}  {cr:5.1f}')
