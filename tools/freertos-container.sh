#!/usr/bin/env bash
set -euo pipefail

usage()
{
    printf 'Usage: %s {init|build|run} [project-directory]\n' "$0" >&2
    exit 2
}

is_windows_host()
{
    case "${OS:-}:$(uname -s)" in
        Windows_NT:*|*:MINGW*|*:MSYS*|*:CYGWIN*) return 0 ;;
        *) return 1 ;;
    esac
}

ACTION="${1:-init}"
case "$ACTION" in
    init|build|run) shift ;;
    *) usage ;;
esac

PROJECT_INPUT="${1:-.}"
if [[ $# -gt 0 ]]; then
    shift
fi
if [[ $# -gt 0 ]]; then
    usage
fi

if [[ ! -d "$PROJECT_INPUT" ]]; then
    printf 'Project directory not found: %s\n' "$PROJECT_INPUT" >&2
    exit 2
fi
PROJECT_DIR="$(cd -- "$PROJECT_INPUT" && pwd -P)"
GENERATED_DIR="$PROJECT_DIR/build/freertos-container"
GENERATED_MAKEFILE="$GENERATED_DIR/Makefile"
REPORT_FILE="$GENERATED_DIR/REPORT.txt"
export FREERTOS_KERNEL_REF="${FREERTOS_KERNEL_REF:-main}"

CONFIG_HEADER="$(find "$PROJECT_DIR" \
    \( -path "$PROJECT_DIR/.git" -o -path "$PROJECT_DIR/build" \) -prune -o \
    -type f -name FreeRTOSConfig.h -print -quit)"
if [[ -z "$CONFIG_HEADER" ]]; then
    printf 'No FreeRTOSConfig.h found under %s\n' "$PROJECT_DIR" >&2
    exit 1
fi
CONFIG_RELATIVE="${CONFIG_HEADER#"$PROJECT_DIR"/}"
if [[ "$CONFIG_RELATIVE" == */* ]]; then
    CONFIG_DIR="${CONFIG_RELATIVE%/*}"
else
    CONFIG_DIR=.
fi
if [[ "$CONFIG_DIR" == *[[:space:]]* || "$CONFIG_DIR" == *'#'* ]]; then
    printf 'FreeRTOSConfig.h is under an unsupported path: %s\n' "$CONFIG_DIR" >&2
    exit 1
fi

mkdir -p "$GENERATED_DIR"

WINDOWS_API_RE='(^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"](windows|conio)\.h[>"])|(^|[^[:alnum:]_])(QueryPerformanceCounter|QueryPerformanceFrequency|CreateThread|SetThreadAffinityMask|GetTickCount|Sleep|_getch|_kbhit|LARGE_INTEGER|HANDLE)([^[:alnum:]_]|$)'
WINDOWS_GUARD_RE='^[[:space:]]*#[[:space:]]*(if|ifdef)[[:space:]].*(_WIN32|WIN32|_WIN64|WIN64)'
windows_files=()
excluded_sources=()
excluded_optional_sources=()
app_sources=()
portable_entry_points=()
unsupported_paths=()
kernel_dir=/opt/FreeRTOS-Kernel
local_kernel=

while IFS= read -r -d '' kernel_config; do
    candidate="${kernel_config%/include/FreeRTOS.h}"
    if [[ -f "$candidate/portable/ThirdParty/GCC/Posix/port.c" ]]; then
        local_kernel="${candidate#"$PROJECT_DIR"/}"
        kernel_dir="/workspace/$local_kernel"
        break
    fi
done < <(
    find "$PROJECT_DIR" \
        \( -path "$PROJECT_DIR/.git" -o -path "$PROJECT_DIR/build" \) -prune -o \
        -type f -path '*/include/FreeRTOS.h' -print0
)

add_windows_file()
{
    local path="$1"
    local existing

    for existing in "${windows_files[@]}"; do
        if [[ "$existing" == "$path" ]]; then
            return
        fi
    done
    windows_files+=("$path")
}

while IFS= read -r -d '' source_file; do
    relative_path="${source_file#"$PROJECT_DIR"/}"

    if [[ -n "$local_kernel" && "$relative_path" == "$local_kernel/"* ]]; then
        continue
    fi

    if [[ "$relative_path" == *[[:space:]]* || "$relative_path" == *'#'* ]]; then
        unsupported_paths+=("$relative_path")
        continue
    fi

    case "$relative_path" in
        *test*|*Test*|*TEST*|*coverage*|*Coverage*|*COVERAGE*|*demo*|*Demo*|*DEMO*|*example*|*Example*)
            excluded_optional_sources+=("$relative_path")
            continue
            ;;
    esac

    if grep -Eq "$WINDOWS_API_RE" "$source_file"; then
        add_windows_file "$relative_path"
        if ! grep -Eq "$WINDOWS_GUARD_RE" "$source_file"; then
            excluded_sources+=("$relative_path")
            continue
        fi
    fi

    app_sources+=("$relative_path")
    if grep -Eq '^[[:space:]]*(int|void)[[:space:]]+main[[:space:]]*\(' "$source_file"; then
        portable_entry_points+=("$relative_path")
    fi
done < <(
    find "$PROJECT_DIR" \
        \( -path "$PROJECT_DIR/.git" -o -path "$PROJECT_DIR/build" \) -prune -o \
        -type f -name '*.c' -print0
)

while IFS= read -r -d '' header_file; do
    relative_path="${header_file#"$PROJECT_DIR"/}"
    if [[ -n "$local_kernel" && "$relative_path" == "$local_kernel/"* ]]; then
        continue
    fi
    if grep -Eq "$WINDOWS_API_RE" "$header_file"; then
        add_windows_file "$relative_path"
    fi
done < <(
    find "$PROJECT_DIR" \
        \( -path "$PROJECT_DIR/.git" -o -path "$PROJECT_DIR/build" \) -prune -o \
        -type f -name '*.h' -print0
)

buildable=1
if [[ ${#portable_entry_points[@]} -ne 1 ]]; then
    buildable=0
fi
if [[ ${#unsupported_paths[@]} -gt 0 ]]; then
    buildable=0
fi

{
    printf 'FreeRTOS container initialization report\n'
    printf 'Project: %s\n' "$PROJECT_DIR"
    printf 'FreeRTOS kernel: %s\n' "$kernel_dir"
    printf 'FreeRTOS configuration: %s\n' "${CONFIG_HEADER#"$PROJECT_DIR"/}"
    printf 'Debian image: Debian 13 (trixie)\n'
    printf '\n'

    if [[ ${#windows_files[@]} -eq 0 ]]; then
        printf 'Windows API scan: no known Windows APIs detected; Linux build only.\n'
    else
        printf 'Windows API scan: detected Windows-specific or conditionally guarded code:\n'
        for path in "${windows_files[@]}"; do
            printf '  - %s\n' "$path"
        done
        printf '\n'
        if [[ ${#excluded_sources[@]} -gt 0 ]]; then
            printf 'Excluded from the Linux source list (requires a POSIX replacement if used):\n'
            for path in "${excluded_sources[@]}"; do
                printf '  - %s\n' "$path"
            done
        fi
        printf 'The original Windows Makefile is not overwritten; run it natively on Windows.\n'
    fi

    if [[ ${#excluded_optional_sources[@]} -gt 0 ]]; then
        printf '\nExcluded test/demo/coverage/example sources:\n'
        for path in "${excluded_optional_sources[@]}"; do
            printf '  - %s\n' "$path"
        done
    fi

    if [[ ${#portable_entry_points[@]} -eq 1 ]]; then
        printf '\nLinux entry point: %s\n' "${portable_entry_points[0]}"
    else
        printf '\nLinux build is not ready: expected exactly one portable main() function, found %s.\n' \
            "${#portable_entry_points[@]}"
    fi

    if [[ ${#unsupported_paths[@]} -gt 0 ]]; then
        printf '\nSkipped source paths containing whitespace or # (unsupported by generated Makefile):\n'
        for path in "${unsupported_paths[@]}"; do
            printf '  - %s\n' "$path"
        done
    fi

    printf '\nLinux application sources selected:\n'
    for path in "${app_sources[@]}"; do
        printf '  - %s\n' "$path"
    done

    printf '\nDetection is heuristic. Review this report and the generated source list before relying on the build.\n'
} > "$REPORT_FILE"

{
    cat <<'MAKEFILE'
BUILD_DIR := ./build
FREERTOS_KERNEL_DIR ?= /opt/FreeRTOS-Kernel
MAKEFILE

    if [[ -n "$local_kernel" ]]; then
        printf 'FREERTOS_KERNEL_DIR := %s\n' "$kernel_dir"
    fi
    printf 'FREERTOS_CONFIG_DIR := %s\n' "$CONFIG_DIR"

    cat <<'MAKEFILE'
CC := gcc
CFLAGS := -O0 -g3 -Wall -Wextra -Wcast-qual -std=c11 \
	-D_POSIX_C_SOURCE=200809L -DFREERTOS_LINUX -DprojCOVERAGE_TEST=0 \
	-I. -I$(FREERTOS_CONFIG_DIR) -I$(FREERTOS_KERNEL_DIR)/include \
	-I$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix
LDLIBS := -pthread -lm
EXE := $(BUILD_DIR)/RTOSDemo
PROJECT_HEADERS := $(shell find . -path ./build -prune -o -name '*.h' -print)
MAKEFILE

    printf 'APP_SOURCES :='
    for source_file in "${app_sources[@]}"; do
        printf ' %s' "$source_file"
    done
    printf '\n'
    printf 'PORTABLE_BUILD := %s\n' "$buildable"

    cat <<'MAKEFILE'
KERNEL_SOURCES := \
	$(wildcard $(FREERTOS_KERNEL_DIR)/*.c) \
	$(FREERTOS_KERNEL_DIR)/portable/MemMang/heap_4.c \
	$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix/port.c \
	$(FREERTOS_KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c

.PHONY: all run clean

ifeq ($(PORTABLE_BUILD),1)
all: $(EXE)

$(EXE): $(APP_SOURCES) $(KERNEL_SOURCES) $(PROJECT_HEADERS)
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(APP_SOURCES) $(KERNEL_SOURCES) -o $@ $(LDLIBS)

run: $(EXE)
	stdbuf -oL -eL ./$(EXE)
else
all run:
	@printf 'Linux build not ready; review build/freertos-container/REPORT.txt\n' >&2
	@false
endif

clean:
	rm -rf $(BUILD_DIR)
MAKEFILE
} > "$GENERATED_MAKEFILE"

cat > "$GENERATED_DIR/Dockerfile" <<'DOCKERFILE'
FROM debian:trixie-slim

ARG FREERTOS_KERNEL_REF=main

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    git \
    && rm -rf /var/lib/apt/lists/*

DOCKERFILE

if [[ -z "$local_kernel" ]]; then
    cat >> "$GENERATED_DIR/Dockerfile" <<'DOCKERFILE'
RUN git clone --depth 1 --branch "$FREERTOS_KERNEL_REF" \
    https://github.com/FreeRTOS/FreeRTOS-Kernel.git /opt/FreeRTOS-Kernel
DOCKERFILE
fi

cat >> "$GENERATED_DIR/Dockerfile" <<'DOCKERFILE'
WORKDIR /workspace
DOCKERFILE

cat > "$GENERATED_DIR/compose.yaml" <<'COMPOSE'
services:
  freertos:
    build:
      context: build/freertos-container
      dockerfile: Dockerfile
      args:
        FREERTOS_KERNEL_REF: ${FREERTOS_KERNEL_REF:-main}
    working_dir: /workspace
    volumes:
      - .:/workspace
    stdin_open: true
    tty: true
COMPOSE

compose()
{
    docker compose \
        --project-directory "$PROJECT_DIR" \
        --file "$GENERATED_DIR/compose.yaml" \
        "$@"
}

case "$ACTION" in
    init)
        printf 'Generated container files in %s\n' "$GENERATED_DIR"
        printf 'Review %s\n' "$REPORT_FILE"
        ;;
    build)
        container_status=0
        windows_status=0

        compose build || container_status=$?
        if [[ $container_status -eq 0 ]]; then
            compose run --rm freertos make -f build/freertos-container/Makefile \
                || container_status=$?
        fi

        if is_windows_host && [[ -f "$PROJECT_DIR/Makefile" ]]; then
            make -C "$PROJECT_DIR" -f Makefile || windows_status=$?
        fi

        if [[ $container_status -ne 0 || $windows_status -ne 0 ]]; then
            printf 'Build results: Linux container=%s, native Windows=%s\n' \
                "$container_status" "$windows_status" >&2
            exit 1
        fi
        ;;
    run)
        compose run --build --rm freertos make -f build/freertos-container/Makefile run
        ;;
esac
