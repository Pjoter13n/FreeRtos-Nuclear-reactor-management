APP_SOURCES := $(shell find . -name "*.c" \
	-not -path "./build/*" \
	-not -path "./docker/*" \
	-not -path "./scripts/*" \
	-not -path "./tools/*" \
	-not -path "./Trace_Recorder_CA/*" \
	-printf "%p ")

INCLUDE_DIRS := $(shell find . -name "*.h" \
	-not -path "./build/*" \
	-not -path "./docker/*" \
	-exec dirname {} \; | sort -u)

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))

CC := gcc

# KLUCZ: -include config/compat.h wstrzykuje poprawki do KAŻDEGO pliku .c
CFLAGS := -Wall -O2 -std=c11 -D_POSIX_C_SOURCE=200809L -DFREERTOS_LINUX \
	      -include config/compat.h $(INCLUDES)

LDFLAGS := -lpthread -lrt -lm
KERNEL_DIR := /opt/FreeRTOS-Kernel
KERNEL_SOURCES := \
	$(wildcard $(KERNEL_DIR)/tasks.c) \
	$(wildcard $(KERNEL_DIR)/queue.c) \
	$(wildcard $(KERNEL_DIR)/list.c) \
	$(wildcard $(KERNEL_DIR)/portable/MemMang/heap_4.c) \
	$(wildcard $(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/port.c) \
	$(wildcard $(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c)

KERNEL_CFLAGS := -I$(KERNEL_DIR)/include -I$(KERNEL_DIR)/portable/ThirdParty/GCC/Posix -I$(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils

EXE := rtos_app
all: build/$(EXE)

build/$(EXE): $(APP_SOURCES) $(KERNEL_SOURCES)
	@mkdir -p build
	@echo "📦 Kompilowanie plików..."
	@$(CC) $(CFLAGS) $(KERNEL_CFLAGS) $(APP_SOURCES) $(KERNEL_SOURCES) -o build/$(EXE) $(LDFLAGS)
	@echo "✅ Sukces! Plik binarny: build/$(EXE)"

run: build/$(EXE)
	./build/$(EXE)

clean:
	rm -rf build config conio.h BlockQ.h

.PHONY: all run clean
