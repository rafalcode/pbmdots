#!/usr/bin/env Rscript
# this script does what?
library(ggplot2)
library(Cairo)

# ps <- read.csv("pts2.tab", sep=" ", header=F)
ps <- read.csv("rho3.t", sep=" ", header=F)

ps$V2 <- -ps$V2

CairoPNG("fname.png", 800, 800)
gg <- ggplot(ps, aes(x=V1, y=V2)) +
    geom_point()
show(gg)
dev.off()
