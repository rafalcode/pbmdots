#!/usr/bin/env Rscript
# this handles the output of genrd2 which operates on a pbm file.
# there is metadata at the top so I use readLines() and not read.csv()
# and then parse the meta data to get over widht and height
library(ggplot2)
library(gridExtra)
library(Cairo)

# flines <- readLines("pbpts2.csv") ## File LINES
flines <- readLines("r7_22.csv") ## File LINES
metadims <- gsub("# width=(\\d+) height=(\\d+)$", "\\1 \\2", flines[1])
wh <- as.numeric(unlist(strsplit(metadims, split=" ")))
pts <- as.numeric(unlist(strsplit(flines[-1], split=",")))
lpts <- length(pts)

hwrat <- wh[2]/wh[1]

df <- data.frame(X=pts[seq(1,lpts,2)], Y=pts[seq(2,lpts,2)])
# ma <- matrix(pts, ncol=2, byrow=T)

flines <- readLines("dot0r7.csv")
metadims <- gsub("# width=(\\d+) height=(\\d+)$", "\\1 \\2", flines[1])
wh2 <- as.numeric(unlist(strsplit(metadims, split=" ")))
pt2 <- as.numeric(unlist(strsplit(flines[-1], split=",")))
lpt2 <- length(pt2)
df2 <- data.frame(X=pt2[seq(1,lpt2,2)], Y=pt2[seq(2,lpt2,2)])

# Cairo image template
gg <- ggplot(df, aes(x=X, y=Y)) +
    xlim(0,wh[1]) +
    ylim(0,wh[2]) +
    geom_point()
g2 <- ggplot(df2, aes(x=X, y=Y)) +
    xlim(0,wh2[1]) +
    ylim(0,wh2[2]) +
    geom_point()
CairoPNG("ggpb2.png", 1000, 800)
# show(gg)
grid.arrange(gg, g2, ncol=2)
dev.off()
