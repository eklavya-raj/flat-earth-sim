"""Rolling, ocean, air and sun on the rigid disc, using the checked gravity in ground.py"""
from ground import *
from scipy.integrate import solve_ivp, quad
from scipy.interpolate import CubicSpline, RectBivariateSpline
from scipy.optimize import brentq
rs=np.concatenate([[0],np.linspace(250,19900,90)])*1e3
hs=np.array([0,50,100,200,400,800,1400,2200])*1e3
P=np.zeros((len(rs),len(hs)));GR=np.zeros(len(rs));GZ=np.zeros(len(rs))
for i,r in enumerate(rs):
    for j,h in enumerate(hs):
        q=volume(r,h); P[i,j]=q[2]
        if j==0: GR[i],GZ[i]=(0 if r==0 else q[0]),q[1]
gr=CubicSpline(rs,-GR); gz=CubicSpline(rs,-GZ); phi=RectBivariateSpline(rs,hs,P)
# check: slope of the potential must be the force
for k in(3000,10000,17000):
    print('potential slope vs force',k, float(phi.ev(k*1e3+5e4,0)-phi.ev(k*1e3-5e4,0))/1e5, float(gr(k*1e3)))
g0=float(gz(0)); lean=lambda r:np.degrees(np.arctan2(gr(r),gz(r)))
find=lambda f,a,b:brentq(f,a,b)/1e3
print('\nlean degrees -> km:',{d:round(find(lambda r:lean(r)-d,1e4,1.985e7)) for d in(0.6,1,3,5,10,15,20,30,35,40,45)})
D=lambda lat:(90-lat)*np.pi/180*R/np.pi/1e3
for n,la in dict(Reykjavik=64.15,London=51.5,NewYork=40.71,Delhi=28.61,Mumbai=19.08,equator=0,Sydney=-33.87).items():
    r=D(la)*1e3; climb=float(phi.ev(r,0)-phi.ev(0,0))/g0/1e3
    print(f'{n:9s} {r/1e3:7.0f} km  lean {lean(r):5.2f}  in {gr(r):.3f} down {gz(r):.3f}  same climb as {climb:6.0f} km at centre g')
print('climb pole->19900 km',float(phi.ev(1.99e7,0)-phi.ev(0,0))/g0/1e3)
# parked car: slides when tan(lean) > mu ; neutral car rolls when tan > crr
for n,mu in(('neutral car, rolling resistance 0.01',.01),('wet road 0.4',.4),('dry road 0.7',.7),('dry road 0.8',.8)):
    print(n, 'moves beyond', round(find(lambda r:float(gr(r)/gz(r))-mu,1e4,1.985e7)),'km')
# solid ball rolling from rest, no drag: a = 5/7 g_in. check energy against the potential
for k in(5000,10008,15000):
    s=solve_ivp(lambda t,y:[y[1],-5/7*np.sign(y[0])*float(gr(abs(y[0])))],(0,2e4),[k*1e3,0],events=[lambda t,y:y[0]],rtol=1e-9,atol=1e-3)
    s.t_events; t=s.t_events[0][0]; v=abs(s.y_events[0][0][1])
    print(f'ball from {k}: after 10 s {0.5*5/7*gr(k*1e3)*100:.1f} m, {5/7*gr(k*1e3)*10*3.6:.0f} km/h; reaches centre {t/60:.1f} min at {v/1e3:.3f} km/s, energy says {np.sqrt(10/7*float(phi.ev(k*1e3,0)-phi.ev(0,0)))/1e3:.3f}')
# ---- ocean: all of Earth's water (1.335e18 m3), surface follows constant potential, with its own pull
V=1.335e18; rw=1025.; r=np.linspace(0,1.2e7,481); own=np.zeros_like(r)
def ringphi(a,x,dz):
    s=(a+x)**2+dz*dz; return -G*2/np.pi*ellipkm1(((a-x)**2+dz*dz)/s)/np.sqrt(s)
def top(C,own):
    out=np.zeros_like(r)
    for i,x in enumerate(r):
        f=lambda h:float(phi.ev(x,h))+own[i]-C
        if f(0)<0: out[i]=brentq(f,0,7.9e5) if f(7.9e5)>0 else 7.9e5
    return out
def vol(h): return np.trapezoid(2*np.pi*r*h,r)
def solve(own,V=V):
    c0=float(phi.ev(0,0))+own[0]
    C=brentq(lambda C:vol(top(C,own))-V,c0+1e4,c0+3e6,xtol=10); return top(C,own),C
for it in range(8):
    h,C=solve(own); e=h.max(),np.interp(1,-h[::-1]+1,r[::-1]) 
    edge=r[np.argmax(h<=0)]/1e3
    print(f'ocean pass {it}: depth at pole {h[0]/1e3:.1f} km, reaches {edge:.0f} km, volume {vol(h):.4g}')
    if it==0: h_no=h
    n=np.zeros_like(r); a,wa=gl(400); a=(a+1)/2*edge*1e3; wa=wa/2*edge*1e3; H=np.interp(a,r,h)
    for i,x in enumerate(r):                                  # its own pull, water as rings at half height
        n[i]=sum((rw*H*2*np.pi*a*wa*ringphi(a,x,np.abs(H*f-h[i])+3e3)).sum() for f in(.1,.3,.5,.7,.9))/5
    own=n
k=2*g0/ (r[40]**2); print('closed form check: r=(4V/(pi k))^.25 with k = in/down per metre:',(4*V/np.pi/(float(gr(1e6)/gz(1e6))/1e6))**.25/1e3,'km, depth',.5*(float(gr(1e6)/gz(1e6))/1e6)*((4*V/np.pi/(float(gr(1e6)/gz(1e6))/1e6))**.5)/1e3)
print('pressure at the bottom, pole, incompressible: %.2f GPa'%(rw*g0*h[0]/1e9))
# ---- air: same mass as ours (5.15e18 kg), 15 C everywhere, no ocean in the way, then sitting on the ocean
Rair=287.05; Tk=288.15; M=5.15e18
def air(ground,own=0*r):
    z=np.linspace(0,1.5e6,3001); m=np.zeros_like(r); base=np.zeros_like(r)
    p0=float(phi.ev(0,ground[0]))+own[0]
    for i,x in enumerate(r):
        e=np.exp(-(phi.ev(np.full_like(z,x),ground[i]+z)+own[i]-p0)/(Rair*Tk)); m[i]=np.trapezoid(e,z); base[i]=e[0]
    rho0=M/np.trapezoid(2*np.pi*r*m,r); return rho0*base*Rair*Tk/101325
p=air(np.zeros_like(r)); print('air on dry ground: pole %.1f atm'%p[0], {k:float('%.3g'%np.interp(k*1e3,r,p)) for k in(500,1000,1500,2000,2500,2778,3000,4280)})
print('  1 atm at',round(np.interp(0,np.log(p[::-1])*-1*-1,r[::-1])/1e3),'km; Everest-top 0.33 atm at',round(np.interp(np.log(.33),np.log(p[::-1]),r[::-1])/1e3),'km; 0.001 atm at',round(np.interp(np.log(.001),np.log(p[::-1]),r[::-1])/1e3))
w=air(h,own); print('air over the ocean: pole %.2f atm'%w[0], {k:float('%.3g'%np.interp(k*1e3,r,w)) for k in(1000,2000,2500,2750,3000,3350,3500,4281,5000,5481,6000,6826,8000,10008)})
print('  hand check: air weight / ocean area = %.1f atm'%(M*g0/(np.pi*(edge*1e3)**2)/101325),' 1 atm at',round(np.interp(0,np.log(w[::-1]),r[::-1])/1e3),' 0.33 atm at',round(np.interp(np.log(.33),np.log(w[::-1]),r[::-1])/1e3),'km')
for t in(250,310):
    Tk=t; print('  temperature',t,'K: pole %.1f atm, London %.2g atm'%(air(h,own)[0],np.interp(4.281e6,r,air(h,own))))
np.savetxt('ocean_profile.csv',np.c_[r/1e3,h/1e3,w],delimiter=',',header='km_from_pole,ocean_depth_km,air_atm_at_surface',comments='',fmt='%.6g')
np.savetxt('lean.csv',np.c_[rs/1e3,gr(rs),gz(rs),lean(rs)],delimiter=',',header='km_from_pole,in_ms2,down_ms2,lean_deg',comments='',fmt='%.6g')
# ---- sun 5000 km up, circling above the equator (10,008 km from the pole)
Rs=10007.5; H=5000.
far=Rs*2; print('\nsun: farthest equator point %.1f deg, %.2fx smaller than overhead; rim far side %.1f deg'%(np.degrees(np.arctan(H/far)),np.hypot(H,far)/H,np.degrees(np.arctan(H/(Rs+20015)))))
