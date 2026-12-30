#!/usr/bin/env Rscript
# output basic lm info
library(ggplot2)
library(Cairo)

flines <- readLines("imr3.csv") ## File LINES

# yes, this looks awkward, but these are special files.
metadims <- gsub("# width=(\\d+) height=(\\d+)$", "\\1 \\2", flines[1])

# note strplit - it will split strings, then has to be changed to ints.
wh <- as.numeric(unlist(strsplit(metadims, split=" ")))
pts <- as.numeric(unlist(strsplit(flines[-1], split=",")))
lpts <- length(pts)

hwrat <- wh[2]/wh[1]

df <- data.frame(X=pts[seq(1,lpts,2)], Y=pts[seq(2,lpts,2)])

# We will now assume this came from a dot locating (leptonica) program like dot0
# which give us matrix indices which above all have y reversed.
#  (and are also zero indexed - but that's not so important)
# so: 
df$Y <- wh[2] - df$Y

ll <- lm(Y~X, df)
df$R <- residuals(ll)
cat(paste0(paste(ll$coefficients, collapse=" ")), "\n")
# print(as.matrix(df), quote=F, right=T)
write.table(df, row.names=F, col.names=F)

CairoPNG("lmout.png", 600, 600)
gg <- ggplot(df, aes(x=X, y=Y)) +
    geom_point() +
    geom_smooth(method=lm, se=F, color='#376795')
show(gg)
invisible(dev.off())
