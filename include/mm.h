/*
 * mm.h — 物理内存管理：物理分区 + Untyped 能力 + Frame
 *
 * 对齐 OS-Design-v1.0 第 5.2 节 与 Kernel-Interface-Spec 第 5 节：
 *   - 启动时物理内存划分为 实时区 / 兼容区 / AI 区 / 保留区
 *   - 各分区生成独立 Untyped 能力
 *   - AI 区物理页不可被实时区/兼容区映射
 *   - 无全局按需分页、无跨分区回收
 *   - 内核静态数据结构预算：500 MB 配置下 ≤ 2 MB
 *
 * 阶段 0 实现要点：
 *   - 静态数组描述物理页与分区，不动态分配（满足实时约束）
 *   - Untyped retype 从预分配池提取 Frame，失败返回明确错误码
 */

#ifndef MM_H
#define MM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* ------------------------------------------------------------------ */
/* 错误码（对齐 Kernel-Interface-Spec 第 6 节）                        */
/* ------------------------------------------------------------------ */

typedef enum {
    E_OK        = 0,
    E_CAP       = -1,  /* 能力不足或无效 */
    E_MEM       = -2,  /* Untyped 预算耗尽 */
    E_DEADLINE  = -3,  /* IPC 截止时间超时 */
    E_ARCH      = -4,  /* HAL 不支持该原语 */
    E_PARTITION = -5,  /* 跨物理分区映射被拒绝 */
    E_STATE     = -6,  /* 对象状态非法 */
} kerr_t;

/* ------------------------------------------------------------------ */
/* 物理分区类型（对齐设计文档第 4 节预算建议）                          */
/* ------------------------------------------------------------------ */

typedef enum {
    PART_RT,       /* 实时区：约 64 MB */
    PART_COMPAT,   /* 兼容区：约 64 MB */
    PART_AI,       /* AI 区：约 300 MB，硬隔离 */
    PART_RESERVED, /* 保留区：约 72 MB */
    PART_COUNT,
} part_type_t;

/* 分区元数据 */
typedef struct {
    part_type_t type;
    uintptr_t   base;       /* 物理起始地址 */
    uint64_t    size;       /* 字节数 */
    uint64_t    total_frames;   /* 总页数（4 KiB） */
    uint64_t    free_frames;    /* 剩余可分配页数 */
} partition_t;

/* ------------------------------------------------------------------ */
/* 物理页 / Frame                                                      */
/* ------------------------------------------------------------------ */

/* 页大小固定 4 KiB（阶段 0 基线；大页映射后续支持） */
#define PAGE_SIZE     4096
#define PAGE_SHIFT    12

typedef struct {
    uintptr_t  paddr;       /* 物理地址 */
    part_type_t part;       /* 所属分区 */
    bool       in_use;      /* 是否已分配 */
    uint32_t   owner;       /* 所属能力空间（多用户隔离预留，阶段 0 为 0） */
} frame_t;

/* ------------------------------------------------------------------ */
/* Untyped 能力                                                        */
/* ------------------------------------------------------------------ */

/* Untyped：未类型化物理内存能力，代表一段连续物理内存。
 * 通过 untyped_retype 雕刻为 Frame 等对象（阶段 0 仅 Frame）。 */
typedef struct {
    uintptr_t  base;        /* 物理基址 */
    uint64_t   size;        /* 字节数 */
    part_type_t part;       /* 所属分区 */
    uint64_t   cursor;      /* 分配游标（字节偏移，线性雕刻） */
    bool       valid;
} untyped_t;

/* ------------------------------------------------------------------ */
/* 接口                                                                */
/* ------------------------------------------------------------------ */

/*
 * 内存管理初始化：
 *   1. 解析 multiboot2 memory map
 *   2. 划分物理分区
 *   3. 为各分区生成 Untyped 能力
 * 返回 0 成功，否则为 E_* 错误码。
 */
int mm_init(uintptr_t multiboot_info_addr, uint32_t multiboot_magic);

/* 从指定分区分配一页（4 KiB 对齐物理页）。 */
kerr_t mm_alloc_frame(part_type_t part, frame_t **out);

/* 释放一页。 */
kerr_t mm_free_frame(frame_t *f);

/* 分区统计信息输出到 console（用于启动日志）。 */
void mm_dump(void);

/* 查询分区信息。 */
const partition_t *mm_partition(part_type_t part);

/* 获取物理页总数 / 空闲页总数（用于验收 RSS 统计）。 */
uint64_t mm_total_frames(void);
uint64_t mm_free_frames(void);

#endif /* MM_H */
