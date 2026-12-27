"""How far a simulated answer can be from the truth by luck alone."""

from __future__ import annotations

from math import sqrt
from typing import Tuple


def wilson_interval(hits: int, trials: int, z: float = 1.96) -> Tuple[float, float]:
    """A 95% interval for a chance. Unlike the usual one it still works at 0% and 100%."""
    if trials < 1:
        raise ValueError("need at least one trial")
    rate, spread = hits / trials, z * z / trials
    centre = (rate + spread / 2) / (1 + spread)
    half = z / (1 + spread) * sqrt(rate * (1 - rate) / trials + spread / (4 * trials))
    return max(0.0, centre - half), min(1.0, centre + half)


def z_score(hits: int, trials: int, expected: float) -> float:
    """Gap between simulation and theory, in standard errors."""
    error = sqrt(expected * (1 - expected) / trials)
    gap = hits / trials - expected
    if error == 0:
        return 0.0 if abs(gap) < 1e-12 else float("inf")
    return gap / error
