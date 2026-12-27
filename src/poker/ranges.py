"""Exact odds between starting hands, and unbeatable all-in-or-fold strategies.

With few chips left, heads-up poker comes down to one decision: go all-in or fold. The small
blind decides first, then the big blind calls or folds. This finds the pair of strategies
where neither player can do better by changing, which is called a Nash equilibrium.
"""

from __future__ import annotations

import json
from functools import lru_cache
from typing import NamedTuple, Tuple

import numpy as np

from .engine import BINARY, run

RANKS = "AKQJT98765432"
KINDS = 169
BOARDS = 1_712_304  # five cards from the 48 left after two hands
COMBOS = np.array([6 if i == j else 4 if i < j else 12 for i in range(13) for j in range(13)])


def name(kind: int) -> str:
    i, j = divmod(kind, 13)
    return RANKS[i] * 2 if i == j else RANKS[i] + RANKS[j] + "s" if i < j else RANKS[j] + RANKS[i] + "o"


NAMES = [name(kind) for kind in range(KINDS)]


class Odds(NamedTuple):
    equity: np.ndarray  # [i, j]: share of the pot kind i wins against kind j, counting ties as half
    pairs: np.ndarray   # [i, j]: ways to deal the two hands without sharing a card
    win: np.ndarray
    tie: np.ndarray


@lru_cache(maxsize=None)
def all_odds() -> Odds:
    """All 169 x 169 matchups. The engine takes a second or two, so the answer is kept."""
    saved = BINARY.with_name("matrix.json")
    if saved.exists() and saved.stat().st_mtime >= BINARY.stat().st_mtime:
        raw = json.loads(saved.read_text())
    else:
        raw = run("matrix")
        saved.write_text(json.dumps(raw))
    wins = np.array(raw["wins"], dtype=float).reshape(KINDS, KINDS)
    ties = np.array(raw["ties"], dtype=float).reshape(KINDS, KINDS)
    total = wins + ties + wins.T
    return Odds((wins + ties / 2) / total, total / BOARDS, wins / total, ties / total)


def against_random() -> np.ndarray:
    """How each hand does against one random hand."""
    odds = all_odds()
    return (odds.equity * odds.pairs).sum(axis=1) / odds.pairs.sum(axis=1)


class Solution(NamedTuple):
    stack: float
    shove: np.ndarray      # chance of going all-in with each of the 169 hands
    call: np.ndarray       # chance of calling with each hand
    value: float           # what the small blind wins per hand, in big blinds
    exploitability: float  # most that two perfect opponents could gain in total, per hand

    @property
    def shove_share(self) -> float:
        return float(self.shove @ COMBOS / COMBOS.sum())

    @property
    def call_share(self) -> float:
        return float(self.call @ COMBOS / COMBOS.sum())


def _game(stack: float) -> Tuple[np.ndarray, np.ndarray]:
    odds = all_odds()
    chance = odds.pairs / odds.pairs.sum()
    return chance, chance * stack * (2 * odds.equity - 1)  # money won by the small blind when called


def value(stack: float, shove: np.ndarray, call: np.ndarray) -> float:
    """The small blind's average result for any two strategies."""
    chance, showdown = _game(stack)
    folded = -0.5 * (chance.sum(axis=1) @ (1 - shove))
    return float(folded + shove @ chance @ (1 - call) + shove @ showdown @ call)


def best_responses(stack: float, shove: np.ndarray, call: np.ndarray) -> Tuple[float, float]:
    """The best the small blind can do against ``call``, and the big blind against ``shove``."""
    chance, showdown = _game(stack)
    all_in = chance @ (1 - call) + showdown @ call
    small = np.maximum(all_in, -0.5 * chance.sum(axis=1)).sum()
    fold_first = 0.5 * (chance.sum(axis=1) @ (1 - shove))
    big = np.maximum(-(shove @ showdown), -(shove @ chance)).sum() + fold_first
    return float(small), float(big)


@lru_cache(maxsize=None)
def solve(stack: float, rounds: int = 4000) -> Solution:
    """Regret matching: both players keep moving towards whatever they wish they had done.

    The average of everything they tried gets closer and closer to a strategy nobody can
    beat. How close is measured exactly afterwards, so nothing has to be taken on trust.
    """
    if not 1 < stack <= 100:
        raise ValueError("the stack must be above 1 and at most 100 big blinds")
    chance, showdown = _game(stack)
    seat = chance.sum(axis=1)
    regret_shove, regret_call = np.zeros((2, KINDS)), np.zeros((2, KINDS))
    total_shove, total_call = np.zeros(KINDS), np.zeros(KINDS)

    def current(regret: np.ndarray) -> np.ndarray:
        both = regret.sum(axis=0)
        return np.where(both > 0, regret[0] / np.where(both > 0, both, 1), 0.5)

    def update(regret: np.ndarray, act: np.ndarray, fold: np.ndarray, play: np.ndarray) -> None:
        got = play * act + (1 - play) * fold
        regret[0] = np.maximum(regret[0] + act - got, 0)
        regret[1] = np.maximum(regret[1] + fold - got, 0)

    for t in range(1, rounds + 1):
        call = current(regret_call)
        shove = current(regret_shove)
        update(regret_shove, chance @ (1 - call) + showdown @ call, -0.5 * seat, shove)
        shove = current(regret_shove)
        update(regret_call, -(shove @ showdown), -(shove @ chance), call)
        total_shove += t * shove
        total_call += t * current(regret_call)
    weight = rounds * (rounds + 1) / 2
    shove, call = total_shove / weight, total_call / weight
    small, big = best_responses(stack, shove, call)
    return Solution(stack, shove, call, value(stack, shove, call), small + big)
