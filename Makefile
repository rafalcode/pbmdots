CC=gcc
CFLAGS0=-g -Wall
CFLAGS=-g -Wall -std=c99
DBGCFLAGS=-g -Wall -DDBG
SPECLIBS=-lleptonica
SPECLIB2=-lcairo -lm
BZLIBS=-lbz2

# looking for uov? chekc the juegoca repository

EXECUTABLES=gl0 coordrd prd genrd onesrd genrd2 genrd3 line lin2 lmrd dot0 kmrd

gl0: gl0.c
	${CC} ${CFLAGS} -o $@ $^
prd: prd.c
	${CC} ${CFLAGS} -o $@ $^
lmrd: lmrd.c
	${CC} ${CFLAGS0} -o $@ $^ ${SPECLIB2}

# using my old matead program
# read coords.
coordrd: coordrd.c
	${CC} ${CFLAGS} -o $@ $^
# print out pbm in a way the eye can manually verify
genrd: genrd.c
	${CC} ${CFLAGS} -o $@ $^
genrd2: genrd2.c
	${CC} ${CFLAGS} -o $@ $^
genrd3: genrd3.c
	${CC} ${CFLAGS} -o $@ $^
# get the coords of the ones.
onesrd: onesrd.c
	${CC} ${CFLAGS} -o $@ $^

dot0: dot0.c
	${CC} ${CFLAGS} -o $@ $^ $(SPECLIBS)
# read one arm of a Kaplan-Meier plot
kmrd: kmrd.c
	${CC} ${CFLAGS0} -O2 -o $@ $^ $(SPECLIBS) -lm
line: line.c
	${CC} ${CFLAGS} -o $@ $^ $(SPECLIB2)
lin2: lin2.c
	${CC} ${CFLAGS} -o $@ $^ $(SPECLIB2)

.PHONY: clean kmtest

# try kmrd on simulated plots
kmtest: kmrd
	Rscript kmtest.R

clean:
	rm -f ${EXECUTABLES}
