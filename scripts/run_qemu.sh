#!/usr/bin/env bash
# run_qemu.sh — 启动 x86_64 内核于 QEMU（multiboot2 直载）
#
# 前置：已执行 `make` 生成 build/kernel.bin，且 qemu-system-x86_64 在 PATH 中。
set -e

KERNEL="build/kernel.bin"
QEMU="${QEMU:-qemu-system-x86_64}"

if [ ! -f "$KERNEL" ]; then
    echo "错误：未找到 $KERNEL，请先执行 make"
    exit 1
fi

# -kernel 直接加载 multiboot2 内核；-serial stdio 将串口输出重定向到终端
exec "$QEMU" \
    -kernel "$KERNEL" \
    -serial stdio \
    -m 64M \
    -no-reboot \
    -no-shutdown
