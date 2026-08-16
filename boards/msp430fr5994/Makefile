PFE_ROOT := ../..
CC := msp430-elf-gcc
SIZE := msp430-elf-size
BUILD ?= build
MSP430_GCC_SUPPORT_FILES ?=
CONFIG_HEADER ?=

CPPFLAGS := -DPFE_EMBEDDED_MINIMAL -DPFE_MAX_FRAME_SIZE=192 \
	-DPFE_MAX_ROUTES=4 -DPFE_MAX_ROUTE_MATCHES=2 -DPFE_MAX_PEERS=2 \
	-DPFE_NAME_MAX=24 -DPFE_HOST_MAX=24 -DPFE_PATH_MAX=24 \
	-I$(PFE_ROOT)/common/include -I$(PFE_ROOT)/platform/embedded \
	-I$(PFE_ROOT)/boards/common
ifneq ($(strip $(CONFIG_HEADER)),)
CPPFLAGS += -DPFE_CONFIG_HEADER=\"$(abspath $(CONFIG_HEADER))\"
endif
ifneq ($(strip $(MSP430_GCC_SUPPORT_FILES)),)
CPPFLAGS += -I$(MSP430_GCC_SUPPORT_FILES)/include
LDFLAGS += -L$(MSP430_GCC_SUPPORT_FILES)/include
endif
CFLAGS := -mmcu=msp430fr5994 -std=c17 -Os -g -ffunction-sections \
	-fdata-sections -Wall -Wextra -Wpedantic
LDFLAGS += -mmcu=msp430fr5994 -Wl,--gc-sections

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
all: $(BUILD)/pfe_msp430fr5994.elf

$(BUILD):
	mkdir -p $@

$(BUILD)/pfe_msp430fr5994.elf: $(SOURCES) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(LDFLAGS) -o $@
	$(SIZE) $@

clean:
	rm -rf $(BUILD)
