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

/*
 * memory map 标签（type = 6）
 * 总大小 = sizeof(struct multiboot2_tag) + entry_size * entry_count
 */
struct multiboot2_tag_mmap {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
    /* 后续为 entry_count 个 multiboot2_mmap_entry */
};

/* 单个内存映射项 */
struct multiboot2_mmap_entry {
    uint64_t addr;
    uint64_t len;
    uint32_t type;
    uint32_t reserved;
};

/* 内存类型（type 字段） */
#define MULTIBOOT2_MEMORY_AVAILABLE        1
#define MULTIBOOT2_MEMORY_RESERVED         2
#define MULTIBOOT2_MEMORY_ACPI_RECLAIMABLE 3
#define MULTIBOOT2_MEMORY_NVS              4
#define MULTIBOOT2_MEMORY_BADRAM           5

/*
 * 信息指针结构：总大小字段 + 后续 8 字节对齐的标签序列。
 * multiboot_info 指向此结构起始。
 */
struct multiboot2_info {
    uint32_t total_size;
    uint32_t reserved;
    /* 后续为 multiboot2_tag 序列 */
};

/* 标签对齐工具 */
static inline const struct multiboot2_tag *
mb2_next_tag(const struct multiboot2_tag *tag)
{
    uintptr_t raw = (uintptr_t)tag + ((tag->size + 7) & ~7u);
    return (const struct multiboot2_tag *)raw;
}

#endif /* MULTIBOOT2_H */
