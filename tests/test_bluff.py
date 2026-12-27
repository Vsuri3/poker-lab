import unittest

from poker.bluff import best_bluffs, best_calls, guaranteed, results


class Bluff(unittest.TestCase):
    def test_no_other_frequency_does_better(self):
        for bet in (0.25, 0.5, 1, 2):
            best = guaranteed(best_bluffs(bet), bet)
            self.assertGreaterEqual(best + 1e-12, max(guaranteed(i / 1000, bet) for i in range(1001)))
            called, folded = results(best_bluffs(bet), bet)
            self.assertAlmostEqual(called, folded)

    def test_never_and_always_bluffing_are_equally_useless(self):
        self.assertAlmostEqual(guaranteed(0, 1), 0.5)
        self.assertAlmostEqual(guaranteed(1, 1), 0.5)
        self.assertAlmostEqual(guaranteed(0.5, 1), 0.75)

    def test_right_calls_make_bluffing_pointless(self):
        for bet in (0.5, 1, 2):
            calls = best_calls(bet)
            for bluffs in (0, 0.3, 1):
                called, folded = results(bluffs, bet)
                self.assertAlmostEqual(calls * called + (1 - calls) * folded, guaranteed(best_bluffs(bet), bet))


if __name__ == "__main__":
    unittest.main()
