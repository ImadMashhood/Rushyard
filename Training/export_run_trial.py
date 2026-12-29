"""Export the retained Gen 5 fast adapter and frozen ProtoMotions decoder. No training."""
import copy
import sys
from pathlib import Path
import torch
from export import load, export, SHA

base=Path(__file__).resolve().parent

@torch.no_grad()
def main(folder, number):
    p,_=load(base/"releases/steering-01")
    source={331:"runs/gen5-5/foundation.pt",100:"runs/gen5-02/pace-4-5.60-balance.pt"}[number]
    ck=torch.load(base/source,map_location="cpu",weights_only=True)
    if ck['round'] != number:
        raise ValueError(f"Expected round {number} in {source}")
    if ck['prior'] != SHA or ck['mode'] != 'fast':
        raise ValueError("Wrong Gen 5 foundation")
    p.slow=copy.deepcopy(p.adapter).eval()
    p.slow.load_state_dict(ck['slow'])
    p.adapter.load_state_dict(ck['weights'])
    print("Gen 5 running, round",ck['round'])
    folder.mkdir(parents=True,exist_ok=True)
    export(p,folder)

if __name__ == '__main__':
    main(Path(sys.argv[1]), int(sys.argv[2]) if len(sys.argv)>2 else 100)
