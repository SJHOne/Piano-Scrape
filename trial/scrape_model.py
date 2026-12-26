"""Rough trial of a calculated piano string scrape. Writes two WAVs and comparison.png beside itself."""
import numpy as np,librosa,soundfile as sf,matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy.signal import lfilter,butter,sosfilt,fftconvolve
sr=44100; R=np.random.default_rng(1963); OUT='E:/Claude/TARDIS Piano/trial/'
REF={'demo':'Tardis sound effect.mp3','full':'TARDIS - Brian Hodgson.mp3'}      # measured only, never used as sound
ref={k:(lambda x,r:librosa.resample(x.mean(1),orig_sr=r,target_sr=22050))(*sf.read(OUT+'../'+v,always_2d=True)) for k,v in REF.items()}
E=[50,100,200,400,800,1600,3200,6400,11000]
def bands(s,r):
    P=abs(np.fft.rfft(s*np.hanning(len(s))))**2; k=np.fft.rfftfreq(len(s),1/r); v=np.array([10*np.log10(P[(k>=l)&(k<h)].sum()+1e-20) for l,h in zip(E,E[1:])]); return v-v.max()
def scrape(lasts,peak,start=.35,end=.45,lean=.55,wrap=.0012,L=1.6,f0=41,tail=1.2,rough=1.0,noise=2.2,shelf=(0,)*8):
    """peak: turns of copper crossed a second at the fastest. No recording is used."""
    n=int((lasts+tail)*sr); t=np.arange(n)/sr; u=np.clip(t/lasts,0,1)
    v=np.where(t<lasts,np.interp(u,[0,lean*.5,lean,(1+lean)/2,1],[start,.8,1,.85,end]),0)
    w=np.convolve(R.standard_normal(n//400+3),np.ones(6)/6,'same'); v*=1+.06*np.interp(t*sr/400,np.arange(len(w)),w)      # an unsteady hand
    turn=np.cumsum(v)*peak/sr; at=.12+turn*wrap/L                                                                        # place along the string, 0 to 1
    hit=np.flatnonzero(np.diff(np.floor(turn))>0); e=np.zeros(n); hit=np.clip(hit+(R.standard_normal(len(hit))*rough*.12*sr/peak).astype(int),0,n-1); np.add.at(e,hit,(1+.8*rough*R.standard_normal(len(hit)))*v[hit]); e=lfilter(*butter(1,900,fs=sr),e)*4
    press=np.clip(np.minimum(t/.12,(lasts-t)/.06),0,1); e=e*press*30+noise*R.standard_normal(n)*press*v*(.45+.55*(.5+.5*np.cos(2*np.pi*turn)))
    y=np.zeros(n); B=1.2e-4
    for k in range(1,160):                                                                                               # the string's own notes, stretched by its stiffness
        f=k*f0*np.sqrt(1+B*k*k)*(1+.012*R.standard_normal())
        if f>7000: break
        d=1/(3+f/130); q=np.exp(-1/(d*sr)); y+=lfilter([1-q],[1,-2*q*np.cos(2*np.pi*f/sr),q*q],e*np.sin(np.pi*k*at))*.3*np.exp(.7*R.standard_normal())/ (1+f/1500)*2*np.pi*f/200
    for f,g,bw in ((745,1,28),(1720,1.1,70),(2650,.9,120),(3700,.7,160),(4770,.7,200)):                                    # ringing along its length, and the frame
        q=np.exp(-np.pi*bw/sr); y+=g*22*lfilter([1-q],[1,-2*q*np.cos(2*np.pi*f/sr),q*q],e)
    y+=.25*np.append(0,np.diff(e))
    return y
def colour(y,g):
    F=np.fft.rfft(y); k=np.fft.rfftfreq(len(y),1/sr); c=np.sqrt(np.array(E[:-1])*np.array(E[1:])); return np.fft.irfft(F*10**(np.interp(np.log(np.maximum(k,20)),np.log(c),g)/20),len(y))
norm=lambda y,p=.7:y*p/abs(y).max()
# 1. the raw scrape, against the demonstration
want=np.mean([bands(ref['demo'][int(a*22050):int(b*22050)],22050) for a,b in((32.1,33.4),(34.2,35.5),(36.1,37.35))],0)
raw=[scrape(1.2,p) for p in(560,500,680)]; plain=np.mean([bands(y[:int(1.25*sr)],sr) for y in raw],0)
g=np.zeros(8)
for _ in range(6): g+=.8*(want-np.mean([bands(colour(y,g)[:int(1.25*sr)],sr) for y in raw],0)); g-=g[3]
g=np.clip(g,-20,20); raw=[colour(y,g) for y in raw]; got=np.mean([bands(y[:int(1.25*sr)],sr) for y in raw],0)
print('bands Hz   ',E); print('demo       ',want.round(1)); print('model plain',plain.round(1)); print('model + one tone curve',got.round(1),'curve',g.round(1))
one=np.concatenate([y[:int(2.0*sr)] for y in raw]); sf.write(OUT+'1 raw scrapes, calculated.wav',norm(one),sr)
# 2. the groans: scraped twice as fast, dubbed an octave down, turned over where marked, tone, tape echo, plate
f=ref['full']; G=[(6.95,8.1),(8.55,9.95),(10.3,11.7),(12.05,13.4),(13.9,15.2),(15.6,17.3)]
target=np.mean([bands(f[int(a*22050):int(b*22050)],22050) for a,b in G],0)
def slow(y,semi): r=2**(semi/12); m=int(len(y)/r); return np.interp(np.arange(m)*r,np.arange(len(y)),sosfilt(butter(6,min(.98,r)*.45*sr*.98,fs=sr,output='sos'),y))
mix=np.zeros(int(16*sr))
for (a,b),p,semi,over in zip(G,(1300,1300,1150,1150,1230,1230),(-12,-12,-12,-12,-14,-14),(0,0,0,1,0,0)):
    r=2**(semi/12); y=slow(colour(scrape((b-a)*r,p,start=.55,end=.5,tail=.1),g),semi)
    if over: y=y[::-1]
    m=np.arange(len(y))/sr; y=y*np.clip(m/.15,0,1)*np.clip((len(y)/sr-m)/.2,0,1); s=int((a-6.8)*sr); mix[s:s+len(y)]+=norm(y)
dry=mix.copy(); d=int(.43*sr); 
for i in range(1,5): mix[d*i:]+=.32**i*sosfilt(butter(2,[180,2500/i],'band',fs=sr,output='sos'),dry)[:-d*i]
ir=R.standard_normal(int(2.2*sr))*np.exp(-np.arange(int(2.2*sr))/(.45*sr)); wet=fftconvolve(dry,ir)[:len(mix)]; mix+=.22*wet*np.sqrt((dry**2).mean()/(wet**2).mean())*2
h=np.zeros(8); use=slice(2,8)
seg=lambda y:np.mean([bands(y[int((a-6.8)*sr):int((b-6.8)*sr)],sr) for a,b in G],0)
b0=seg(mix)
for _ in range(6): h[use]+=.8*(target-seg(colour(mix,h)))[use]; h-=h[3]
h=np.clip(h,-20,20); h[:2]=h[2]; out=colour(mix,h)
print('groans     ',target.round(1)); print('ours, first',b0.round(1)); print('ours + tone',seg(out).round(1),'curve',h.round(1),'(below 200 Hz the original is mostly its separate hum)')
sf.write(OUT+'2 groans, calculated.wav',norm(out),sr)
fig,a=plt.subplots(2,2,figsize=(24,18))
def show(ax,y,r,t):
    y=librosa.resample(y,orig_sr=r,target_sr=22050); S=librosa.amplitude_to_db(abs(librosa.stft(y,n_fft=8192,win_length=2048,hop_length=128)),ref=np.max); k=librosa.fft_frequencies(sr=22050,n_fft=8192); m=k<4000; ax.pcolormesh(np.arange(S.shape[1])*128/22050,k[m],S[m],vmin=-60,vmax=-5,cmap='magma',shading='nearest'); ax.set_title(t,fontsize=20)
show(a[0,0],ref['demo'][int(31.98*22050):int(37.8*22050)],22050,'demonstration'); show(a[1,0],one,sr,'calculated scrape')
show(a[0,1],f[int(6.8*22050):int(18*22050)],22050,'finished effect, groans'); show(a[1,1],out[:int(11.2*sr)],sr,'calculated groans')
plt.tight_layout(); plt.savefig(OUT+'comparison.png',dpi=65)
