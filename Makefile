# make         build the static library
# make test    run the tests
# make check   run everything that must pass before a commit
# make valgrind
#              run the tests under Valgrind (Linux)
# make fuzz    fuzz for FUZZ_TIME seconds (needs a clang with libFuzzer)

CFLAGS ?= -O2 -g
CXXFLAGS ?= -O2 -g
B := build

STD := -std=c11
WARN := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion \
	-Wcast-qual -Wcast-align -Wpointer-arith -Wstrict-prototypes \
	-Wmissing-prototypes -Wvla -Wundef
SAN := -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
	-fno-omit-frame-pointer
CHECKED := -DRANGESET_CHECK
# Blocks split and merge all the time with these settings, and slots wear out.
SMALL := $(CHECKED) -DBLOCK=4 -DLAST_GENERATION=5

# The newest Homebrew LLVM, or clang from PATH. Apple's clang has no libFuzzer.
FUZZ_CC ?= $(or $(lastword $(sort $(wildcard /opt/homebrew/opt/llvm*/bin/clang))),clang)
FUZZ_TIME ?= 60

TEST := test/test_rangeset.c rangeset.c
DEPS := rangeset.c rangeset.h test/model.h test/heap.h

.PHONY: all test check sanitize valgrind analyze cpp fuzz clean

all: $(B)/librangeset.a

$(B):
	mkdir -p $@

$(B)/rangeset.o: rangeset.c rangeset.h | $(B)
	$(CC) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

$(B)/librangeset.a: $(B)/rangeset.o
	$(AR) rcs $@ $^

$(B)/test: test/test_rangeset.c $(DEPS) | $(B)
	$(CC) $(STD) $(WARN) -Werror $(CHECKED) $(CFLAGS) $(TEST) -o $@

$(B)/test-san: test/test_rangeset.c $(DEPS) | $(B)
	$(CC) $(STD) $(WARN) -Werror $(CHECKED) $(SAN) $(TEST) -o $@

$(B)/test-san-small: test/test_rangeset.c $(DEPS) | $(B)
	$(CC) $(STD) $(WARN) -Werror $(SMALL) $(SAN) $(TEST) -o $@

$(B)/test-cpp: test/test_cpp.cc $(B)/librangeset.a
	$(CXX) $(CXXFLAGS) -Wall -Wextra -Werror $< $(B)/librangeset.a -o $@

$(B)/fuzz: fuzz/fuzz_rangeset.c $(DEPS) | $(B)
	$(FUZZ_CC) $(STD) $(SMALL) $(SAN) -fsanitize=fuzzer fuzz/fuzz_rangeset.c rangeset.c -o $@

test: $(B)/test
	./$<

sanitize: $(B)/test-san $(B)/test-san-small
	./$(B)/test-san
	./$(B)/test-san-small

valgrind: $(B)/test
	valgrind --quiet --error-exitcode=1 --leak-check=full \
	--errors-for-leak-kinds=all ./$< 40

cpp: $(B)/test-cpp
	./$<

analyze:
	$(FUZZ_CC) --analyze --analyzer-output text -Xclang -analyzer-werror $(STD) rangeset.c

check: test sanitize cpp analyze

fuzz: $(B)/fuzz
	mkdir -p $(B)/corpus
	./$< -max_total_time=$(FUZZ_TIME) -max_len=2048 $(B)/corpus

clean:
	rm -rf $(B)
