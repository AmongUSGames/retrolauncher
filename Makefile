# Retro Launcher - build with devkitPro (devkitARM + libctru + citro2d/citro3d).
ifeq ($(strip $(DEVKITARM)),)
$(error Please set DEVKITARM, e.g. export DEVKITARM=/opt/devkitpro/devkitARM)
endif
ifeq ($(strip $(DEVKITPRO)),)
$(error Please set DEVKITPRO, e.g. export DEVKITPRO=/opt/devkitpro)
endif

TARGET      := retrolauncher
APP_TITLE   := Retro Launcher
APP_DESC    := Starts your retro games in RetroArch cores
APP_AUTHOR  := Retro Launcher

CC          := $(DEVKITARM)/bin/arm-none-eabi-gcc
CTRULIB     := $(DEVKITPRO)/libctru
PORTLIBS    := $(DEVKITPRO)/portlibs/3ds
TOOLS       := $(DEVKITPRO)/tools/bin

ARCH        := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS      := -std=gnu11 -g -Wall -O2 -mword-relocations -ffunction-sections -fno-strict-aliasing $(ARCH) \
               -D__3DS__ -DARM11 -I$(CTRULIB)/include -I$(PORTLIBS)/include
LDFLAGS     := -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -L$(CTRULIB)/lib -L$(PORTLIBS)/lib
LIBS        := -lcitro2d -lcitro3d -lctru -lm

SRC         := $(wildcard source/*.c)
OBJ         := $(SRC:source/%.c=build/%.o)
ICON        := icon.png

.PHONY: all clean
all: $(TARGET).3dsx

build/%.o: source/%.c | build
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

build:
	mkdir -p build

$(TARGET).elf: $(OBJ)
	$(CC) $(LDFLAGS) $^ $(LIBS) -o $@

$(TARGET).smdh: $(ICON)
	$(TOOLS)/smdhtool --create "$(APP_TITLE)" "$(APP_DESC)" "$(APP_AUTHOR)" $(ICON) $@

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
	$(TOOLS)/3dsxtool $< $@ --smdh=$(TARGET).smdh

clean:
	rm -rf build $(TARGET).elf $(TARGET).smdh $(TARGET).3dsx

-include $(OBJ:.o=.d)
