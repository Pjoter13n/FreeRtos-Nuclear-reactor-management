# --- INTELIGENTNY MAKEFILE ---

# 1. Automatyczne wykrywanie plików źródłowych (.c)
# Wykluczamy foldery build, docker, skrypty i narzędzia
APP_SOURCES := $(shell find . -name "*.c" \
    -not -path "./build/*" \
    -not -path "./docker/*" \
    -not -path "./scripts/*" \
    -not -path "./tools/*" \
    -not -path "./Trace_Recorder_CA/*" \
    -printf "%p ")

# 2. Automatyczne wykrywanie folderów z nagłówkami (.h) dla flagi -I
# Znajdujemy wszystkie pliki .h, wyciągamy ich foldery i dodajemy prefix -I
INCLUDE_DIRS := $(shell find . -name "*.h" \
    -not -path "./build/*" \
    -not -path "./docker/*" \
    -exec dirname {} \; | sort -u)

# Tworzymy listę flag: -I./folder1 -I./folder2 ...
INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))

# 3. Konfiguracja Kompilatora i Jądra (Stałe wewnątrz kontenera)
CC := gcc
CFLAGS := -Wall -O2 -std=c11 -D_POSIX_C_SOURCE=200809L -DFREERTOS_LINUX $(INCLUDES)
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

# 4. Cel końcowy
EXE := build/rtos_app

all: build/$(EXE)

build/$(EXE): $(APP_SOURCES) $(KERNEL_SOURCES)
    @mkdir -p build
    @echo "📦 Kompilowanie plików: $(APP_SOURCES)"
    @$(CC) $(CFLAGS) $(KERNEL_CFLAGS) $(APP_SOURCES) $(KERNEL_SOURCES) -o build/$(EXE) $(LDFLAGS)
    @echo "✅ Sukces! Plik binarny: $(EXE)"

run: build/$(EXE)
    ./build/$(EXE)

clean:
    rm -rf build

.PHONY: all run clean
