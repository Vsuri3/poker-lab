import unittest
from xml.etree import ElementTree

import numpy as np

from poker.charts import equity_chart, field_chart, ranges_chart, stacks_chart
from poker.engine import run
from poker.ranges import (BOARDS, COMBOS, KINDS, NAMES, against_random, all_odds, best_responses,
                          solve, value)


def kind(name):
    return NAMES.index(name)


class Odds(unittest.TestCase):
    def test_known_matchups(self):
        equity = all_odds().equity
        for a, b, expected in (("AA", "KK", 0.8195), ("AKs", "QQ", 0.4605), ("JTs", "AKo", 0.4051)):
            self.assertAlmostEqual(equity[kind(a), kind(b)], expected, places=4)
        self.assertAlmostEqual(against_random()[kind("AA")], 0.8520, places=4)
        self.assertAlmostEqual(against_random()[kind("32o")], 0.3230, places=4)

    def test_everything_adds_up(self):
        odds = all_odds()
        self.assertTrue(np.allclose(odds.equity + odds.equity.T, 1))
        self.assertTrue(np.allclose(odds.pairs, odds.pairs.round()))
        self.assertEqual(int(odds.pairs.sum()), 1326 * 1225)
        self.assertTrue(np.array_equal(odds.pairs.sum(axis=1), COMBOS * 1225))
        self.assertEqual(BOARDS, 48 * 47 * 46 * 45 * 44 // 120)

    def test_dealt_hands_agree(self):
        """Within 4 standard errors. The seed is fixed, so it is never flaky."""
        equity = against_random()
        for name in ("AA", "T9s", "72o"):
            r = run("field", name, "--hands", 2_000_000)
            self.assertLess(abs(r["mean"] - equity[kind(name)]) / r["error"], 4)


class AllInOrFold(unittest.TestCase):
    def test_nobody_can_do_better(self):
        for stack in (2, 7, 10, 20):
            s = solve(stack)
            self.assertLess(s.exploitability, 1e-5)
            self.assertGreaterEqual(s.exploitability, -1e-12)

    def test_published_ranges(self):
        s = solve(10)
        self.assertAlmostEqual(s.shove_share, 0.583, places=2)
        self.assertAlmostEqual(s.call_share, 0.374, places=2)
        self.assertGreater(s.shove[kind("K2o")], 0.99)
        self.assertLess(s.shove[kind("72o")], 0.01)

    def test_other_strategies_do_worse(self):
        """Nothing the small blind tries beats the solution's value against a perfect caller."""
        s, rng = solve(10), np.random.default_rng(1)
        for shove in (np.ones(KINDS), np.zeros(KINDS), *rng.random((20, KINDS))):
            self.assertLessEqual(value(10, shove, s.call), s.value + 1e-5)
        self.assertAlmostEqual(best_responses(10, s.shove, s.call)[0], s.value, places=5)

    def test_shorter_stacks_play_more_hands(self):
        shares = [solve(stack).shove_share for stack in (3, 6, 10, 15, 20)]
        self.assertEqual(shares, sorted(shares, reverse=True))

    def test_played_hands_agree(self):
        s = solve(10)
        chances = " ".join(repr(float(x)) for x in (*s.shove, *s.call))
        r = run("duel", "--stack", 10, "--hands", 10_000_000, stdin=chances)
        self.assertLess(abs(r["mean"] - s.value) / r["error"], 4)


class Rest(unittest.TestCase):
    def test_threads_and_seeds(self):
        def mean(**options):
            words = [w for k, v in options.items() for w in (f"--{k}", v)]
            return run("field", "KQs", "--hands", 100_000, *words)["mean"]
        self.assertEqual(mean(threads=1), mean(threads=5))
        self.assertNotEqual(mean(seed=1), mean(seed=2))

    def test_engine_rejects_bad_input(self):
        for words in (("field", "AKx"), ("field",), ("duel", "--stack", 0), ("bluff",)):
            with self.subTest(words=words), self.assertRaises(ValueError):
                run(*words)

    def test_charts_are_valid_svg(self):
        for svg in (ranges_chart(), equity_chart(), stacks_chart(), field_chart(20_000)):
            ElementTree.fromstring(svg)


if __name__ == "__main__":
    unittest.main()
