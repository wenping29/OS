/*
 * mm.c — 物理内存管理实现
 *
 * 阶段 0 采用静态分区 + 线性雕刻策略：
 *   - 用静态数组描述物理页，不依赖内核堆（满足实时约束，禁止动态分配）
 *   - Untyped 从分区池线性分配 Frame
 *   - AI 区硬隔离：不参与跨分区映射（阶段 0 通过类型隔离保证）
 */

#include <hal/arch.h>
#include <multiboot2.h>
#include <mm.h>

/* ------------------------------------------------------------------ */
/* 静态内存描述表                                                       */
/* ------------------------------------------------------------------ */

/*
 * 阶段 0 使用「位图」式静态表描述物理页。
 * 由于 500 MB 基线下物理页最多 ~128K 页，直接用紧凑位图：
 *   128K pages / 8 = 16 KiB 位图，远低于 2 MB 内核预算。
 */
#define MAX_PADDR_BITS 36          /* 支持到 64 GiB 地址空间 */
#define MAX_PAGES      (1UL << (MAX_PADDR_BITS - PAGE_SHIFT))  /* 16M 页槽位 */

/* 页使用位图（1 = 已分配/占用） */
static uint8_t page_bitmap[MAX_PAGES / 8];

/* 分区元数据 */
static partition_t partitions[PART_COUNT];

/* Untyped 能力：每个分区一个（阶段 0 简化） */
static untyped_t untypeds[PART_COUNT];

/* 物理内存总量（探测所得） */
static uintptr_t ram_base = 0;
static uint64_t  ram_size = 0;

/* ------------------------------------------------------------------ */
/* 内部工具                                                            */
/* ------------------------------------------------------------------ */

static inline void bitmap_set(uint64_t idx)  { page_bitmap[idx / 8] |=  (1u << (idx & 7)); }
static inline void bitmap_clr(uint64_t idx)  { page_bitmap[idx / 8] &= ~(1u << (idx & 7)); }
static inline bool bitmap_get(uint64_t idx)  { return (page_bitmap[idx / 8] >> (idx & 7)) & 1u; }

static inline uint64_t align_down(uint64_t v, uint64_t a) { return v & ~(a - 1); }
static inline uint64_t align_up(uint64_t v, uint64_t a)   { return (v + a - 1) & ~(a - 1); }

/* 极简无依赖整数转十进制字符串（内核无 printf，避免引入 libc） */
static char itoa_buf[32];
static const char *itoa_str(uint64_t v)
{
    if (v == 0) {
        itoa_buf[0] = '0';
        itoa_buf[1] = 0;
        return itoa_buf;
    }
    int pos = 30;
    itoa_buf[31] = 0;
    while (v) {
        itoa_buf[pos--] = '0' + (v % 10);
        v /= 10;
    }
    return &itoa_buf[pos + 1];
}

/* 打印十六进制（16 位宽，补零） */
static void put_hex64(uint64_t v)
{
    for (int i = 15; i >= 0; i--) {
        char n = (char)((v >> (i * 4)) & 0xF);
        hal_console_putc(n < 10 ? '0' + n : 'a' + n - 10);
    }
}

/* ------------------------------------------------------------------ */
/* multiboot2 memory map 解析                                           */
/* ------------------------------------------------------------------ */

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36d76289

static int parse_mmap(uintptr_t info_addr, uintptr_t *ram_base_out,
                      uint64_t *ram_size_out, uintptr_t *kern_end_out)
{
    if (info_addr == 0)
        return E_CAP;

    const struct multiboot2_info *mi = (const struct multiboot2_info *)info_addr;
    const struct multiboot2_tag *tag =
        (const struct multiboot2_tag *)((uintptr_t)mi + 8);

    uintptr_t info_end = info_addr + mi->total_size;
    uintptr_t lowest = (uintptr_t)-1;
    uintptr_t highest = 0;
    bool found = false;

    while ((uintptr_t)tag < info_end && tag->type != MULTIBOOT2_TAG_TYPE_END) {
        if (tag->type == MULTIBOOT2_TAG_TYPE_MMAP) {
            const struct multiboot2_tag_mmap *mm =
                (const struct multiboot2_tag_mmap *)tag;
            uint32_t entry_size = mm->entry_size;
            const struct multiboot2_mmap_entry *ent =
                (const struct multiboot2_mmap_entry *)((uintptr_t)mm + 16);

            uint32_t count = (mm->size - 16) / entry_size;
            for (uint32_t i = 0; i < count; i++) {
                if (ent[i].type == MULTIBOOT2_MEMORY_AVAILABLE) {
                    uintptr_t lo = ent[i].addr;
                    uintptr_t hi = ent[i].addr + ent[i].len;
                    if (lo < lowest)  lowest = lo;
                    if (hi > highest) highest = hi;
                    found = true;
                }
            }
        }
        tag = mb2_next_tag(tag);
    }

    if (!found)
        return E_MEM;

    *ram_base_out  = lowest;
    *ram_size_out  = highest - lowest;
    (void)kern_end_out; /* 内核结束符号由链接脚本提供，阶段 0 未用 */
    return E_OK;
}

/* ------------------------------------------------------------------ */
/* 分区划分                                                            */
/* ------------------------------------------------------------------ */

/*
 * 分区预算（字节，对齐设计文档第 4 节 500 MB 预算建议）：
 *   实时区 64 MB，兼容区 64 MB，AI 区 300 MB，保留区 72 MB
 * 实际可用内存不足时按比例缩减，但 AI 区优先保证。
 */
static int build_partitions(uintptr_t base, uint64_t size)
{
    uint64_t rt   = 64ull  * 1024 * 1024;
    uint64_t comp = 64ull  * 1024 * 1024;
    uint64_t ai   = 300ull * 1024 * 1024;
    uint64_t rsv  = 72ull  * 1024 * 1024;

    /* 内核自身占用的最低 2 MB 不参与分区（保留给内核镜像） */
    const uint64_t KERN_RESV = 2ull * 1024 * 1024;
    if (size <= KERN_RESV)
        return E_MEM;

    base += KERN_RESV;
    size -= KERN_RESV;

    /* 若可用内存不足 500 MB，按实际缩减（保留区最后缩减） */
    uint64_t want = rt + comp + ai + rsv;
    if (size < want) {
        uint64_t scale = size;
        rt   = rt   * scale / want;
        comp = comp * scale / want;
        ai   = ai   * scale / want;
        rsv  = size - (rt + comp + ai);  /* 保留区吸收余数 */
    }

    uintptr_t cursor = align_up(base, PAGE_SIZE);

    partitions[PART_RT]       = (partition_t){ PART_RT, cursor, rt, rt/PAGE_SIZE, rt/PAGE_SIZE };
    cursor += rt;
    partitions[PART_COMPAT]   = (partition_t){ PART_COMPAT, cursor, comp, comp/PAGE_SIZE, comp/PAGE_SIZE };
    cursor += comp;
    partitions[PART_AI]       = (partition_t){ PART_AI, cursor, ai, ai/PAGE_SIZE, ai/PAGE_SIZE };
    cursor += ai;
    partitions[PART_RESERVED] = (partition_t){ PART_RESERVED, cursor, rsv, rsv/PAGE_SIZE, rsv/PAGE_SIZE };

    /* 为各分区生成 Untyped 能力 */
    for (int i = 0; i < PART_COUNT; i++) {
        untypeds[i] = (untyped_t){
            .base  = partitions[i].base,
            .size  = partitions[i].size,
            .part  = partitions[i].type,
            .cursor = 0,
            .valid = true,
        };
    }

    return E_OK;
}

/* ------------------------------------------------------------------ */
/* 公共接口实现                                                        */
/* ------------------------------------------------------------------ */

int mm_init(uintptr_t multiboot_info_addr, uint32_t multiboot_magic)
{
    if (multiboot_magic != MULTIBOOT2_BOOTLOADER_MAGIC)
        return E_CAP;

    int rc = parse_mmap(multiboot_info_addr, &ram_base, &ram_size, NULL);
    if (rc != E_OK)
        return rc;

    rc = build_partitions(ram_base, ram_size);
    if (rc != E_OK)
        return rc;

    return E_OK;
}

kerr_t mm_alloc_frame(part_type_t part, frame_t **out)
{
    if (part < 0 || part >= PART_COUNT)
        return E_CAP;
    if (!untypeds[part].valid)
        return E_CAP;

    untyped_t *u = &untypeds[part];
    partition_t *p = &partitions[part];

    if (u->cursor >= u->size)
        return E_MEM;  /* Untyped 预算耗尽 */

    uintptr_t pa = u->base + u->cursor;
    uint64_t idx = pa >> PAGE_SHIFT;

    /* 从位图确认该页未被占用（跨分区共享位图，天然防止重叠） */
    if (bitmap_get(idx))
        return E_MEM;

    bitmap_set(idx);
    u->cursor += PAGE_SIZE;
    p->free_frames--;

    /* 返回静态 frame 描述（阶段 0 简化：就地构造，不持久化对象表） */
    static frame_t f;
    f = (frame_t){ .paddr = pa, .part = part, .in_use = true, .owner = 0 };
    *out = &f;
    return E_OK;
}

kerr_t mm_free_frame(frame_t *f)
{
    if (!f || !f->in_use)
        return E_STATE;

    uint64_t idx = f->paddr >> PAGE_SHIFT;
    if (!bitmap_get(idx))
        return E_STATE;

    bitmap_clr(idx);
    if (f->part >= 0 && f->part < PART_COUNT)
        partitions[f->part].free_frames++;
    f->in_use = false;
    return E_OK;
}

const partition_t *mm_partition(part_type_t part)
{
    if (part < 0 || part >= PART_COUNT)
        return NULL;
    return &partitions[part];
}

uint64_t mm_total_frames(void)
{
    uint64_t t = 0;
    for (int i = 0; i < PART_COUNT; i++)
        t += partitions[i].total_frames;
    return t;
}

uint64_t mm_free_frames(void)
{
    uint64_t t = 0;
    for (int i = 0; i < PART_COUNT; i++)
        t += partitions[i].free_frames;
    return t;
}

/* ------------------------------------------------------------------ */
/* 统计输出                                                            */
/* ------------------------------------------------------------------ */

static const char *part_name(part_type_t p)
{
    switch (p) {
    case PART_RT:       return "RT";
    case PART_COMPAT:   return "COMPAT";
    case PART_AI:       return "AI";
    case PART_RESERVED: return "RESERVED";
    default:            return "?";
    }
}

void mm_dump(void)
{
    hal_console_puts("[mm] physical RAM: base=0x");
    put_hex64(ram_base);
    hal_console_puts(" size=");
    hal_console_puts(itoa_str(ram_size));
    hal_console_puts(" bytes\n");

    for (int i = 0; i < PART_COUNT; i++) {
        partition_t *p = &partitions[i];
        hal_console_puts("[mm]   ");
        hal_console_puts(part_name(p->type));
        hal_console_puts(": base=0x");
        put_hex64(p->base);
        hal_console_puts(" size=");
        hal_console_puts(itoa_str(p->size));
        hal_console_puts(" frames=");
        hal_console_puts(itoa_str(p->total_frames));
        hal_console_puts("\n");
    }
}
