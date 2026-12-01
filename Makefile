# Makefile — RT-μK 阶段 0 构建系统（x86_64）
#
# 工具链：x86_64-elf-gcc（GCC 交叉编译器），QEMU 用于启动验证。
# 若使用系统 gcc（原生 x86_64），可用 CC ?= gcc 覆盖。
#
# 用法：
#   make            # 编译内核
#   make run        # QEMU 启动验证
#   make clean      # 清理构建产物

ARCH      := x86_64
CC        ?= x86_64-elf-gcc
LD        ?= x86_64-elf-ld
OBJCOPY   ?= x86_64-elf-objcopy
QEMU      ?= qemu-system-x86_64

# 目录
SRC_DIR   := src
HAL_DIR   := hal/$(ARCH)
ARCH_DIR  := arch/$(ARCH)
INC_DIR   := include
BUILD_DIR := build

# freestanding 头文件目录（stddef.h/stdint.h 等），-nostdinc 屏蔽系统路径后仍需
GCCINC    := $(shell $(CC) -print-file-name=include)

# 编译/链接标志
CFLAGS    := -m64 -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
             -ffreestanding -fno-stack-protector -fno-pic -fno-pie \
             -nostdlib -nostdinc -fno-builtin -fno-common \
             -Wall -Wextra -O2 \
             -isystem $(GCCINC) \
             -I$(INC_DIR) -I$(HAL_DIR)

LDFLAGS   := -nostdlib -z max-page-size=0x1000 -T $(ARCH_DIR)/linker.ld

# 源文件
C_SRCS    := $(SRC_DIR)/main.c $(SRC_DIR)/mm.c $(HAL_DIR)/serial.c \
             $(HAL_DIR)/idt.c $(HAL_DIR)/interrupt.c
ASM_SRCS  := $(ARCH_DIR)/boot.S $(ARCH_DIR)/interrupt.S

C_OBJS    := $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SRCS))
ASM_OBJS  := $(patsubst %.S,$(BUILD_DIR)/%.o,$(ASM_SRCS))
OBJS      := $(C_OBJS) $(ASM_OBJS)

TARGET    := $(BUILD_DIR)/kernel.bin

.PHONY: all run clean dirs

all: $(TARGET)

dirs:
	@mkdir -p $(BUILD_DIR)/$(SRC_DIR) $(BUILD_DIR)/$(HAL_DIR) $(BUILD_DIR)/$(ARCH_DIR)

$(BUILD_DIR)/%.o: %.c | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.S | dirs
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(LD) $(LDFLAGS) -o $(BUILD_DIR)/kernel.elf $(OBJS)
	$(OBJCOPY) -O binary $(BUILD_DIR)/kernel.elf $(TARGET)
	@echo "[build] $(TARGET) ready"

run: $(TARGET)
	$(QEMU) -kernel $(TARGET) -serial stdio -m 64M -no-reboot -no-shutdown

# headless 启动验证：无图形、串口输出重定向到文件，超时后自动退出。
# 用于 CI（GitHub Actions）在无终端环境下验证内核能否启动。
qemu-headless: $(TARGET)
	@echo "[verify] headless boot, timeout 5s"
	@rm -f $(BUILD_DIR)/boot.log
	@timeout 5 $(QEMU) -kernel $(TARGET) -display none \
		-serial file:$(BUILD_DIR)/boot.log \
		-m 64M -no-reboot -no-shutdown \
		-d in_asm -D $(BUILD_DIR)/qemu.trace \
		>$(BUILD_DIR)/qemu.stdout 2>$(BUILD_DIR)/qemu.stderr; \
	code=$$?; \
	if [ $$code -eq 124 ]; then \
		echo "[verify] kernel kept running (expected timeout), boot OK"; \
	elif [ $$code -eq 0 ]; then \
		echo "[verify] kernel exited on its own"; \
	else \
		echo "[verify] QEMU error code $$code"; \
	fi
	@echo "---- boot.log ----"
	@cat $(BUILD_DIR)/boot.log || echo "(empty boot.log)"
	@echo "---- boot.log (verbatim) ----" >> $(BUILD_DIR)/boot.log.snapshot
	@cat $(BUILD_DIR)/boot.log >> $(BUILD_DIR)/boot.log.snapshot
	@if [ -n "$$GITHUB_STEP_SUMMARY" ]; then \
		echo '### Kernel boot log' >> $$GITHUB_STEP_SUMMARY; \
		echo '```' >> $$GITHUB_STEP_SUMMARY; \
		cat $(BUILD_DIR)/boot.log >> $$GITHUB_STEP_SUMMARY; \
		echo '```' >> $$GITHUB_STEP_SUMMARY; \
	fi

clean:
	rm -rf $(BUILD_DIR)
