.PHONY: all clean
BUILD ?= build
CONFIG_HEADER ?=

all:
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release \
		-DPFE_CONFIG_HEADER="$(CONFIG_HEADER)"
	cmake --build $(BUILD) --parallel

clean:
	cmake --build $(BUILD) --target clean 2>/dev/null || true
