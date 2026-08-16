PROJECT_ROOT := .
BUILD_DIR ?= build
CC := gcc
PYTHON ?= python3

WARNINGS := -Wall -Wextra -Wpedantic -Werror
CFLAGS ?= -std=c17 -O2 -g
HOST_CPPFLAGS := -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE \
	-Icommon/include -Iplatform/posix -Iboards/linux
HOST_CFLAGS := $(CFLAGS) $(WARNINGS)

COMMON_SOURCES := \
	common/src/pfe_status.c \
	common/src/pfe_crc32c.c \
	common/src/pfe_cobs.c \
	common/src/pfe_protocol.c \
	common/src/pfe_ring.c \
	common/src/pfe_route.c \
	common/src/pfe_config.c \
	common/src/pfe_config_minimal.c \
	common/src/pfe_node.c
POSIX_SOURCES := platform/posix/pfe_posix.c platform/posix/pfe_serial.c
AGENT_SOURCE := platform/posix/pfe_linux_agent.c

EMBEDDED_SOURCES := \
	common/src/pfe_status.c \
	common/src/pfe_crc32c.c \
	common/src/pfe_cobs.c \
	common/src/pfe_protocol.c \
	common/src/pfe_route.c \
	common/src/pfe_config_minimal.c \
	common/src/pfe_node.c \
	platform/embedded/pfe_uart_framer.c \
	platform/embedded/pfe_embedded_runtime.c \
	boards/common/pfe_embedded_app.c
STUB_CPPFLAGS := -DPFE_HOST_STUB -DPFE_EMBEDDED_MINIMAL \
	-Icommon/include -Iplatform/embedded -Iboards/common

LINUX_AGENTS := \
	$(BUILD_DIR)/pfe-agent-rpi5 \
	$(BUILD_DIR)/pfe-agent-rpi4 \
	$(BUILD_DIR)/pfe-agent-beaglebone-black \
	$(BUILD_DIR)/pfe-agent-stm32mp135
STUBS := \
	$(BUILD_DIR)/stubs/frdm-k64f \
	$(BUILD_DIR)/stubs/rpi-pico \
	$(BUILD_DIR)/stubs/msp430fr5994 \
	$(BUILD_DIR)/stubs/nexys-a7-microblaze
TOOLS := $(BUILD_DIR)/pfe-send $(BUILD_DIR)/pfe-recv

.PHONY: all linux tools stubs test check validate-config generated-check gui gui-check integration clean help

all: linux tools stubs

linux: $(LINUX_AGENTS)

tools: $(TOOLS)

stubs: $(STUBS)

$(BUILD_DIR) $(BUILD_DIR)/stubs:
	mkdir -p $@

define BUILD_AGENT
$(BUILD_DIR)/pfe-agent-$(1): $(COMMON_SOURCES) $(POSIX_SOURCES) $(AGENT_SOURCE) $(2) | $(BUILD_DIR)
	$(CC) $(HOST_CPPFLAGS) $(HOST_CFLAGS) $$^ -o $$@
endef

$(eval $(call BUILD_AGENT,rpi5,boards/linux/rpi5/profile.c))
$(eval $(call BUILD_AGENT,rpi4,boards/linux/rpi4/profile.c))
$(eval $(call BUILD_AGENT,beaglebone-black,boards/linux/beaglebone_black/profile.c))
$(eval $(call BUILD_AGENT,stm32mp135,boards/linux/stm32mp135/profile.c))

$(BUILD_DIR)/pfe-send: $(COMMON_SOURCES) platform/posix/pfe_posix.c tools/pfe_send.c | $(BUILD_DIR)
	$(CC) $(HOST_CPPFLAGS) $(HOST_CFLAGS) $^ -o $@

$(BUILD_DIR)/pfe-recv: $(COMMON_SOURCES) platform/posix/pfe_posix.c tools/pfe_recv.c | $(BUILD_DIR)
	$(CC) $(HOST_CPPFLAGS) $(HOST_CFLAGS) $^ -o $@

define BUILD_STUB
$(BUILD_DIR)/stubs/$(1): $(EMBEDDED_SOURCES) boards/$(2)/main.c boards/$(2)/board_port.c boards/$(2)/board_config.h | $(BUILD_DIR)/stubs
	$(CC) $(STUB_CPPFLAGS) $(HOST_CFLAGS) $$(filter %.c,$$^) -o $$@
endef

$(eval $(call BUILD_STUB,frdm-k64f,frdm_k64f))
$(eval $(call BUILD_STUB,rpi-pico,rpi_pico))
$(eval $(call BUILD_STUB,msp430fr5994,msp430fr5994))
$(eval $(call BUILD_STUB,nexys-a7-microblaze,nexys_a7_microblaze))

$(BUILD_DIR)/test-pfe: $(COMMON_SOURCES) tests/test_pfe.c | $(BUILD_DIR)
	$(CC) -Icommon/include $(HOST_CFLAGS) $^ -o $@

test: $(BUILD_DIR)/test-pfe
	./$(BUILD_DIR)/test-pfe

validate-config: $(LINUX_AGENTS)
	./$(BUILD_DIR)/pfe-agent-rpi5 --config config/examples/rpi5.pfe --validate
	./$(BUILD_DIR)/pfe-agent-rpi4 --config config/examples/rpi4.pfe --validate
	./$(BUILD_DIR)/pfe-agent-beaglebone-black --config config/examples/beaglebone-black.pfe --validate
	./$(BUILD_DIR)/pfe-agent-stm32mp135 --config config/examples/stm32mp135.pfe --validate

gui:
	$(PYTHON) gui/pfe_gui.py

gui-check:
	$(PYTHON) -m py_compile gui/config_model.py gui/deploy.py gui/pfe_gui.py \
		tests/integration_smoke.py tests/test_config_model.py
	$(PYTHON) gui/config_model.py validate config/example-project.json
	$(PYTHON) -m unittest discover -s tests -p 'test_*.py'

generated-check: linux gui-check | $(BUILD_DIR)/stubs
	$(PYTHON) gui/config_model.py generate config/example-project.json $(BUILD_DIR)/generated-check
	./$(BUILD_DIR)/pfe-agent-rpi5 --config $(BUILD_DIR)/generated-check/linux/pfe-rpi5-hub.pfe --validate
	./$(BUILD_DIR)/pfe-agent-rpi4 --config $(BUILD_DIR)/generated-check/linux/pfe-rpi4-edge.pfe --validate
	./$(BUILD_DIR)/pfe-agent-beaglebone-black --config $(BUILD_DIR)/generated-check/linux/pfe-beaglebone.pfe --validate
	./$(BUILD_DIR)/pfe-agent-stm32mp135 --config $(BUILD_DIR)/generated-check/linux/pfe-stm32mp135.pfe --validate
	$(CC) $(STUB_CPPFLAGS) -DPFE_MAX_FRAME_SIZE=1024 -DPFE_MAX_ROUTES=16 \
		-DPFE_MAX_ROUTE_MATCHES=8 -DPFE_MAX_PEERS=8 \
		-DPFE_CONFIG_HEADER=\"$(abspath $(BUILD_DIR)/generated-check/embedded/pfe-frdm-k64f-board_config.h)\" \
		$(HOST_CFLAGS) $(EMBEDDED_SOURCES) boards/frdm_k64f/main.c boards/frdm_k64f/board_port.c \
		-o $(BUILD_DIR)/stubs/generated-frdm-k64f
	$(CC) $(STUB_CPPFLAGS) -DPFE_MAX_FRAME_SIZE=512 -DPFE_MAX_ROUTES=8 \
		-DPFE_MAX_ROUTE_MATCHES=4 -DPFE_MAX_PEERS=4 \
		-DPFE_CONFIG_HEADER=\"$(abspath $(BUILD_DIR)/generated-check/embedded/pfe-rpi-pico-board_config.h)\" \
		$(HOST_CFLAGS) $(EMBEDDED_SOURCES) boards/rpi_pico/main.c boards/rpi_pico/board_port.c \
		-o $(BUILD_DIR)/stubs/generated-rpi-pico
	$(CC) $(STUB_CPPFLAGS) -DPFE_MAX_FRAME_SIZE=192 -DPFE_MAX_ROUTES=4 \
		-DPFE_MAX_ROUTE_MATCHES=2 -DPFE_MAX_PEERS=2 -DPFE_NAME_MAX=24 \
		-DPFE_HOST_MAX=24 -DPFE_PATH_MAX=24 \
		-DPFE_CONFIG_HEADER=\"$(abspath $(BUILD_DIR)/generated-check/embedded/pfe-msp430-board_config.h)\" \
		$(HOST_CFLAGS) $(EMBEDDED_SOURCES) boards/msp430fr5994/main.c boards/msp430fr5994/board_port.c \
		-o $(BUILD_DIR)/stubs/generated-msp430fr5994
	$(CC) $(STUB_CPPFLAGS) -DPFE_MAX_FRAME_SIZE=1024 -DPFE_MAX_ROUTES=16 \
		-DPFE_MAX_ROUTE_MATCHES=8 -DPFE_MAX_PEERS=8 \
		-DPFE_CONFIG_HEADER=\"$(abspath $(BUILD_DIR)/generated-check/embedded/pfe-nexys-a7-board_config.h)\" \
		$(HOST_CFLAGS) $(EMBEDDED_SOURCES) boards/nexys_a7_microblaze/main.c boards/nexys_a7_microblaze/board_port.c \
		-o $(BUILD_DIR)/stubs/generated-nexys-a7
	./$(BUILD_DIR)/stubs/generated-frdm-k64f
	./$(BUILD_DIR)/stubs/generated-rpi-pico
	./$(BUILD_DIR)/stubs/generated-msp430fr5994
	./$(BUILD_DIR)/stubs/generated-nexys-a7
	@echo "Generated Linux and embedded configurations accepted by all C targets."

integration: $(BUILD_DIR)/pfe-agent-rpi5 $(TOOLS)
	$(PYTHON) tests/integration_smoke.py \
		--agent $(BUILD_DIR)/pfe-agent-rpi5 \
		--sender $(BUILD_DIR)/pfe-send \
		--receiver $(BUILD_DIR)/pfe-recv

check: test stubs validate-config generated-check integration

clean:
	rm -rf $(BUILD_DIR) gui/__pycache__ tests/__pycache__

help:
	@echo "make all             Build Linux agents, tools, and embedded host stubs"
	@echo "make check           Run unit, config, GUI, stub, and integration checks"
	@echo "make gui             Start the Tkinter configurator"
	@echo "make -C boards/...   Cross-build an individual hardware target"
