CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Imain -Imain/vendor/u8g2
BUILD := build-host

CORE_SRCS := main/book.c main/dates.c main/i18n.c main/money.c main/store.c
APP_SRCS := main/app.c main/book.c main/canvas.c main/dates.c main/i18n.c main/modals.c \
            main/money.c main/home_clay.c main/screens.c main/store.c main/ui.c main/ui_components.c
U8G2_SRCS := $(wildcard main/vendor/u8g2/*.c)
FONT_SRCS := $(wildcard main/fonts/*.c)

.PHONY: all test ui-test compact-test device-test preview gallery tokens-check loader-check elf-check clean

all: test ui-test compact-test device-test preview gallery

$(BUILD):
	mkdir -p $(BUILD)

test: | $(BUILD)
	$(CC) $(CFLAGS) tests/core_test.c $(CORE_SRCS) -o $(BUILD)/core-test
	$(BUILD)/core-test

ui-test: | $(BUILD)
	$(CC) $(CFLAGS) tests/ui_flow_test.c $(APP_SRCS) $(U8G2_SRCS) $(FONT_SRCS) -o $(BUILD)/ui-flow-test
	$(BUILD)/ui-flow-test

tokens-check:
	python3 scripts/gen_ui_tokens.py --check

compact-test: tokens-check | $(BUILD)
	$(CC) $(CFLAGS) tests/compact_test.c $(APP_SRCS) $(U8G2_SRCS) $(FONT_SRCS) -o $(BUILD)/compact-test
	$(BUILD)/compact-test

device-test: | $(BUILD)
	$(CC) $(CFLAGS) -Iinclude tests/device_harness.c $(APP_SRCS) $(U8G2_SRCS) $(FONT_SRCS) -o $(BUILD)/device-harness
	$(BUILD)/device-harness

preview: | $(BUILD)
	$(CC) $(CFLAGS) tools/preview.c $(APP_SRCS) $(U8G2_SRCS) $(FONT_SRCS) -o $(BUILD)/preview
	$(BUILD)/preview $(BUILD)/screens

gallery: tokens-check | $(BUILD)
	$(CC) $(CFLAGS) tools/gallery.c $(APP_SRCS) $(U8G2_SRCS) $(FONT_SRCS) -o $(BUILD)/gallery-render
	mkdir -p $(BUILD)/gallery
	$(BUILD)/gallery-render $(BUILD)/gallery
	python3 scripts/build_gallery.py $(BUILD)/gallery

# Run after `idf.py elf` and from a checkout where ../src/services is SolarOS.
loader-check: | $(BUILD)
	$(CC) -std=c11 -O1 -Itests/stubs -Iinclude -I../src/services tests/loader_probe.c \
	    ../src/services/solar_os_native_elf.c -o $(BUILD)/loader-probe
	$(BUILD)/loader-probe build/solaros_native_flux.app.elf

# Run after `idf.py elf` to validate the module structure and manifest.
elf-check:
	python3 scripts/check_elf.py build/solaros_native_flux.app.elf

clean:
	rm -rf $(BUILD)
