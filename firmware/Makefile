CC ?= cc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Werror -pedantic
CPPFLAGS := -Iinclude -I../algorithms/include -I../algorithms/tests
LDLIBS := -lm

BUILD := build
ALGO_DIR := ../algorithms
ALGO_SRC := $(ALGO_DIR)/src/depth_model.c \
            $(ALGO_DIR)/src/median_filter.c \
            $(ALGO_DIR)/src/kalman.c \
            $(ALGO_DIR)/src/ring_buffer.c \
            $(ALGO_DIR)/src/calibration.c \
            $(ALGO_DIR)/src/depth_pipeline.c

TEST_SRC := tests/test_main.c tests/test_telemetry.c tests/test_nmea.c tests/test_dji.c tests/test_ms5837.c tests/test_winch.c tests/test_mission.c tests/test_depth_service.c
CORE_SRC := src/telemetry.c src/nmea.c src/dji_link.c src/ms5837.c src/winch.c src/mission.c src/depth_service.c

APP_SRC := src/app.c src/platform_host.c
TEST_BIN := $(BUILD)/test_firmware
SIM_BIN := $(BUILD)/aerodepth-sim

.PHONY: all test sim run target-check golden clean

all: test

$(BUILD):
	mkdir -p $(BUILD)

$(TEST_BIN): $(CORE_SRC) $(TEST_SRC) include/*.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(CORE_SRC) $(ALGO_SRC) $(TEST_SRC) $(LDLIBS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(SIM_BIN): $(CORE_SRC) $(APP_SRC) $(ALGO_SRC) include/*.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DPLATFORM_HOST -o $@ $(CORE_SRC) $(APP_SRC) $(ALGO_SRC) $(LDLIBS)

sim: $(SIM_BIN)

run: $(SIM_BIN)
	./$(SIM_BIN)

target-check: | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $(BUILD)/platform_rv1103.o src/platform_rv1103.c

golden: | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $(BUILD)/golden_frame src/telemetry.c tools/golden_frame.c
	./$(BUILD)/golden_frame

clean:
	rm -rf $(BUILD)
