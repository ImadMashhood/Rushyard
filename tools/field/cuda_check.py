"""Verify that the SOMA forward pass ran compute on the selected provider."""
import json
from pathlib import Path


def verify_cuda(net, calls):
    return verify_backend(net, calls, True)


def verify_backend(net, calls, cuda):
    provider = 'CUDAExecutionProvider' if cuda else 'CPUExecutionProvider'
    device = 'CUDA' if cuda else 'CPU'
    if net.get_providers()[0] != provider or len(calls) != 2 or not all(calls):
        raise RuntimeError('Both SOMA actors must run during warmup')
    profile = Path(net.end_profiling())
    events = json.loads(profile.read_text(encoding='utf-8'))
    kernels = [e.get('args', {}).get('op_name', '') for e in events
               if e.get('cat') == 'Node'
               and e.get('args', {}).get('provider') == provider]
    if not any(op and 'Memcpy' not in op for op in kernels):
        raise RuntimeError(f'SOMA warmup executed no {device} compute operations')
    print(f'SOMA {device} verified', len(kernels), 'operations', flush=True)
    profile.unlink(missing_ok=True)
    return len(kernels)
