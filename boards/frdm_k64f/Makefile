PFE_ROOT := ../..
CC := arm-none-eabi-gcc
AR := arm-none-eabi-ar
BUILD ?= build
CONFIG_HEADER ?=

CPPFLAGS := -DPFE_EMBEDDED_MINIMAL -DPFE_MAX_FRAME_SIZE=1024 \
	-DPFE_MAX_ROUTES=16 -DPFE_MAX_ROUTE_MATCHES=8 -DPFE_MAX_PEERS=8 \
	-I$(PFE_ROOT)/common/include -I$(PFE_ROOT)/platform/embedded \
	-I$(PFE_ROOT)/boards/common
ifneq ($(strip $(CONFIG_HEADER)),)
CPPFLAGS += -DPFE_CONFIG_HEADER=\"$(abspath $(CONFIG_HEADER))\"
endif
CFLAGS := -std=c17 -Os -g3 -mcpu=cortex-m4 -mthumb -ffunction-sections \
	-fdata-sections -Wall -Wextra -Wpedantic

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
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(notdir $(SOURCES)))

.PHONY: all clean info
all: $(BUILD)/libpfe_frdm_k64f.a

$(BUILD):
	mkdir -p $@

define compile_rule
$(BUILD)/$(notdir $(1:.c=.o)): $(1) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $$< -o $$@
endef
$(foreach source,$(SOURCES),$(eval $(call compile_rule,$(source))))

$(BUILD)/libpfe_frdm_k64f.a: $(OBJECTS)
	$(AR) rcs $@ $^

info:
	@echo "This target creates a GNU Arm static library."
	@echo "Link it with mcux_uart_hooks.c in an MCUXpresso SDK FRDM-K64F armgcc project."

clean:
	rm -rf $(BUILD)
