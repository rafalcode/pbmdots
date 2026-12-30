# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Purpose

Recover the data behind published graphs: find the pixel coordinates of dots in a scatter plot image, then re-plot and analyse them in R. Kaplan-Meier curves are handled by a separate route (`kmrd`, see below).

## Build

Plain Makefile, one standalone `.c` file per program (no shared headers or library). Build by name; there is no `all` target, so bare `make` only builds `gl0`.

```sh
make genrd2        # no dependencies
make dot0          # needs leptonica (also kmrd)
make lmrd          # needs cairo (also line, lin2)
make clean         # removes all the compiled programs
```

`matread.c`, `genread.c` and `onecoo.c` have no make target; `genread.c` includes a `genread.h` that is not in the repo.

There is no linter. To check a change:
- dot detectors: run on `r7_22.pbm`; `genrd2` should give the 15 points in `r7pts.txt`.
- `kmrd`: `make kmtest` (a few seconds) simulates plots with known truth, scores the drops and marks found, and exits 1 if they fall below the limits in `kmtest.R`. `Rscript kmtest.R 3 ./kmrd somedir` uses fewer plots and keeps them for inspection. The simulated plots do not have dots, so also check `pancan_km.png` if available.

## Pipeline

```sh
bash png2pn.sh plot.png            # ImageMagick: threshold to ASCII P1 plot.pbm
./genrd2 plot.pbm > pts.csv        # route A: hand-written detector
./dot0 plot.png > pts.csv          # route B: leptonica connected components (more robust)
Rscript lmout.R > lm.txt           # regression: coefficients line, then "X Y residual" rows
./lmrd lm.txt                      # cairo drawing of line and points, writes lmrd.png
```

The interchange format is a `# width=W height=H` line followed by `x,y` lines. The R scripts parse that first line with a regex, so detectors must keep it exact and print nothing else to stdout (`dot0` sends its count to stderr).

R scripts take no arguments: input and output filenames are hardcoded, with alternatives commented out. They need ggplot2 and Cairo, plus gridExtra for `ggpb2.R`/`ggpb3.R`.

## Coordinate conventions

This is the easiest thing to get wrong, as each program differs:

| Source | Output |
|---|---|
| `genrd2`, `genrd3` | integer `x,y`, 1-indexed, y already flipped to increase upward |
| `dot0` | box centres (halves), y increasing downward, not corrected on purpose: that is the R script's job |
| `onesrd` | every black pixel as `row,col`, 0-indexed, no header line |

- `ggpb0.R` and `lmout.R` expect raw `dot0` output and flip with `df$Y <- wh[2] - df$Y`.
- `ggpb2.R`, `ggpb3.R` and `dec_cor.R` do not flip. The local `dot0r7.csv` read by the first two already has y flipped, so it is not raw output of the current `dot0`.

Detected points can include spurious ones (axis or label remnants), which wreck `cor()`; these have been removed by hand (see `wtfcor.txt`, untracked).

## Kaplan-Meier curves

```sh
./kmrd plot.png 50 5276B5 > arm1.csv      # one arm: value at the last x tick, colour of the arm (RRGGBB)
Rscript kmipd.R arm1.csv 92 60 2 92,69,50,... arm1_ipd.csv   # N, events, at-risk table spacing and numbers
Rscript kmcmp.R arm1_ipd.csv arm2_ipd.csv 6,12,18,24 out.png # medians, survival, hazard ratio, to check against the paper
```

- `kmrd.c` works on the colour image, not on a pbm, and outputs `type,time,surv` in axis units, already calibrated from the ticks. Rows are in curve order, which `kmipd.R` relies on.
- Principle: the curve never goes up, so the rightmost curve pixel of each row gives the time of the next drop, and the rows where that edge jumps are the survival levels. Rows spoiled by censoring marks are skipped. `findticks()` runs first and decides from the image whether the marks are ticks (`|`, `+`, or standing on the line); if not, `finddots()` fits discs, and a dot's centre gives the level it hides.
- It assumes black axes with outside ticks, y from 0 to 1, x starting at 0, a distinct colour per arm and no gridlines. `KMDBG=1` prints how each level was found.
- `kmipd.R` finds whole numbers of events and censored patients by dynamic programming, constrained to the given N and event count. The individual times are the read ones, but how censored patients are shared among dots is a best fit, not a reading.
- Check on `pancan_km.png` (untracked, like all png): hazard ratio 0.55 (0.37-0.82), published 0.53 (0.35-0.82). Its marks are dots; ticks were only checked on simulated plots with known truth (about 95% of drops and 83-97% of marks found on 2400x1600 images). Ticks standing on the line are the hardest, as they look like the vertical when next to it.

## How the detectors work

`genrd.c` → `genrd2.c` → `genrd3.c` are successive copies, all from an old `matread.c`; the `processinpf()` tokenizer is duplicated across the readers, so a parser fix must be repeated in each.

- `genrd2`/`genrd3` encode each 2x2 neighbourhood as a 4-bit hex code (top-left=8, top-right=4, bottom-left=2, bottom-right=1) in the array `oc`. Code `2` marks a blob's top-right corner, so each `2` yields one point, with special cases for neighbouring codes `7`, `B` and `E`. `prtoc()` prints the codes for debugging.
- `genrd3` is the in-progress version for bigger dots: `twosr2()` measures the distance down from the `2` to the matching `8`, but only prints it (`to8=`, on stderr) so far, so its points are the same as those of `genrd2`.
- `BLANKBLOCKX`/`BLANKBLOCKY` blank a top-left rectangle (e.g. an "r=" label). They are compile-time values found by manual inspection per image, currently set for r3, with the r7 values commented out. The rectangle is clipped to the image, so an image no bigger than it is blanked entirely and gives no points.
- `dot0` thresholds at 120 and drops wide flat boxes (`w > 30 && h <= 3`) as regression lines.

## Known problems

- All four PBM readers check the header (P1, dimensions, pixel count) and exit 1 with a message on stderr if it is wrong. `fixed*.pbm` are eye-readable dumps, not real PBMs, and are rejected.
- The PBM parsers require `P1` on line 1 and `width height` on line 2, not counting comment-only lines. `#` comments are accepted anywhere by all four PBM readers (`genrd`, `genrd2`, `genrd3`, `onesrd`). (`prd` and `coordrd` read comma-separated numbers, not PBM.)

## Git

`.gitignore` covers the compiled programs plus `*.png`, `*.csv`, `*.txt` and `*.t`, though several data files of those types were committed earlier and remain tracked. New sample data of these types needs `git add -f`.
