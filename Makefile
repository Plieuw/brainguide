CC ?= cc
CXX ?= c++
AR ?= ar
CFLAGS ?= -Os -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -Werror
CORE_FLAGS = -std=c99 -ffreestanding -fno-builtin
.PHONY: all core test research-test firmware clean
all: core
core: build/libbrainguide-core.a

build/sine.o: core/sine.c core/sine.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/sine.c -o $@

build/libbrainguide-core.a: build/sine.o
	$(AR) rcs $@ $<

build/sine_test: tests/sine_test.c build/libbrainguide-core.a
	$(CC) $(CFLAGS) -std=c99 tests/sine_test.c build/libbrainguide-core.a -lm -o $@

test: build/sine_test
	./build/sine_test

# Existing waveguide research is opt-in and not linked into the active core.
research-test: build/waveguide_test
	./build/waveguide_test

build/waveguide_test: tests/waveguide_test.cpp dsp/waveguide.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 tests/waveguide_test.cpp -o $@

# No guessed target, linker address, vendor resource patch or updater.
firmware:
	@echo "BLOCKED: BRAINS board/HAL, application layout and update/recovery format not verified."
	@false

clean:
	rm -rf build
