# pbmdots
This is about identifying the location (coordinates) of dots in an image.
It's done in an old-fashioned way, by first converting the png to pbm P1
using a threshold (50% is good).

# spirit
There is a strong graph-reverse-engineering spirit here. It comes about because many academic paper prodcues graphs
often without the underlying data. So the aim is to recover the data behind the graph.

this can be quite difficult when the points are not black and a bit too big. But a core ambition is also to reverse engineer
kaplan meier graphs, very challenging as it is step changes we are required to reverse engineer.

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
