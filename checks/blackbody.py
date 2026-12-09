# linear sRGB colour of a glowing body, from the CIE 1931 curves (Wyman et al. 2013 fits)
import numpy as np
l=np.arange(380,781,1.0)
g=lambda m,a,b:np.exp(-0.5*((l-m)*np.where(l<m,a,b))**2)
X=0.362*g(442.0,.0624,.0374)+1.056*g(599.8,.0264,.0323)-0.065*g(501.1,.0490,.0382)
Y=0.821*g(568.8,.0213,.0247)+0.286*g(530.9,.0613,.0322)
Z=1.217*g(437.0,.0845,.0278)+0.681*g(459.0,.0385,.0725)
M=np.array([[3.2406,-1.5372,-.4986],[-.9689,1.8758,.0415],[.0557,-.2040,1.0570]])
def rgb(T):
    B=l**-5.0/(np.exp(1.43878e7/(l*T))-1)
    v=np.array([(B*c).sum() for c in (X,Y,Z)]); x,y=v[0]/v.sum(),v[1]/v.sum()
    c=np.clip(M@(v/v[1]),0,None); return c/c.max(),x,y
if __name__=="__main__":
    for T in (1000,1500,2000,2300,2500,3000,4000,6500):
        c,x,y=rgb(T); s=np.where(c<=.0031308,12.92*c,1.055*c**(1/2.4)-.055)
        print(T,"xy %.4f %.4f"%(x,y),"linear",c.round(3),"srgb",(s*255).round().astype(int))
