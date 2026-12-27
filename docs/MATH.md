# The mathematics

**Contents:** [Ranking a hand](#1-ranking-a-hand) · [169 starting hands](#2-169-starting-hands) · [Exact odds](#3-exact-odds-for-every-matchup) · [The game](#4-all-in-or-fold) · [Finding the solution](#5-finding-the-solution) · [Proof](#6-how-we-know-its-right) · [Bluffing](#7-bluffing) · [Limits](#8-what-this-does-not-model)

## 1. Ranking a hand

Each suit is a 13-bit number with a bit for every rank held. Call them $a, b, c, d$.

- **Pairs or better:** ranks held at least twice are `(a & b) | (c & d) | ((a | b) & (c | d))`.
- **Three or four of a kind** work the same way with more ANDs.
- **A flush** is a suit with five or more bits set.
- **A straight:** put a copy of the ace below the two, then take `m & m>>1 & m>>2 & m>>3 & m>>4`. Any bit that survives is the bottom of five in a row.

The result is one number: the category in the top bits, then the ranks that make the hand, then the kickers. A bigger number is always a better hand and equal numbers are ties. Counting all $\binom{52}{7} = 133{,}784{,}560$ hands gives exactly the known totals, from 41,584 straight flushes to 58,627,800 single pairs.

## 2. 169 starting hands

There are $\binom{52}{2} = 1326$ ways to be dealt two cards, but before the flop only the ranks and whether the suits match can matter:

| Kind | How many | Ways each |
|---|---|---|
| Pairs | 13 | 6 |
| Suited | 78 | 4 |
| Offsuit | 78 | 12 |

## 3. Exact odds for every matchup

The number of ways to deal two hands and a board is

$$\frac{1326 \cdot 1225}{2} \cdot \binom{48}{5} = 812{,}175 \cdot 1{,}712{,}304 \approx 1.39 \times 10^{12}.$$

Two ideas make that manageable.

**Suits are interchangeable.** Renaming the suits turns one board into another without changing who wins between kinds of hands. So the engine only uses boards whose four suit numbers are in decreasing order, and counts each one $24 / (\text{ways to swap equal suits})$ times. That leaves 134,459 of the 2,598,960 boards.

**Sort, don't compare.** On a board there are $\binom{47}{2} = 1081$ possible hands. Sort them by strength and walk up the list, keeping count of how many hands of each kind have been passed. If $N_j$ is the number of kind $j$ passed so far, then a hand $\lbrace x, y \rbrace$ beats

$$N_j - N_j(x) - N_j(y)$$

hands of kind $j$, where $N_j(x)$ counts the ones that use card $x$ and so can't be held at the same time. That one line replaces 169 kinds' worth of comparisons and is just adding rows of small numbers, which the processor does 16 at a time. Ties are found by counting again after the whole group of equal hands has been passed.

![Every hand against a random one](figures/equity.svg)

## 4. All-in or fold

Both players have $S$ big blinds. The small blind posts 0.5 and acts first. In big blinds, the small blind wins

- $-0.5$ by folding,
- $+1$ by going all-in when the big blind folds,
- $S(2E_{ij} - 1)$ on average when kind $i$ is called by kind $j$, where $E_{ij}$ is the share of the pot from section 3.

A strategy is a chance of playing each of the 169 kinds: $\sigma_i$ for going all-in and $\kappa_j$ for calling. With $\pi_{ij}$ the chance of that deal, the small blind's average result is

$$V(\sigma, \kappa) = \sum_{i,j} \pi_{ij} \Big[ -\tfrac12 (1 - \sigma_i) + \sigma_i (1 - \kappa_j) + \sigma_i \kappa_j S(2E_{ij} - 1) \Big].$$

Note that $\pi_{ij}$ is not just a product. Holding an ace makes it less likely that they have one.

One player's gain is the other's loss. By von Neumann's minimax theorem there is a pair of strategies where neither can do better alone, and every such pair gives the same value.

## 5. Finding the solution

The solver plays the game against itself. For every hand it keeps a running total of *regret*: how much better it would have done by always choosing one action instead of what it did. Each round it plays every action in proportion to its positive regret.

If both players' average regret goes to zero, their average strategies approach an equilibrium. This version resets negative regrets to zero and gives later rounds more weight, which is known as CFR+. 4,000 rounds of 169 × 169 matrix products take about 0.2 seconds.

## 6. How we know it's right

Finding the solution is the hard part. Checking it is easy. Given $\sigma$, the big blind's best reply is simply to choose the better option for each hand, and the same goes the other way. The **exploitability** is what the two best replies win in total:

$$\max_{\sigma'} V(\sigma', \kappa) - \min_{\kappa'} V(\sigma, \kappa').$$

It's zero only for a perfect pair, and it's never negative. With 10 big blinds it's $2 \times 10^{-7}$ big blinds per hand, so nobody could ever tell the difference at a table.

| Stack | All-in | Call | Small blind wins |
|---|---|---|---|
| 5 | 71.5% | 62.1% | +0.056 |
| 10 | 58.3% | 37.4% | −0.045 |
| 15 | 45.7% | 28.5% | −0.127 |
| 20 | 40.2% | 21.7% | −0.183 |

The C++ engine then deals 50 million hands with these strategies. It measured −0.04504 against an exact −0.04537, a gap of 0.5 standard errors.

![Hands played by stack](figures/stacks.svg)

## 7. Bluffing

The pot is 1 and you can bet $b$. Half your hands always win and half always lose. You bet all the winners and a share $f$ of the losers.

- If they always call: $\frac12(1 + b) - \frac12 f b$.
- If they always fold: $\frac12 + \frac12 f$.

They pick whichever is lower. Your best choice makes them equal:

$$f = \frac{b}{1 + b}.$$

For a pot-sized bet that's 1/2, and you win 3/4 of the pot instead of 1/2. At $f = 0$ and at $f = 1$ you win exactly 1/2, so always bluffing is no better than never bluffing.

It works the other way round too. If they call with chance $1/(1+b)$, a bluff wins nothing on average, so they can't be pushed around either.

## 8. What this does not model

- **More than two players.** The strategies here are only for heads-up play.
- **Bigger stacks.** Above 10 to 15 big blinds, raising less than everything is better, and the game is far too big to solve this way.
- **Tournament payouts.** Chips are worth the same here whether you have 1 or 1,000.
- **Weak opponents.** The strategy can't be beaten, but it doesn't try to take advantage of anybody either.

This is maths about cards, not advice about money.

## Further reading

- J. von Neumann, "Zur Theorie der Gesellschaftsspiele", *Mathematische Annalen* 100, 1928. The minimax theorem.
- H. W. Kuhn, "A Simplified Two-Person Poker", 1950. A tiny poker game where bluffing is provably right.
- M. Zinkevich, M. Johanson, M. Bowling and C. Piccione, "Regret Minimization in Games with Incomplete Information", *NIPS*, 2007.
- O. Tammelin, "Solving Large Imperfect Information Games Using CFR+", 2014.
- B. Chen and J. Ankenman, *The Mathematics of Poker*, 2006.
