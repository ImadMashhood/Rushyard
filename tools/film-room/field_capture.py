"""Frame IDs from DVIDS 629070, silent 1024x576 source. Original timing includes slow replays."""
from pathlib import Path
import sys, hashlib
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools/field/tackle'))
from extract import solve,read,torch
source,out,gem=map(Path,sys.argv[1:])
assert hashlib.sha256(source.read_bytes()).hexdigest()=='27d5d3e59b8463d8e1d991018f9c6d6580efed5c890592d0ecff5f15cee6f6f5'
out.mkdir(exist_ok=True,parents=True)
torch.set_num_threads(3)
# Crop xy and size on 210x118 contact sheets. Guard against changing player identities.
runs={
'carrier':(2166,[(2070,123,51,94),(2078,125,47,97),(2086,132,49,100),(2094,129,49,98),(2102,119,48,95),(2110,124,47,98),(2118,120,48,96),(2126,111,50,104),(2134,119,54,101),(2142,95,47,96),(2150,104,48,98),(2158,101,47,98),(2166,89,50,101),(2174,92,48,101),(2182,102,53,105),(2190,96,47,112),(2198,102,50,115),(2206,100,51,114),(2214,99,49,115),(2222,109,49,114),(2230,113,45,119),(2238,109,44,122),(2246,104,42,127),(2254,104,44,122),(2262,104,46,116),(2270,109,50,110),(2278,105,51,105),(2286,105,51,102),(2294,105,48,102)]),
'rise':(5133,[(5098,76,68,157),(5113,75,70,149),(5123,73,67,136),(5133,86,69,120),(5143,89,63,114),(5153,83,54,115),(5163,91,48,118)]),
'contest':(2876,[(2848,76,72,56),(2858,92,70,63),(2863,86,68,72),(2868,91,67,74),(2873,94,58,81),(2878,98,57,86),(2883,90,73,79),(2888,73,77,82)]),
'drive':(3712,[(3696,102,51,62),(3704,107,51,65),(3712,116,53,74),(3720,122,50,80),(3728,124,51,83),(3732,138,51,90)])}
data={}
for key,(_,r) in runs.items():
    rows=[(i,*([v*320/210 for v in (x,y,h)]*2)) for i,x,y,h in r]
    rgb,boxes,ids=read(source,rows)
    data[key]=rgb,boxes[:,:1].copy(),ids
solve(data,out,gem,{n:t[0] for n,t in runs.items()},fps=30000/1001)
