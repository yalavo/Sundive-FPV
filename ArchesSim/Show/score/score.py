"""Sundial | original instrumental for the Arches FPV short.
Run python3 score.py with NumPy and SciPy installed. No samples. All timings in sixteenths.
"""
from pathlib import Path
import wave
import numpy as np
from scipy.signal import butter,sosfilt,fftconvolve,lfilter,resample_poly

sr=48000
step=60/144/4
n=20*sr
tau=np.pi*2
rng=np.random.default_rng(362034)
sin=lambda x:np.sin(tau*x)
def hz(m):return 440.*2.**((m-69)/12)
def ts(sec):return np.arange(round(sr*sec))/sr
def fade(t,a):return np.clip(t/a,0,1)**2*(3-2*np.clip(t/a,0,1))
def filt(x,h,mode='low',order=2):
    return sosfilt(butter(order,h,btype=mode,fs=sr,output='sos'),x,axis=0)
def noise(t,lo,hi):
    a=filt(rng.normal(size=len(t)),[lo,hi],'band')
    return a/np.std(a)
def env(t,a,d,tail=.02):
    return fade(t,a)*np.exp(-t/d)*fade(t[-1]-t,tail)
def bus():return np.zeros((n,2))
drum,top,low,pad,keys,lead,fx=[bus() for _ in range(7)]
duck=np.ones(n)
def put(b,s,v,amp=1,pan=0):
    i=round(s*step*sr)
    if i>=n:return
    if i<0:v=v[-i:]; i=0
    if len(v)>n-i:v=v[:n-i]
    if v.ndim==1:v=v[:,None]
    b[i:i+len(v)]+=amp*v*np.sqrt([1-pan,1+pan])
def kick(s,amp):
    t=ts(.36)
    f=55*t+2.4*(1-np.exp(-t/.026))+.58*(1-np.exp(-t/.004))
    body=sin(f)*env(t,.0008,.116,.09)
    click=noise(t,2200,7800)*env(t,.0002,.006)
    put(drum,s,.83*np.tanh(1.55*body)+.13*click,amp)
    i=round(s*sr*step)
    duck[i:i+len(t)]=np.minimum(duck[i:i+len(t)],1-.60*env(t,.004,.118,.08))
def snare(s,amp):
    t=ts(.37)
    body=(sin(187*t+.92*(1-np.exp(-t/.009)))+.36*sin(332*t))*env(t,.001,.055)
    snap=noise(t,850,8800)*env(t,.0007,.059)
    put(drum,s,np.tanh(.9*body+.47*snap),amp*.79)
    for pm in [-1,1]:
        clap=noise(t,1100,4600)*env(t,.001,.077)
        for j,tap in enumerate([.75,.48,.67,1.]):
            clap+=tap*noise(t,950,5500)*np.exp(-((t-.006*j-.003)/.003)**2)
        put(top,s+.014*pm,clap,amp*.106,pm*.69)
def hat(s,a,d,pan):
    t=ts(min(.74,d*6))
    bell=sum(sin(f*t+sin(1.63*f*t)*.9) for f in (4914,6127,7155,10460))*.24
    h=noise(t,5850,14800)*.8+bell
    put(top,s,h*env(t,.001,d),a*.109,pan)
def cym(s,a):
    t=ts(1.95)
    for pm in [-1,1]:
        crash=noise(t,5100,15350)+.36*noise(t,1720,11200)
        put(fx,s,crash*env(t,.005,.456,.36),a*.068,pm*.82)
def sweep(end,length,a):
    t=ts(step*length)
    for pm in [-1,1]:
        w=noise(t,580,9400)
        w=w*(t/t[-1])**3 *fade(t[-1]-t,.035)
        put(fx,end-length,w,.067*a,.7*pm)

# B minor into D major. Each chord includes open upper strings.
chords=[
(35,[50,57,59,66,73]),(31,[50,55,59,62,69]),
(38,[50,57,62,66,76]),(33,[52,57,61,64,71]),
(35,[50,57,59,66,73]),(31,[50,55,59,62,69]),
(38,[50,57,62,66,76]),(33,[52,57,61,64,71]),
(31,[50,55,59,62,69]),(30,[50,57,62,66,76]),
(33,[52,57,61,64,71]),(38,[50,57,62,66,71])]
def air(s,notes,v):
    t=ts(1.95)
    for j,m in enumerate(notes):
        f=hz(m)
        for pm in [-1,1]:
            p=f*t*(1+.0026*pm)+rng.uniform()+.009*sin(3.4*t)
            w=sin(p)+.37*sin(2*p)+.17*sin(3*p)+.072*sin(4*p)
            put(pad,s,w*env(t,.185,3.4,.432),.058*v,pm*.8)
def bass(s,m,l,a):
    t=ts(step*l+.072)
    p=hz(m)*t+.062*(1-np.exp(-t/.009))
    q=sin(p)+.40*sin(2*p+.026)+.18*sin(3*p)+.08*sin(4*p)
    q+=.29*sin(p*2.008)*np.exp(-t/.103)
    put(low,s,np.tanh(q*1.35)*env(t,.007,.96,.075),.534*a)
def chord(s,notes,a):
    t=ts(.46)
    for j,m in enumerate(notes):
        p=hz(m)*t
        v=sin(p+.21*sin(p*2)*np.exp(-t/.071))+.21*sin(2.004*p)
        v=v*env(t,.003,.133,.13)
        put(keys,s+.014*j,v,.084*a,(-1)**j*.57)
def pluck(s,m,l,a):
    t=ts(step*l+.2)
    p=hz(m)*t+.044*(1-np.exp(-t/.009))+.009*sin(5*t)*fade(t,.16)
    # Short, glassy FM transient over a pair of gently detuned strings.
    mallet=sin(p+.163*sin(2.005*p)*np.exp(-t/.079))
    bright=sin(p*3.008)*np.exp(-t/.056)*.26
    put(lead,s,(mallet+bright)*env(t,.002,.263,.185),.238*a)
    for pm in [-1,1]:
        r=p*(1+.0027*pm)
        w=sin(r)+.38*sin(2*r)+.21*sin(3*r)+.12*sin(4*r)
        put(lead,s+.012,(w+.25*sin(r*.5))*env(t,.017,.422,.19),.098*a,pm*.71)

# Call, higher answer, octave drop and a descending turnaround.
theme=[
 [(0,66,3),(3,69,2),(6,73,4),(11,71,2),(14,69,2)],
 [(0,67,4),(6,66,2),(8,64,3),(12,62,3)],
 [(0,66,3),(3,69,2),(6,74,4),(11,76,2),(14,74,2)],
 [(0,73,5),(6,69,3),(10,64,2),(13,69,2)],
 [(0,71,4),(6,73,2),(8,74,3),(12,78,3)],
 [(0,79,4),(6,78,2),(8,76,3),(11,74,2),(14,71,1)],
 [(0,69,3),(3,74,2),(6,78,5),(12,76,2),(14,74,2)],
 [(0,73,3),(3,71,2),(6,69,4),(12,64,3)],
 [(0,67,3),(3,69,2),(6,71,5),(12,74,3)],
 [(0,69,3),(3,74,2),(6,78,4),(11,76,2),(14,74,2)],
 [(0,73,4),(6,69,2),(8,71,2),(10,73,2),(12,76,3)],
 [(0,74,7)]]
for b,(root,notes) in enumerate(chords):
    s=b*16
    air(s,notes,.82 if b<2 else 1.)
    for j,(i,m,l) in enumerate(theme[b]):
        pluck(s+i,m,l,(.82 if b<2 else 1.)*(1 if j==0 else .84)*(.9 if m>=76 else 1))
    if b in [0,1,8,11]:
        bass(s,root,9 if b==11 else 11,.87)
        if b!=11:bass(s+12,root+12,2,.57)
        chord(s,notes,1.2)
    else:
        for i,l,o,a in [(0,2.8,0,1),(3,2,0,.86),(6,1.5,12,.84),(8,3.6,0,1),(12,1.6,0,.88),(14,1,12,.73)]:
            bass(s+i,root+o,l,a)
        for i in [2,6,10,13.98]:chord(s+i,notes,.875 if i in [2,10] else .65)
    if b in [0,11]:
        kick(s,.83)
        if b==0:
            for i in [6,10,14]:hat(s+i,.63,.06,.26)
        continue
    if b==8:
        kick(s,.98)
        snare(s+4,.64)
        for i in [8,10,11,12,13,14,14.5,15,15.5]:
            snare(s+i,.12+.055*(i-8))
        continue
    for i in ([0,6,10] if b%2 else [0,3,7,10]):
        kick(s+i,.99 if i==0 else .76 if i in [3,7] else .91)
    for i in [4,12]:snare(s+i+.043,.91 if b>1 else .69)
    if b%2:snare(s+9.08,.23)
    if b in [3,7,10]:
        for i in [13,14,15]:snare(s+i,.22+.103*(i-13))
    for i in range(16):
        if i%2 and (b==1 or i in [3,7,11]):continue
        a=[.57,.32,.93,.28][i%4]*rng.uniform(.86,1.04)
        hat(s+i+(.086 if i%2 else 0),a,.093 if i in [6,14] else .029,(-.31 if i%2==0 else .54))
    for i in [2,5,8,11,14]:
        t=ts(.13)
        put(top,s+i+.04,noise(t,3700,11900)*env(t,.019,.038),.043,.68 if i%2 else -.64)
for s,a in [(0,.5),(32,1),(64,.7),(96,.78),(128,.65),(144,.9),(176,.88)]:
    cym(s,a)
    if s>0:sweep(s,8 if s!=144 else 15,a)
# Stereo echoes and a synthetic impulse response for early reflections and tail.
def echo(x,delay,amount):
    i=round(delay*step*sr)
    y=bus()
    y[i:]=amount*filt(x[:-i,::-1],[430,5100],'band')
    return y
def room(x):
    t=ts(1.51)
    out=bus()
    for c in [0,1]:
        ir=rng.normal(size=len(t))*env(t,.07,.226,.35)*(t>.021)
        ir=ir/np.linalg.norm(ir)
        for j,g in [(27,.27),(41,.22),(63,.16)]:
            ir[round(sr*(j+4*c)*.001)]+=g
        out[:,c]=fftconvolve(x[:,c],ir)[:n]
    return filt(out,[360,6500],'band')
lead=lead+echo(lead,3,.223)+echo(lead,6,.102)+echo(lead,9,.048)
pad=filt(pad,[155,3210],'band')
wet=room(.21*lead+.14*keys+.057*drum+.08*top+.09*pad)
music=(lead*.86+pad+keys+wet)*(.44+.56*duck[:,None])
mix=music+low*.78*duck[:,None]+drum*.93+top*.92+fx
side=filt((mix[:,0]-mix[:,1])*.5,180,"high")
mix+=.42*side[:,None]*np.array([1,-1])
mix=filt(mix,33,'high')
t=ts(20.)
mix*= (fade(t,.025)*fade(20-t,.73))[:,None]
mix=1.38*np.tanh(mix/1.38)
# BS.1770 K weighting at 48 kHz and 400 ms gating.
def lufs(y):
    y=lfilter([1.53512485958697,-2.69169618940638,1.19839281085285],
              [1,-1.69065929318241,.73248077421585],y,axis=0)
    y=lfilter([1,-2,1],[1,-1.99004745483398,.99007225036621],y,axis=0)
    e=(y*y).sum(axis=1).reshape(-1,4800).mean(axis=1)
    p=np.convolve(e,np.ones(4)*.25,'valid')
    p=p[p>10**((-70+.691)/10)]
    return -.691+10*np.log10(p[p>.1*p.mean()].mean())
mix*=10**((-19.5-lufs(mix))/20)
pk=np.abs(resample_poly(mix,4,1,axis=0)).max()
print('Integrated LUFS',lufs(mix),'dBTP',20*np.log10(pk),'correlation',np.corrcoef(mix.T)[0,1])
print('RMS per bar',np.round(10*np.log10((mix**2).reshape(12,-1).mean(axis=1)),1))
assert pk<.98
pcm=np.rint(mix*32767+rng.triangular(-1,0,1,mix.shape)).astype('<i2')
pcm[:2]=pcm[-2:]=0
with wave.open(str(Path(__file__).with_name("score.wav")),'wb') as f:
    f.setparams((2,2,sr,n,'NONE','not compressed'))
    f.writeframes(pcm.tobytes())
