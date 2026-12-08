"""Exact answers next to the iron-and-rock simulation. python exact_iron.py iron"""
import sys, csv, numpy as np
from scipy.optimize import brentq
from eos import *
d = sys.argv[1]
load = lambda f: {k: np.array([float(r[k]) for r in rows]) for rows in [list(csv.DictReader(open(f'{d}/{f}.csv')))] for k in rows[0]}
pc = lambda a, b: 100 * (a / b - 1)
tab = tables(); Pc, s, q = planet(tab=tab); Rc, Rp = s.t[-1], q.t[-1]
b = load('c_ball'); o = np.argsort(b['r']); r, m = b['r'][o], b['m'][o]; cm = np.cumsum(m)
def mass_at(x): return s.sol(x)[0] if x < Rc else q.sol(min(x, Rp))[0]
print(f'PLANET exact radius {Rp*1e3:.0f} km, core {Rc*1e3:.0f} km, centre {Pc:.0f} GPa')
for f in (.1, .325, .5, .75, .9, .98):
    a = np.interp(f * cm[-1], cm, r); e = brentq(lambda x: mass_at(x) - f * EARTH, 1e-2, Rp); print(f'  radius holding {f*100:.0f}% of the mass: sim {a*1e3:.0f}, exact {e*1e3:.0f} km ({pc(a, e):+.1f}%)')
for lo, hi, n in ((0, 1, 'iron'), (2, 2.6, 'iron'), (3.8, 4.2, 'rock'), (4.8, 5.2, 'rock'), (5.5, 5.8, 'rock')):
    k = (b['r'] >= lo) & (b['r'] < hi); t = tab[0] if n == 'iron' else tab[1]; sol = s if n == 'iron' else q
    e = np.mean([np.interp(sol.sol(max(x, 2e-3))[1], t[2], t[0]) for x in b['r'][k]]); print(f'  density {lo}-{hi} thousand km ({n}): sim {b["rho"][k].mean():.2f}, exact {e:.2f} ({pc(b["rho"][k].mean(), e):+.1f}%)')
c = load('c_disc')
for name, z0 in (('in the iron', 0.), ('in the rock, 300 km up', .30)):
    w = (c['m'] * -c['gz'])[c['z'] > z0].sum() / (np.pi * 1.5 ** 2); near = abs(c['z'] - z0) < .06; print(f'DISC pressure {name}: sim {c["P"][near].mean():.2f} GPa, weight of everything above {w:.2f} ({pc(c["P"][near].mean(), w):+.0f}%)')
for f, mat, n in (('c_shock', ROCK, 'ROCK'), ('c_ironshock', IRON, 'IRON')):
    h = load(f); R, P, U = hugoniot(mat, 4.); k = (abs(h['x']) > .35) & (abs(h['x']) < .8)
    print(f'{n} blocks meeting at 8 km/s: density sim {h["rho"][k].mean():.3f} exact {R:.3f} ({pc(h["rho"][k].mean(), R):+.1f}%), pressure {h["P"][k].mean():.0f} / {P:.0f} GPa ({pc(h["P"][k].mean(), P):+.1f}%), energy {h["u"][k].mean():.2f} / 8.00 ({pc(h["u"][k].mean(), 8):+.1f}%)')
g = load('c_shear'); print(f'SHEAR rate: sim {g["rate"].mean():.3f}, exact 2.000 ({pc(g["rate"].mean(), 2):+.1f}%)')
g = load('c_sine'); kk = 2 * np.pi / 6; fit = (g['ax'] * g['vx']).sum() / (g['vx'] ** 2).sum(); ex = -50 * kk ** 2 / g['rho'].mean(); print(f'FRICTION force: sim {fit:.3f}, exact {ex:.3f} ({pc(fit, ex):+.1f}%)')
