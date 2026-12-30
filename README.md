# pbmdots
This is about identifying the location (coordinates) of dots in an image.
It's done in an old-fashioned way, by first converting the png to pbm P1
using a threshold (50% is good).

# spirit
There is a strong graph-reverse-engineering spirit here. It comes about because many academic paper prodcues graphs
often without the underlying data. So the aim is to recover the data behind the graph.

this can be quite difficult when the points are not black and a bit too big. A core ambition is also to reverse engineer
kaplan meier graphs, very challenging as it is step changes we are required to reverse engineer. There is now a first
version of this, see the Kaplan-Meier section below.

# pixels to dot
So a key problem is that what looks like a dot is usually more than one pixel. Well if it was 3, fine
or any odd number in fact, that's not so bad, but often it is two pixels. Right so, which one to choose?

# proceduew
use onesrd to read the pbm and output the coordinates of ones.

# using leptonica
this is a well known mature library

# direction of y
In graphs we move upward, but when analysing a matrix, which is what an image is,
we start at the top and move downward. So when we detect using matrix motion,
the first points we see are actually the last points in a plot. So we need to subtract
the y coordinate from the total height, to get the "plottable coordinate".

# pixels are 1 indexed.
because zero pixels is an empty image.

# dot0.c
this uses leptonica and it's pretty good, but very likely
to be more robust than my own effort. Note I make the decision
to not correct for inverted y AND for zero indexing because this
program's job is really identifying the locations of the points.
So, the postporcessing R script should take care of that.

# Kaplan-Meier curves
Three programs, used one after the other:

* `kmrd` (C, leptonica) reads one arm of the plot from the colour image, no pbm needed. It outputs the drops and the
censoring marks, already in the units of the axes.
* `kmipd.R` rebuilds the patients (time and status) from that, using the number of patients, the number of events
and the at-risk table, which you type in from the figure.
* `kmcmp.R` compares two arms: medians, survival at given times, hazard ratio and a plot. So you can check against the paper.

The arguments of `kmrd` are the image, the value at the last tick of the x axis, and the colour of the arm:

```
make kmrd
./kmrd plot.png 50 5276B5 > arm1.csv
./kmrd plot.png 50 AE4B2B > arm2.csv
Rscript kmipd.R arm1.csv 92 60 2 92,69,50,41,34,24,18,17,14,10,10,8,8,7,5,3,3,3,3,2,1,1,1,0 arm1_ipd.csv
Rscript kmipd.R arm2.csv 62 44 2 62,39,23,10,6,6,4,4,4,2,2,2,2,1,1,0 arm2_ipd.csv
Rscript kmcmp.R arm1_ipd.csv arm2_ipd.csv 6,12,18,24 kmcmp.png
```

For `kmipd.R` that's: input, patients, events, spacing of the at-risk table, its numbers, output.

The idea is that the curve never goes up. So the rightmost pixel of the curve on each row gives the time of the next drop,
and the rows where that edge jumps to the right are the survival levels.

On the one figure tried so far, the rebuilt patients give a hazard ratio of 0.55 (0.37-0.82), and the paper says 0.53 (0.35-0.82).

`make kmtest` tries `kmrd` on simulated plots, where the right answer is known, and says how much of it was found.

Limits:

* each arm needs its own colour, the axes must be black with the ticks outside, survival goes from 0 to 1,
time starts at 0, and there should be no gridlines.
* censoring can be shown as dots, ticks crossing the curve, plus signs, or ticks standing on it: `kmrd` finds out which.
Marks right on top of a vertical, or covered by the other arm, can be missed. Ticks were only tested on simulated plots.
* several censored patients can be under the same dot. How they are shared out is a best fit, not a reading.
