/*
 * interrupt.c — Local APIC / IOAPIC / 单调时钟 实现
 *
 * 对齐 HAL-Interface-Spec.md：
 *   - 硬中断最小操作：本层只做 EOI 与时间戳，不做复杂处理（线程化留给阶段 1）
 *   - 单调时钟：TSC 作为 monotonic 源；APIC Timer 提供周期性 tick
 *   - TSC 频率校准：通过 PIT 在启动时标定，供 hal_timer_read 换算为微秒
 */

#include <hal/x86_64/interrupt.h>
#include <hal/arch.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* MMIO 读写                                                           */
/* ------------------------------------------------------------------ */

static inline void mmio_write32(uintptr_t addr, uint32_t val)
{
    *(volatile uint32_t *)addr = val;
}

static inline uint32_t mmio_read32(uintptr_t addr)
{
    return *(volatile uint32_t *)addr;
}

/* ------------------------------------------------------------------ */
/* MSR 读写                                                            */
/* ------------------------------------------------------------------ */

static inline uint64_t rdmsr(uint32_t msr)
{
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void wrmsr(uint32_t msr, uint64_t val)
{
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)val), "d"((uint32_t)(val >> 32)));
}

static inline uint64_t rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

/* ------------------------------------------------------------------ */
/* 全局状态（前置定义，供校准函数引用）                                */
/* ------------------------------------------------------------------ */

static uint64_t tsc_freq_hz = 0;     /* TSC 频率（Hz），校准后确定 */
static uint64_t boot_tsc     = 0;    /* 启动时刻 TSC，用于计算相对时间 */
static uint32_t apic_ticks_per_us = 0;

/* ------------------------------------------------------------------ */
/* Local APIC 状态                                                     */
/* ------------------------------------------------------------------ */

static uintptr_t lapic_base = LAPIC_DEFAULT_BASE;
static uint32_t  lapic_id   = 0;

static inline uint32_t lapic_read(uint32_t reg)  { return mmio_read32(lapic_base + reg); }
static inline void lapic_write(uint32_t reg, uint32_t val) { mmio_write32(lapic_base + reg, val); }

int lapic_init(void)
{
    /* 从 IA32_APIC_BASE MSR 获取真实基址并使能 APIC（bit 11 = EN, bit 10 = X2APIC_EN） */
    uint64_t apic_base_msr = rdmsr(MSR_IA32_APIC_BASE);
    lapic_base = (uintptr_t)(apic_base_msr & 0xFFFFF000ULL);

    /* 强制 xAPIC 模式（清除 X2APIC bit 10），设置 EN（bit 11） */
    apic_base_msr &= ~(1ULL << 10);
    apic_base_msr |=  (1ULL << 11);
    wrmsr(MSR_IA32_APIC_BASE, apic_base_msr);

    lapic_id = (lapic_read(LAPIC_REG_ID) >> 24) & 0xFF;

    /* 设置任务优先级为 0，允许所有中断 */
    lapic_write(LAPIC_REG_TPR, 0);

    /* SVR：bit 8 = APIC 使能，低 8 位 = 伪中断向量 */
    lapic_write(LAPIC_REG_SVR, (1 << 8) | VECTOR_SPURIOUS);

    return 0;
}

/* ------------------------------------------------------------------ */
/* IOAPIC                                                              */
/* ------------------------------------------------------------------ */

static uintptr_t ioapic_base = IOAPIC_DEFAULT_BASE;

static inline uint32_t ioapic_read(uint8_t reg)
{
    mmio_write32(ioapic_base + IOAPIC_REGSEL, reg);
    return mmio_read32(ioapic_base + IOAPIC_WIN);
}

static inline void ioapic_write(uint8_t reg, uint32_t val)
{
    mmio_write32(ioapic_base + IOAPIC_REGSEL, reg);
    mmio_write32(ioapic_base + IOAPIC_WIN, val);
}

/* 写 IOAPIC 重定向表项（64 位，分两个 32 位寄存器） */
static void ioapic_write_redir(uint8_t index, uint64_t entry)
{
    ioapic_write(IOAPIC_REDTBL + index * 2,     (uint32_t)entry);
    ioapic_write(IOAPIC_REDTBL + index * 2 + 1, (uint32_t)(entry >> 32));
}

int ioapic_init(void)
{
    /* 阶段 0 使用默认 IOAPIC 基址 0xFEC00000（QEMU 兼容） */
    uint32_t ver = ioapic_read(IOAPIC_VER);
    uint8_t max_redir = (ver >> 16) & 0xFF;

    /* 屏蔽所有 IRQ 输入 */
    for (uint8_t i = 0; i <= max_redir && i < IOAPIC_MAX_RED; i++) {
        ioapic_write_redir(i, (1ULL << 16) | 0xFF);  /* mask=1, vector=0xFF */
    }

    /* 路由 IRQ0 (PIT) 到 BSP 的 vector VECTOR_APIC_TIMER，物理目标模式 */
    uint64_t redir = (uint64_t)VECTOR_APIC_TIMER;     /* vector */
    redir |= ((uint64_t)lapic_id) << 56;             /* destination = BSP APIC ID */
    ioapic_write_redir(0, redir);                    /* mask=0 → 使能 */

    /* 路由 IRQ1 (键盘) 到 VECTOR_KEYBOARD */
    uint64_t kbd = (uint64_t)VECTOR_KEYBOARD;
    kbd |= ((uint64_t)lapic_id) << 56;
    ioapic_write_redir(1, kbd);

    return 0;
}

/* ------------------------------------------------------------------ */
/* PIT 校准 TSC 频率                                                   */
/* ------------------------------------------------------------------ */

#define PIT_CH0       0x40
#define PIT_CTRL      0x43
#define PIT_HZ        1193182ULL

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t r;
    __asm__ volatile("inb %1, %0" : "=a"(r) : "Nd"(port));
    return r;
}

/* 用 PIT channel 0 定时 10ms，标定 TSC 频率（Hz） */
static uint64_t calibrate_tsc(void)
{
    const uint16_t COUNT = (uint16_t)(PIT_HZ / 100);  /* 10 ms */

    outb(PIT_CTRL, 0x34);            /* ch0, LSB then MSB, one-shot, binary */
    outb(PIT_CH0, COUNT & 0xFF);
    outb(PIT_CH0, (COUNT >> 8) & 0xFF);

    uint64_t start = rdtsc();

    /* 轮询 PIT channel 0 计数：读回法，当 MSB 读到变化即计时开始，
     * 等待计数值递减到 0。使用两次 LSB/MSB 锁存读取。 */
    for (;;) {
        outb(PIT_CTRL, 0x00);        /* 锁存 ch0 当前计数 */
        uint8_t lo = inb(PIT_CH0);
        uint8_t hi = inb(PIT_CH0);
        uint16_t cur = ((uint16_t)hi << 8) | lo;
        if (cur == 0)
            break;
        /* 超时保护：若 1 秒过去仍未归零，放弃校准 */
        if (rdtsc() - start > (tsc_freq_hz ? tsc_freq_hz : 0xFFFFFFFFULL))
            break;
    }

    uint64_t end = rdtsc();
    uint64_t tsc_per_10ms = end - start;
    if (tsc_per_10ms == 0)
        return 0;
    return tsc_per_10ms * 100;       /* → Hz */
}

/* ------------------------------------------------------------------ */
/* 单调时钟                                                            */
/* ------------------------------------------------------------------ */

/* APIC Timer 分频系数（divide by 16） */
#define APIC_TIMER_DIV16   0x3

int lapic_timer_init(void)
{
    tsc_freq_hz = calibrate_tsc();
    boot_tsc = rdtsc();

    if (tsc_freq_hz == 0)
        return HAL_EINVAL;

    /* APIC Timer 分频 16 */
    lapic_write(LAPIC_REG_TIMER_DIV, APIC_TIMER_DIV16);

    /* 校准 APIC Timer：用 TSC 测量 10ms 内 APIC timer 递减数 */
    uint64_t tsc_start = rdtsc();
    lapic_write(LAPIC_REG_TIMER_INITCnt, 0xFFFFFFFF);
    /* 忙等约 10ms（用 TSC） */
    uint64_t wait = tsc_freq_hz / 100;
    while (rdtsc() - tsc_start < wait) { }
    uint32_t elapsed = 0xFFFFFFFF - lapic_read(LAPIC_REG_TIMER_CURCnt);
    lapic_write(LAPIC_REG_TIMER_INITCnt, 0);  /* 停止 timer */

    apic_ticks_per_us = elapsed / 10000;      /* 10ms = 10000us */
    if (apic_ticks_per_us == 0)
        apic_ticks_per_us = 1;

    return 0;
}

/* 设置单调时钟起点（由 intr_init 在全局启用中断前调用） */
static void timer_mark_boot(void)
{
    boot_tsc = rdtsc();
}

/* ------------------------------------------------------------------ */
/* 中断分发                                                            */
/* ------------------------------------------------------------------ */

static volatile uint64_t tick_count = 0;

void isr_dispatch(const interrupt_frame_t *frame)
{
    uint32_t vec = frame->vector;

    /* APIC 定时器（周期 tick）：确认，计数，时间戳（阶段 0 不做调度） */
    if (vec == VECTOR_APIC_TIMER) {
        tick_count++;
        lapic_write(LAPIC_REG_EOI, 0);
        return;
    }

    /* 键盘中断：仅确认并读取扫描码，不做处理（线程化留阶段 1） */
    if (vec == VECTOR_KEYBOARD) {
        (void)inb(0x60);
        lapic_write(LAPIC_REG_EOI, 0);
        return;
    }

    /* 伪中断无需 EOI */
    if (vec == VECTOR_SPURIOUS)
        return;

    /* 其他中断：确认即可（阶段 0 最小硬中断处理） */
    lapic_write(LAPIC_REG_EOI, 0);
}

/* ------------------------------------------------------------------ */
/* 中断子系统总初始化                                                  */
/* ------------------------------------------------------------------ */

int intr_init(void)
{
    idt_init();
    if (lapic_init() != 0)
        return HAL_EINVAL;
    if (ioapic_init() != 0)
        return HAL_EINVAL;
    if (lapic_timer_init() != 0)
        return HAL_EINVAL;
    timer_mark_boot();

    /* 阶段 0 暂不启用全局中断（sti），避免周期性 tick 干扰启动日志输出；
     * 后续调度器接入后在适当时机 sti。此处仅验证初始化流程正确。 */
    return HAL_OK;
}

/* ------------------------------------------------------------------ */
/* ArchOps 中断接口实现（对齐 hal/arch.h）                             */
/* ------------------------------------------------------------------ */

void hal_irq_ack(uint32_t irq)   { (void)irq; lapic_write(LAPIC_REG_EOI, 0); }
void hal_irq_eoi(uint32_t irq)   { (void)irq; lapic_write(LAPIC_REG_EOI, 0); }

void hal_irq_mask(uint32_t irq)
{
    if (irq >= IOAPIC_MAX_RED)
        return;
    uint8_t reg = IOAPIC_REDTBL + irq * 2;
    uint32_t lo = ioapic_read(reg);
    ioapic_write(reg, lo | (1U << 16));            /* mask bit */
}

void hal_irq_unmask(uint32_t irq)
{
    if (irq >= IOAPIC_MAX_RED)
        return;
    uint8_t reg = IOAPIC_REDTBL + irq * 2;
    uint32_t lo = ioapic_read(reg);
    ioapic_write(reg, lo & ~(1U << 16));
}

/* 单调时钟读取：返回自启动以来的微秒数（基于校准后的 TSC） */
uint64_t hal_timer_read(void)
{
    uint64_t delta = rdtsc() - boot_tsc;
    if (tsc_freq_hz == 0)
        return delta;
    return (delta * 1000000ULL) / tsc_freq_hz;
}

/* 设置一次性截止时间（微秒）：配置 APIC Timer initial count。
 * 返回 0 成功。阶段 0 仅设置硬件，不阻塞等待（截止时间语义由 IPC 层处理）。 */
int hal_timer_set(uint64_t deadline_us)
{
    uint64_t ticks = deadline_us * apic_ticks_per_us;
    if (ticks == 0)
        ticks = 1;
    if (ticks > 0xFFFFFFFFULL)
        ticks = 0xFFFFFFFFULL;
    lapic_write(LAPIC_REG_TIMER_INITCnt, (uint32_t)ticks);
    return HAL_OK;
}

/* 供启动日志打印校准信息 */
uint64_t intr_tsc_freq_hz(void) { return tsc_freq_hz; }
uint32_t intr_apic_ticks_per_us(void) { return apic_ticks_per_us; }
