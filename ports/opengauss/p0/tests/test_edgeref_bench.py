"""Offline checks for EdgeRef workload construction and result acceptance."""
from argparse import Namespace
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import edgeref_bench as bench


class Workload(unittest.TestCase):
    def setUp(self):
        self.args = Namespace(clients=[1, 32, 96], ratios=[0, 1, 10, 50, 100], count=2400,
                              single_count=300, warmup=100, vertices=128, window_seconds=15,
                              budget=150, sample_ms=0)

    def test_distribution(self):
        a = self.args
        bench.validate(a)
        wide = bench.fixture(a.vertices)
        self.assertEqual(sum(wide.values())*2, len(wide))
        for clients in a.clients:
            for ratio in a.ratios:
                n = bench.request_count(a, clients)
                tasks = bench.schedule(wide, clients, ratio, n, a.warmup, 10)
                self.assertEqual(tasks, bench.schedule(wide, clients, ratio, n, a.warmup, 10))
                pairs = [k for warm, timed in tasks for k in warm+timed]
                self.assertEqual(len(pairs), n+a.warmup)
                self.assertEqual(len(set(pairs)), len(pairs))
                self.assertTrue(all(warm and timed for warm, timed in tasks))
                moves = [sum(wide[k] for k in timed) for _, timed in tasks]
                self.assertEqual(sum(moves)*100, n*ratio)
                self.assertLessEqual(max(moves)-min(moves), 1)

    def test_invalid(self):
        for key, value in [('vertices', 50), ('clients', [0]), ('ratios', [101]), ('count', 101),
                           ('warmup', 32), ('count', 5000), ('budget', 0), ('ratios', [1, 1])]:
            with self.subTest(key=key, value=value), self.assertRaises(RuntimeError):
                bench.validate(Namespace(**{**vars(self.args), key: value}))

    def test_wrong_mover_despite_matching_percentage(self):
        a, b = (1, 2), (1, 3)
        old = {a: '(2,1)', b: '(2,2)'}
        with patch.object(bench, 'snapshot', return_value={a: '(2,1)', b: '(3,1)'}):
            with self.assertRaisesRegex(RuntimeError, 'movement mismatch'):
                bench.verify(None, [([], [a,b])], 1, {a: True, b: False}, {}, old, 50)

    def test_timeout_before_dispatch(self):
        with self.assertRaisesRegex(RuntimeError, 'time limit'):
            bench.update(None, [(1, 2)], 1, 0)

    def test_mismatched_inputs(self):
        a = {'workload': 'a'}
        b = {'workload': 'b'}
        with patch.object(bench, 'results', side_effect=[({}, [a]), ({}, [b])]):
            with self.assertRaisesRegex(RuntimeError, 'different requests'):
                bench.compare(['old', 'new'])
        with patch.object(bench, 'results', side_effect=[({'seed': 1}, [a]), ({'seed': 2}, [a])]):
            with self.assertRaisesRegex(RuntimeError, 'different configurations'):
                bench.compare(['old', 'new'])

    def test_incomplete(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/'old.jsonl'
            path.write_text(json.dumps({'kind': 'header', 'build': 'p40'}))
            with self.assertRaisesRegex(RuntimeError, 'incomplete'):
                bench.results(path, 'p40')


if __name__ == '__main__':
    unittest.main()
