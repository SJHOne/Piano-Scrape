"""Measures the engine's sounds against the approved trials. Usage: compare.py folder"""
import sys,numpy as np,soundfile as sf,librosa,scrape_model_2 as m
from pathlib import Path
F=Path(sys.argv[1]); get=lambda p:(lambda x,r:librosa.resample(x,orig_sr=r,target_sr=m.sr))(*sf.read(p)); here=Path(__file__).parent
five=[(i*1.8+.1,i*1.8+1.2) for i in range(5)]+[(9.1,11.6)]
for n,p,segs,t0 in (('trial 3',here/'3 groans, softer.wav',m.G,6.8),('engine groans',F/'groans.wav',m.G,6.8),('trial 4',here/'4 groans, softest, tape pushed hard.wav',m.G,6.8),('engine pressed',F/'pressed.wav',m.G,6.8),('trial 5',here/'5 five strings, then across them.wav',five,0),('engine strings',F/'strings.wav',five,0),('demo',None,m.D,0),('engine raw',F/'raw.wav',[(.1,1.2),(2.1,3.2),(4.1,5.2)],0)):
    y=m.ref['demo'] if p is None else get(p); m.measure(n,y,segs,t0)
    if p and p.parent==F: print('      peak %.2f'%abs(y).max(), 'rms by stroke',[round(20*np.log10(np.sqrt(np.mean(y[int((a-t0)*m.sr):int((b-t0)*m.sr)]**2))+1e-9),1) for a,b in segs])
