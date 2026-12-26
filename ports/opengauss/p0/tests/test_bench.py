"""Pure result-checker tests. No database required."""
import unittest
from bench import summarize, verify


class CheckResults(unittest.TestCase):
    before = {7: (12, 3, 41), 8: (1, 4, 5)}
    results = [{'totals': {7: (2, 15, 1, 55)}}, {'totals': {7: (1, 14, 2, 42)}}]

    def test_unordered_clients(self):
        verify(self.before, {7: (15, 1, 55), 8: (1, 4, 5)}, self.results)

    def test_inconsistent_windows(self):
        for changed in [{7: (14, 1, 55)}, {7: (15, 2, 42)}, {7: (15, 1, 99)},
                        {8: (2, 4, 5)}, {9: (0, 4, 5)}]:
            after = {7: (15, 1, 55), 8: (1, 4, 5)}
            after.update(changed)
            with self.assertRaises(RuntimeError):
                verify(self.before, after, self.results)

    def test_histogram(self):
        stats = summarize({200: 94, 1000: 4, 5000: 2})
        self.assertEqual([stats['p50_ms'], stats['p95_ms'], stats['p99_ms']], [0.2, 1, 5])


if __name__ == '__main__':
    unittest.main()
