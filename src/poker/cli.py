"""Command line interface: ``python -m poker <command>``."""

from __future__ import annotations

import argparse
from pathlib import Path
from typing import Optional, Sequence

import numpy as np

from . import __version__
from .charts import write_figures
from .engine import run
from .ranges import BOARDS, NAMES, against_random, all_odds, solve

CATEGORIES = ("High card", "Pair", "Two pair", "Three of a kind", "Straight", "Flush", "Full house",
              "Four of a kind", "Straight flush")


def _kind(text: str) -> int:
    high, low = text[:2].upper(), text[2:].lower()
    for found in (high + low, high[::-1] + low):  # KAs means AKs
        if found in NAMES:
            return NAMES.index(found)
    raise ValueError(f"unknown hand {text!r}, try AA, AKs or T9o")


def _odds(args: argparse.Namespace) -> None:
    a, b = _kind(args.first), _kind(args.second)
    odds = all_odds()
    print(f"\n{NAMES[a]} against {NAMES[b]}, all-in before the flop.\n")
    print(f"  {NAMES[a]} wins   {odds.win[a, b]:>8.3%}")
    print(f"  {NAMES[b]} wins   {odds.win[b, a]:>8.3%}")
    print(f"  tie        {odds.tie[a, b]:>8.3%}")
    print(f"\nExact, over {int(odds.pairs[a, b]) * BOARDS:,} ways to deal the cards.")


def _grid(play: np.ndarray) -> None:
    for i in range(13):
        cells = []
        for j in range(13):
            chance, name = play[13 * i + j], NAMES[13 * i + j]
            cells.append(f"{name:<4}" if chance > 0.98 else f"{name + '?':<4}" if chance > 0.02 else "  . ")
        print("  " + " ".join(cells))


def _shove(args: argparse.Namespace) -> None:
    s = solve(args.stack)
    print(f"\nHeads-up with {args.stack:g} big blinds each, all-in or fold.")
    print(f"\nSmall blind goes all-in with {s.shove_share:.1%} of hands:\n")
    _grid(s.shove)
    print(f"\nBig blind calls with {s.call_share:.1%}:\n")
    _grid(s.call)
    chances = " ".join(repr(float(x)) for x in (*s.shove, *s.call))
    r = run("duel", "--stack", args.stack, "--hands", args.hands, "--seed", args.seed, stdin=chances)
    print("\n? means sometimes. The small blind's result, in big blinds per hand:")
    print(f"  exact      {s.value:+.5f}")
    print(f"  simulated  {r['mean']:+.5f} ± {1.96 * r['error']:.5f}   z = {(r['mean'] - s.value) / r['error']:+.2f}")
    print(f"Two perfect opponents could gain at most {s.exploitability:.1e} between them.")


def _report(args: argparse.Namespace) -> None:
    counted = run("categories")
    total = sum(counted["counts"])
    print(f"\nAll {total:,} seven-card hands, counted in {counted['seconds']:.2f}s\n")
    for name, n in reversed(list(zip(CATEGORIES, counted["counts"]))):
        print(f"  {name:<18}{n:>12,}{n / total:>10.4%}")
    equity = against_random()
    order = np.argsort(-equity)
    print("\nAll-in against one random hand: exact, and dealt "
          f"{args.hands:,} times\n\n  {'hand':<8}{'exact':>9}{'simulated':>12}{'z':>8}")
    for kind in (*order[:5], *order[len(order) // 2 - 1:len(order) // 2 + 1], *order[-3:]):
        r = run("field", NAMES[kind], "--hands", args.hands, "--seed", args.seed)
        print(f"  {NAMES[kind]:<8}{equity[kind]:>9.3%}{r['mean']:>12.3%}{(r['mean'] - equity[kind]) / r['error']:>+8.2f}")


def _figures(args: argparse.Namespace) -> None:
    for path in write_figures(args.out, args.seed):
        print(f"wrote {path}")


def _parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="poker", description="Texas hold'em odds and all-in strategy.")
    parser.add_argument("--version", action="version", version=__version__)
    commands = parser.add_subparsers(dest="command", required=True)
    odds = commands.add_parser("odds", help="exact odds between two hands, like: odds AKs QQ")
    odds.add_argument("first")
    odds.add_argument("second")
    odds.set_defaults(run=_odds)
    shove = commands.add_parser("shove", help="the unbeatable all-in-or-fold strategy")
    shove.add_argument("--stack", type=float, default=10, help="big blinds each (10)")
    shove.add_argument("--hands", type=int, default=20_000_000)
    shove.add_argument("--seed", type=int, default=2026)
    shove.set_defaults(run=_shove)
    report = commands.add_parser("report", help="hand rankings and odds, checked by simulation")
    report.add_argument("--hands", type=int, default=1_000_000)
    report.add_argument("--seed", type=int, default=2026)
    report.set_defaults(run=_report)
    figures = commands.add_parser("figures", help="regenerate the SVG charts")
    figures.add_argument("--out", type=Path, default=Path("docs/figures"))
    figures.add_argument("--seed", type=int, default=2026)
    figures.set_defaults(run=_figures)
    return parser


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = _parser()
    args = parser.parse_args(argv)
    try:
        args.run(args)
    except ValueError as error:
        parser.error(str(error))
    except KeyboardInterrupt:
        print()
    return 0
