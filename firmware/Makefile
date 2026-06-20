# ============================================================
#  医用血压自测系统 - ARM GCC Makefile
#  MCU: STM32F103C8T6 (Cortex-M3, 64KB Flash, 20KB RAM)
# ============================================================

# 工具链设置 (需要安装 arm-none-eabi-gcc)
PREFIX  = arm-none-eabi-
CC      = $(PREFIX)gcc
AS      = $(PREFIX)as
LD      = $(PREFIX)ld
OBJCOPY = $(PREFIX)objcopy
OBJDUMP = $(PREFIX)objdump
SIZE    = $(PREFIX)size
GDB     = $(PREFIX)gdb

# 项目设置
TARGET  = bp_monitor
BUILD   = build
SRC_DIR = src

# 源文件
C_SOURCES = \
    $(SRC_DIR)/main.c \
    $(SRC_DIR)/sensor.c \
    $(SRC_DIR)/signal_filter.c \
    $(SRC_DIR)/bp_algorithm.c \
    $(SRC_DIR)/display.c

# 启动文件 (需要根据实际使用的启动文件修改)
# 如果使用 STM32 标准启动文件, 需要放在 startup/ 目录
S_SOURCES =

# 编译选项
CFLAGS  = -mcpu=cortex-m3 -mthumb
CFLAGS += -std=c99 -Wall -Wextra -Werror
CFLAGS += -O2 -ffunction-sections -fdata-sections
CFLAGS += -fno-common
CFLAGS += -I$(SRC_DIR)
CFLAGS += -DSTM32F103xB

# 链接选项
LDFLAGS  = -mcpu=cortex-m3 -mthumb
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Wl,-Map=$(BUILD)/$(TARGET).map
LDFLAGS += --specs=nosys.specs
LDFLAGS += -lm

# 调试版本选项
ifdef DEBUG
CFLAGS += -g3 -O0 -DDEBUG
endif

# 对象文件
OBJECTS = $(addprefix $(BUILD)/,$(notdir $(C_SOURCES:.c=.o)))
OBJECTS += $(addprefix $(BUILD)/,$(notdir $(S_SOURCES:.s=.o)))

# 链接脚本 (需要根据实际芯片型号选择)
# STM32F103C8T6: 64KB Flash @ 0x08000000, 20KB RAM @ 0x20000000
LDSCRIPT = stm32f103c8.ld

# ============================================================
#  构建规则
# ============================================================

.PHONY: all clean flash size

all: $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin size

# 创建构建目录
$(BUILD):
	mkdir -p $(BUILD)

# 编译 C 源文件
$(BUILD)/%.o: $(SRC_DIR)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# 编译汇编文件
$(BUILD)/%.o: $(SRC_DIR)/%.s | $(BUILD)
	$(AS) -mcpu=cortex-m3 -mthumb $< -o $@

# 链接 ELF 文件
$(BUILD)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

# 生成 HEX 文件 (用于烧录)
$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

# 生成 BIN 文件 (用于烧录)
$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

# 生成反汇编 (调试用)
$(BUILD)/$(TARGET).dis: $(BUILD)/$(TARGET).elf
	$(OBJDUMP) -d -S $< > $@

# 显示固件大小
size: $(BUILD)/$(TARGET).elf
	@echo "============ Firmware Size ============"
	$(SIZE) $<
	@echo "======================================="

# 烧录 (使用 ST-Link 和 st-flash)
flash: $(BUILD)/$(TARGET).bin
	st-flash write $< 0x08000000

# 使用 OpenOCD 烧录
flash-ocd: $(BUILD)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
		-c "program $< verify reset exit"

# 清理
clean:
	rm -rf $(BUILD)

# 调试 (使用 GDB + OpenOCD)
debug: $(BUILD)/$(TARGET).elf
	$(GDB) $< -ex "target remote :3333" -ex "monitor reset halt" -ex "load"

# 依赖关系自动生成
-include $(OBJECTS:.o=.d)
