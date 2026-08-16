PFE_ROOT := ../..
CC := mb-gcc
SIZE := mb-size
BUILD ?= build
BSP_DIR ?=
CONFIG_HEADER ?=

ifeq ($(strip $(BSP_DIR)),)
$(warning BSP_DIR is not set; point it to the Vitis standalone BSP directory)
endif

CPPFLAGS := -DPFE_EMBEDDED_MINIMAL -DPFE_MAX_FRAME_SIZE=1024 \
	-DPFE_MAX_ROUTES=16 -DPFE_MAX_ROUTE_MATCHES=8 -DPFE_MAX_PEERS=8 \
	-I$(PFE_ROOT)/common/include -I$(PFE_ROOT)/platform/embedded \
	-I$(PFE_ROOT)/boards/common -I$(BSP_DIR)/include
ifneq ($(strip $(CONFIG_HEADER)),)
CPPFLAGS += -DPFE_CONFIG_HEADER=\"$(abspath $(CONFIG_HEADER))\"
endif
CFLAGS := -std=c17 -Os -g -ffunction-sections -fdata-sections \
	-Wall -Wextra -Wpedantic
LDFLAGS := -Wl,--gc-sections -L$(BSP_DIR)/lib -Wl,-T,$(BSP_DIR)/lib/lscript.ld
LDLIBS := -lxil -lc -lgcc

SOURCES := main.c board_port.c \
	$(PFE_ROOT)/boards/common/pfe_embedded_app.c \
	$(PFE_ROOT)/platform/embedded/pfe_embedded_runtime.c \
	$(PFE_ROOT)/platform/embedded/pfe_uart_framer.c \
	$(PFE_ROOT)/common/src/pfe_status.c \
	$(PFE_ROOT)/common/src/pfe_crc32c.c \
	$(PFE_ROOT)/common/src/pfe_cobs.c \
	$(PFE_ROOT)/common/src/pfe_protocol.c \
	$(PFE_ROOT)/common/src/pfe_route.c \
	$(PFE_ROOT)/common/src/pfe_node.c \
	$(PFE_ROOT)/common/src/pfe_config_minimal.c

.PHONY: all clean
all: $(BUILD)/pfe_nexys_a7_microblaze.elf

$(BUILD):
	mkdir -p $@

$(BUILD)/pfe_nexys_a7_microblaze.elf: $(SOURCES) | $(BUILD)
	@test -n "$(BSP_DIR)" || (echo "Set BSP_DIR to the Vitis BSP"; exit 2)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDFLAGS) $(LDLIBS) -o $@
	$(SIZE) $@

clean:
	rm -rf $(BUILD)
