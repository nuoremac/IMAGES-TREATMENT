# Image processing project in C.
#
#   make            build the library and all examples
#   make test       build and run every tests/test_*.c
#   make clean      remove the build/ folder
#
# Each file in src/ is compiled into build/libimages.a.
# Each file in examples/ becomes build/examples/<name>.
# Each tests/test_<name>.c becomes build/tests/test_<name>.

CC       = gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -pedantic -O2 -g
CPPFLAGS = -Iinclude -isystem third_party -MMD -MP
LDLIBS   = -lm

BUILD    = build
LIB      = $(BUILD)/libimages.a

SRC      = $(wildcard src/*.c)
OBJ      = $(SRC:src/%.c=$(BUILD)/obj/%.o)
EXAMPLES = $(patsubst examples/%.c,$(BUILD)/examples/%,$(wildcard examples/*.c))
TESTS    = $(patsubst tests/%.c,$(BUILD)/tests/%,$(wildcard tests/test_*.c))

.PHONY: all examples test clean

all: $(LIB) examples

examples: $(EXAMPLES)

$(LIB): $(OBJ)
	ar rcs $@ $^

$(BUILD)/obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/examples/%: examples/%.c $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDLIBS) -o $@

$(BUILD)/tests/%: tests/%.c tests/test.h $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDLIBS) -o $@

test: $(TESTS)
	@mkdir -p $(BUILD)/tests/tmp
	@failed=0; \
	for t in $(TESTS); do \
		echo "== $$t"; \
		./$$t || failed=1; \
	done; \
	if [ $$failed -eq 0 ]; then echo "ALL TESTS PASSED"; else echo "SOME TESTS FAILED"; fi; \
	exit $$failed

clean:
	rm -rf $(BUILD)

-include $(OBJ:.o=.d)
