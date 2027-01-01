CC ?= cc
CXX ?= c++
AR ?= ar
CFLAGS ?= -Os -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -Werror
WIND_SRC = core/wind.c core/organism.c core/critter.c dsp/vector_waveguide.c dsp/resonator.c dsp/string_tail.c dsp/solid.c dsp/space.c dsp/choir.c dsp/warp.c dsp/twist.c dsp/knots.c dsp/cross.c dsp/sympathy.c dsp/fold.c
WIND_HDR = core/wind.h core/models.h dsp/grid.h dsp/vector_waveguide.h dsp/resonator.h dsp/string_tail.h dsp/solid.h dsp/acid.h dsp/space.h dsp/choir.h dsp/warp.h dsp/tanh.h dsp/twist.h dsp/knots.h dsp/cross.h dsp/sympathy.h dsp/fold.h core/critter.h dsp/fixed.h dsp/blep.h
CORE_FLAGS = -std=c99 -ffreestanding -fno-builtin
.PHONY: all core test research-test target-test pack-test wind-test string-test expressive-test voice-test overlap-test panel-test source-test knots-test critter-test sync-test cross-test sympathy-test gill-test fold-test ui-test splash-test keep-test controls-test space-test force-test wind-target-test firmware firmware-sine sine-page guide-page clean
all: core
core: build/libbrainguide-core.a

build/sine.o: core/sine.c core/sine.h core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/sine.c -o $@

build/allpass.o: core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/allpass.c -o $@

build/wind.o: core/wind.c $(WIND_HDR) core/sine.h core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/wind.c -o $@

build/vector_waveguide.o: dsp/vector_waveguide.c dsp/vector_waveguide.h core/sine.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/vector_waveguide.c -o $@

build/warp.o: dsp/warp.c dsp/warp.h dsp/tanh.h core/sine.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/warp.c -o $@

build/twist.o: dsp/twist.c dsp/twist.h core/sine.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/twist.c -o $@

build/knots.o: dsp/knots.c dsp/knots.h dsp/fixed.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/knots.c -o $@

build/cross.o: dsp/cross.c dsp/cross.h dsp/fixed.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/cross.c -o $@
build/sympathy.o: dsp/sympathy.c dsp/sympathy.h dsp/resonator.h dsp/fixed.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/sympathy.c -o $@
build/fold.o: dsp/fold.c dsp/fold.h dsp/fixed.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/fold.c -o $@

build/critter.o: core/critter.c core/critter.h core/wind.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/critter.c -o $@
build/organism.o: core/organism.c core/organism.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c core/organism.c -o $@

build/choir.o: dsp/choir.c dsp/choir.h core/sine.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/choir.c -o $@

build/space.o: dsp/space.c dsp/space.h dsp/choir.h dsp/tanh.h core/sine.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/space.c -o $@

build/solid.o: dsp/solid.c dsp/solid.h dsp/grid.h dsp/resonator.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/solid.c -o $@

build/string_tail.o: dsp/string_tail.c dsp/string_tail.h dsp/vector_waveguide.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/string_tail.c -o $@

build/resonator.o: dsp/resonator.c dsp/resonator.h
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE_FLAGS) -c dsp/resonator.c -o $@

build/libbrainguide-core.a: build/sine.o build/allpass.o build/wind.o build/vector_waveguide.o build/resonator.o build/string_tail.o build/solid.o build/space.o build/choir.o build/warp.o build/twist.o build/knots.o build/cross.o build/sympathy.o build/fold.o build/critter.o build/organism.o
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

# Model and real-time DMA service tests (no connected hardware).
wind-test: build/wind_test
	./build/wind_test

build/wind_test: tests/wind_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/wind_test.c -lm -o $@

string-test: build/string_test
	./build/string_test

build/string_test: tests/string_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/string_test.c -lm -o $@

expressive-test: build/expressive_test
	./build/expressive_test

build/expressive_test: tests/expressive_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/expressive_test.c -lm -o $@

voice-test: build/voice_test
	./build/voice_test

build/voice_test: tests/voice_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/voice_test.c -lm -o $@

panel-test: build/panel_test
	./build/panel_test

build/panel_test: tests/panel_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/panel_test.c -lm -o $@

source-test: build/source_test
	./build/source_test

build/source_test: tests/source_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/source_test.c -lm -o $@

knots-test: build/knots_test
	./build/knots_test

build/knots_test: tests/knots_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/knots_test.c -lm -o $@

space-test: build/space_test
	./build/space_test

force-test: build/force_test
	./build/force_test

build/force_test: tests/force_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -std=c99 core/*.c dsp/*.c tests/force_test.c -lm -o $@

build/space_test: tests/space_test.c dsp/space.c dsp/choir.c dsp/space.h dsp/choir.h dsp/tanh.h core/sine.c core/allpass.c
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 dsp/space.c dsp/choir.c core/sine.c core/allpass.c tests/space_test.c -lm -o $@

controls-test: build/controls_test
	./build/controls_test

build/controls_test: tests/controls_test.c ui/controls.c ui/controls.h $(WIND_SRC) $(WIND_HDR) core/sine.c core/allpass.c
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 ui/controls.c $(WIND_SRC) core/sine.c core/allpass.c tests/controls_test.c -lm -o $@

keep-test: build/keep_test
	./build/keep_test

build/keep_test: tests/keep_test.c ui/keep.c ui/keep.h ui/controls.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 ui/keep.c tests/keep_test.c -o $@

splash-test: build/splash_test
	./build/splash_test

build/splash_test: tests/splash_test.c ui/splash.c ui/splash.h ui/guests.c ui/guests.h ui/canvas.c ui/canvas.h dsp/fixed.h core/sine.c core/allpass.c
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. ui/splash.c ui/guests.c ui/canvas.c core/sine.c core/allpass.c tests/splash_test.c -o $@

ui-test: build/ui_test
	./build/ui_test

build/ui_test: tests/ui_test.c ui/vector_display.c ui/vector_display.h ui/guests.c ui/guests.h ui/canvas.h $(WIND_SRC) $(WIND_HDR) core/sine.c core/allpass.c
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 ui/vector_display.c ui/guests.c ui/canvas.c $(WIND_SRC) core/sine.c core/allpass.c tests/ui_test.c -o $@

overlap-test: build/overlap_test
	./build/overlap_test

build/overlap_test: tests/overlap_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/overlap_test.c -lm -o $@

wind-target-test: build/wind_target_test
	./build/wind_target_test

build/wind_target_test: tests/wind_target_test.c ui/crash.c ui/crash.h ui/splash.c ui/splash.h ui/guests.c ui/guests.h ui/canvas.c ui/canvas.h ui/keep.c ui/keep.h ui/vector_display.c ui/vector_display.h ui/controls.c ui/controls.h target/brains/main.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -DHOST -DBRAIN_WIND target/brains/main.c ui/crash.c ui/splash.c ui/guests.c ui/canvas.c ui/keep.c ui/vector_display.c ui/controls.c $(WIND_SRC) core/sine.c core/allpass.c tests/wind_target_test.c -o $@

# Offline preview only: no USB write or bootloader replacement.
firmware:
	sh target/brains/build.sh wind

firmware-sine:
	sh target/brains/build.sh sine

# One HTML file each, to install from Chrome or Edge.
sine-page: firmware-sine
	python3 tools/build_install_page.py sine

guide-page: firmware
	python3 tools/build_install_page.py wind

clean:
	rm -rf build


gill-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/gill_test.c $(WIND_SRC) core/sine.c core/allpass.c -lm -o build/gill_test
	./build/gill_test

fold-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/fold_test.c $(WIND_SRC) core/sine.c core/allpass.c -lm -o build/fold_test
	./build/fold_test

cross-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/cross_test.c $(WIND_SRC) core/sine.c core/allpass.c -lm -o build/cross_test
	./build/cross_test

sympathy-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/sympathy_test.c $(WIND_SRC) core/sine.c core/allpass.c -lm -o build/sympathy_test
	./build/sympathy_test

sync-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/sync_test.c $(WIND_SRC) ui/controls.c core/sine.c core/allpass.c -lm -o build/sync_test
	./build/sync_test

critter-test:
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -I. tests/critter_test.c $(WIND_SRC) core/sine.c core/allpass.c ui/vector_display.c -lm -o build/critter_test
	./build/critter_test

.PHONY: manual
# Needs python3, node with playwright, and Chromium. Writes docs/manual.pdf.
manual:
	mkdir -p build
	$(CC) -O2 -std=c99 -I. tools/manual/dump.c core/organism.c core/critter.c core/sine.c core/allpass.c ui/vector_display.c ui/guests.c ui/canvas.c dsp/*.c -o build/manual_dump
	./build/manual_dump build/manual.raw > build/manual.json
	python3 tools/manual/build.py
	node tools/manual/print.cjs

.PHONY: wind-demos expressive-demos
wind-demos: build/render_winds
	mkdir -p build/wind-demos
	./build/render_winds build/wind-demos

expressive-demos: build/render_winds
	mkdir -p build/expressive-demos
	./build/render_winds build/expressive-demos expressive

build/render_winds: tools/render_winds.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tools/render_winds.c -o $@

# Shared vector network, independent laboratory tests.
.PHONY: vector-test vector-spectrum
vector-test: build/vector_test
	./build/vector_test

build/vector_test: tests/vector_waveguide_test.c dsp/vector_waveguide.c dsp/vector_waveguide.h core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 dsp/vector_waveguide.c core/sine.c core/allpass.c tests/vector_waveguide_test.c -lm -o $@

vector-spectrum: build/vector_test
	python3 tools/vector_spectrum.py build/vector_test

.PHONY: vector-feedback-demo
vector-feedback-demo: build/render_vector_feedback
	mkdir -p build/vector-feedback
	./build/render_vector_feedback build/vector-feedback/feedback-morph.wav

build/render_vector_feedback: tools/render_vector_feedback.c dsp/vector_waveguide.c dsp/vector_waveguide.h core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 dsp/vector_waveguide.c core/sine.c core/allpass.c tools/render_vector_feedback.c -o $@

.PHONY: model-vector-test
model-vector-test: build/model_vector_test
	./build/model_vector_test

build/model_vector_test: tests/model_vector_test.c $(WIND_SRC) $(WIND_HDR) core/sine.c core/sine.h core/allpass.c core/allpass.h
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 $(WIND_SRC) core/sine.c core/allpass.c tests/model_vector_test.c -o $@

.PHONY: articulation-test
articulation-test: build/articulation_test
	./build/articulation_test

build/articulation_test: tests/articulation_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 core/*.c dsp/*.c tests/articulation_test.c -o $@

.PHONY: gesture-test
gesture-test: build/gesture_test
	./build/gesture_test

build/gesture_test: tests/gesture_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 core/*.c dsp/*.c tests/gesture_test.c -o $@

.PHONY: section-test
section-test: build/section_test
	./build/section_test

build/section_test: tests/section_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 core/*.c dsp/*.c tests/section_test.c -o $@

.PHONY: lively-test
lively-test: build/lively_test
	./build/lively_test
build/lively_test: tests/lively_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 core/*.c dsp/*.c tests/lively_test.c -lm -o $@

.PHONY: run-test
run-test: build/run_test
	./build/run_test
build/run_test: tests/run_test.c $(wildcard core/*.c core/*.h dsp/*.c dsp/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -std=c99 -DBRAIN_WIND core/*.c dsp/*.c tests/run_test.c -o $@
