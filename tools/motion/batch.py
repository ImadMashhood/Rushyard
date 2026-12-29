"""Run frame-level pose inference on curated clips. Index uses inclusive end frames."""
import argparse, csv, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

def run(row):
    key = f"{Path(row['file']).stem}-{int(row['start']):06d}"
    out = args.output / key
    end = int(row['end']) + 1
    window = row.get('window') or ('533 136 747 422' if row['file']=='dash.mp4' else '')
    if (out/'meta.json').exists():
        meta = json.loads((out/'meta.json').read_text())
        if meta['end']==end and (meta['window'] or [])==list(map(float,window.split())):
            return
    extra = ['--window',*window.split()] if window else ['--seed',*row['seed'].split()]
    subprocess.run([sys.executable, Path(__file__).with_name('track.py'), args.film/row['file'], out,
                    '--start',row['start'],'--end',str(end),'--threads','1', *extra],
                   check=True, env=dict(os.environ,OPENBLAS_NUM_THREADS='1',OMP_NUM_THREADS='1'))

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('index',type=Path)
    p.add_argument('film',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--workers',type=int,default=4)
    args=p.parse_args()
    with args.index.open() as f:
        rows=list(csv.DictReader(f))
    with ThreadPoolExecutor(args.workers) as pool:
        list(pool.map(run,rows))
