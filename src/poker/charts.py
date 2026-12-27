"""The README charts. ``python -m poker figures`` rebuilds all of them from the engine."""

from __future__ import annotations

from pathlib import Path
from typing import Dict, List

from .canvas import AXIS, BLUE, GREEN, GRID, MUTED, ORANGE, PURPLE, Canvas
from .engine import run
from .ranges import NAMES, against_random, solve

RAMP = ["#cce3fd", "#b6d5f8", "#9dc8f7", "#84b9f3", "#6aabf1", "#519ced", "#338ced",
        "#257de0", "#2370cd", "#1b64be", "#1757ac", "#0f4a96", "#0e3d7e"]


def _grid(c: Canvas, left: float, top: float, size: float, colour, label=None) -> None:
    """The 13 by 13 grid of starting hands."""
    for kind, name in enumerate(NAMES):
        i, j = divmod(kind, 13)
        fill, ink = colour(kind)
        c.rect(left + j * size, top + i * size, size - 2, size - 2, fill, 3)
        c.text(left + (j + 0.5) * size - 1, top + (i + 0.5) * size + (3 if label is None else -1), name,
               size=9 if size < 34 else 11, fill=ink, anchor="middle", weight=600)
        if label is not None:
            c.text(left + (j + 0.5) * size - 1, top + (i + 0.5) * size + 13, label(kind), size=10, fill=ink,
                   anchor="middle")


def ranges_chart(stack: float = 10) -> str:
    """Both halves of the unbeatable strategy."""
    s = solve(stack)
    c = Canvas(860, 560, f"With {stack:g} big blinds, go all-in with more than half your hands",
               "Coloured hands play, grey hands fold. Suited hands are above the diagonal and offsuit below it.")
    size = 30
    for left, title, share, play, colour in ((32, "Small blind goes all-in", s.shove_share, s.shove, GREEN),
                                             (440, "Big blind calls", s.call_share, s.call, BLUE)):
        c.text(left, 104, title, size=15, weight=600)
        c.text(left + 388, 104, f"{share:.1%} of hands", size=13, fill=MUTED, anchor="end")
        _grid(c, left, 118, size, lambda k: (colour, "#ffffff") if play[k] > 0.5 else ("#e6eaea", MUTED))
    c.text(32, 536, f"Neither player can gain by changing anything. Checked to {s.exploitability:.7f} big blinds per hand.",
           size=13, fill=MUTED)
    return c.render()


def equity_chart() -> str:
    """How good each hand is, all-in against a random one."""
    equity = against_random()
    low, high = equity.min(), equity.max()

    def colour(kind: int):
        step = min(len(RAMP) - 1, int((equity[kind] - low) / (high - low) * len(RAMP)))
        return RAMP[step], "#ffffff" if step >= 7 else "#0b0b0b"

    c = Canvas(860, 690, "Every starting hand against a random one",
               "Chance of winning an all-in in percent, with ties as half. Exact, over every possible board.")
    _grid(c, 130, 90, 45, colour, lambda kind: f"{100 * equity[kind]:.1f}")
    return c.render()


def stacks_chart() -> str:
    """Shorter stacks mean wider ranges."""
    stacks = [1.5, *range(2, 26)]
    solved = [solve(stack) for stack in stacks]
    c = Canvas(860, 440, "The fewer chips you have, the more you should gamble",
               "Share of hands played in the unbeatable strategy, by stack size.")
    left, right, top, bottom = 72, 660, 92, 366

    def x(stack: float) -> float:
        return left + (right - left) * stack / 25

    def y(share: float) -> float:
        return bottom - (bottom - top) * share

    for tick in (0, 0.25, 0.5, 0.75, 1):
        c.line((left, y(tick)), (right, y(tick)), GRID if tick else AXIS)
        c.text(left - 10, y(tick) + 4, f"{tick:.0%}", fill=MUTED, anchor="end")
    for tick in range(0, 26, 5):
        c.text(x(tick), bottom + 22, str(tick), fill=MUTED, anchor="middle")
    c.text((left + right) / 2, bottom + 48, "Stack, in big blinds", fill=MUTED, anchor="middle")
    for shares, colour, label in (([s.shove_share for s in solved], GREEN, "Small blind all-in"),
                                  ([s.call_share for s in solved], BLUE, "Big blind calls")):
        c.path([(x(a), y(b)) for a, b in zip(stacks, shares)], colour, 2.5)
        c.text(right + 12, y(shares[-1]) + 5, label, size=14, weight=600)
    return c.render()


def field_chart(hands: int = 1_000_000, seed: int = 2026) -> str:
    """Big hands lose value fast as more people join in."""
    c = Canvas(860, 450, "Aces want one opponent, not nine",
               f"Share of the pot won against random hands, {hands / 1e6:g} million deals per dot.")
    left, right, top, bottom = 72, 700, 92, 376

    def x(players: int) -> float:
        return left + (right - left) * (players - 1) / 8

    def y(share: float) -> float:
        return bottom - (bottom - top) * share / 0.9

    for tick in (0, 0.2, 0.4, 0.6, 0.8):
        c.line((left, y(tick)), (right, y(tick)), GRID if tick else AXIS)
        c.text(left - 10, y(tick) + 4, f"{tick:.0%}", fill=MUTED, anchor="end")
    for hand, colour, shift in (("AA", BLUE, 5), ("AKs", ORANGE, 0), ("JTs", GREEN, 13), ("72o", PURPLE, 5)):
        shares = [run("field", hand, "--players", n, "--hands", hands, "--seed", seed)["mean"] for n in range(1, 10)]
        c.path([(x(n), y(s)) for n, s in enumerate(shares, 1)], colour)
        for n, s in enumerate(shares, 1):
            c.dot(x(n), y(s), colour)
        c.text(right + 14, y(shares[-1]) + shift, hand, size=14, weight=600)
    for n in range(1, 10):
        c.text(x(n), bottom + 22, str(n), fill=MUTED, anchor="middle")
    c.text((left + right) / 2, bottom + 48, "Opponents", fill=MUTED, anchor="middle")
    return c.render()


def draw_all(seed: int = 2026) -> Dict[str, str]:
    return {"ranges.svg": ranges_chart(), "equity.svg": equity_chart(), "stacks.svg": stacks_chart(),
            "field.svg": field_chart(seed=seed)}


def write_figures(folder: Path, seed: int = 2026) -> List[Path]:
    folder.mkdir(parents=True, exist_ok=True)
    written = []
    for name, svg in draw_all(seed).items():
        path = folder / name
        path.write_text(svg, encoding="utf-8")
        written.append(path)
    return written
