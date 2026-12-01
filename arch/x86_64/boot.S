/*
 * boot.S — x86_64 Multiboot2 启动入口
 *
 * 流程：
 *   1. 32 位入口（multiboot2 头部 + entry）
 *   2. 建立 4 级页表（恒等映射低 2 MiB）
 *   3. 开启长模式（64 位）
 *   4. 跳入 64 位 C 代码（hal_boot_init → kernel_main）
 *
 * 说明：阶段 0 采用「恒等映射低 2 MiB + 高半区映射」的极简页表策略，
 *       仅用于跑通启动闭环与串口输出；正式内存管理随后续阶段替换。
 */

#define ASM_FILE 1

.set MULTIBOOT2_HEADER_MAGIC, 0xe85250d6
.set MULTIBOOT2_ARCH_I386,     0

.section .multiboot2
.align 8
multiboot2_header:
    .long MULTIBOOT2_HEADER_MAGIC                    /* magic */
    .long MULTIBOOT2_ARCH_I386                       /* architecture */
    .long multiboot2_header_end - multiboot2_header  /* header_length */
    .long -(MULTIBOOT2_HEADER_MAGIC + MULTIBOOT2_ARCH_I386 \
            + (multiboot2_header_end - multiboot2_header))
    /* 入口地址标签 */
    .align 8
    .short 3                                          /* type = entry_address */
    .short 0                                          /* flags */
    .long 12                                          /* size */
    .long _start                                      /* entry address */
    /* 结束标签 */
    .align 8
    .short 0                                          /* type = end */
    .short 0
    .long 8
multiboot2_header_end:

.section .bss
.align 4096
boot_stack_bottom:
    .skip 16384                                      /* 16 KiB 启动栈 */
boot_stack_top:

/* 页表存储于 .bss */
.align 4096
pml4_table:
    .skip 4096
pdp_table:
    .skip 4096
pd_table:
    .skip 4096

/* multiboot 信息保存 */
.align 8
.global multiboot_magic
multiboot_magic:
    .skip 4
.global multiboot_info
multiboot_info:
    .skip 8

.section .text
.code32
.global _start
.type _start, @function
_start:
    cli
    cld

    /* 保存 multiboot2 魔数与信息指针 */
    movl %eax, multiboot_magic
    movl %ebx, multiboot_info

    /* ---- 建立 4 级页表：恒等映射低 2 MiB + 高半区映射 ---- */

    /* PML4[0] -> PDP */
    movl $pdp_table, %eax
    orl  $0x3, %eax
    movl %eax, pml4_table

    /* PML4[511] -> PDP（高半区） */
    movl $pdp_table, %eax
    orl  $0x3, %eax
    movl %eax, pml4_table + 511*8

    /* PDP[0] -> PD */
    movl $pd_table, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table

    /* PDP[510] -> PD（高半区第一个 1 GiB） */
    movl $pd_table, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 510*8

    /* PD[0] -> 2 MiB 大页，恒等映射物理 0 */
    movl $0x83, pd_table
    movl $0x0,  pd_table + 4
    movl $0x0,  pd_table + 8

    /* ---- 开启 PAE + 长模式 ---- */
    movl %cr4, %eax
    orl  $(1 << 5), %eax
    movl %eax, %cr4

    movl $pml4_table, %eax
    movl %eax, %cr3

    movl $0xC0000080, %ecx
    rdmsr
    orl  $(1 << 8), %eax
    wrmsr

    movl %cr0, %eax
    orl  $0x80000000, %eax
    movl %eax, %cr0

    /* 加载 64 位 GDT */
    lgdt gdt64_descriptor

    /* 远跳转进入 64 位长模式 */
    ljmp $0x08, $long_mode_entry

.code64
long_mode_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss

    movq $boot_stack_top, %rsp

    call hal_boot_init
    call kernel_main

halt_loop:
    hlt
    jmp halt_loop

/* 用于 .size 界定的段内结束符号 */
_start_end:

.section .data
.align 8
gdt64:
    .quad 0x0000000000000000
    .quad 0x00af9a000000ffff
    .quad 0x00af92000000ffff

gdt64_descriptor:
    .word gdt64_descriptor - gdt64 - 1
    .quad gdt64

.size _start, _start_end - _start
