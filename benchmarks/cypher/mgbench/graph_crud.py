"""Custom mgbench Workload. Only used on the preloaded fixture."""
from collections import Counter

from workloads.base import Workload
from paired import CASES


def parameters(op, slot, k):
    # Read-only sources never overlap mutable source keys or node updates.
    if slot not in range(4) or k < 0:
        raise ValueError("slot out of range")
    if op in ('NR', 'ER', 'RC', 'RL'):
        s = 1 + (k*7919 + 317*slot) % 15000
        if op == 'NR':
            return {'id':s}
        if op == 'ER':
            return {'s':s,'t':s+4*(1+k%25)}
        return {'s':s}
    if k >= 4000:
        raise ValueError("exhausted distinct write keys")
    off = slot*4000+k
    s = 20001 + slot*4000 + (k*7919)%4000
    v = 1000000 + off
    if op == 'NC':
        return {'id':100001 + off,'v':v}
    if op == 'NU':
        return {'id':s,'v':v}
    if op == 'ND':
        return {'id':40001 + off}
    if op == 'hot':
        return {'s':39000,'t':1+off,'v':v}
    j = {'EU':1,'EM1':6,'ED':11,'EC':26,'EM0':27,'mix_create':28,'mix_set':7}[op]
    p = {'s':s,'t':s+4*j}
    if op != 'ED':
        p['v'] = v
    return p


class GraphCrud(Workload):
    NAME = "graphcrud"
    SIZES = {"default":{"vertices":100000,"edges":1000000}}

    def custom_import(self, *args, **kwargs):
        raise RuntimeError("Use the preloaded comparison in run.sh")

    def __init__(self, variant, benchmark_context):
        super().__init__(variant,benchmark_context)
        self.counts = Counter()
        self.slot = int(benchmark_context.vendor_args['slot'])

    def item(self, op):
        k = self.counts[op]
        self.counts[op] += 1
        template = {'hot':'EC', 'mix_create':'EC', 'mix_set':'EU'}.get(op,op)
        return CASES[template], parameters(op,self.slot,k)

    def benchmark__crud__NR(self): return self.item('NR')
    def benchmark__crud__ER(self): return self.item('ER')
    def benchmark__crud__RC(self): return self.item('RC')
    def benchmark__crud__RL(self): return self.item('RL')
    def benchmark__crud__NC(self): return self.item('NC')
    def benchmark__crud__NU(self): return self.item('NU')
    def benchmark__crud__ND(self): return self.item('ND')
    def benchmark__crud__EC(self): return self.item('EC')
    def benchmark__crud__EU(self): return self.item('EU')
    def benchmark__crud__ED(self): return self.item('ED')
    def benchmark__crud__EM0(self): return self.item('EM0')
    def benchmark__crud__EM1(self): return self.item('EM1')
    def benchmark__crud__hot(self): return self.item('hot')

    def benchmark__traffic__node_read(self): return self.item('NR')
    def benchmark__traffic__edge_read(self): return self.item('ER')
    def benchmark__traffic__top20_read(self): return self.item('RL')
    def benchmark__traffic__degree_read(self): return self.item('RC')
    def benchmark__traffic__edge_write(self): return self.item('mix_create')
    def benchmark__traffic__edge_update(self): return self.item('mix_set')
