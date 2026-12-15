# Edge detection filters (Prewitt, Sobel, Laplacian)
#
#   make            build the library objects, the tests and the example
#   make test       build and run the unit tests
#   make example    build and run the example (writes PGM files to output/)
#   make clean      remove build products

CC      ?= gcc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS += -Iinclude
LDLIBS  += -lm

BUILD   := build
LIB_SRC := src/edge_filters.c src/pgm_io.c
LIB_OBJ := $(patsubst src/%.c,$(BUILD)/%.o,$(LIB_SRC))

.PHONY: all test example clean

all: $(BUILD)/test_edge_filters $(BUILD)/example_edges

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/test_edge_filters: tests/test_edge_filters.c $(LIB_OBJ)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/example_edges: examples/example_edges.c $(LIB_OBJ)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@ $(LDLIBS)

test: $(BUILD)/test_edge_filters
	./$(BUILD)/test_edge_filters

example: $(BUILD)/example_edges
	mkdir -p output
	./$(BUILD)/example_edges

clean:
	rm -rf $(BUILD) output
