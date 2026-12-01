/*
 * multiboot2.h — Multiboot2 规范常量与结构定义
 * 对齐 GRUB/QEMU 的 Multiboot2 规范。
 */

#ifndef MULTIBOOT2_H
#define MULTIBOOT2_H

#include <stdint.h>

/* Multiboot2 魔数：加载器写入 EAX，内核据此判断是否由 multiboot2 引导。 */
#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36d76289

/* 架构：0 表示 i386（32 位），由 32 位引导代码切换到 64 位长模式。 */
#define MULTIBOOT2_ARCH_I386 0

/* 头部魔数 */
#define MULTIBOOT2_HEADER_MAGIC 0xe85250d6

/* 信息请求标签（可选，此处请求 framebuffer 与内存信息，供后续阶段使用） */
#define MULTIBOOT2_TAG_TYPE_END           0
#define MULTIBOOT2_TAG_TYPE_INFO_REQ      1
#define MULTIBOOT2_TAG_TYPE_ADDR          2
#define MULTIBOOT2_TAG_TYPE_ENTRY         3
#define MULTIBOOT2_TAG_TYPE_FRAMEBUFFER   5
#define MULTIBOOT2_TAG_TYPE_MMAP          6

/* 标签按 8 字节对齐 */
#define MULTIBOOT2_TAG_ALIGN 8

/* 头部结构（GCC packed，确保与规范字节布局一致） */
struct multiboot2_header {
    uint32_t magic;
    uint32_t architecture;
    uint32_t header_length;
    uint32_t checksum; /* magic + architecture + header_length + checksum == 0 */
};

/* 通用标签头 */
struct multiboot2_tag {
    uint32_t type;
    uint32_t size;
};

#endif /* MULTIBOOT2_H */
