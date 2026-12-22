# STM32F401 sensor node
#
#   make               build firmware (needs arm-none-eabi-gcc)
#   make test          build and run unit tests on the host (needs gcc)
#   make test SANITIZE=1   ...with AddressSanitizer + UBSan (Linux/macOS)
#   make check         compile-check firmware sources with the host gcc
#   make flash         program a NUCLEO-F401RE via OpenOCD
#   make lint          static analysis with cppcheck
#   make clean

TARGET    := sensor_node
BUILD_DIR := build

# ---- toolchains -----------------------------------------------------------
CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size
HOST_CC ?= gcc

GIT_HASH := $(shell git describe --always --dirty 2>/dev/null || echo unknown)

# ---- sources ----------------------------------------------------------------
LIB_SRCS := \
	lib/ring_buffer.c \
	lib/crc16.c \
	lib/scheduler.c \
	lib/debounce.c \
	lib/cli.c \
	lib/fixed_fmt.c \
	lib/telemetry.c

SENSOR_SRCS := sensors/bme280.c

DRIVER_SRCS := \
	drivers/clock.c \
	drivers/gpio.c \
	drivers/systick.c \
	drivers/uart.c \
	drivers/i2c.c \
	drivers/watchdog.c \
	drivers/system.c

APP_SRCS := \
	app/main.c \
	app/app_tasks.c \
	app/app_cli.c

PLATFORM_SRCS := platform/startup_stm32f401.c platform/syscalls.c

FW_SRCS  := $(PLATFORM_SRCS) $(DRIVER_SRCS) $(LIB_SRCS) $(SENSOR_SRCS) $(APP_SRCS)
INCLUDES := -Iplatform -Ibsp -Idrivers -Ilib -Isensors -Iapp

# ---- firmware flags -----------------------------------------------------------
MCU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
WARNINGS  := -Wall -Wextra -Wshadow -Wundef -Wdouble-promotion -Wstrict-prototypes -Wformat=2

CFLAGS := $(MCU_FLAGS) -std=c11 $(WARNINGS) -Os -g3 \
          -ffunction-sections -fdata-sections -fno-common \
          -DFW_GIT_HASH=\"$(GIT_HASH)\" $(INCLUDES) -MMD -MP

LDFLAGS := $(MCU_FLAGS) -T platform/stm32f401re.ld \
           --specs=nano.specs \
           -Wl,--gc-sections -Wl,-Map=$(BUILD_DIR)/$(TARGET).map \
           -Wl,--print-memory-usage -Wl,--no-warn-rwx-segments

FW_OBJS := $(FW_SRCS:%.c=$(BUILD_DIR)/fw/%.o)
ELF     := $(BUILD_DIR)/$(TARGET).elf

.PHONY: all test check flash lint clean

all: $(ELF) $(BUILD_DIR)/$(TARGET).bin $(BUILD_DIR)/$(TARGET).hex
	$(SIZE) $(ELF)

$(BUILD_DIR)/fw/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(FW_OBJS) platform/stm32f401re.ld
	$(CC) $(FW_OBJS) $(LDFLAGS) -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

%.hex: %.elf
	$(OBJCOPY) -O ihex $< $@

-include $(FW_OBJS:.o=.d)

# ---- host unit tests ------------------------------------------------------------
TEST_SRCS := \
	tests/test_main.c \
	tests/mock_i2c.c \
	tests/test_ring_buffer.c \
	tests/test_crc16.c \
	tests/test_scheduler.c \
	tests/test_debounce.c \
	tests/test_cli.c \
	tests/test_fixed_fmt.c \
	tests/test_telemetry.c \
	tests/test_bme280.c

HOST_CFLAGS := -std=c11 -Wall -Wextra -Wshadow -Werror -O1 -g \
               -D__USE_MINGW_ANSI_STDIO=1 -Ilib -Isensors -Itests

SANITIZE ?= 0
ifeq ($(SANITIZE),1)
HOST_CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
endif

TEST_BIN := $(BUILD_DIR)/host/run_tests

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRCS) $(LIB_SRCS) $(SENSOR_SRCS) $(wildcard lib/*.h sensors/*.h tests/*.h)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) $(TEST_SRCS) $(LIB_SRCS) $(SENSOR_SRCS) -o $@ -lm

# Syntax/type check of the firmware sources without an ARM toolchain.
# (Inline assembly is not checked; syscalls.c is newlib-specific and skipped.)
check:
	$(HOST_CC) -fsyntax-only -std=c11 $(WARNINGS) -Wno-attributes \
	    -DFW_GIT_HASH=\"$(GIT_HASH)\" $(INCLUDES) $(filter-out platform/syscalls.c,$(FW_SRCS))

# ---- tools ------------------------------------------------------------------------
flash: $(ELF)
	openocd -f board/st_nucleo_f4.cfg -c "program $(ELF) verify reset exit"

lint:
	cppcheck --std=c11 --enable=warning,portability,performance \
	    --error-exitcode=1 --inline-suppr --quiet \
	    $(INCLUDES) lib sensors drivers app platform

clean:
	rm -rf $(BUILD_DIR)
