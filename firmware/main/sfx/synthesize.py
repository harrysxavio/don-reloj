"""Regenerate the original Don effects; external sources documented separately.
Run with Python 3, NumPy and SciPy. This is not needed to build the firmware.
"""
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfilt

OUT = Path(__file__).parent
RATE = 16000
RNG = np.random.default_rng(16173)

def times(length):
    return np.arange(round(length * RATE)) / RATE

def fade(t, attack=.005, release=.04):
    return np.minimum(1, np.minimum(t/attack, (t[-1]-t)/release))

def partial(t, freq):
    return np.sin(np.cumsum(np.broadcast_to(freq, t.shape))*(2*np.pi/RATE))

def noise(t, band):
    return sosfilt(butter(2, band, btype='bandpass', fs=RATE, output='sos'), RNG.normal(0, 1, len(t)))

def overlay(signal, clip, start):
    idx = round(start * RATE)
    signal[idx:idx+len(clip)] += clip

def wav(name, signal, peak):
    samples = np.rint(signal * peak / max(abs(signal))).astype('<i2')
    with wave.open(str(OUT / (name + '.wav')), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(samples.tobytes())

# Wobbling sprung doorstop, with two decaying resonant overtones.
t = times(.65)
f = 172 + 228*np.exp(-t/.068) + 32*np.sin(2*np.pi*18*t)*np.exp(-t/.29)
waveform = partial(t, f) + .39*partial(t, 2.23*f) + .15*partial(t, 3.47*f)
wav('boing', waveform*np.exp(-t/.22)*fade(t), 14800)

# Two toy duck calls where narrowing high partials make the squawk.
b = np.zeros(round(.75 * RATE))
for offset, length, base, scale in [(0, .24, 421, 1), (.29, .37, 340, .9)]:
    t = times(length)
    f = base + 135*np.exp(-t/.059) - 80*t/length + 13*np.sin(2*np.pi*23*t)
    squawk = sum(w*partial(t, k*f) for k,w in [(1,.78),(2,.64),(3,.44),(4,.28),(5,.12)])
    overlay(b, scale*(squawk+.18*noise(t, [1100,3600]))*fade(t, .035, .09), offset)
wav('duck', b, 14200)

# Five-note glockenspiel fanfare and quietly ringing chord.
b = np.zeros(round(.95 * RATE))
for start,f,amp in [(0,523.25,1),(.12,659.25,1),(.24,783.99,1),(.38,1046.5,1),
                    (.38,659.25,.35),(.38,783.99,.35),(.38,1318.51,.21)]:
    t = times(.54 if start>=.38 else .33)
    z = sum(w*partial(t,k*f)*np.exp(-t/d) for k,w,d in [(1,1,.19),(2.004,.29,.10),(3.011,.12,.055)])
    overlay(b, amp*z*fade(t, .004, .04), start)
wav('tada', b, 14500)

# A little bubble and a higher sparkle.
t = times(.22)
f = 570+690*np.exp(-t/.014) + 62*np.sin(2*np.pi*20*t)
x = (partial(t,f)+.30*noise(t,[600,2300]))*np.exp(-t/.029)
x += .22*partial(t,1684)*np.exp(-t/.058)
wav('pop', x*fade(t, .001, .012), 13000)

# Three knocks. Each is a wooden thud with two short low resonances.
b = np.zeros(round(.88 * RATE))
for start,strength in [(0,1),(.185,.9),(.411,.94)]:
    t = times(.265)
    x = .73*partial(t, 176)*np.exp(-t/.044) + .63*partial(t, 366)*np.exp(-t/.024)
    x += .47*noise(t,[690,3320])*np.exp(-t/.017)
    overlay(b, strength*x*fade(t,.001,.018),start)
wav('knocks', b, 15600)

# Two gentle huffs and one long wind gust, good on a small watch speaker.
b = np.zeros(round(2.45*RATE))
for start,length,amp in [(0,.32,.61),(.36,.31,.73),(.78,1.61,1)]:
    t = times(length)
    envelope = (np.sin(np.pi*t/length))**1.25
    lfo = .85+.15*np.sin(2*np.pi*t*7.1)
    x = noise(t,[380,2150]) + .41*noise(t,[155,595])
    x += .14*partial(t,286+110*t+34*np.sin(2*np.pi*t*2.2))
    overlay(b,x*envelope*amp*lfo,start)
wav('wind', b,12250)

# Four little masonry taps: a ringing ceramic tick and a dead sandier tail.
b=np.zeros(round(.9*RATE))
for i,start in enumerate([0,.137,.302,.493]):
    t = times(.21)
    x = .42*partial(t,312+i*17)*np.exp(-t/.029) + .37*partial(t,1352+i*55)*np.exp(-t/.019)
    x += noise(t,[790,3170])*np.exp(-t/.012)
    overlay(b, x*fade(t,.001,.016)*(.8 + (i % 2)*.2),start)
wav('bricks', b,14750)

# Two playful pig snorts. Formants and shaped noise, no animal recording.
b=np.zeros(round(.88*RATE))
for start,length,base in [(0,.32,121),(.374,.43,103)]:
    t=times(length)
    f=base+55*np.sin(np.pi*t/length) + 9*np.sin(t*2*np.pi*28)
    sound = .37*partial(t,f) + .34*partial(t,4*f) + .14*partial(t,7*f)
    sound += .52*noise(t,[370,1550]) + .19*noise(t,[1230,2480])
    envelope = (fade(t, .055, .10))**.6 * (.65 + .35*np.sin(t*2*np.pi*24)**2)
    overlay(b,sound*envelope,start)
wav('pig', b,13900)
