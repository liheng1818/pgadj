"""Fast checks for the built mgbench client, independent of running databases."""
import os
import unittest
from pathlib import Path
from unittest.mock import patch

import helpers
from benchmark import get_queries
from benchmark_context import BenchmarkContext
from graph_crud import GraphCrud, parameters
from paired import CASES, Checked, check, paired_execute, operation
from plan import windows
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
        runs = list(windows("compare"))
        self.assertEqual(len(runs), 60)
        for r, reverse in zip(runs[:30], runs[30:]):
            self.assertEqual((r['op'],r['workers']), (reverse['op'],reverse['workers']))
            self.assertEqual(r['order'], reverse['order'][::-1])
        self.assertEqual(len(list(windows("smoke"))), 15)

    def test_keys(self):
        pairs = []
        for row in windows("compare"):
            stats = {"total_operations": {"EC": 200, "EU": 200}}
            pairs.append((row, {"pgadj": stats}))
        nodes, changes, edges = expected(pairs)
        self.assertEqual(len(nodes), 100000)
        self.assertEqual(len(changes[39000]), 4*620)
        self.assertEqual(edges, 1000000+4*(2*620+200))
        with self.assertRaises(ValueError):
            parameters('EC', 0, 4000)
        with self.assertRaises(ValueError):
            expected(pairs+pairs)

    def test_merge_and_selection(self):
        self.assertEqual(CASES["EM0"], CASES["EM1"])
        for code in ("EM0", "EM1"):
            self.assertEqual(operation(CASES[code],parameters(code,0,0)), code)
        self.assertEqual(len(list(windows("compare", ["EM0", "EM1"]))), 8)
        with self.assertRaises(ValueError):
            list(windows("smoke", ["unsupported"]))

    def test_detect_wrong_results(self):
        p = parameters('RL',0,0)
        rows = [(p['s']+4*j,j) for j in range(25,5,-1)]
        check(CASES['RL'],p,rows)
        with self.assertRaises(ValueError):
            check(CASES['RL'],p,rows[::-1])
        with self.assertRaises(ValueError):
            check(CASES['EC'],{'v':1},[])
        with self.assertRaises(ValueError):
            check_nodes([(1,1),(1,1)], {1:1})
        with self.assertRaises(ValueError):
            check_edges([(1, [(5,1),(5,1)])], {}, 2)

    def test_actual_multiprocess_client(self):
        ctx = BenchmarkContext(vendor_name='pgadj',vendor_args=dict(slot='0',count='2080',warm='80',port='1'))
        g = GraphCrud('default',ctx)
        batch = get_queries(g.benchmark__crud__NR,2080,ctx)
        with patch("python_client.get_python_client",return_value=LocalReader):
            s = paired_execute(ctx,batch,1)
        self.assertEqual(s['completed_per_worker'], [2000])
        self.assertEqual(s['latency_stats']['iterations'], 2000)
        self.assertEqual(s['operations'], {'NR':2000})
        self.assertAlmostEqual(s['throughput'] * s['duration'], 2000)
        with self.assertRaises(ValueError):
            paired_execute(ctx, batch[:-1], 1)


if __name__ == "__main__":
    unittest.main()
