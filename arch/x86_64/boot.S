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

.section .multiboot2, "a", @progbits
.align 8
multiboot2_header:
    .long MULTIBOOT2_HEADER_MAGIC                    /* magic */
    .long MULTIBOOT2_ARCH_I386                       /* architecture */
    .long multiboot2_header_end - multiboot2_header  /* header_length */
    .long -(MULTIBOOT2_HEADER_MAGIC + MULTIBOOT2_ARCH_I386 \
            + (multiboot2_header_end - multiboot2_header))
    /* 地址标签（raw 镜像必须：告诉 loader 加载范围） */
    .align 8
    .short 2                                          /* type = address */
    .short 0                                          /* flags */
    .long 24                                          /* size */
    .long _load_addr                                  /* header_addr */
    .long _load_addr                                  /* load_addr */
    .long _load_end                                   /* load_end_addr */
    .long _bss_end                                    /* bss_end_addr */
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

/* 页表存储于 .bss
 * 映射低 4 GiB（2 MiB 大页），覆盖 APIC MMIO 区域：
 *   Local APIC 0xFEE00000 / IOAPIC 0xFEC00000 位于第 4 个 1 GiB 段。 */
.align 4096
pml4_table:
    .skip 4096
pdp_table:
    .skip 4096
pd_table_0:
    .skip 4096
pd_table_1:
    .skip 4096
pd_table_2:
    .skip 4096
pd_table_3:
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

    /* ---- 汇编级串口哨兵 'A'：证明执行流到达 _start（32 位） ---- */
    movw $0x3F8, %dx
    movb $'A', %al
    outb %al, %dx

    /* 保存 multiboot2 魔数与信息指针 */
    movl %eax, multiboot_magic
    movl %ebx, multiboot_info

    /* ---- 建立 4 级页表：恒等映射低 4 GiB（2 MiB 大页） ---- */

    /* PML4[0] -> PDP */
    movl $pdp_table, %eax
    orl  $0x3, %eax
    movl %eax, pml4_table

    /* PML4[511] -> PDP（高半区） */
    movl $pdp_table, %eax
    orl  $0x3, %eax
    movl %eax, pml4_table + 511*8

    /* PDP[0..3] -> pd_table_0..3（覆盖低 4 GiB） */
    movl $pd_table_0, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 0*8
    movl $pd_table_1, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 1*8
    movl $pd_table_2, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 2*8
    movl $pd_table_3, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 3*8

    /* PDP[510] -> pd_table_3（高半区映射，保留） */
    movl $pd_table_3, %eax
    orl  $0x3, %eax
    movl %eax, pdp_table + 510*8

    /* 填充 4 个 PD 表，每个 512 项 2 MiB 大页，恒等映射物理地址 */
    xorl %ecx, %ecx                      /* 外层：PD 索引 0..3 */
    .Lfill_pd_outer:
    movl pdp_table(,%ecx,8), %esi        /* 读取 PDP[ecx]（含 0x3 flag） */
    andl $0xfffff000, %esi               /* 取 PD 表物理地址 */
    movl %ecx, %ebp
    shll $30, %ebp                       /* 段起始物理 = ecx * 1 GiB */
    movl $512, %edx                      /* 内层：512 项 */
    .Lfill_pd_inner:
    /* 2MiB 大页 PDE：低32位 = (phys & 0xFFE00000) | 0x83，高32位 = phys>>32(=0) */
    movl %ebp, %eax
    andl $0xFFE00000, %eax               /* 保留物理地址 bit21..31 */
    orl  $0x83, %eax                     /* present | writable | huge */
    movl %eax, (%esi)                    /* PDE 低 32 位 */
    movl $0, 4(%esi)                     /* PDE 高 32 位 = 0（低 4GiB） */
    addl $0x200000, %ebp                 /* 下一页 +2 MiB */
    addl $8, %esi                        /* 下一项 */
    decl %edx
    jnz .Lfill_pd_inner
    incl %ecx
    cmpl $4, %ecx
    jl .Lfill_pd_outer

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

    /* 哨兵 'B'：长模式 + 页表 + 栈已就绪（64 位，直接端口写） */
    movw $0x3F8, %dx
    movb $'B', %al
    outb %al, %dx

    call hal_boot_init
    /* 哨兵 'C'：hal_boot_init 返回（串口 C 初始化完成） */
    movw $0x3F8, %dx
    movb $'C', %al
    outb %al, %dx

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
