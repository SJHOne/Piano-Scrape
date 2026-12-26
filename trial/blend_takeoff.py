"""Piano Scrape's groans in the place of the first six in the take-off's layer, as loud, and the two moans kept."""
import sys, numpy as np, soundfile as sf
from scipy.signal import butter, sosfilt, resample_poly
o = sys.argv[1]; old, r = sf.read(o + "/layer Groans.wav"); old, r = old[:96000 * 40], 48000; old = resample_poly(old, 1, 2); new, r2 = sf.read(sys.argv[2]); assert r == r2 == 48000
s = lambda t: int(t * r); mid = lambda x: sosfilt(butter(2, [200, 4000], "band", fs=r, output="sos"), x)
rms = lambda x: np.sqrt(np.mean(x ** 2)); G = [(6.95, 8.1), (8.55, 9.95), (10.3, 11.7), (12.05, 13.4), (13.9, 15.2), (15.6, 17.3)]
start = 6.8 + .5 - .28; y = np.zeros(max(len(old), s(start) + len(new))); y[s(start):s(start) + len(new)] = new
a, b = mid(old), mid(y); gain = np.mean([20 * np.log10(rms(a[s(p + .5):s(q + .5)]) / rms(b[s(p + .5):s(q + .5)])) for p, q in G]); y *= min(10 ** (gain / 20), .95 / abs(y).max())
print("old layer, dB each:", [round(20 * np.log10(rms(a[s(p + .5):s(q + .5)])), 1) for p, q in G], "gain", round(gain, 1), "peak", round(abs(y).max(), 2))
join, f = s(17.6), s(.25); w = np.clip((np.arange(len(y)) - join) / f, 0, 1); full = np.zeros(len(y)); full[:len(old)] = old
out = y * np.cos(w * np.pi / 2) + full * np.sin(w * np.pi / 2); sf.write(o + "/scraped.wav", np.clip(out, -.99, .99), r, subtype="PCM_24")
