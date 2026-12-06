CC ?= cc
ROOT := ../..
BUILD := build
OUT := out
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter \
	-I. -I$(ROOT)/main -I$(ROOT)/main/vendor/u8g2
U8G2_SRCS := $(wildcard $(ROOT)/main/vendor/u8g2/*.c)
FONT_SRCS := $(wildcard $(ROOT)/main/fonts/*.c)
SRCS := home_poc.c $(ROOT)/main/canvas.c $(U8G2_SRCS) $(FONT_SRCS)

.PHONY: all clean
all: $(BUILD)/home_poc out
	$(BUILD)/home_poc $(OUT)

$(BUILD)/home_poc: $(SRCS) clay.h | $(BUILD)
	$(CC) $(CFLAGS) $(SRCS) -o $@

$(BUILD):
	mkdir -p $(BUILD)

out:
	mkdir -p $(OUT)

clean:
	rm -rf $(BUILD) $(OUT)
