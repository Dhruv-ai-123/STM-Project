# =============================================================================
# Phase 1 — Brain-only PC build (no STM32 hardware required)
# Usage:
#   make          -> builds and runs the test
#   make build    -> builds only
#   make clean    -> removes binary
# =============================================================================

CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g -Ibrain
LDFLAGS = -lm

BRAIN_SRCS = brain/sensor_schema.c \
             brain/crc16.c          \
             brain/aggregator.c     \
             brain/framer.c         \
             brain/schema_registry.c\
             brain/adaptive_controller.c \
             brain/main_test.c

TARGET = test_pipeline

.PHONY: all build clean run

all: build run

build: $(TARGET)

$(TARGET): $(BRAIN_SRCS)
	$(CC) $(CFLAGS) $(BRAIN_SRCS) -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
