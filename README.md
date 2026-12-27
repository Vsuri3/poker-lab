<p align="center"><img src="docs/figures/banner.svg" alt="Poker Lab. A board is dealt and two hole cards make a royal flush." width="100%"></p>

[![tests](https://github.com/Vsuri3/poker-lab/actions/workflows/ci.yml/badge.svg)](https://github.com/Vsuri3/poker-lab/actions/workflows/ci.yml)

When you're short on chips in a poker game, it comes down to one decision: go all-in or fold. **There's a perfect answer for every hand**, and this project finds it.

With 10 big blinds each, the small blind should go all-in with **58.3%** of hands and the big blind should call with **37.4%**. If both do that, neither can gain anything by changing.

![The perfect all-in and calling ranges with 10 big blinds](docs/figures/ranges.svg)

Getting there needs the exact odds of every starting hand against every other one. That covers **1.39 trillion** deals, and the C++ engine does it in about **1.2 seconds**.

## Try it

You need a C++17 compiler, `make` and Python 3.9 or newer. NumPy is installed for you in a local folder.

```bash
git clone https://github.com/Vsuri3/poker-lab.git
cd poker-lab
make report
```

```text
All-in against one random hand: exact, and dealt 1,000,000 times

  hand        exact   simulated       z
  AA        85.204%     85.187%   -0.47
  KK        82.396%     82.431%   +0.94
  QQ        79.925%     79.904%   -0.54
  JJ        77.469%     77.405%   -1.55
  TT        75.012%     75.051%   +0.91
  T7s       50.639%     50.680%   +0.84
  J6s       50.606%     50.654%   +0.99
  62o       34.075%     34.028%   -1.02
  42o       33.200%     33.253%   +1.16
  32o       32.303%     32.360%   +1.27
```

`z` is the gap between theory and simulation in standard errors.

| Command | What it does |
|---|---|
| `make report` | Count every seven-card hand and check the odds by dealing |
| `make shove` | The perfect strategy with 10 big blinds |
| `make figures` | Rebuild every chart in this README |
| `make test` | Run the C++ and Python tests |

Compare any two hands, or change the stack:

```bash
export PYTHONPATH=src
.venv/bin/python -m poker odds AKs QQ
.venv/bin/python -m poker shove --stack 6
```

There is also a **playable version** where you play against the perfect strategy: open [`docs/index.html`](docs/index.html) in a browser after cloning, or [play it on my website](https://vanshsuri.tech/poker.html).

## The reasoning in one minute

1. **Going all-in wins in two ways.** They can fold, or they can call and lose. Calling only wins one way. That's why the small blind plays many more hands than the big blind.
2. **The two strategies depend on each other.** If you go all-in with everything, they should call more. If they call more, you should go all-in less. Somewhere in the middle neither of you wants to change. That's a Nash equilibrium.
3. **Fewer chips means more hands.** The blinds are worth more to a short stack, so waiting for a good hand costs too much.

![Share of hands played by stack size](docs/figures/stacks.svg)

## How good is each hand?

![Every starting hand against a random one](docs/figures/equity.svg)

An ace with anything beats a random hand more often than not. But the best hand with one opponent isn't always worth much with nine. Aces win 85% of the time against one random hand and only 31% against nine.

![Four hands against more and more opponents](docs/figures/field.svg)

## How often should you bluff?

Say you've got a winner half the time and nothing the other half, with one bet left. If you never bluff, they fold whenever you bet. If you always bluff, they always call. Both make exactly the same money, and it's the least you can make. With a pot-sized bet the right answer is to bluff with **half** of your losing hands, and then it doesn't matter what they do.

[`bluff.py`](src/poker/bluff.py) has the formulas, and the [website version](https://vanshsuri.tech/poker.html) lets you slide the numbers around.

## Assumptions, and what breaks without them

| Assumption | If it fails |
|---|---|
| Two players | With more people behind you, go all-in with fewer hands |
| All-in or fold only | Fine with about 10 big blinds or less. With more, smaller raises are better |
| No antes | Antes make the pot bigger, so both sides should play more hands |
| Chips are worth the same however many you have | Near the money in a tournament, losing hurts more than winning helps |
| Your opponent plays perfectly | Against a weaker player you can do even better by aiming at their mistakes |

[**docs/MATH.md**](docs/MATH.md) has the full derivations: how the evaluator ranks a hand with bit tricks, how 1.39 trillion deals become 134,459 boards, how the strategy is found and how it's proved to be right.

## How it works

```text
engine/
├── rng.hpp        xoshiro256++, with a private generator for each block of work
├── cards.hpp      cards, starting hands and the seven-card evaluator
├── equity.hpp     exact odds for all 169 x 169 matchups
├── simulate.hpp   deals real hands to check everything
└── main.cpp       options in, JSON out
src/poker/
├── ranges.py      the all-in-or-fold solver, and proof that it can't be beaten
├── bluff.py       how often to bluff and call
├── charts.py      draws the SVG charts from scratch
└── cli.py         command line interface
```

**No tables, just bits.** A hand is four 13-bit numbers, one per suit. A few ANDs and ORs find the pairs, and shifting a number against itself finds the straights. It gets through all 133,784,560 seven-card hands in about 0.2 seconds.

**One pass instead of a million comparisons.** On each board the engine sorts all 1,081 possible hands from worst to best and walks up the list once. What's been passed so far is what each hand beats. A test does one matchup the slow way and gets exactly the same count.

**The answer comes with proof.** After solving, the program works out the most that a perfect opponent could win against each strategy. With 10 big blinds that's 0.0000002 big blinds per hand.

## Tests

```bash
make test
```

They check the evaluator against the known number of every kind of hand, the clever counting against brute force, the strategy against the best possible opponents, and everything against dealt hands.

In VS Code, <kbd>Cmd/Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>B</kbd> builds the engine and runs the report, and *Tasks: Run Task* lists the rest.

## License

[MIT](LICENSE)
