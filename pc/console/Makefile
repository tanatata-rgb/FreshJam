CC ?= gcc
CFLAGS ?= -std=c99 -O2 -Wall
CPPFLAGS += -DC99 -I../IchigoJam_BASIC -I./src

all: FreshJam

FreshJam: ../IchigoJam_BASIC/main.c
	$(CC) $(CFLAGS) $(CPPFLAGS) ../IchigoJam_BASIC/main.c -o $@

test: FreshJam
	python3 ../tests/run_tests.py

clean:
	rm -f FreshJam IchigoJam_BASIC

.PHONY: all test clean
