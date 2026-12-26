"""Custom mgbench Workload. Only used on the preloaded fixture."""
from collections import Counter

from workloads.base import Workload
from layout import layout
from paired import CASES
from plan import SCALES


class GraphCrud(Workload):
    NAME = "graphcrud"
    DEFAULT_VARIANT = "small"
    VARIANTS = [*SCALES, "custom"]
    SIZES = {k:dict(vertices=n, edges=10*n) for k,n in SCALES.items()}

    def custom_import(self, *args, **kwargs):
        raise RuntimeError("Use the preloaded comparison in run.sh")

    def __init__(self, variant, benchmark_context):
        self.graph = layout()
        plan = self.graph.plan
        if variant != plan.variant:
            raise ValueError("workload and preloaded variant disagree")
        self.SIZES = {variant:dict(vertices=plan.vertices, edges=plan.edges)}
        super().__init__(variant,benchmark_context)
        self.counts = Counter()
        self.slot = int(benchmark_context.vendor_args['slot'])

    def item(self, op):
        k = self.counts[op]
        self.counts[op] += 1
        template = {'hot':'EC', 'mix_create':'EC', 'mix_set':'EU'}.get(op,op)
        return CASES[template], self.graph.parameters(op,self.slot,k)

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
