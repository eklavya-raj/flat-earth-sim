"""How big is the ball at the end? python ball.py dump.csv ..."""
import sys, numpy as np, csv
for f in sys.argv[1:]:
    d = np.genfromtxt(f, delimiter=',', names=True); o = np.argsort(d['r']); d = d[o]; M = d['m'].sum(); cm = np.cumsum(d['m'])
    near = cm[np.searchsorted(d['r'], 20)] / M
    print(f, f'mass within 20 thousand km {near*100:.1f}%')
    print('  radius holding', ' '.join(f'{q*100:.0f}%: {np.interp(q*near*M, cm, d["r"])*1e3:.0f}' for q in (.1, .325, .5, .75, .9, .95, .98, .995)), 'km of the ball')
    e = np.arange(0, 16.1, 1)
    for a, b in zip(e, e[1:]):
        k = (d['r'] >= a) & (d['r'] < b)
        if k.sum() > 3: print(f'  {a:4.0f}-{b:.0f}: density {d["m"][k].sum()/(4/3*np.pi*(b**3-a**3)):6.3f}  energy {np.median(d["u"][k]):5.1f}  iron {d["iron"][k].mean()*100:3.0f}%  speed {np.median(d["speed"][k]):.2f}  P {np.median(d["P"][k]):.1f}')
