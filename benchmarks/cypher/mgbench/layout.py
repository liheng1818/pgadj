"""Deterministic simple directed graph. Memory is proportional to the test requests,
not the size of the graph. Edge rank also serves as its initial ts property.
"""
from collections import Counter
from functools import lru_cache
from itertools import islice
import math
import random

from plan import Plan

READS = ("NR","ER","RC","RL")
NEW = ("EC","EM0","mix_create")
OLD = ("EU","ED","EM1","mix_set")


def coprime_step(size, start):
    while math.gcd(size, start) != 1:
        start += 1
    return start


def zipf_rank(rng, size):
    """Exact truncated Zipf with exponent 1, via a log-uniform proposal."""
    while True:
        rank = min(size, int(math.exp(rng.random()*math.log1p(size))))
        if rng.random()*rank*math.log1p(1/rank) <= math.log(2):
            return rank


def mix_counts(n):
    # Same seed and type selection as mgbench realistic_workload, before it
    # picks the individual functions. The result is checked against both runs.
    rng = random.Random(f"{n}_10_80_10_0")
    return Counter(rng.choices(("mix_create","read","mix_set","analytical"),
                               weights=(10,80,10,0), k=n))


class Layout:
    def __init__(self, plan):
        self.plan = plan
        self.a = plan.active
        self.step = coprime_step(self.a, 4)
        self.inverse = pow(self.step,-1,self.a)
        self.pool = {}
        self.starts = {}
        self.mixed = {}
        offsets = Counter()
        streams = {True:self.edge_keys(True), False:self.edge_keys(False)}
        for row in plan.windows():
            slot, op = row["slot"], row["op"]
            n = row["warm"] + row["count"]
            if op=="mix":
                counts = self.mixed[slot] = mix_counts(n)
                work = [(k,counts[k]) for k in ("mix_create","mix_set")]
            else:
                work = [(op,n)]
            for name, amount in work:
                self.starts[name,slot] = offsets[name]
                offsets[name] += amount
                if name in NEW+OLD:
                    keys = list(islice(streams[name in NEW], amount))
                    if len(keys)!=amount:
                        raise ValueError(f"Not enough distinct edges for {name}. Change graph density or reduce scenarios.")
                    self.pool[name,slot] = keys

    def prefix(self, k):
        """Number of original edges of sources 1..k, also used for streaming verification."""
        a, m = self.a, self.plan.edges
        if k<=0:
            return 0
        if k>=a:
            return m
        if self.plan.distribution == "powerlaw":
            # Reserve one per source, cap at a-1, round only cumulative counts.
            return k + min(k*(a-2), int((m-a)*(k/a)**0.35))
        head = 0
        if self.plan.distribution == "supernode":
            hubs = min(a-1,1+(m-a)//3)
            if k<=2:
                return hubs*k
            head = 2*hubs
            k, a, m = k-2, a-2, m-head
        q, r = divmod(m,a)
        return head + k*q + min(k,r)

    def degree(self,s):
        return self.prefix(s)-self.prefix(s-1)

    def target(self,s,j):
        return 1+(s-1+self.step*j)%self.a

    def rank(self,s,t):
        return ((t-s)*self.inverse)%self.a if 1<=t<=self.a else 0

    def edges(self):
        for s in range(1,self.a+1):
            for j in range(1,self.degree(s)+1):
                yield s, self.target(s,j), j

    def edge_keys(self, new):
        """Assign disjoint (source,target) keys to every mutation in the plan."""
        size = self.a//2
        rng = random.Random(f"{self.plan.seed}:{new}")
        step = coprime_step(size,7919)
        used = Counter()
        first = rng.randrange(size)
        # Sweep even sources for uniform access or when skew has filled the hubs.
        def sweep():
            while True:
                progress = False
                for i in range(size):
                    s = 2*(1+(first+i*step)%size)
                    capacity = self.a-1-self.degree(s) if new else self.degree(s)
                    if used[s] < capacity:
                        progress = True
                        yield s
                if not progress:
                    return
        fallback = sweep()
        while True:
            s = None
            if self.plan.distribution == "zipfian":
                for _ in range(8):
                    candidate = 2*zipf_rank(rng,size)
                    degree = self.degree(candidate)
                    if used[candidate] < (self.a-1-degree if new else degree):
                        s = candidate
                        break
            elif self.plan.distribution == "supernode" and rng.random()<0.5:
                capacity = self.a-1-self.degree(2) if new else self.degree(2)
                if used[2] < capacity:
                    s = 2
            if s is None:
                s = next(fallback, None)
                if s is None:
                    return
            used[s] += 1
            j = used[s] + (self.degree(s) if new else 0)
            yield s,self.target(s,j)

    def read_source(self, rng):
        # Odd sources are immutable, including the first hub.
        count = (self.a+1)//2
        if self.plan.distribution == "zipfian":
            return 2*zipf_rank(rng,count)-1
        if self.plan.distribution == "supernode" and rng.random()<0.5:
            return 1
        return 2*rng.randrange(count)+1

    def parameters(self, op, slot, k, rng=None):
        if not 0<=slot<self.plan.slots or k<0:
            raise ValueError("invalid slot or query number")
        if op in READS:
            if rng is None:
                rng = random.Random(f"{self.plan.seed}/{op}/{slot}/{k}")
            s = self.read_source(rng)
            if op=="NR":
                return {"id":s}
            if op=="ER":
                return {"s":s, "t":self.target(s,rng.randint(1,self.degree(s)))}
            return {"s":s}
        off = self.starts[op,slot]+k
        v = self.plan.vertices + 1 + off
        if op=="NC":
            return {"id":v,"v":v}
        if op=="ND":
            return {"id":self.plan.vertices-off}
        if op=="NU":
            half = self.a//2
            return {"id":2*(1+(off*coprime_step(half,7919))%half),"v":v}
        if op=="hot":
            return {"s":2,"t":self.a+1+off,"v":v}
        s,t = self.pool[op,slot][k]
        p = {"s":s,"t":t}
        if op!="ED":
            p["v"] = v
        return p


@lru_cache(maxsize=1)
def layout():
    return Layout(Plan.load())
