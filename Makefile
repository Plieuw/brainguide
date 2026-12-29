CC ?= cc
CXX ?= c++
AR ?= ar
CFLAGS ?= -Os -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -Werror
CORE_FLAGS = -std=c99 -ffreestanding -fno-builtin
.PHONY: all core test research-test target-test pack-test firmware clean
all: core
core: build/libbrainguide-core.a

build/sine.o: core/sine.c core/sine.h core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/sine.c -o $@

build/allpass.o: core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/allpass.c -o $@

build/libbrainguide-core.a: build/sine.o build/allpass.o
	$(AR) rcs $@ $^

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

build/brains_target_test: tests/brains_target_test.c target/brains/main.c core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -DHOST target/brains/main.c core/sine.c core/allpass.c tests/brains_target_test.c -o $@

target-test: build/brains_target_test
	./build/brains_target_test

pack-test:
	python3 tests/pack_test.py

# Offline preview only: no USB write or bootloader replacement.
firmware:
	sh target/brains/build.sh

clean:
	rm -rf build
