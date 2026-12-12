CC := gcc
BUILD_DIR := build
EXE := $(BUILD_DIR)/rtos_app
FREERTOS_KERNEL_DIR ?= /opt/FreeRTOS-Kernel

APP_SOURCES := \
	src/main/main_linux.c \
	src/main/main_blinky.c \
	src/platform/platform_time.c \
	src/tasks/tasks_safety.c \
	src/tasks/tasks_sensors.c \
	src/tasks/task_gui.c \
	src/utils/code_coverage_additions.c \
	src/utils/ring_buffer.c

KERNEL_SOURCES := $(wildcard $(FREERTOS_KERNEL_DIR)/*.c) \
	$(FREERTOS_KERNEL_DIR)/portable/MemMang/heap_4.c \
	$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix/port.c \
	$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c

INCLUDES := -Iconfig \
	-Isrc/main \
	-Isrc/platform \
	-Isrc/tasks \
	-Isrc/utils \
	-I$(FREERTOS_KERNEL_DIR)/include \
	-I$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix \
	-I$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils

CFLAGS := -Wall -O2 -std=c11 -D_POSIX_C_SOURCE=200809L \
	-DFREERTOS_LINUX -DENABLE_GUI=1 -DprojCOVERAGE_TEST=0 $(INCLUDES)
LDFLAGS := -lraylib -lGL -lm -pthread -ldl -lrt -lX11

all: $(EXE)

$(EXE): $(APP_SOURCES) $(KERNEL_SOURCES) config/FreeRTOSConfig.h
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(APP_SOURCES) $(KERNEL_SOURCES) -o $@ $(LDFLAGS)

run: $(EXE)
	./$(EXE)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all run clean
