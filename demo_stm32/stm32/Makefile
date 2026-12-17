# Build firmware bằng dòng lệnh (song song với STM32CubeIDE): make        -> build/demo_stm32.elf/.bin
#                                                               make test   -> test trên PC (gcc)
# Cờ giống project CubeIDE nhưng -O2 (kế hoạch task S5: khoảng nghỉ giữa hai khung SPI nhỏ).
PREFIX ?= arm-none-eabi-
CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
SIZE    = $(PREFIX)size
BUILD   = build
TARGET  = $(BUILD)/demo_stm32

SRCS = $(wildcard Core/Src/*.c) $(wildcard USB_DEVICE/App/*.c) $(wildcard USB_DEVICE/Target/*.c) \
       $(wildcard Middlewares/ST/STM32_USB_Device_Library/Core/Src/*.c) \
       $(wildcard Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Src/*.c) \
       $(wildcard Drivers/STM32F1xx_HAL_Driver/Src/*.c)
ASMS = Core/Startup/startup_stm32f103c8tx.s
INCS = -ICore/Inc -IUSB_DEVICE/App -IUSB_DEVICE/Target \
       -IDrivers/STM32F1xx_HAL_Driver/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
       -IMiddlewares/ST/STM32_USB_Device_Library/Core/Inc -IMiddlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc \
       -IDrivers/CMSIS/Device/ST/STM32F1xx/Include -IDrivers/CMSIS/Include
MCU    = -mcpu=cortex-m3 -mthumb -mfloat-abi=soft
CFLAGS = $(MCU) -std=gnu11 -O2 -g3 -Wall -ffunction-sections -fdata-sections \
         -DUSE_HAL_DRIVER -DSTM32F103xB $(INCS) -MMD -MP
LDFLAGS = $(MCU) -TSTM32F103C8TX_FLASH.ld --specs=nano.specs --specs=nosys.specs \
          -Wl,--gc-sections -Wl,-Map=$(TARGET).map

OBJS = $(addprefix $(BUILD)/,$(SRCS:.c=.o) $(ASMS:.s=.o))

all: $(TARGET).bin

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@
	$(SIZE) $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(MCU) -x assembler-with-cpp -c $< -o $@

test:
	cd Core && gcc -Wall -Wextra -I Inc test/test_host.c Src/link.c Src/sched.c -o t && ./t

clean:
	rm -rf $(BUILD) Core/t Core/t.exe

-include $(OBJS:.o=.d)
.PHONY: all test clean
