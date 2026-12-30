#!/usr/bin/env Rscript
# Compare two arms rebuilt by kmipd.R: prints medians, survival at given times and hazard ratio, and plots the curves.
# These can be checked against what the paper says.
# usage: kmcmp.R <treatment csv> <control csv> <times, comma separated> <output png>
library(survival)
library(Cairo)

args <- commandArgs(trailingOnly=T)
if(length(args)!=4) stop("usage: kmcmp.R <treatment csv> <control csv> <times, comma separated> <output png>")
df <- rbind(cbind(read.csv(args[1]), arm="treatment"), cbind(read.csv(args[2]), arm="control"))
df$arm <- factor(df$arm, levels=c("control", "treatment"))
tims <- as.numeric(strsplit(args[3], ",")[[1]])

fit <- survfit(Surv(time, status)~arm, df)
print(fit)
for(a in levels(df$arm)) {
    sf <- survfit(Surv(time, status)~1, df[df$arm==a,])
    cat(a, "survival % at", args[3], ":", round(100*summary(sf, times=tims, extend=T)$surv, 1), "\n")
}
cx <- summary(coxph(Surv(time, status)~arm, df))
cat(sprintf("Hazard ratio %.2f (95%% CI %.2f-%.2f), logrank P=%.4f\n", cx$conf.int[1], cx$conf.int[3], cx$conf.int[4], cx$sctest[3]))

CairoPNG(args[4], 1000, 700)
plot(fit, col=c("#AE4B2B", "#5276B5"), lwd=2, mark.time=T, pch=16, xlab="Time", ylab="Survival", las=1)
legend("topright", levels(df$arm), col=c("#AE4B2B", "#5276B5"), lwd=2, bty="n")
invisible(dev.off())
