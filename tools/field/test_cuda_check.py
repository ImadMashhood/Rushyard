import json
from pathlib import Path
from tempfile import TemporaryDirectory
from cuda_check import verify_cuda, verify_backend

class Session:
    def __init__(self, file):
        self.file = file
    def get_providers(self):
        return ['CUDAExecutionProvider', 'CPUExecutionProvider']
    def end_profiling(self):
        return self.file

def test():
    with TemporaryDirectory() as folder:
        profile=Path(folder)/'test.json'
        session=Session(profile)
        for provider, op, allowed in [('CPUExecutionProvider','MatMul',False),
                                      ('CUDAExecutionProvider','MemcpyFromHost',False),
                                      ('CUDAExecutionProvider','MatMul',True)]:
            profile.write_text(json.dumps([dict(cat='Node',args=dict(provider=provider,op_name=op))]))
            try:
                count=verify_cuda(session,[1,1])
            except RuntimeError:
                assert not allowed
            else:
                assert allowed and count==1
        session.get_providers = lambda: ['CPUExecutionProvider']
        profile.write_text(json.dumps([dict(cat='Node',args=dict(provider='CPUExecutionProvider',op_name='MatMul'))]))
        for mode, calls in ((True,[1,1]),(False,[0,1])):
            try:
                verify_backend(session,calls,mode)
            except RuntimeError:
                pass
            else:
                raise AssertionError('Wrong backend or inactive actor was accepted')
        assert verify_backend(session,[1,1],False)==1
        print('PASS: synthetic profile validation (CPU, copy-only, compute)')
if __name__=='__main__':
    test()
