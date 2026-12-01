/*
 * interrupt.h — x86_64 中断与时钟 HAL 内部接口
 *
 * 对齐 HAL-Interface-Spec.md：
 *   - 硬中断仅做最小操作（确认与 EOI），唤醒由上层处理
 *   - 中断线程化：hardirq 只确认，实际处理交给线程（阶段 1 接入调度器）
 *   - 单调时钟与截止时间：TSC 作为单调时钟源，APIC Timer 用于周期性调度 tick
 */

#ifndef HAL_X86_64_INTERRUPT_H
#define HAL_X86_64_INTERRUPT_H

#include <stdint.h>
#include <hal/arch.h>

/* ------------------------------------------------------------------ */
/* 向量号分配                                                          */
/* ------------------------------------------------------------------ */

#define VECTOR_APIC_TIMER    0x30   /* APIC 定时器（IRQ 0 路由目标） */
#define VECTOR_SPURIOUS      0xFF   /* APIC 伪中断 */
#define VECTOR_KEYBOARD      0x31   /* 键盘（IRQ 1） */

/* ------------------------------------------------------------------ */
/* IDT 门描述符（128 位）                                              */
/* ------------------------------------------------------------------ */

typedef struct {
    uint16_t offset_low;   /* 入口地址 bits 0..15 */
    uint16_t selector;     /* 代码段选择子 (0x08) */
    uint8_t  ist;          /* IST 索引 (0) */
    uint8_t  type_attr;    /* 0x8E = present | 64-bit interrupt gate */
    uint16_t offset_mid;   /* 入口地址 bits 16..31 */
    uint32_t offset_high;  /* 入口地址 bits 32..63 */
    uint32_t reserved;
} __attribute__((packed)) idt_gate_t;

typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) idtr_t;

/* 中断栈帧：由汇编 stub 压入，供 C 中断分发器使用 */
typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip, cs, rflags, rsp, ss;
} __attribute__((packed)) interrupt_frame_t;

#define IDT_ENTRIES 256

/* ------------------------------------------------------------------ */
/* Local APIC 寄存器偏移（MMIO，基址由 IA32_APIC_BASE MSR 给出）       */
/* ------------------------------------------------------------------ */

#define LAPIC_REG_ID        0x020
#define LAPIC_REG_VER       0x030
#define LAPIC_REG_TPR       0x080
#define LAPIC_REG_EOI       0x0B0
#define LAPIC_REG_SVR       0x0F0
#define LAPIC_REG_ISR_BASE  0x100
#define LAPIC_REG_TMR_BASE  0x180
#define LAPIC_REG_IRR_BASE  0x200
#define LAPIC_REG_ESR       0x280
#define LAPIC_REG_LVT_TIMER 0x320
#define LAPIC_REG_TIMER_INITCnt 0x380
#define LAPIC_REG_TIMER_CURCnt  0x390
#define LAPIC_REG_TIMER_DIV     0x3E0

#define LAPIC_DEFAULT_BASE  0xFEE00000UL
#define IOAPIC_DEFAULT_BASE 0xFEC00000UL

/* ------------------------------------------------------------------ */
/* IOAPIC 寄存器                                                       */
/* ------------------------------------------------------------------ */

#define IOAPIC_REGSEL  0x00
#define IOAPIC_WIN     0x10
#define IOAPIC_ID      0x00
#define IOAPIC_VER     0x01
#define IOAPIC_ARB     0x02
#define IOAPIC_REDTBL  0x10
#define IOAPIC_MAX_RED 24   /* 阶段 0 支持最多 24 条 IRQ 输入 */

/* ------------------------------------------------------------------ */
/* MSR                                                                 */
/* ------------------------------------------------------------------ */

#define MSR_IA32_APIC_BASE 0x01B
#define MSR_IA32_TSC       0x010

/* ------------------------------------------------------------------ */
/* 初始化与分发                                                        */
/* ------------------------------------------------------------------ */

/* 中断子系统总初始化：IDT → Local APIC → IOAPIC → Timer */
int intr_init(void);

/* IDT 初始化 */
void idt_init(void);

/* Local APIC 初始化，返回 0 成功 */
int lapic_init(void);

/* IOAPIC 初始化，返回 0 成功 */
int ioapic_init(void);

/* APIC Timer 初始化（周期性 tick），返回 0 成功 */
int lapic_timer_init(void);

/* C 中断分发器，由汇编 stub 调用 */
void isr_dispatch(const interrupt_frame_t *frame);

/* 校准信息（启动日志用） */
uint64_t intr_tsc_freq_hz(void);
uint32_t intr_apic_ticks_per_us(void);

/* 仅供汇编使用的 C 符号 */
extern void isr_common_stub(void);

#endif /* HAL_X86_64_INTERRUPT_H */
