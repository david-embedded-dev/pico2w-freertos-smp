#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$PROJECT_DIR/build"

for tool in cmake ninja arm-none-eabi-size; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        printf 'Error: required tool not found: %s\n' "$tool" >&2
        exit 1
    fi
done

for dependency in \
    "$PROJECT_DIR/libs/pico-sdk/external/pico_sdk_import.cmake" \
    "$PROJECT_DIR/libs/FreeRTOS-Kernel/portable/ThirdParty/Community-Supported-Ports/GCC/RP2350_ARM_NTZ/FreeRTOS_Kernel_import.cmake"; do
    if [[ ! -f "$dependency" ]]; then
        printf 'Error: missing dependency: %s\n' "$dependency" >&2
        printf 'Initialize the submodules with: git submodule update --init --recursive\n' >&2
        exit 1
    fi
done

if command -v nproc >/dev/null 2>&1; then
    JOBS="$(nproc)"
else
    JOBS=1
fi

cmake -S "$PROJECT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DPICO_BOARD=pico2_w \
    -DCMAKE_BUILD_TYPE=Debug

cmake --build "$BUILD_DIR" --clean-first --parallel "$JOBS"

ELF_FILE="$BUILD_DIR/app/pico-freertos.elf"
BIN_FILE="$BUILD_DIR/app/pico-freertos.bin"
if [[ ! -f "$ELF_FILE" || ! -f "$BIN_FILE" ]]; then
    printf 'Error: expected firmware outputs were not generated under %s\n' "$BUILD_DIR/app" >&2
    exit 1
fi

# Capacities for the pico2_w board selected above: 4 MiB flash and 520 KiB SRAM.
FLASH_CAPACITY_BYTES=$((4 * 1024 * 1024))
RAM_CAPACITY_BYTES=$((520 * 1024))
FLASH_USED_BYTES="$(stat -c '%s' "$BIN_FILE")"

# Count allocated ELF sections mapped to SRAM, including linker-reserved heap
# and stack areas. Debug sections are excluded because they are not loaded.
RAM_USED_BYTES="$(arm-none-eabi-size -A "$ELF_FILE" | awk '
    $1 ~ /^\./ && $2 ~ /^[0-9]+$/ &&
    $1 ~ /^\.(ram_vector_table|uninitialized_data|data|tdata|tbss|tbss_space|bss|tls0|tls1|persistent_data|dummy_pre_heap|heap|scratch_x|scratch_y|stack1_dummy|stack_dummy)$/ {
        total += $2
    }
    END { printf "%.0f\n", total }
')"

printf '\nFirmware memory usage:\n'
awk -v used="$FLASH_USED_BYTES" -v total="$FLASH_CAPACITY_BYTES" \
    'BEGIN { printf "Flash: %d / %d bytes (%.1f%%), %d bytes remaining\n", used, total, used * 100 / total, total - used }'
awk -v used="$RAM_USED_BYTES" -v total="$RAM_CAPACITY_BYTES" \
    'BEGIN { printf "RAM:   %d / %d bytes (%.1f%%), %d bytes remaining\n", used, total, used * 100 / total, total - used }'
printf 'Flash image: %s\n' "$BIN_FILE"
printf 'RAM usage is the ELF allocation, including linker-reserved heap and stacks.\n'
