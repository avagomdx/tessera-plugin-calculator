# Calculator

A calculator on your Tessera screen, with large round keys: the sum and its result at the top, the keys under them.
It needs no internet and nothing of Home Assistant.

## What it looks like

On a 4-inch Guition screen (480 × 480). These are illustrations: Tessera draws the real calculator with its own fonts
and colours, so the details differ.

| On a whole page | A small tile | Opened over the page |
|---|---|---|
| <img src="docs/screenshots/page.png" width="260" alt="Calculator on a whole page, as on an iPhone: 1.200 + 48,5 = 1.248,5 above round keys, the operators in orange"> | <img src="docs/screenshots/tile.png" width="260" alt="A small tile with the last result 1.248,5"> | <img src="docs/screenshots/over-the-page.png" width="260" alt="The calculator over the page, with a back key"> |

## Set up

1. In the Tessera app: **Plugins → Add with a link**, and paste the link of this repository.
2. Add **Calculator** to your screen. Tessera builds the screen's firmware again (a few minutes).
3. In **Layout**, add a **Calculator** tile:
   - **Whole page** on: the calculator itself fills the page.
   - Smaller (1×1 to 2×2): the tile shows the last result, and a tap opens the calculator over the page.
4. **Save & send**.

## How it works

- × and ÷ go before + and −: `2 + 3 × 4 = 14`.
- **C** clears everything, **⌫** takes back the last digit (or the last operator), **%** divides the number by 100.
- After **=**, a digit starts a new sum and an operator goes on from the result.
- Another operator right after one replaces it.
- The decimal mark follows the screen's language: `12,5` in Dutch, `12.5` in English.
- Dividing by zero says **Error**; any key starts again.
- The small tile and the calculator over the page share one sum: close it and open it again, and the sum is still
  there (until the screen restarts).
- Fast taps on one key all count (`222`), on Tessera with plugin API 0.31 or newer.

## Good to know

- Up to twelve digits per number. Results show ten significant digits; very large or very small ones as a power of
  ten (`1,23457e+15`).
- The calculator works with the screen's own decimal numbers, so `0,1 + 0,2` shows `0,3` but sums with many decimals
  can be off in the last digit.
