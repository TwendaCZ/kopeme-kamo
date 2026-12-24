# Music and sounds of the trailer, made from nothing: 120 beats a minute, D minor, 50 seconds.
import numpy as np, wave, sys
SR=48000; T=50.0; N=int(SR*T); rng=np.random.default_rng(3)
L=np.zeros(N+SR*6); R=np.zeros_like(L)
def add(x,at,vol=1,pan=0.0):
    i=int(at*SR); x=np.asarray(x)*vol; j=min(len(L),i+len(x)); x=x[:j-i]
    L[i:j]+=x*np.sqrt((1-pan)/2)*1.414; R[i:j]+=x*np.sqrt((1+pan)/2)*1.414
def tt(d): return np.arange(int(d*SR))/SR
def filt(x,lo=0,hi=20000):
    X=np.fft.rfft(x,2*len(x)); f=np.fft.rfftfreq(2*len(x),1/SR)
    g=1/np.sqrt(1+(f/hi)**8)
    if lo: g*=1/np.sqrt(1+(lo/np.maximum(f,1))**8)
    return np.fft.irfft(X*g)[:len(x)]
noise=lambda d: rng.standard_normal(int(d*SR))
def edge(x,a=.003,r=.02):
    n=len(x); a=int(a*SR); r=int(r*SR); x=x.copy(); x[:a]*=np.linspace(0,1,a); x[-r:]*=np.linspace(1,0,r); return x
def saw(f,d,det=(0,)):
    t=tt(d); return sum(2*((f*(1+q)*t+rng.random())%1)-1 for q in det)/len(det)
def kick():
    t=tt(.38); return edge(np.tanh(2.2*np.sin(2*np.pi*(46*t+9*(1-np.exp(-t*34))))*np.exp(-t*8))+.25*filt(noise(.38),1500,6000)*np.exp(-t*160),.001)
def clang(f=410,d=.7,k=7):
    t=tt(d); return edge(sum(a*np.sin(2*np.pi*f*m*t+m)*np.exp(-t*k*(1+m*.35)) for m,a in ((1,.6),(2.76,.5),(5.4,.35),(8.93,.22),(13.3,.12)))+.4*filt(noise(d),2500,9000)*np.exp(-t*70),.0008)
def snare():
    t=tt(.3); return edge(.8*filt(noise(.3),900,8000)*np.exp(-t*17)+.5*np.sin(2*np.pi*190*t)*np.exp(-t*24),.001)
def hat(d=.06): return edge(filt(noise(d),7000,16000)*np.exp(-tt(d)*60),.0005,.01)
def boom(d=2.6):
    t=tt(d); return edge(np.tanh(2*np.sin(2*np.pi*(31*t+14*(1-np.exp(-t*7))))*np.exp(-t*1.7))+.7*filt(noise(d),40,900)*np.exp(-t*3.2),.002,.3)
def pick():
    t=tt(.5); return edge(clang(1250,.5,16)*.6+.9*filt(noise(.5),500,5000)*np.exp(-t*55),.0005)
def thud():
    t=tt(.22); return edge(np.sin(2*np.pi*(85*t+4*(1-np.exp(-t*50))))*np.exp(-t*20)+.3*clang(700,.22,26),.0008)
def rumble(d):
    t=tt(d); return edge(filt(noise(d),30,260)*np.sin(np.pi*np.minimum(1,t/d))**.6,.02,.3)
def riser(d):
    t=tt(d); out=np.zeros(len(t)); k=16
    for i in range(k):
        a,b=i*len(t)//k,(i+1)*len(t)//k; out[a:b]=filt(noise(d)[:b-a],200+i*230,1200+i*800)
    return edge(out*(t/d)**2*.8+.35*np.sin(2*np.pi*(120*t+330*t**2/d))*(t/d)**2,.01,.01)
hz=lambda m: 440*2**((m-69)/12)
Ch=[(38,(62,65,69)),(34,(58,62,65)),(41,(60,65,69)),(36,(60,64,67))]   # Dm Bb F C
B=.5
def bass(m,at,d,v): 
    x=filt(np.tanh(1.6*saw(hz(m),d,(-.004,.004))),0,650)+.6*np.sin(2*np.pi*hz(m)*tt(d)); add(edge(x*np.exp(-tt(d)*2.2),.004),at,v)
def pad(notes,at,d,v,hi=1800):
    for i,m in enumerate(notes): add(edge(filt(saw(hz(m),d,(-.006,-.002,.003,.007)),120,hi),.12,.25),at,v,(-.6,0,.6)[i%3])
def pluck(m,at,v,pan):
    t=tt(.42); add(edge((np.sin(2*np.pi*hz(m)*t)+.45*np.sin(2*np.pi*hz(m)*2*t)*np.exp(-t*9)+.2*np.sin(2*np.pi*hz(m)*4*t)*np.exp(-t*22))*np.exp(-t*8),.002),at,v,pan)
    add(edge(np.sin(2*np.pi*hz(m)*t)*np.exp(-t*8),.002),at+.375,v*.3,-pan)
def lead(m,at,d,v):
    t=tt(d); vib=1+.004*np.sin(2*np.pi*5.5*t); x=filt(2*((np.cumsum(hz(m)*vib)/SR)%1)-1,200,3200); add(edge(x,.01,.08),at,v,.15); add(edge(x,.01,.08),at+.375,v*.25,-.5)
def drums(bar,full):
    for b in range(4):
        at=bar*2+b*B
        add(kick(),at,.8)
        if full and b==3: add(kick(),at+.25,.5)
        if b%2: add(snare(),at,.42 if full else .25); add(clang(520,.4,11),at,.13,.3)
        for h in range(4 if full else 2): add(hat(),at+h*B/(4 if full else 2),.16 if h%2 else .09,.35)
# 0-6 s: dark hall, one man with a pickaxe
pad((38,45,50),0,6.2,.10,500); add(rumble(6),0,.16)
for i in range(4): add(clang(196,1.8,2.4),i*1.5+.02,.05,-.4)
for i in range(8): add(pick(),2+i*B+.5*0+.03,.42,.15)
for i in range(16): pluck((62,69,65,69)[i%4],2+i*.25,.035+.004*i,-.4 if i%2 else .4)
# 6-16 s: first machines
add(boom(),6,.75); add(clang(300,1.4,4),6,.3)
for bar in range(3,8):
    root,c=Ch[(bar-3)%4]; at=bar*2
    drums(bar,False)
    for e in range(8): bass(root,at+e*.25,.24,.26 if e%2==0 else .17)
    for e in range(16): 
        if e%2==0 or bar>5: pluck(c[(e*2)%3]+12*(e%4==3),at+e*.125,.085,-.5 if e%2 else .5)
for i in range(16): add(thud(),8+i*.25,.34,-.3+.04*i)
add(riser(2),14,.32)
# 16-38 s: the factory runs
add(boom(),16,.95); add(clang(260,2,3),16,.4)
mel=[(74,1.5),(72,.5),(69,1),(65,1),  (70,1.5),(69,.5),(65,2),  (69,1.5),(72,.5),(77,1),(72,1),  (76,1.5),(74,.5),(72,2)]
for bar in range(8,19):
    root,c=Ch[(bar-8)%4]; at=bar*2
    if bar in (14,15) : 
        # the mountain fights back: only drums and a low note
        drums(bar,False); bass(38-(bar==15),at,1.9,.5); continue
    drums(bar,True); pad(c,at,2.05,.075,2600)
    for e in range(8): bass(root,at+e*.25,.24,.34 if e in (0,3,6) else .2)
    for e in range(16): pluck(c[(e*2)%3]+12*(e%4==3),at+e*.125,.07,-.6 if e%2 else .6)
for start in (16,32):
    at=start
    for m,b in mel:
        if (start==16 and at<28) or (start==32 and at<38): lead(m,at,b*B*.96,.085)
        at+=b*B
for i in range(4): add(boom(1.3),28.02+i*8/30,.4-.05*i,-.3+.2*i)
add(rumble(2),30,.7); add(boom(),30,.7)
for i in range(4): add(clang(330+90*i,.5,8),36+i*B,.24,-.4+.27*i)
# 38-41 s: breath, the cutter bites
add(rumble(3),38,.5); add(riser(2.95),38,.75); pad((50,57,62),38,2.95,.05,900)
for i in range(6): add(kick(),38+i*B,.35+.06*i)
# 41 s: daylight
add(boom(4),41,1.1); add(clang(220,3.5,1.6),41,.35); add(edge(filt(noise(3),3000,14000)*np.exp(-tt(3)*1.6),.002),41,.16)
D=[(38,(62,66,69,74)),(43,(62,67,71,74)),(45,(61,64,69,76)),(38,(62,66,69,74))]
for i,(root,c) in enumerate(D):
    at=41+(0,2,3,4)[i]; d=(2,1,1,5)[i]; pad(c,at,d+.1,.085,3600); bass(root,at,d,.4)
    if i<3:
        for e in range(d*8): pluck(c[e%4]+12,at+e*.125,.07,-.6 if e%2 else .6)
for m,at,d in ((74,41,.95),(78,42,.95),(79,43,.95),(76,44,.95),(78,45,.45),(81,45.5,2.4)): lead(m,at,d,.09)
for i in range(8): add(kick(),41+i*B,.6)
for i in range(4): add(snare(),41.5+i,.3)
add(clang(294,4,1.3),45,.3); add(boom(4),45,.7)
S=np.stack([L,R])[:, :N]
# a little hall
ir=rng.standard_normal((2,int(1.5*SR)))*np.exp(-tt(1.5)*4.2)
n=1
while n<N+ir.shape[1]: n*=2
wet=np.fft.irfft(np.fft.rfft(S,n)*np.fft.rfft(ir,n),n)[:,:N]; wet*=.16*np.sqrt((S**2).mean()/(wet**2).mean())*2.0
S=S+wet
f=np.ones(N); k=int(2.2*SR); f[-k:]=np.linspace(1,0,k)**1.3; S*=f
S/=np.percentile(np.abs(S),99.7); S=np.tanh(S*1.05)*.89
with wave.open(sys.argv[-1],'wb') as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((S.T*32767).astype('<i2').tobytes())
r=[float(np.sqrt((S[:,int(a*SR):int((a+2)*SR)]**2).mean())) for a in range(0,50,2)]; print('LOUD',' '.join(f'{20*np.log10(x+1e-9):.0f}' for x in r))
