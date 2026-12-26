"""Second trial: softer, and with a choice of string. Writes WAVs beside itself. The recordings are measured only."""
import numpy as np,librosa,soundfile as sf
from pathlib import Path
from scipy.signal import lfilter,butter,sosfilt,sosfiltfilt,fftconvolve
from scipy.ndimage import median_filter
sr=44100; OUT=Path(__file__).parent; R=np.random.default_rng(1963)
ref={k:(lambda x,r:librosa.resample(x.mean(1),orig_sr=r,target_sr=sr))(*sf.read(OUT.parent/v,always_2d=True)) for k,v in {'demo':'Tardis sound effect.mp3','full':'TARDIS - Brian Hodgson.mp3'}.items()}
G=[(6.95,8.1),(8.55,9.95),(10.3,11.7),(12.05,13.4),(13.9,15.2),(15.6,17.3)]; D=[(32.1,33.4),(34.2,35.5),(36.1,37.35)]
E=[200,400,800,1600,3200,6400]
def spec(s): return np.fft.rfftfreq(8192,1/sr),np.mean(abs(librosa.stft(s,n_fft=8192,hop_length=1024))**2,1)
def bands(s): k,P=spec(s); v=np.array([10*np.log10(P[(k>=l)&(k<h)].sum()+1e-20) for l,h in zip(E,E[1:])]); return (v-v[1]).round(1)
def ring(s,lo=300,hi=3000):      # how far single notes stand out of the sound around them, in dB: higher is more metallic
    k,P=spec(s); d=10*np.log10(P+1e-20); d-=median_filter(d,41); m=(k>lo)&(k<hi); return round(float(np.percentile(d[m],97)),1)
def measure(name,y,segs,t0=0): a=[y[int((p-t0)*sr):int((q-t0)*sr)] for p,q in segs]; print(f'{name:34s} ring {np.mean([ring(s) for s in a]):4.1f} dB   balance',np.mean([bands(s) for s in a],0).round(1))
KEYS=dict(f0=41.,L=1.6,wrap=1.2)
def scrape(lasts,peak,f0=41.,L=1.6,start=.35,end=.45,lean=.55,wrap=1.2,tail=.6,soft=1.,noise=2.2):
    n=int((lasts+tail)*sr); t=np.arange(n)/sr; u=np.clip(t/lasts,0,1); x=np.linspace(0,1,200)
    hand=np.convolve(np.pad(np.interp(x,[0,lean*.5,lean,(1+lean)/2,1],[start,.8,1,.85,end]),20,'edge'),np.hanning(41)/np.hanning(41).sum(),'valid')
    v=np.where(t<lasts,np.interp(u,x,hand),0); w=np.convolve(R.standard_normal(n//400+8),np.ones(6)/6,'same'); v*=1+.06*np.interp(t*sr/400,np.arange(len(w)),w)
    turn=np.cumsum(v)*peak/sr; at=.12+turn*wrap*.001/L
    hit=np.flatnonzero(np.diff(np.floor(turn))>0); e=np.zeros(n); hit=np.clip(hit+(R.standard_normal(len(hit))*.12*sr/peak).astype(int),0,n-1); np.add.at(e,hit,(1+.8*R.standard_normal(len(hit)))*v[hit]); e=lfilter(*butter(1,900,fs=sr),e)*4
    press=np.clip(np.minimum(t/.12,(lasts-t)/.08),0,1); e=e*press*30+noise*R.standard_normal(n)*press*v*(.45+.55*(.5+.5*np.cos(2*np.pi*turn)))
    y=np.zeros(n)
    for one in (-.4,.5):                                  # a pair of strings, a little apart, damped by the hand and by one another
        for k in range(1,200):
            f=k*(f0+one*f0/60)*np.sqrt(1+1.2e-4*k*k)*(1+.008*R.standard_normal())
            if f>5000: break
            d=1/(3+f/130*(1+2.2*soft)); q=np.exp(-1/(d*sr)); y+=lfilter([1-q],[1,-2*q*np.cos(2*np.pi*f/sr),q*q],e*np.sin(np.pi*k*at))*.22*np.exp(.3*R.standard_normal())/(1+f/1500)*2*np.pi*f/200/np.sqrt(d)*np.sqrt(1/(3+f/130))
    for f,g,bw in ((745,1,60),(1720,.8,220),(2650,.5,420),(3700,.3,600),(4770,.2,800)):
        f*=(1.6/L)**.5; bw*=.5+.5*soft; q=np.exp(-np.pi*bw/sr); y+=g*22*lfilter([1-q],[1,-2*q*np.cos(2*np.pi*f/sr),q*q],e)*(bw/60)**.5*.6
    return y
def tilt(y,g,c=(280,560,1130,2260,4500)): F=np.fft.rfft(y); k=np.fft.rfftfreq(len(y),1/sr); return np.fft.irfft(F*10**(np.interp(np.log(np.maximum(k,20)),np.log(c),g)/20),len(y))
def tape(y,drive,top,flutter=.0012):
    """Too loud on to tape: treble is pushed before the squash and pulled after it, so the highs give way first. Then lost highs and unsteady speed."""
    y=y/np.sqrt(np.mean(y[abs(y)>1e-4*abs(y).max()]**2)); up=butter(1,2500,'high',fs=sr,output='sos'); z=np.repeat(y+1.2*sosfilt(up,y),1)
    z4=librosa.resample(z*drive,orig_sr=sr,target_sr=4*sr); z=librosa.resample(np.tanh(z4),orig_sr=4*sr,target_sr=sr)[:len(y)]/drive
    z=sosfilt(butter(1,top*.55,fs=sr,output='sos'),z); z=sosfilt(butter(2,top,fs=sr,output='sos'),z)
    t=np.arange(len(z))/sr; p=np.arange(len(z))+sr*(flutter/(2*np.pi*.9)*np.sin(2*np.pi*.9*t)+flutter*.5/(2*np.pi*9)*np.sin(2*np.pi*9*t)); return np.interp(p,np.arange(len(z)),z)
def slow(y,semi): r=2**(semi/12); return np.interp(np.arange(int(len(y)/r))*r,np.arange(len(y)),sosfilt(butter(6,r*.44*sr,fs=sr,output='sos'),y))
norm=lambda y,p=.6:y*p/abs(y).max()
def save(n,y): sf.write(OUT/n,norm(y),sr); print('wrote',n)
def groans(soft,drive,top):
    mix=np.zeros(int(16*sr))
    for (a,b),p,semi,over in zip(G,(1300,1300,1150,1150,1130,1130),(-12,-12,-12,-12,-14,-14),(0,0,0,1,0,0)):
        y=slow(scrape((b-a)*2**(semi/12),p,start=.55,end=.5,tail=.1,soft=soft),semi)
        if over: y=y[::-1]
        m=np.arange(len(y))/sr; y=y*np.sin(np.clip(m/.25,0,1)*np.pi/2)*np.sin(np.clip((len(y)/sr-m)/.3,0,1)*np.pi/2); s=int((a-6.8)*sr); mix[s:s+len(y)]+=norm(y)
    dry=tape(mix,drive,top); mix=dry.copy(); d=int(.43*sr)
    for i in range(1,5): mix[d*i:]+=.32**i*sosfilt(butter(2,[150,1800/i],'band',fs=sr,output='sos'),dry)[:-d*i]
    n=int(2.2*sr); ir=sosfilt(butter(1,1800,fs=sr,output='sos'),R.standard_normal(n))*np.exp(-np.arange(n)/(.45*sr)); wet=fftconvolve(dry,ir)[:len(mix)]; mix+=.4*wet*np.sqrt((dry**2).mean()/(wet**2).mean())
    want=np.mean([bands(ref['full'][int(a*sr):int(b*sr)]) for a,b in G],0); g=np.zeros(5); seg=lambda y:np.mean([bands(y[int((a-6.8)*sr):int((b-6.8)*sr)]) for a,b in G],0)
    for _ in range(6): g+=.8*(want-seg(tilt(mix,g)))
    g=np.clip(g,-12,6); print('   tone curve',g.round(1)); return tilt(mix,g)
if __name__=='__main__':
    measure('finished effect',ref['full'],G); measure('demonstration',ref['demo'],D)
    for n in ('1 raw scrapes, calculated.wav','2 groans, calculated.wav'):
        y=sf.read(OUT/n)[0]; measure('first trial: '+n[:8],y,[(.05,1.2),(2.05,3.2),(4.05,5.2)] if n[0]=='1' else G,0 if n[0]=='1' else 6.8)
    A=groans(1,.6,5200); measure('3 softer',A,G,6.8); save('3 groans, softer.wav',A)
    B=tape(groans(1.8,1.6,3600),1.1,3400); measure('4 softest, tape pushed hard',B,G,6.8); save('4 groans, softest, tape pushed hard.wav',B)
    # five strings under the same stroke, lowest first: thinner copper and shorter strings going up. Then a stroke that slides over all of them.
    S=[(29,1.9,1.7),(37,1.75,1.4),(49,1.6,1.1),(65,1.4,.85),(87,1.2,.65)]; row=[]
    for f0,L,wrap in S: y=scrape(1.3,.62/(wrap*.001),f0=f0,L=L,wrap=wrap,soft=1,tail=.5); row.append(norm(tape(y,.6,6500)))
    glide=np.zeros(int(3.2*sr))
    for i,(f0,L,wrap) in enumerate(S):
        y=norm(scrape(.75,.75/(wrap*.001),f0=f0,L=L,wrap=wrap,soft=1,start=.8,end=.8,tail=.7)); s=int(i*.42*sr); y=y[:len(glide)-s]; glide[s:s+len(y)]+=y
    save('5 five strings, then across them.wav',np.concatenate(row+[norm(tape(glide,.6,6500))]))
