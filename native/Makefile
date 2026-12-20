CC       := gcc
CXX      := g++
CSTD     := -std=c99
STD      := -std=c++17
WARN     := -Wall -Wextra -Werror
SHARED_DIR := shared
V31_DIR  := ../firmware/v00.31/src
INC      := -Iinclude -I$(SHARED_DIR)/include
REPO     := $(abspath ..)
DEFS     := -DMPK_REPO_ROOT=\"$(REPO)\"

CFLAGS_REL    := $(CSTD) -O3 $(WARN) -I$(V31_DIR) -MMD -MP
CFLAGS_ASAN   := $(CSTD) -O2 -g -fno-omit-frame-pointer -fsanitize=address,undefined $(WARN) -I$(V31_DIR) -MMD -MP
CXXFLAGS_REL  := $(STD) -O3 $(WARN) $(INC) $(DEFS) -MMD -MP
CXXFLAGS_ASAN := $(STD) -O2 -g -fno-omit-frame-pointer -fsanitize=address,undefined $(WARN) $(INC) $(DEFS) -MMD -MP

LIB_SRCS        := src/cortex_m4.cpp src/mpk_loader.cpp src/ssd1306.cpp src/midi_codec.cpp src/mpk_board.cpp src/sam2635_bridge.cpp src/mpk_engine.cpp
SHARED_SRCS     := $(SHARED_DIR)/src/built_in_synth.cpp $(SHARED_DIR)/src/midi_transport.cpp $(SHARED_DIR)/src/sample_bank.cpp
CORE_TEST_SRC   := tests/test_mpk_core.cpp
ENGINE_TEST_SRC := tests/test_mpk_engine.cpp
V31_CORE_SRC    := $(V31_DIR)/v31_core.c
V31_TEST_SRC    := tests/test_v31_unit.cpp
V31_CUJ_SRC     := tests/mpk_v31_cuj_tests.cpp

BUILD_DIR := build
ASAN_DIR  := build/asan

LIB_OBJS         := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(LIB_SRCS))
SHARED_OBJS      := $(patsubst $(SHARED_DIR)/src/%.cpp,$(BUILD_DIR)/seq_%.o,$(SHARED_SRCS))
ASAN_OBJS        := $(patsubst src/%.cpp,$(ASAN_DIR)/%.o,$(LIB_SRCS))
SHARED_ASAN_OBJS := $(patsubst $(SHARED_DIR)/src/%.cpp,$(ASAN_DIR)/seq_%.o,$(SHARED_SRCS))

.PHONY: all test test-asan verify clean

all: $(BUILD_DIR)/libmpk_core.a $(BUILD_DIR)/mpk_core_tests $(BUILD_DIR)/mpk_engine_tests $(BUILD_DIR)/mpk_v31_unit_tests $(BUILD_DIR)/mpk_v31_cuj_tests $(BUILD_DIR)/mpk_firmware_verify

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(ASAN_DIR):
	@mkdir -p $(ASAN_DIR)

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -c $< -o $@

$(BUILD_DIR)/seq_%.o: $(SHARED_DIR)/src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -c $< -o $@

$(BUILD_DIR)/libmpk_core.a: $(LIB_OBJS) $(SHARED_OBJS)
	ar rcs $@ $^

$(BUILD_DIR)/mpk_core_tests: $(CORE_TEST_SRC) $(BUILD_DIR)/libmpk_core.a | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -pthread $(DEFS) $(CORE_TEST_SRC) $(BUILD_DIR)/libmpk_core.a -o $@

$(BUILD_DIR)/mpk_engine_tests: $(ENGINE_TEST_SRC) $(BUILD_DIR)/libmpk_core.a | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -pthread $(DEFS) $(ENGINE_TEST_SRC) $(BUILD_DIR)/libmpk_core.a -o $@

$(BUILD_DIR)/v31_core.o: $(V31_CORE_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS_REL) -c $< -o $@

$(BUILD_DIR)/mpk_v31_unit_tests: $(V31_TEST_SRC) $(BUILD_DIR)/v31_core.o | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -I$(V31_DIR) $(V31_TEST_SRC) $(BUILD_DIR)/v31_core.o -o $@

$(BUILD_DIR)/mpk_v31_cuj_tests: $(V31_CUJ_SRC) $(BUILD_DIR)/libmpk_core.a | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -pthread $(DEFS) $(V31_CUJ_SRC) $(BUILD_DIR)/libmpk_core.a -o $@

$(BUILD_DIR)/mpk_firmware_verify: tests/mpk_firmware_verify.cpp $(BUILD_DIR)/libmpk_core.a | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_REL) -pthread $(DEFS) tests/mpk_firmware_verify.cpp $(BUILD_DIR)/libmpk_core.a -o $@

$(ASAN_DIR)/%.o: src/%.cpp | $(ASAN_DIR)
	$(CXX) $(CXXFLAGS_ASAN) -c $< -o $@

$(ASAN_DIR)/seq_%.o: $(SHARED_DIR)/src/%.cpp | $(ASAN_DIR)
	$(CXX) $(CXXFLAGS_ASAN) -c $< -o $@

$(ASAN_DIR)/mpk_core_tests: $(CORE_TEST_SRC) $(ASAN_OBJS) $(SHARED_ASAN_OBJS) | $(ASAN_DIR)
	$(CXX) $(CXXFLAGS_ASAN) -pthread $(DEFS) $(CORE_TEST_SRC) $(ASAN_OBJS) $(SHARED_ASAN_OBJS) -o $@

$(ASAN_DIR)/mpk_engine_tests: $(ENGINE_TEST_SRC) $(ASAN_OBJS) $(SHARED_ASAN_OBJS) | $(ASAN_DIR)
	$(CXX) $(CXXFLAGS_ASAN) -pthread $(DEFS) $(ENGINE_TEST_SRC) $(ASAN_OBJS) $(SHARED_ASAN_OBJS) -o $@

$(ASAN_DIR)/v31_core.o: $(V31_CORE_SRC) | $(ASAN_DIR)
	$(CC) $(CFLAGS_ASAN) -c $< -o $@

$(ASAN_DIR)/mpk_v31_unit_tests: $(V31_TEST_SRC) $(ASAN_DIR)/v31_core.o | $(ASAN_DIR)
	$(CXX) $(CXXFLAGS_ASAN) -I$(V31_DIR) $(V31_TEST_SRC) $(ASAN_DIR)/v31_core.o -o $@

verify: $(BUILD_DIR)/mpk_firmware_verify
	./$(BUILD_DIR)/mpk_firmware_verify ../firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin

test: all
	python3 -B -m unittest discover -s ../tools -p 'test_*.py' -v
	./$(BUILD_DIR)/mpk_v31_unit_tests
	./$(BUILD_DIR)/mpk_core_tests
	./$(BUILD_DIR)/mpk_engine_tests
	./$(BUILD_DIR)/mpk_firmware_verify ../firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin
	./$(BUILD_DIR)/mpk_v31_cuj_tests

test-asan: $(ASAN_DIR)/mpk_v31_unit_tests $(ASAN_DIR)/mpk_core_tests $(ASAN_DIR)/mpk_engine_tests
	./$(ASAN_DIR)/mpk_v31_unit_tests
	./$(ASAN_DIR)/mpk_core_tests
	./$(ASAN_DIR)/mpk_engine_tests

clean:
	rm -rf $(BUILD_DIR)

-include $(LIB_OBJS:.o=.d) $(SHARED_OBJS:.o=.d) $(ASAN_OBJS:.o=.d) $(SHARED_ASAN_OBJS:.o=.d) $(BUILD_DIR)/test_mpk_core.d $(BUILD_DIR)/test_mpk_engine.d $(BUILD_DIR)/v31_core.d $(BUILD_DIR)/mpk_v31_unit_tests.d $(BUILD_DIR)/mpk_v31_cuj_tests.d $(BUILD_DIR)/mpk_firmware_verify.d $(ASAN_DIR)/test_mpk_core.d $(ASAN_DIR)/test_mpk_engine.d $(ASAN_DIR)/v31_core.d $(ASAN_DIR)/mpk_v31_unit_tests.d
