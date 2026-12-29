CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -Werror
.PHONY: test clean
test: build/waveguide_test
	./build/waveguide_test

build/waveguide_test: tests/waveguide_test.cpp dsp/waveguide.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 tests/waveguide_test.cpp -o $@

clean:
	rm -rf build
