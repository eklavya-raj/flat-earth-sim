# equirectangular NASA Blue Marble -> azimuthal map with the north pole in the middle
import sys, numpy as np
from PIL import Image
src = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(np.float32)
H, W = src.shape[:2]
N = 4096
y, x = np.mgrid[0:N, 0:N]
x = (x + .5) / N * 2 - 1; y = (y + .5) / N * 2 - 1
r = np.clip(np.hypot(x, y), 0, 1)
lon = np.arctan2(-x, y)                     # 0 deg points to +y, east runs anticlockwise seen from above
u = ((lon / np.pi + 1) / 2 * W - .5) % W
v = np.clip(r * H - .5, 0, H - 1.001)       # r=0 pole, r=1 south pole
u0 = np.floor(u).astype(int); v0 = np.floor(v).astype(int)
fu = (u - u0)[..., None]; fv = (v - v0)[..., None]
u0 %= W; u1 = (u0 + 1) % W; v1 = v0 + 1
out = (src[v0, u0]*(1-fu) + src[v0, u1]*fu)*(1-fv) + (src[v1, u0]*(1-fu) + src[v1, u1]*fu)*fv
out = out.clip(0, 255).astype(np.uint8)
out.tofile('map.raw')
Image.fromarray(out).resize((900, 900)).save('shots/map.jpg')
