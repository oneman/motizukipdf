CC      ?= cc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra -pedantic
LDLIBS  = -lm
OBJ     = abcdemo.o arith.o witt.o

abcdemo: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDLIBS)

%.o: %.c arith.h witt.h
	$(CC) $(CFLAGS) -c $<

check: abcdemo
	./tests.sh

clean:
	rm -f abcdemo $(OBJ)

.PHONY: check clean
