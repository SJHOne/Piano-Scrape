"""How near each take-off comes to the finished effect, over the six groans. Octave balance and how much the groans swell."""
import sys, numpy as np, librosa
from scipy.signal import butter, sosfilt
o = sys.argv[1]; G = [(6.95, 8.1), (8.55, 9.95), (10.3, 11.7), (12.05, 13.4), (13.9, 15.2), (15.6, 17.3)]; bands = [150, 300, 600, 1200, 2400, 4800]; r = 48000
def go(name, f, lead):
    x, _ = librosa.load(f, sr=r, duration=30); x = x[int(lead * r):]; lv = []; e = []
    for lo in bands:
        y = sosfilt(butter(4, [lo, lo * 2], "band", fs=r, output="sos"), x); lv.append(10 * np.log10(np.mean([np.mean(y[int(a * r):int(b * r)] ** 2) for a, b in G])))
    y = sosfilt(butter(4, [300, 4800], "band", fs=r, output="sos"), x); w = int(.05 * r); env = 10 * np.log10(np.convolve(y ** 2, np.ones(w) / w, "same")[int(6.9 * r):int(17.3 * r)][::480] + 1e-9); lv = np.array(lv); return name, lv - lv.max(), env
a = go("the effect", "E:/Claude/TARDIS Piano/TARDIS - Brian Hodgson.mp3", 0); best = None
print(a[0], np.round(a[1], 1), "swing", round(np.percentile(a[2], 90) - np.percentile(a[2], 10), 1))
for n, f in (("present", "8 TARDIS take-off"), ("scraped", "9 take-off, scraped")):
    b = go(n, f"{o}/{f}.wav", .5); print(n, np.round(b[1], 1), "swing", round(np.percentile(b[2], 90) - np.percentile(b[2], 10), 1), "balance out by", round(np.sqrt(np.mean((b[1] - a[1]) ** 2)), 1), "dB; swelling follows it", round(np.corrcoef(a[2], b[2])[0, 1], 2))
for n, f in (("present", "8 TARDIS take-off"), ("scraped", "9 take-off, scraped")):
    c = []
    for d in range(-30, 31, 2):
        b = go(n, f"{o}/{f}.wav", .5 + d / 100); c.append((round(np.corrcoef(a[2], b[2])[0, 1], 2), d / 100))
    print(n, "best (likeness, seconds late):", max(c))
