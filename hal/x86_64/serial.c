/*
 * serial.c — x86_64 串口（COM1, 0x3F8）早期控制台实现
 * 实现 hal_console_putc / hal_console_puts 及 hal_boot_init。
 */

#include <hal/arch.h>
#include <stdint.h>

#define COM1_PORT 0x3F8

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

/* 等待发送缓冲空闲（线路状态寄存器第 5 位） */
static void serial_wait_tx_ready(void) {
    while ((inb(COM1_PORT + 5) & 0x20) == 0) {
        /* spin */
    }
}

/* 初始化 COM1：115200 8N1，关闭中断，无 FIFO */
void serial_init(void) {
    outb(COM1_PORT + 1, 0x00); /* 关闭中断 */
    outb(COM1_PORT + 3, 0x80); /* 使能 DLAB */
    outb(COM1_PORT + 0, 0x03); /* 分频低位（115200） */
    outb(COM1_PORT + 1, 0x00); /* 分频高位 */
    outb(COM1_PORT + 3, 0x03); /* 8N1，关闭 DLAB */
    outb(COM1_PORT + 2, 0xC7); /* 使能并清空 FIFO，14 字节阈值 */
    outb(COM1_PORT + 4, 0x0B); /* IRQ 使能，RTS/DSR 置位 */
}

void hal_console_putc(char c) {
    if (c == '\n') {
        serial_wait_tx_ready();
        outb(COM1_PORT, '\r');
    }
    serial_wait_tx_ready();
    outb(COM1_PORT, (uint8_t)c);
}

void hal_console_puts(const char *s) {
    while (*s) {
        hal_console_putc(*s++);
    }
}

int hal_boot_init(void) {
    serial_init();
    hal_console_puts("[hal] x86_64 serial console initialized (COM1, 115200)\n");
    return HAL_OK;
}
