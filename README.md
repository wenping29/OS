# RT-μK 实时微内核 — 阶段 0（HAL 骨架 + 启动）

分离式实时桌面操作系统的内核实现。本仓库当前为**阶段 0**：HAL 骨架、x86_64 启动、串口控制台，跑通最小启动闭环。

设计依据：`deepseek_markdown_20261201_216fa6.md`（OS-Design v1.0 / Kernel-Interface-Spec / HAL-Interface-Spec / Acceptance-Test-Plan 四合一基线）。

## 技术选型

| 项 | 选型 |
|---|---|
| 语言 | C（HAL 底层、启动代码、C ABI 边界） |
| 构建 | GCC 交叉工具链 + Makefile |
| 启动 | Multiboot2（QEMU `-kernel` 直载） |
| 目标架构 | x86_64（当前）；ARM64 后续接入 |
| 内核入口 | `_start`（32 位）→ 长模式（64 位）→ `hal_boot_init` → `kernel_main` |

## 目录结构

```
.
├── include/
│   ├── multiboot2.h        # Multiboot2 规范结构定义
│   └── hal/arch.h          # ArchOps 抽象接口（对齐 HAL-Interface-Spec）
├── arch/x86_64/
│   ├── boot.S              # 启动汇编：Multiboot2 头、页表、长模式
│   └── linker.ld           # 链接脚本（加载 1 MiB，高半区虚拟映射）
├── hal/x86_64/
│   └── serial.c            # COM1 串口驱动 + hal_boot_init
├── src/
│   └── main.c              # kernel_main 内核主入口（阶段 0 死循环）
├── scripts/run_qemu.sh     # QEMU 启动脚本
└── Makefile                # 构建系统
```

## 工具链安装（Windows）

本机尚未安装工具链，需先完成以下安装：

### 1. GCC 交叉编译器（x86_64-elf）

**方式 A（推荐，预编译）**：从 <https://github.com/arch-os/manifest> 或 <https://github.com/ethandennis/x86_64-elf-toolchain> 获取 `x86_64-elf` 工具链，解压后将 `bin` 目录加入 `PATH`。

**方式 B（WSL/MSYS2）**：
```bash
# MSYS2
pacman -S mingw-w64-x86_64-gcc   # 或自建交叉工具链
```

### 2. QEMU

从 <https://www.qemu.org/download/> 下载 Windows 安装包，安装后将 QEMU 目录加入 `PATH`。

安装后验证：
```bash
x86_64-elf-gcc --version
qemu-system-x86_64 --version
```

## 构建与运行

```bash
make          # 编译内核 → build/kernel.bin
make run      # QEMU 启动验证
make clean    # 清理
```

若 `x86_64-elf-gcc` 不在 PATH 或使用其他命名，可覆盖：
```bash
make CC=/path/to/x86_64-elf-gcc LD=... OBJCOPY=...
```

预期启动输出：
```
=============================================
  RT-uK real-time microkernel (stage 0)
  target: x86_64
=============================================
[boot] multiboot2 OK, info=0x...
[kernel] entering idle loop
```

## GitHub Actions 云端编译（免本机工具链）

本仓库已配置 `.github/workflows/build.yml`，`git push` 到 `main` 后自动在云端完成：安装 `x86_64-elf` 工具链 → `make` 编译 → QEMU headless 启动验证 → 上传产物。

云端会产出两个 artifact：

| artifact | 内容 |
|---|---|
| `kernel-binary` | `build/kernel.bin`、`build/kernel.elf` |
| `boot-log` | `build/boot.log`（内核串口启动日志） |

在仓库 Actions 页面查看运行结果与下载产物；启动是否成功看 `boot-log` 里是否打印 `[kernel] entering idle loop`。

构建状态徽章（替换 `wenping29` 为你的用户名）：

```
![build](https://github.com/wenping29/OS/actions/workflows/build.yml/badge.svg)
```

> 注：云端能完成「编译 + 验证能启动」，但无法实时交互看串口。若要本机实时调试串口，仍需装 QEMU 后 `make run`。

## 阶段 0 范围与后续

**已实现**：Multiboot2 启动、4 级页表 + 长模式、COM1 串口控制台、ArchOps 接口定义。

**未实现（后续阶段）**：
- 物理内存探测与 Untyped 能力、物理分区（实时/兼容/AI/保留）
- 中断（APIC/IOAPIC）与线程化 IRQ
- 时钟（单调时钟、截止时间）
- 上下文切换与 RT-μK 调度器
- IPC / 能力系统
- ARM64 HAL
- IOMMU（VT-d / SMMUv3）

## 关键设计约束（务必遵守）

1. 架构相关代码只进 `hal/<arch>/` 与 `arch/<arch>/`；上层内核不得出现 `#ifdef __x86_64__` 等架构条件编译。
2. HAL 只实现机制，不实现策略。
3. 某架构无法实现的原语在链接阶段失败，而非运行时未定义行为。
4. 内核运行时不动态分配；对象由 Untyped 显式雕刻创建。
