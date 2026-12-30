#!/usr/bin/env Rscript
# Test kmrd on simulated Kaplan-Meier plots, for which the right answer is known.
# usage: kmtest.R [number of plots of each type, default 15] [program, default ./kmrd] [directory to keep the plots in]
# Each plot has two arms, and is drawn with each style of censoring mark, at two sizes.
# Exits with 1 if kmrd fails on any plot, or if it finds clearly less than it did when this was written.
library(survival)
library(Cairo)
library(parallel)

args <- commandArgs(trailingOnly=T)
NP <- if(length(args)>0) as.integer(args[1]) else 15
EXE <- normalizePath(if(length(args)>1) args[2] else "./kmrd", mustWork=T)
OUT <- if(length(args)>2) args[3] else tempfile("kmtest")
if(is.na(NP) || NP<1) stop("The number of plots should be at least 1")
dir.create(OUT, showWarnings=F, recursive=T)

COLS <- c("#5276B5", "#AE4B2B")
XMAX <- 40
STYLES <- c("bar", "plus", "up", "none") # crossing the curve, plus signs, standing on the curve, no marks
SIZES <- list(large=list(w=2400, h=1600, lwd=6, half=14, tolt=.06),
              small=list(w=1000, h=700, lwd=2.5, half=7, tolt=.12))
TOLS <- .006 # tolerance for survival, tolt is the one for time
# lowest acceptable % of drops and of marks found: about 5 less than what was found when this was written
MINS <- read.table(header=T, text="
type       drops marks
bar_large  91    89
bar_small  84    86
plus_large 91    92
plus_small 85    91
up_large   90    78
up_small   86    76
none_large 92    NA
none_small 87    NA")

simarm <- function(n, rate) {
    t <- rexp(n, rate)
    cens <- pmin(runif(n, 1, XMAX*1.3), XMAX)
    data.frame(time=round(pmin(t, cens), 2), status=as.integer(t<=cens))
}

# draws the plot, returns the truth: a data frame for each arm
drawkm <- function(fname, style, sz) {
    arms <- list(simarm(60, .05), simarm(50, .1))
    CairoPNG(fname, sz$w, sz$h)
    par(mar=c(5,5,2,2), cex=sz$w/900)
    plot(NA, xlim=c(0,XMAX), ylim=c(0,1), bty="l", xlab="Months", ylab="Survival", xaxs="i", yaxs="i", axes=F)
    axis(1, seq(0,XMAX,5), lwd=3)
    axis(2, seq(0,1,.2), las=1, lwd=3)
    par(xpd=T)
    px <- diff(grconvertX(0:1, "device", "user")) # size of a pixel
    py <- abs(diff(grconvertY(0:1, "device", "user")))
    truth <- lapply(1:2, function(i) {
        f <- survfit(Surv(time, status)~1, arms[[i]])
        lines(c(0, f$time), c(1, f$surv), type="s", col=COLS[i], lwd=sz$lwd, lend=2, ljoin=1)
        k <- f$n.censor>0
        x <- f$time[k]
        y <- f$surv[k]
        up <- sz$half*py
        if(style!="none")
            segments(x, if(style=="up") y else y-up, x, y+up, col=COLS[i], lwd=sz$lwd, lend=1)
        if(style=="plus")
            segments(x-sz$half*px, y, x+sz$half*px, y, col=COLS[i], lwd=sz$lwd, lend=1)
        ev <- f$n.event>0
        rbind(data.frame(type="event", time=f$time[ev], surv=f$surv[ev]),
              data.frame(type=rep("censor", sum(k)), time=x, surv=y))
    })
    invisible(dev.off())
    truth
}

# found, total and false ones, each of the found being used only once
score <- function(got, tru, tolt) {
    used <- rep(F, nrow(got))
    for(i in seq_len(nrow(tru))) {
        d <- abs(got$time-tru$time[i])
        d[used | d>=tolt | abs(got$surv-tru$surv[i])>=TOLS] <- Inf
        if(any(is.finite(d))) used[which.min(d)] <- T
    }
    c(sum(used), nrow(tru), sum(!used))
}

one <- function(style, size, seed) {
    set.seed(seed*100)
    sz <- SIZES[[size]]
    fname <- file.path(OUT, sprintf("%s_%s_%i.png", style, size, seed))
    truth <- drawkm(fname, style, sz)
    do.call(rbind, lapply(1:2, function(i) {
        csv <- sub("png$", paste0(i, ".csv"), fname)
        err <- sub("csv$", "err", csv)
        ret <- system2(EXE, c(shQuote(fname), XMAX, sub("#", "", COLS[i])), stdout=csv, stderr=err)
        res <- data.frame(type=paste(style, size, sep="_"), fail=as.integer(ret!=0), d1=0, d2=0, d3=0, m1=0, m2=0, m3=0)
        if(ret!=0) {
            message("FAILED: ", fname, " arm ", i, ": ", tail(readLines(err), 1))
            return(res)
        }
        got <- read.csv(csv, comment.char="#")
        tru <- truth[[i]]
        res[3:5] <- score(got[got$type=="event",], tru[tru$type=="event",], sz$tolt)
        res[6:8] <- score(got[got$type=="censor",], tru[tru$type=="censor",], sz$tolt)
        res
    }))
}

jobs <- expand.grid(style=STYLES, size=names(SIZES), seed=seq_len(NP), stringsAsFactors=F)
res <- mclapply(seq_len(nrow(jobs)), function(i) one(jobs$style[i], jobs$size[i], jobs$seed[i]),
                mc.cores=max(1, min(4, detectCores()-1, na.rm=T)))
broken <- sapply(res, inherits, "try-error")
if(any(broken)) stop("The test itself failed: ", res[[which(broken)[1]]])
res <- aggregate(. ~ type, do.call(rbind, res), sum)

ok <- sum(res$fail)==0
cat(sprintf("%-11s %22s %7s %22s %7s\n", "", "drops found", "false", "marks found", "false"))
for(i in seq_len(nrow(res))) {
    r <- res[i,]
    mn <- MINS[MINS$type==r$type,]
    pd <- 100*r$d1/r$d2
    pm <- 100*r$m1/r$m2
    nomarks <- is.na(mn$marks)
    low <- !isTRUE(pd>=mn$drops) || (!nomarks && !isTRUE(pm>=mn$marks))
    if(low) ok <- F
    cat(sprintf("%-11s %11i/%i (%.0f%%) %7i %22s %7i %s\n", r$type, r$d1, r$d2, pd, r$d3,
                if(nomarks) "-" else sprintf("%i/%i (%.0f%%)", r$m1, r$m2, pm), r$m3, if(low) "  <- TOO LOW" else ""))
}
if(length(args)>2) cat("Plots and output kept in", OUT, "\n") else unlink(OUT, recursive=T)
cat(if(ok) "OK\n" else "FAILED\n")
quit(status=if(ok) 0 else 1)
