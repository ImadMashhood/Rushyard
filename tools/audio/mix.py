"""Render Rushyard's field mic, broadcast and control effects. Run from any directory."""
from pathlib import Path
from functools import lru_cache
import subprocess
import numpy as np
from scipy.signal import butter, sosfilt, resample, fftconvolve
from scipy.io import wavfile

ROOT=Path(__file__).resolve().parents[2]/'art/Sound'
DEST=ROOT/'Bank'
DEST.mkdir(exist_ok=True)
SR=48000
rng=np.random.default_rng(777)
def n(t):return int(round(t*SR))
def peak(x):return x/max(.000001,np.max(abs(x)))
def filt(x,cut,kind='low'):
    return sosfilt(butter(2,cut,btype=kind,fs=SR,output='sos'),x,axis=0)
@lru_cache(None)
def raw(key):
    src=ROOT/'Source'/key
    if src.with_suffix('.wav').exists():
        rate,x=wavfile.read(src.with_suffix('.wav'))
        x=x.astype(float)/32768
        return x if rate==SR else resample(x,round(len(x)*SR/rate),axis=0)
    b=subprocess.check_output(['ffmpeg','-v','error','-i',str(src.with_suffix('.ogg')),'-f','f32le','-ar',str(SR),'-ac','1','-'])
    return np.frombuffer(b,'<f4').astype(float)
def fade(a,attack=.001,tail=.02):
    x=a.copy()
    m,l=min(len(x),n(attack)),min(len(x),n(tail))
    if m:x[:m]*=np.linspace(0,1,m).reshape((-1,)+(1,)*(x.ndim-1))
    if l:x[-l:]*=np.linspace(1,0,l).reshape((-1,)+(1,)*(x.ndim-1))
    return x
def rate(x,r):
    return resample(x,max(1,round(len(x)/r)),axis=0)
def cut(key,t=0,end=None,speed=1,low=17000):
    x=raw(key)[n(t):None if end is None else n(end)]
    if x.ndim>1:x=x.mean(axis=1)
    x=peak(filt(filt(x,38,'high'),low))
    x=x[max(0,np.where(abs(x)>.045)[0][0]-220):]
    return fade(rate(x,speed))
def stack(*items):
    out=np.zeros(max(n(t)+len(x) for t,g,x in items))
    for t,g,x in items:out[n(t):n(t)+len(x)]+=g*x
    return out
def thud(f,d=.30):
    t=np.arange(n(d))/SR
    return fade(np.sin(2*np.pi*(t*f+2*(1-np.exp(-32*t))))*np.exp(-5*t/d),.004)
def air(d,low):
    t=np.linspace(0,1,n(d))
    return peak(filt(rng.normal(size=len(t)),low)*np.sin(np.pi*t)**2)
# Scattered early concrete returns, then a short diffuse stadium response.
t=np.arange(n(.94))/SR
ir=filt(rng.normal(size=len(t)),4150)*np.exp(-5.9*t)*np.clip((t-.052)*12,0,1)
ir=ir/np.linalg.norm(ir)*.44
for delay,level in [(.063,.33),(.113,.24),(.157,.18),(.228,.13)]:ir[n(delay)]+=level
def emit(name,x,room=.12,level=.79):
    if room:x=stack((0,1,x),(0,room,fftconvolve(x,ir)))
    x=filt(x,32,'high')
    x=level*peak(np.tanh(1.7*peak(x)))
    wavfile.write(DEST/(name+'.wav'),SR,np.int16(np.round(fade(x,.0006,.022)*32767)))
def arena(name,key,start,end,level,release,loop=0,cutoff=12300):
    x=filt(filt(raw(key)[n(start):n(end)],75,'high'),cutoff)
    if loop:
        l=n(loop)
        k=np.linspace(0,np.pi/2,l)[:,None]
        x=np.concatenate((x[l:-l],x[-l:]*np.cos(k)+x[:l]*np.sin(k)))
    else:x=fade(x,.035,release)
    x=x*level/max(1e-6,np.sqrt(np.mean(x*x)))
    wavfile.write(DEST/(name+'.wav'),SR,np.int16(np.tanh(x)*32767))
arena('Stands','stands',3.3,29.9,.138,0,3.5,4600)
arena('Surge','roar',3.3,15,.15,0,2.25,8300)
arena('Score','roar',1.14,10,.18,3.3)
arena('Cheer','roar',1.15,5.5,.16,2)
arena('Groan0','gasp',.84,5.56,.146,1.6)
arena('Groan1','gasp',6.07,10.9,.146,1.5)
arena('Rise','stands',11.75,17.7,.155,2.15)
for i,(s,e) in enumerate([(12.08,12.57),(12.10,13.28),(15.17,16.45)]):
    emit('Whistle'+str(i),cut('field',s,e,.94,8800),.49,.49)
for i,key in enumerate(['ready','set','go','war_go_go_go','war_look_out']):
    emit('Call'+str(i),cut(key,speed=.93,low=6900),.41,.71)
def fx(key,i):return cut(key+'_00'+str(i))
def swish(i):return cut('swish_'+str(2+i%3))
def cloth(i):return cut('cloth'+str(1+i%3))
def pad(i):
    s=[.04,4.33,7.14,10.65,14.14][i%5]
    return cut('pads',s,s+.71)
def hands(i):
    s=[6.1,7.86,9.72][i%3]
    return cut('field',s,s+.36)
for i,s in enumerate([.08,2,3.59,6.84,8.53,10.43,12.12]):
    emit('Effort'+str(i),cut('effort',s,s+.64,.87+.04*(i%3)),.24)
for i in range(5):
    grass=fx('footstep_grass',i)
    soft=fx('impactSoft_heavy',i)
    shell=fx('impactPlate_light',i)
    wood=fx('impactWood_light',i)
    punch=fx('impactPunch_heavy',i)
    trim=fx('impactGeneric_light',i)
    # Isolated strides from Joseph Sardin's CC0 field recording, no synthetic drum.
    start=(5.52,5.83,7.325,7.59,9.66)[i]
    turf=fade(cut('grass1844',start,start+.217,.94,7200),.003,.071)
    emit('Step'+str(i),stack((0,1,turf),(.008,.34,filt(turf,540))),.016,.69)
    emit('Clash'+str(i),stack((0,.70,rate(wood,.84)),(.004,1,pad(i)),(.012,.46,punch),(.021,.29,rate(shell,.68)),(.063,.24,cloth(i))),.31)
    emit('Land'+str(i),stack((0,.87,rate(pad(i),.85)),(.002,.45,grass),(.02,.42,thud(68,.25)),(.1,.17,cloth(i))),.16)
    emit('Catch'+str(i),stack((0,.76,rate(hands(i),.79+.055*i)),(.001,.55,soft),(.01,.23,thud(118,.1)),(.029,.22,cut('handleSmallLeather'))),.17)
    emit('Skip'+str(i),stack((0,.69,rate(pad(1),1.82+i*.09)),(0,.38,trim),(.016,.29,grass),(.006,.62,thud(130+i*11,.13))),.19)
    if i>=3:continue
    emit('Crush'+str(i),stack((0,.72,rate(wood,.68)),(.004,.59,hands(i)),(.015,1,pad(i+2)),(.011,.87,thud(48+i*4,.47)),(.04,.35,rate(shell,.55)),(.099,.28,rate(punch,.76)),(.138,.26,air(.41,1900))),.44,.91)
    emit('Cut'+str(i),stack((0,.7,grass),(.013,.42,thud(94,.16)),(.053,.64,rate(grass,.76)),(.034,.31,cloth(i))),.11)
    emit('Snap'+str(i),stack((0,.50,rate(hands(i),.87)),(.012,.84,soft),(.062,.29,cut('dropLeather')), (.07,.13,cloth(i))),.19)
    emit('Throw'+str(i),stack((0,.30,fade(rate(swish(i),1.2),.033)),(.007,.20,cloth(i)),(.013,.12,trim),(.025,.53,air(.19,2350))),.13)
    emit('Tip'+str(i),stack((0,.69,rate(hands(i),1.35)),(.002,.49,wood),(.01,.2,thud(158,.08))),.21)
    emit('Rush'+str(i),stack((0,.33,fade(rate(swish(i),.8),.035)),(.017,.68,air(.34,1750)),(.06,.14,cloth(i))),.09)
emit('Gear',stack((0,.42,cut('beltHandle1')),(.03,.52,cut('metalClick')),(.01,.6,cloth(0))),.03)
emit('Laces',stack((0,.65,cut('handleSmallLeather')),(.06,.35,air(.35,1000))),.04)
emit('Break',stack((0,.62,air(.42,480)),(.035,.85,thud(52,.85)),(.14,.55,rate(swish(0),.48)),(.5,.28,air(.86,950))),.44)
emit('Pulse',stack((0,.7,thud(60,.15)),(.138,.54,thud(53,.18))),.08)
emit('Race',stack((0,.86,rate(swish(1),.62)),(.09,.66,thud(71,.3)),(.1,.49,cut('metalClick'))),.25)
emit('Salute',stack((0,.35,air(.56,800)),(.18,.77,thud(55,.75)),(.2,.74,rate(pad(2),.67)),(.49,.37,rate(pad(0),.76))),.65)
for key,a,b in [('Tick','tick','click'),('Choose','select','toggle'),('Lock','confirmation','switch'),('Back','back','close'),('Deny','error','switch'),('Page','scroll','click')]:
    emit(key,stack((0,.67,cut(a+'_001',speed=.91)),(.012,.45,cut(b+'_001',speed=.76)),(.015,.32,thud(119,.13))),0,.64)
# Signature close mics, aligned to the first frame of physical contact.
emit('Boot',stack((0,.97,rate(hands(2),.8)),(.006,.68,fx('impactWood_light',3)),(.012,.49,fx('impactPlate_light',2)),(.021,1,pad(2)),(.019,.95,thud(49,.36)),(.063,.4,rate(pad(0),1.4))),.54,.87)
emit('Slam',stack((0,.75,pad(3)),(.011,.81,rate(pad(0),.79)),(.016,.62,fx('footstep_grass',4)),(.009,1,thud(46,.6)),(.075,.56,rate(fx('impactPunch_heavy',1),.84)),(.092,.34,air(.44,1250))),.46,.88)
emit('Line',stack((0,.92,rate(hands(0),1.16)),(.012,.85,pad(4)),(.006,.68,fx('impactPunch_heavy',4)),(.011,.68,thud(69,.32)),(.07,.33,rate(cloth(2),.9))),.48,.85)
emit('Twin',stack((0,.83,pad(0)),(0,.64,hands(0)),(.01,.64,thud(61,.37)),(.071,.79,rate(pad(2),.77)),(.07,.6,fx('impactWood_light',0)),(.08,.66,thud(48,.43))),.41,.88)
emit('Facemask',stack((0,.85,fx('impactPlate_light',0)),(.008,1,fx('impactWood_light',1)),(.011,.98,pad(3)),(.024,.49,rate(fx('impactPlate_light',3),.51)),(.006,.81,thud(69,.29))),.54,.84)
emit('Horn',stack((.42,1,cut('horn',speed=.86)),(.55,.34,cut('horn',speed=.85,low=2600))),.21,.46)
emit('Mesh',stack((0,.65,cut('dropLeather')),(.02,.85,fx('impactSoft_heavy',0)),(.045,.33,cloth(0))),.09)
emit('Spiral',fade(air(.65,1850)*(.68+.27*np.sin(np.arange(n(.65))*2*np.pi*15/SR)),.03,.05),.02,.50)
print(len(list(DEST.glob('*.wav'))),'effects')
