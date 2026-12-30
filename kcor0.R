# from Brad Duthie
# https://stirlingcodingclub.github.io/simulating_data/index.html#mvtnorm

N   <- 10000
rho <- 0.3
# x1  <- rnorm(N)
# x1  <- rnorm(n = N, mean = 50, sd = 20)
x1  <- runif(n = N, mean = 0, sd = 1);
x2  <- (rho * x1) + sqrt(1 - rho*rho) * rnorm(n = N, mean = 0, sd = 1);


# You can run cor(x1, x2) on this afterwards and I was getting values from .27 to .33
# for a set rho of .3
