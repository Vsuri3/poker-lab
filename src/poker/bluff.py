"""How often to bluff, in the smallest game where bluffing matters.

One bet is left. Half the time you hold a hand that always wins and half the time one that
always loses, and your opponent cannot tell which. You always bet the winners. The question
is how many of the losers to bet as well.
"""

from __future__ import annotations


def results(bluffs: float, bet: float) -> tuple:
    """Your average share if they always call and if they always fold, with a pot of 1.

    ``bluffs`` is the share of losing hands you bet and ``bet`` is the size, in pots.
    """
    called = 0.5 * (1 + bet) - 0.5 * bluffs * bet
    folded = 0.5 + 0.5 * bluffs
    return called, folded


def guaranteed(bluffs: float, bet: float) -> float:
    """What you make against an opponent who knows exactly how often you bluff."""
    return min(results(bluffs, bet))


def best_bluffs(bet: float) -> float:
    """The share of losing hands to bet so that calling and folding are equally bad for them."""
    return bet / (1 + bet)


def best_calls(bet: float) -> float:
    """How often they have to call so that bluffing gains you nothing."""
    return 1 / (1 + bet)
