"""Iron and olivine (mantle rock) with the Tillotson equation of state. Units: Mm, ks, km/s, g/cm3, GPa, MJ/kg.
Values: Reinhardt & Stadel 2017 (arXiv 1701.08296), table A1, read from the paper itself."""
import numpy as np
from scipy.integrate import solve_ivp
from scipy.optimize import brentq
G = .06674; EARTH = 5972.; IRON_SHARE = .325                     # Earth's core is about 32.5% of its mass
IRON = dict(rho0=7.86, a=.5, b=1.5, A=128., B=105., u0=9.5, uiv=1.42, ucv=8.45, al=5., be=5.)
ROCK = dict(rho0=3.5, a=.5, b=1.4, A=131., B=49., u0=550., uiv=4.5, ucv=15., al=5., be=5.)
def pressure(m, rho, u):
    e = rho / m['rho0']; mu = e - 1; nu = 1 / e - 1; w = u / (m['u0'] * e * e) + 1
    cold = (m['a'] + m['b'] / w) * rho * u + m['A'] * mu + m['B'] * mu * mu
    if e >= 1 or u <= m['uiv']: return max(cold, 0.)
    hot = m['a'] * rho * u + (m['b'] * rho * u / w + m['A'] * mu * np.exp(-m['be'] * nu)) * np.exp(-m['al'] * nu * nu)
    if u >= m['ucv']: return max(hot, 0.)
    return max(((u - m['uiv']) * hot + (m['ucv'] - u) * cold) / (m['ucv'] - m['uiv']), 0.)
def cold_energy(m, top=3.0, n=3001):
    """energy of squeezing it without adding heat: du = P/rho^2 drho"""
    r = np.linspace(1, top, n) * m['rho0']; u = np.zeros(n)
    for i in range(n - 1):
        h = r[i + 1] - r[i]; f = lambda q, v: pressure(m, q, v) / q ** 2
        k1 = f(r[i], u[i]); k2 = f(r[i] + h / 2, u[i] + h / 2 * k1); k3 = f(r[i] + h / 2, u[i] + h / 2 * k2); k4 = f(r[i + 1], u[i] + h * k3); u[i + 1] = u[i] + h / 6 * (k1 + 2 * k2 + 2 * k3 + k4)
    return r, u
def tables():
    return [(r, u, np.array([pressure(m, a, b) for a, b in zip(r, u)])) for m in (IRON, ROCK) for r, u in [cold_energy(m)]]
def planet(M=EARTH, share=IRON_SHARE, tab=None):
    """cold ball with an iron core, hydrostatic equilibrium, from the centre out"""
    (ri, ui, pi), (rr, ur, pr) = tab or tables(); Mc = share * M
    def out(Pc):
        f = lambda r, y, R, P: [4 * np.pi * r * r * np.interp(y[1], P, R), -G * y[0] * np.interp(y[1], P, R) / r ** 2]
        e1 = lambda r, y, *_: y[0] - Mc; e1.terminal = True; e2 = lambda r, y, *_: y[1] - 1e-6; e2.terminal = True
        rc = np.interp(Pc, pi, ri); r0 = 1e-3
        s = solve_ivp(f, [r0, 30], [4 / 3 * np.pi * r0 ** 3 * rc, Pc], args=(ri, pi), events=[e1, e2], rtol=1e-8, atol=1e-8, dense_output=True)
        if s.t_events[1].size: return s.y[0, -1], s, None
        q = solve_ivp(f, [s.t[-1], 30], s.y[:, -1], args=(rr, pr), events=e2, rtol=1e-8, atol=1e-8, dense_output=True); return q.y[0, -1], s, q
    Pc = brentq(lambda p: out(p)[0] - M, 150, 900); _, s, q = out(Pc); return Pc, s, q
def hugoniot(m, up):
    """shock into cold material, up = speed of the material behind it: density, pressure, shock speed"""
    def f(x): r = m['rho0'] * x; P = pressure(m, r, up * up / 2); return P * (x - 1) / x / m['rho0'] - up * up
    x = brentq(f, 1.001, 3.5); P = pressure(m, m['rho0'] * x, up * up / 2); return m['rho0'] * x, P, P / (m['rho0'] * up)
if __name__ == '__main__':
    Pc, s, q = planet(); print(f'cold Earth of this iron and rock: radius {q.t[-1]*1e3:.0f} km (measured 6371), core {s.t[-1]*1e3:.0f} km (measured 3480)')
    (ri, ui, pi), _ = tables(); print(f'  centre {Pc:.0f} GPa (measured model 364), {np.interp(Pc, pi, ri):.1f} g/cm3 (13.1); core edge {s.y[1,-1]:.0f} GPa (136)')
    print('iron shocks: lab relation Us = 3.93 + 1.58 up (shock data for iron)')
    for up in (2, 3, 4, 5): r, P, U = hugoniot(IRON, up); print(f'  up {up} km/s: shock speed {U:.2f} against {3.93+1.58*up:.2f} ({100*(U/(3.93+1.58*up)-1):+.1f}%), {P:.0f} GPa')
    for up in (2, 4): r, P, U = hugoniot(ROCK, up); print(f'olivine up {up}: shock {U:.2f} km/s, {P:.0f} GPa, {r:.2f} g/cm3')
    sig = EARTH * 1e21 / (np.pi * 20015e3 ** 2); ti = IRON_SHARE * sig / 7860 / 1e3; tr = (1 - IRON_SHARE) * sig / 3500 / 1e3
    print(f'one Earth over the whole map: {sig:.4g} kg/m2 = rock {tr/2:.1f} km, iron {ti:.1f} km, rock {tr/2:.1f} km, {ti+tr:.0f} km in all; pressure in the middle {np.pi/2*6.674e-11*sig**2/1e9:.2f} GPa')
