# same thing again bc i dont trust myself
import numpy as np
from scipy.special import ellipkm1, ellipe

gravity = 6.674e-11
radius = 20015e3
earth_mass, iron_share = 5.972e24, 0.325
area = np.pi * radius ** 2
iron_thickness = iron_share * earth_mass / (area * 7860)
rock_thickness = (1 - iron_share) * earth_mass / (area * 3500)
# rock iron rock
LAYERS = [(rock_thickness / 2, 3500.), (iron_thickness, 7860.), (rock_thickness / 2, 3500.)]


def slices(start, end, points, near=None, halvings=40):
    edges = [start, end]
    if near is not None and start <= near <= end:
        for side, length in ((-1, near - start), (1, end - near)):
            edges += [near + side * length * 0.5 ** k for k in range(halvings)]
        edges.append(near)
    edges = np.unique(np.clip(edges, start, end))
    position, weight = np.polynomial.legendre.leggauss(points)
    half, middle = np.diff(edges) / 2, (edges[1:] + edges[:-1]) / 2
    return (half[:, None] * position + middle[:, None]).ravel(), (half[:, None] * weight).ravel()


G, R, T, gl, panel = gravity, radius, iron_thickness + rock_thickness, np.polynomial.legendre.leggauss, slices


def ring(a,r,z):
    s=(a+r)**2+z*z; d=(a-r)**2+z*z; m=4*a*r/s; K=ellipkm1(d/s);E=ellipe(m)
    phi=-G*2/np.pi*K/np.sqrt(s)
    gz=-G*2/np.pi*z*E/(d*np.sqrt(s))
    gr=-G/(np.pi*r*np.sqrt(s))*(K+(r*r-a*a-z*z)/d*E) if r>0 else 0*a
    return gr,gz,phi
def volume(r,h):
    # way one rings
    h=max(h,1.); out=np.zeros(3); below=0.
    for thick,rho in LAYERS:
        a,wa=panel(0,R,12,min(r,R)); z,wz=panel(h+below,h+below+thick,12,h+below)
        A,Z=np.meshgrid(a,z); W=np.outer(wz,wa)*2*np.pi*A*rho
        out+=[float((W*k).sum()) for k in ring(A,max(r,1.),Z)]; below+=thick
    return list(out)
def surface(r,h):
    # way two just the skin
    h=max(h,1.); gr=gz=below=0.
    for thick,rho in LAYERS:
        f,wf=panel(0,np.pi,12,0.); wf=wf*2
        d=np.sqrt(r*r+R*R-2*r*R*np.cos(f)); lo,hi=h+below,h+below+thick
        gr+=G*rho*(wf*np.cos(f)*R*(np.arcsinh(hi/d)-np.arcsinh(lo/d))).sum()
        a,wa=panel(0,R,12,min(r,R))
        def face(z): s=(a+r)**2+z*z; return (wa*4*a/np.sqrt(s)*ellipkm1(((a-r)**2+z*z)/s)).sum()
        gz-=G*rho*(face(max(lo,1e-3))-face(hi)); below+=thick
    return -abs(gr),gz
def centre():
    # exact one for the middle
    g=below=0.
    for thick,rho in LAYERS: g+=2*np.pi*G*rho*(thick+np.hypot(R,below)-np.hypot(R,below+thick)); below+=thick
    return g
if __name__=='__main__':
    print('centre: exact',centre(),' volume',-volume(0,0)[1],' surface',-surface(0,0)[1])
    print('\n  km   down(A) in(A)   down(B) in(B)  lean A   lean B  strength')
    for k in (500,1000,2000,3000,4280,5000,5480,6830,8000,10000,10008,12000,13775,15000,17000,19000,19500,19900):
        a=volume(k*1e3,0); b=surface(k*1e3,0)
        print(f'{k:6d} {-a[1]:8.4f} {-a[0]:7.4f} {-b[1]:8.4f} {-b[0]:7.4f} {np.degrees(np.arctan2(a[0],a[1]))%180:7.2f} {np.degrees(np.arctan2(b[0],b[1]))%180:7.2f}  {np.hypot(a[0],a[1]):6.3f}')
