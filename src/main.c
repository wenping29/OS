/*
 * main.c — 内核主入口（阶段 0）
 *
 * 阶段 0 目标：跑通最小启动闭环 —— 串口输出启动信息后进入死循环。
 * 后续阶段将在此接入 RT-μK 调度、IPC、能力系统与内存分区。
 */

#include <hal/arch.h>
#include <hal/x86_64/interrupt.h>
#include <mm.h>

/* 由 boot.S 保存的 multiboot2 魔数与信息指针 */
extern uint32_t multiboot_magic;
extern uint64_t multiboot_info;

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36d76289

void kernel_main(void) {
    hal_console_puts("\n");
    hal_console_puts("=============================================\n");
    hal_console_puts("  RT-uK real-time microkernel (stage 0)\n");
    hal_console_puts("  target: x86_64\n");
    hal_console_puts("=============================================\n");

    if (multiboot_magic == MULTIBOOT2_BOOTLOADER_MAGIC) {
        hal_console_puts("[boot] multiboot2 OK, info=0x");
        for (int i = 7; i >= 0; i--) {
            char nib = (char)((multiboot_info >> (i * 4)) & 0xF);
            hal_console_putc(nib < 10 ? '0' + nib : 'a' + nib - 10);
        }
        hal_console_puts("\n");
    } else {
        hal_console_puts("[boot] WARNING: not booted by multiboot2 (magic mismatch)\n");
    }

    /* 物理内存管理初始化：探测 → 分区 → Untyped 能力 */
    int rc = mm_init((uintptr_t)multiboot_info, multiboot_magic);
    if (rc != E_OK) {
        hal_console_puts("[mm] init FAILED, rc=");
        hal_console_puts("-1");  /* 阶段 0 简化，无法打印负数 */
        hal_console_puts("\n");
    } else {
        mm_dump();
    }

    /* 中断与时钟初始化：IDT → Local APIC → IOAPIC → Timer */
    rc = intr_init();
    if (rc != HAL_OK) {
        hal_console_puts("[intr] init FAILED\n");
    } else {
        hal_console_puts("[intr] IDT + LAPIC + IOAPIC + timer OK\n");
        hal_console_puts("[intr] TSC freq = 0x");
        uint64_t freq = intr_tsc_freq_hz();
        for (int i = 15; i >= 0; i--) {
            char nib = (char)((freq >> (i * 4)) & 0xF);
            hal_console_putc(nib < 10 ? '0' + nib : 'a' + nib - 10);
        }
        hal_console_puts(" Hz\n");
    }

    hal_console_puts("[kernel] entering idle loop\n");

    for (;;) {
        hal_cpu_idle();
    }
}

/*
 * hal_cpu_idle 的空闲实现：hlt 等待中断。
 * 阶段 0 无中断源，等价于停机循环。
 */
void hal_cpu_idle(void) {
    __asm__ volatile("hlt");
}
