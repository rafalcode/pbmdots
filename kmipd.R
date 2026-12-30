#!/usr/bin/env Rscript
# Rebuild individual patient data (time, status) for one arm, from the output of kmrd
# usage: kmipd.R <kmrd csv> <N> <number of events> <spacing of the at-risk table> <at-risk numbers, comma separated> <output csv>
# The output goes to a file because R can put warnings of its own on stdout.
#
# Each drop of a Kaplan-Meier curve is S*(1-d/n): d events among n at risk, both whole numbers. n goes down by the
# events and by the censored. Each dot is at least one censored patient, but several can be on the same place.
# Dynamic programming over (n, events so far) finds the whole numbers which fit best the heights of the drops and
# the at-risk table, and which add up to the given N and number of events.
SDS <- 0.0012   # error of a survival level as read by kmrd: about 2 pixels in 1600
WRISK <- 2      # cost of being off by one (squared) in the at-risk table
WCENS <- 0.5    # cost of each censored patient beyond the first one of a dot
WHID <- 2       # cost of each censored patient at time 0, without a dot (could be under the dot of the other arm)

args <- commandArgs(trailingOnly=T)
if(length(args)!=6) stop("usage: kmipd.R <kmrd csv> <N> <events> <at-risk spacing> <at-risk numbers, comma separated> <output csv>")
km <- read.csv(args[1], comment.char="#")
N <- as.integer(args[2])
E <- as.integer(args[3])
risk <- as.integer(strsplit(args[5], ",")[[1]])
rtim <- (seq_along(risk)-1)*as.numeric(args[4])
if(risk[1]!=N) stop("The first at-risk number should be N")

# rows are in curve order, but dots and drops at (nearly) the same place can be a pixel off
km$time <- cummax(km$time)
items <- rbind(data.frame(type="hidden", time=0, surv=1), km)
# at-risk checks go before anything happening at that time or later
chk <- data.frame(type="risk", time=rtim[-1], surv=risk[-1])
pos <- c(seq_len(nrow(items)), sapply(chk$time, function(t) sum(items$time<t)+.5))
items <- rbind(items, chk)[order(pos),]

cost <- matrix(Inf, N+1, E+1) # [n at risk +1, events so far +1]
cost[N+1, 1] <- 0
back <- vector("list", nrow(items)) # how many patients left at each item, for each state
sold <- 1
for(i in seq_len(nrow(items))) {
    ty <- items$type[i]
    if(ty=="risk") {
        cost <- cost + WRISK*(0:N - items$surv[i])^2
        next
    }
    new <- matrix(Inf, N+1, E+1)
    bk <- matrix(NA_integer_, N+1, E+1)
    for(n in 0:N) for(e in 0:E) {
        co <- cost[n+1, e+1]
        if(!is.finite(co)) next
        ks <- if(ty=="hidden") 0:n else if(n>0) 1:n else next
        if(ty=="event") {
            ks <- ks[ks<=E-e]
            if(items$surv[i]<=0) ks <- ks[ks==n]
            if(!length(ks)) next
            cc <- co + (sold*(1-ks/n)-items$surv[i])^2/(2*SDS^2)
            idx <- cbind(n-ks+1, e+ks+1)
        } else {
            cc <- co + if(ty=="hidden") WHID*ks else WCENS*(ks-1)
            idx <- cbind(n-ks+1, e+1)
        }
        bet <- cc<new[idx]
        new[idx[bet,,drop=F]] <- cc[bet]
        bk[idx[bet,,drop=F]] <- ks[bet]
    }
    cost <- new
    back[[i]] <- bk
    if(ty=="event") sold <- items$surv[i]
}
if(!is.finite(cost[1, E+1])) stop("No solution: N, events and the curve do not agree")

# go back from: nobody left, all events used
n <- 0
e <- E
items$k <- NA
for(i in rev(seq_len(nrow(items)))) {
    if(items$type[i]=="risk") {
        items$k[i] <- n
        next
    }
    k <- back[[i]][n+1, e+1]
    items$k[i] <- k
    n <- n+k
    if(items$type[i]=="event") e <- e-k
}
rk <- items[items$type=="risk",]
message("cost ", round(cost[1, E+1], 1), ", hidden at time 0: ", items$k[1])
message("at risk, table:   ", paste(rk$surv, collapse=" "))
message("at risk, rebuilt: ", paste(rk$k, collapse=" "))
pat <- items[items$type!="risk",]
out <- data.frame(time=rep(pat$time, pat$k), status=rep(as.integer(pat$type=="event"), pat$k))
write.csv(out, args[6], row.names=F, quote=F)
