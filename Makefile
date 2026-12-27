# make         build the static library
# make test    run the tests

CFLAGS ?= -O2 -g
B := build

STD := -std=c11
WARN := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion \
	-Wcast-qual -Wcast-align -Wpointer-arith -Wstrict-prototypes \
	-Wmissing-prototypes -Wvla -Wundef

TEST := test/test_rangeset.c rangeset.c
DEPS := $(TEST) rangeset.h test/heap.h

.PHONY: all test clean

all: $(B)/librangeset.a

$(B):
	mkdir -p $@

$(B)/rangeset.o: rangeset.c rangeset.h | $(B)
	$(CC) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

$(B)/librangeset.a: $(B)/rangeset.o
	$(AR) rcs $@ $^

$(B)/test: $(DEPS) | $(B)
	$(CC) $(STD) $(WARN) -Werror $(CFLAGS) $(TEST) -o $@

test: $(B)/test
	./$<

clean:
	rm -rf $(B)
