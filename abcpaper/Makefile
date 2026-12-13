# abcpaper: the data types and processes of OpenAI's "The abc conjecture" (11 Dec 2026)
#   make            build ./abcp (command line, needs only libc and libm)
#   make view       build ./abcview (XCB window drawn with cairo; also renders PNGs headless)
#   make check      run the self-tests and the known-value tests
CC      ?= cc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra -pedantic
LDLIBS   = -lm
LIB      = src/bn.o src/nt.o src/linalg.o src/triple.o src/witt.o src/vanish.o src/polar.o \
           src/unitri.o src/transport.o src/tensor.o src/params.o src/curves.o src/status.o src/saving.o
HDR      = $(wildcard src/*.h)
VIEWFLAGS = $(shell pkg-config --cflags xcb cairo 2>/dev/null)
VIEWLIBS  = $(shell pkg-config --libs xcb cairo 2>/dev/null)

all: abcp

abcp: src/abcp.o $(LIB)
	$(CC) $(CFLAGS) -o $@ src/abcp.o $(LIB) $(LDLIBS)

view: abcview

abcview: src/abcview.c $(LIB) $(HDR)
	$(CC) $(CFLAGS) $(VIEWFLAGS) -o $@ src/abcview.c $(LIB) $(VIEWLIBS) $(LDLIBS)

src/%.o: src/%.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

check: abcp
	./tests/run.sh

clean:
	rm -f abcp abcview src/*.o

# the report (report/local_saving.pdf) and the film (movie/local_saving.mp4 + .srt).
# Needs Node, Playwright with Chromium, and ffmpeg; `npm ci` in report/ fetches KaTeX and the fonts.
report: abcp
	cd report && npm ci --no-audit --no-fund
	node report/build.js

movie: abcp
	test -d report/node_modules || (cd report && npm ci --no-audit --no-fund)
	test -f report/data/sweep-all.json || node report/build.js
	node movie/build.js

.PHONY: all view check clean report movie
