"""Adapt the upstream single-threaded probe and cache to two preloaded engines."""
import fcntl
from pathlib import Path
import random
import time
from unittest.mock import patch

import benchmark
import helpers
from benchmark_context import BenchmarkContext


class Probe:
    def __init__(self, client, case):
        self.engine = client
        self.case = case
        self.rounds = []

    def start_db(self, mode):
        # The paired runner owns both servers and restores writes after calibration.
        pass

    def stop_db(self, mode):
        pass

    def execute(self, queries, num_workers):
        if num_workers != 1:
            raise ValueError('Calibration requires one client')
        start = time.perf_counter()
        for query, params in queries:
            self.engine.execute((self.case, query, params), validate=False)
        duration = time.perf_counter() - start
        self.rounds.append(dict(count=len(queries), seconds=duration))
        return [{benchmark.DURATION: duration}]


def calibrate(client, obj, case, cfg, namespace):
    """One cache per input graph, server build, execution options and vendor."""
    dest = Path(cfg['cache_directory'])/'query-counts'/namespace/client.vendor
    dest.mkdir(parents=True, exist_ok=True)
    ctx = BenchmarkContext(vendor_name=case.dialect,
                           single_threaded_runtime_sec=cfg['calibrate'],
                           query_count_lower_bound=max(max(cfg['threads']),cfg['query_count_lower_bound']),
                           no_load_query_counts=cfg['no_load_query_counts'])
    probe = Probe(client,case)
    gen = getattr(obj,case.method)
    state = random.getstate()
    try:
        with (dest/'.lock').open('a') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            cache = helpers.Cache(str(dest))
            counts = benchmark.setup_cache_config(ctx,cache)
            # Upstream uses a module-wide config in the CLI. Bind it only
            # for this sequential calibration, before any workers start.
            with patch.object(benchmark,'config',counts,create=True):
                count = benchmark.get_query_cache_count(probe,probe,benchmark.get_queries(gen,1,ctx),
                                                        ctx,obj,case.group,case.query,gen)
            if not cfg['no_save_query_counts']:
                cache.save_config(counts)
    finally:
        random.setstate(state)
    return dict(count=count,cache_hit=not probe.rounds,rounds=probe.rounds)
