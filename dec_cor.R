#!/usr/bin/env Rscript
# dec_cor.R - decrease correlation parameter
# say you have .88 and you want to decrease it to .7
# without changing much th e layout of the points.
# renders a png from a pixel coord text file .. mostly a csv except for first line.
# there is metadata at the top so I use readLines() and not read.csv()
# and then parse the meta data to get over widht and height
library(ggplot2)
library(Cairo)

# pts <- read.csv("pbpts2.csv", header=F)
flines <- readLines("pbpts2.csv") ## File LINES
# flines <- readLines("r7pts.txt") ## File LINES

# yes, this looks awkward, but these are special files.
metadims <- gsub("# width=(\\d+) height=(\\d+)$", "\\1 \\2", flines[1])

# note strplit - it will split strings, then has to be changed to ints.
wh <- as.numeric(unlist(strsplit(metadims, split=" ")))
pts <- as.numeric(unlist(strsplit(flines[-1], split=",")))
lpts <- length(pts)
df <- data.frame(X=pts[seq(1,lpts,2)], Y=pts[seq(2,lpts,2)])

# I want to do decrease corr, OK, le'ts try Gemini's suggestions:
r_old <- cor(df$X, df$Y)
r_target <- 0.7

# 2. Gemini then poshly say "Decompose y"
fit <- lm(df$Y ~ df$X)
y_hat <- predict(fit)
e <- residuals(fit)

# 3. Calculate scaling factor k
# We need to solve for k in the new variance equation:
# Var(y_new) = Var(y_hat) + k^2 * Var(e)
# We want Var(y_new) to equal Var(y)
var_y <- var(df$Y)
var_y_hat <- var(y_hat)
var_e <- var(e)
k <- sqrt((var_y - var_y_hat) / var_e)

# 4. Generate y_new and maintain variance
y_new <- y_hat + (k * e)

# 5. Optional: Minor correction if floating point math deviates slightly
y_new <- scale(y_new) * sd(df$X) + mean(df$Y)

noise_layer <- rnorm(length(df$X), sd=5)

# 3. Add this noise to your y.
# Because the noise is random, it will increase Var(e)
# without affecting the regression line (the signal).
y_new <- df$Y + (2 * noise_layer)
df[,2] <- y_new

# 6. Verify
cat("Original Correlation:", r_old, "\n")
cat("New Correlation:", cor(df$X, y_new), "\n")


hwrat <- wh[2]/wh[1]

# ma <- matrix(pts, ncol=2, byrow=T)

# Cairo image template
CairoPNG("ggpb1.png", 800, round(800*hwrat))
gg <- ggplot(df, aes(x=X, y=Y)) +
    xlim(0,wh[1]) +
    ylim(0,wh[2]) +
    geom_point()
show(gg)
dev.off()
