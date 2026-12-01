/*
 * linker.ld — x86_64 内核链接脚本
 *
 * 阶段 0：内核加载到 1 MiB 处（multiboot2 约定），
 * 同时提供高半区虚拟地址映射（-2 GiB）供内核使用。
 * 后续内存管理阶段将扩展更多 section 与分区符号。
 */

ENTRY(_start)

/* 内核虚拟基址：高半区（0xffffffff80000000） */
KERNEL_VMA = 0xffffffff80000000;
/* 内核物理加载地址：1 MiB */
KERNEL_LMA = 0x100000;

SECTIONS
{
    . = KERNEL_LMA;

    /* multiboot2 头必须位于镜像前 8 KiB */
    .multiboot2 ALIGN(8) : {
        KEEP(*(.multiboot2))
    }

    .text ALIGN(4K) : AT(ADDR(.text)) {
        *(.text .text.*)
    }

    .rodata ALIGN(4K) : {
        *(.rodata .rodata.*)
    }

    .data ALIGN(4K) : {
        *(.data .data.*)
    }

    .bss ALIGN(4K) : {
        *(COMMON)
        *(.bss .bss.*)
    }

    /* 内核结束符号（后续内存管理用于标记可用物理内存起点） */
    _kernel_end = .;
}
