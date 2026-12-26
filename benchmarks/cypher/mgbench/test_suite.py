"""Fast checks for the built mgbench client, independent of running databases."""
import os
import unittest
from pathlib import Path
from io import StringIO
from unittest.mock import patch

import helpers
from benchmark import get_queries
from benchmark_context import BenchmarkContext
from graph_crud import GraphCrud
from layout import Layout
from paired import CASES, Checked, check, paired_execute, operation
from plan import parse, DISTRIBUTIONS
from verify import check_nodes, check_edges, expected


class LocalReader(Checked):
    def __init__(self, host, port):
        pass

    def fetch(self, query, params):
        return [(params['id'],)]

    def close(self):
        pass


class TestBench(unittest.TestCase):
    def test_registry(self):
        work = helpers.get_available_workloads(str(Path(os.environ['MGBENCH'])/'graph_crud.py'))
        names = {k for k,_ in work["graphcrud"][1]["crud"]}
        self.assertEqual(names, set(CASES) | {"hot"})
        self.assertEqual(len(CASES), 12)
        self.assertIn("demo", work)

    def test_schedules(self):
        runs = list(parse(["compare"]).windows())
        self.assertEqual(len(runs), 60)
        for r, reverse in zip(runs[:30], runs[30:]):
            self.assertEqual((r['op'],r['workers']), (reverse['op'],reverse['workers']))
            self.assertEqual(r['order'], reverse['order'][::-1])
        self.assertEqual(len(list(parse(["smoke"]).windows())), 15)

    def test_graphs(self):
        for distribution in DISTRIBUTIONS:
            g = Layout(parse(['smoke','NR','--vertices','103','--edges','497','--distribution',distribution]))
            keys = set()
            for s,t,j in g.edges():
                self.assertNotEqual(s,t)
                self.assertEqual(g.rank(s,t),j)
                keys.add((s,t))
            self.assertEqual(len(keys),497)

    def test_cli(self):
        self.assertEqual(parse(['smoke','--scale','.1']), parse(['smoke','--size','tiny']))
        self.assertEqual(parse(['compare','--size','xlarge']).edges, 1_000_000_000)
        plan = parse('compare RC --vertices 101 --edges 205 --threads 3,7 NR'.split())
        self.assertEqual((plan.vertices,plan.edges,plan.threads,plan.names,plan.variant),
                         (101,205,(3,7),('NR','RC'),'custom'))
        with patch.dict(os.environ, PG_MAX_CONNECTIONS="131"):
            self.assertEqual(parse(['smoke','--threads','128']).threads,(128,))
        for flags in ['--threads 0','--threads 4,4','--threads 98','--vertices 0','--distribution bad',
                      '--vertices 100 --edges 9901','--scale 0.000001','--scale NaN','--size tiny --scale 1',
                      '--vertices 100000 --edges 4294967295 EC','--vertices 4294967295 --edges 500 NC',
                      'unsupported']:
            with self.subTest(flags=flags), patch.dict(os.environ, PG_MAX_CONNECTIONS="100"), \
                    patch('sys.stderr',new=StringIO()), self.assertRaises(SystemExit):
                parse(['smoke', *flags.split()])

    def test_crud_shortcut(self):
        self.assertEqual(parse(['crud']),parse('compare NC NR NU ND EC ER EU ED'.split()))
        self.assertEqual(parse(['crud','ER']),parse(['compare','ER']))
        with patch('sys.stderr',new=StringIO()),self.assertRaises(SystemExit):
            parse(['crud','hot'])

    def test_explicit_windows(self):
        self.assertNotIn('"warmup"',parse(['compare']).dump())
        plan=parse('compare NR ER --threads 1,16 --count 10000 --warmup 500'.split())
        self.assertEqual(len(list(plan.windows())),8)
        self.assertEqual({(r['warm'],r['count']) for r in plan.windows()},{(500,10000)})
        for flags in ('NR --count 32','ER --threads 16 --warmup 8 --count 64',
                      'ND --size tiny --warmup 100 --count 10000'):
            with patch('sys.stderr',new=StringIO()),self.assertRaises(SystemExit):
                parse(['compare',*flags.split()])

    def test_write_budget(self):
        plan = parse('compare --vertices 1000 --threads 1,4,16'.split())
        self.assertEqual(plan.write_budget,50)
        graph = Layout(plan)
        hot_targets, deleted = set(), set()
        for row in plan.windows():
            if row['op'] in ('ND','hot'):
                n = row['warm'] + row['count']
                self.assertLessEqual(n,50)
                self.assertGreaterEqual(min(row['warm'],row['count']),row['workers'])
                for k in range(n):
                    p = graph.parameters(row['op'],row['slot'],k)
                    if 't' in p:
                        hot_targets.add(p['t'])
                    else:
                        deleted.add(p['id'])
        self.assertEqual(len(hot_targets),plan.requests('hot'))
        self.assertFalse(hot_targets & deleted)
        with self.assertRaises(ValueError):
            Layout(parse('smoke EC --vertices 20 --edges 380'.split()))

    def test_skew_and_seed(self):
        def make(dist, seed=2026):
            return Layout(parse(['smoke','NR','--size','tiny','--distribution',dist,'--seed',str(seed)]))
        def read(g):
            return [g.parameters('NR',0,k)['id'] for k in range(2000)]
        uniform = make('uniform')
        self.assertEqual(uniform.degree(1),uniform.degree(uniform.a))
        power = make('powerlaw')
        self.assertGreater(power.degree(1),100*power.degree(power.a))
        zipf = make('zipfian')
        self.assertEqual(zipf.degree(1),uniform.degree(1))
        self.assertGreater(read(zipf).count(1),150)
        self.assertLess(read(uniform).count(1),10)
        hub = make('supernode')
        self.assertEqual(hub.degree(1),hub.a-1)
        self.assertGreater(read(hub).count(1),850)
        self.assertEqual(read(zipf),read(make('zipfian')))
        self.assertNotEqual(read(zipf),read(make('zipfian',99)))

    def test_keys(self):
        for dist in DISTRIBUTIONS:
            graph = Layout(parse(['compare','--threads','1,4,16','--size','tiny','--distribution',dist]))
            pairs = []
            for row in graph.plan.windows():
                mix = graph.mixed[row['slot']]
                stats = {'total_operations':{'EC':mix['mix_create'],'EU':mix['mix_set']}}
                pairs.append((row, {'pgadj':stats}))
            nodes, changes, ne = expected(pairs,graph)
            self.assertEqual(sum(v is None for v in nodes.values()),graph.plan.requests('ND'))
            self.assertEqual(ne,graph.plan.edges + 2*graph.plan.requests('EC') +
                             sum(m['mix_create'] for m in graph.mixed.values()))
            self.assertTrue(all(s%2==0 for s,t in changes))
            with self.assertRaises(ValueError):
                expected(pairs+pairs,graph)

    def test_merge_and_selection(self):
        self.assertEqual(CASES["EM0"], CASES["EM1"])
        graph = Layout(parse(["compare","EM0","EM1"]))
        self.assertEqual(len(list(graph.plan.windows())),8)
        with patch("paired.layout",return_value=graph):
            for op in ("EM0","EM1"):
                self.assertEqual(operation(CASES[op],graph.parameters(op,0,0)),op)

    def test_detect_wrong_results(self):
        graph = Layout(parse(['smoke','RL','--vertices','20','--edges','16']))
        p = graph.parameters('RL',0,0)
        rows = [(graph.target(p['s'],j),j) for j in (2,1)]
        with patch("paired.layout",return_value=graph):
            check(CASES['RL'],p,rows)
            with self.assertRaises(ValueError):
                check(CASES['RL'],p,rows[::-1])
        with self.assertRaises(ValueError):
            check(CASES['EC'],{'v':1},[])
        check_nodes([(i,i) for i in range(1,21)],{},graph)
        with self.assertRaises(ValueError):
            check_nodes([(1,1),(1,1)],{},graph)
        edges = list(graph.edges())
        check_edges(edges,{},16,graph)
        for corrupt in (edges[:-1], edges[1:]+edges[1:2], edges[1:]+[(1,1,999)]):
            with self.assertRaises(ValueError):
                check_edges(corrupt,{},16,graph)

    def test_actual_multiprocess_client(self):
        plan = parse(['smoke','NR','--threads','4'])
        graph = Layout(plan)
        ctx = BenchmarkContext(vendor_name='pgadj',vendor_args=dict(
            plan=plan.fingerprint(),slot='0',count='76',warm='12',port='1'))
        with patch("paired.layout",return_value=graph), patch("graph_crud.layout",return_value=graph), \
                patch("python_client.get_python_client",return_value=LocalReader):
            g = GraphCrud(plan.variant,ctx)
            batch = get_queries(g.benchmark__crud__NR,76,ctx)
            s = paired_execute(ctx,batch,4)
            self.assertTrue(all(s['completed_per_worker']))
            self.assertEqual(s['latency_stats']['iterations'],64)
            self.assertEqual(s['operations'], {'NR':64})
            self.assertAlmostEqual(s['throughput']*s['duration'],64)
            with self.assertRaises(ValueError):
                paired_execute(ctx,batch[:-1],4)


if __name__ == "__main__":
    unittest.main()
