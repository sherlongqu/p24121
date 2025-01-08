CC ?= cc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Werror -pedantic
CPPFLAGS := -Iinclude
LDLIBS := -lm

BUILD := build
LIB_SRC := src/depth_model.c src/median_filter.c src/kalman.c \
           src/ring_buffer.c src/calibration.c src/depth_pipeline.c
TEST_SRC := tests/test_main.c tests/test_depth_model.c tests/test_filters.c \
            tests/test_ring_buffer.c tests/test_calibration.c tests/test_pipeline.c
TEST_BIN := $(BUILD)/test_algorithms

.PHONY: all test sanitize clean

all: test

$(BUILD):
	mkdir -p $(BUILD)

$(TEST_BIN): $(LIB_SRC) $(TEST_SRC) include/depth/*.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(LIB_SRC) $(TEST_SRC) $(LDLIBS)

test: $(TEST_BIN)
	./$(TEST_BIN)

sanitize: | $(BUILD)
	$(CC) $(CPPFLAGS) -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
		-fsanitize=undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
		-o $(BUILD)/test_algorithms_ubsan $(LIB_SRC) $(TEST_SRC) $(LDLIBS)
	./$(BUILD)/test_algorithms_ubsan

clean:
	rm -rf $(BUILD)

.PHONY: tools
tools: | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $(BUILD)/depth_replay $(LIB_SRC) tools/depth_replay.c $(LDLIBS)
