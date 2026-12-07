# textbook answers next to the simulation. units: Mm, ks, km/s, g/cm3, GPa
import sys, numpy as np, csv
from scipy.integrate import solve_ivp
from scipy.optimize import brentq
G, R0, K, n = .06674, 5.514, 200., 4.
P = lambda r: K/n*((r/R0)**n-1)
d = sys.argv[1]
load = lambda f: {k: np.array([float(r[k]) for r in rows]) for rows in [list(csv.DictReader(open(f'{d}/{f}.csv')))] for k in rows[0]}
pc = lambda a, b: 100*(a/b-1)

b = load('c_ball')
M = R0*4/3*np.pi*6.371**3
def planet(rc):
    f = lambda r, y: [4*np.pi*r*r*y[1], -G*y[0]*y[1]/r**2/(K/R0*(y[1]/R0)**(n-1))]
    e = lambda r, y: y[1]-R0
    e.terminal = True
    s = solve_ivp(f, [1e-4, 40], [0, rc], events=e, rtol=1e-9, atol=1e-9, dense_output=True)
    return s
rc = brentq(lambda q: planet(q).y[0, -1]-M, 6, 14)
s = planet(rc); Rx = s.t[-1]
print(f'BALL  exact radius {Rx*1000:.0f} km, centre {rc:.3f} g/cm3, {P(rc):.0f} GPa')
for lo, hi in ((0, 1), (2, 2.4), (3, 3.4), (4, 4.4), (5, 5.4)):
    m = (b['r'] >= lo) & (b['r'] < hi)
    ex = s.sol(np.clip(b['r'][m], 1e-3, Rx))[1].mean()
    print(f'  r {lo}-{hi}: density sim {b["rho"][m].mean():.3f} exact {ex:.3f} ({pc(b["rho"][m].mean(), ex):+.1f}%)')
rm = np.sort(b['r'])[len(b['r'])//2]; ex = brentq(lambda r: s.sol(r)[0]-M/2, 1, Rx)
print(f'  radius holding half the mass: sim {rm*1000:.0f} exact {ex*1000:.0f} km ({pc(rm, ex):+.2f}%)')

c = load('c_disc')
# weigh the actual particles in a column 1.5 Mm wide, top down
for name, z0 in (('middle', 0.), ('halfway up', .215)):
    w = (c['m']*-c['gz'])[c['z'] > z0].sum()/(np.pi*1.5**2)
    near = abs(c['z']-z0) < .08
    print(f'DISC  pressure, {name}: sim {c["P"][near].mean():.1f} GPa, weight of rock above {w:.1f} GPa ({pc(c["P"][near].mean(), w):+.1f}%)')

h = load('c_shock'); U = 8.
ec = lambda x: K/(n*R0)*(x**3/3+1/x-4/3)
def res(x): Ph = R0*U*U*x/(x-1); return P(R0*x)+R0*x*(.5*U*U-ec(x))-Ph   # heat = total energy - squash energy
x = brentq(res, 1.05, 3); Ph = R0*U*U*x/(x-1); uh = .5*U*U-ec(x)
m = (abs(h['x']) > .35) & (abs(h['x']) < .8)
print(f'SHOCK at 8 km/s: exact density {R0*x:.3f}, pressure {Ph:.0f}, heat {uh:.2f}')
print(f'  sim density {h["rho"][m].mean():.3f} ({pc(h["rho"][m].mean(), R0*x):+.1f}%), pressure {h["P"][m].mean():.0f} ({pc(h["P"][m].mean(), Ph):+.1f}%), heat {h["u"][m].mean():.2f} ({pc(h["u"][m].mean(), uh):+.1f}%)')

for lo in np.arange(0, 2, .2):
    k_ = (abs(h['x']) >= lo) & (abs(h['x']) < lo+.2)
    print(f'    |x| {lo:.1f}-{lo+.2:.1f}: density {h["rho"][k_].mean():.2f} pressure {h["P"][k_].mean():.0f} heat {h["u"][k_].mean():.2f} speed {abs(h["vx"][k_]).mean():.2f}')
q = load('c_shear')
print(f'SHEAR rate: sim {q["rate"].mean():.3f} exact 2.000 ({pc(q["rate"].mean(), 2):+.1f}%)')
q = load('c_sine'); kk = 2*np.pi/6
fit = (q['ax']*q['vx']).sum()/(q['vx']**2).sum(); ex = -50*kk**2/q['rho'].mean()
print(f'FRICTION force: sim {fit:.3f} exact {ex:.3f} ({pc(fit, ex):+.1f}%)')
