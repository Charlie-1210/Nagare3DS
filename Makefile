# This Makefile is an edited version of the file found here:
# https://github.com/Steveice10/FBI and has been released under MIT Licence as
# follows:
#
# Copyright © 2015 Steveice10
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

# TARGET #

TARGET := 3DS
LIBRARY := 0

ifeq ($(TARGET),3DS)
    ifeq ($(strip $(DEVKITPRO)),)
        $(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>devkitPro")
    endif

    ifeq ($(strip $(DEVKITARM)),)
        $(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
    endif
endif

# COMMON CONFIGURATION #

NAME := ctrflow

BUILD_DIR := build
OUTPUT_DIR := output
INCLUDE_DIRS := include
SOURCE_DIRS := source

EXTRA_OUTPUT_FILES :=

LIBRARY_DIRS := $(DEVKITPRO)/libctru $(DEVKITPRO)/portlibs/armv6k $(DEVKITPRO)/portlibs/3ds
# ctrflow: citro2d/citro3d para la interfaz (deben ir antes de ctru)
LIBRARIES := citro2d citro3d sidplay mpg123 vorbisidec opusfile opus ogg ctru m

BUILD_FLAGS := -Wall -Wextra -I$(DEVKITPRO)/portlibs/armv6k/include/opus -I$(DEVKITPRO)/portlibs/3ds/include/opus -O3 -g3 -ffunction-sections -fdata-sections
# -O0 -g3 -fstack-protector-strong -fsanitize=undefined -fsanitize-trap
RUN_FLAGS :=

# ctrflow: si no hay etiquetas de git (p. ej. bajaste un .zip), usa 1.0.0
VERSION_PARTS := $(subst ., ,$(shell git describe --tags --abbrev=0 2>/dev/null | sed 's/^v//' || true))
ifeq ($(words $(VERSION_PARTS)),0)
    VERSION_PARTS := 1 0 0
endif

VERSION_MAJOR := $(word 1, $(VERSION_PARTS))
VERSION_MINOR := $(word 2, $(VERSION_PARTS))
VERSION_MICRO := $(word 3, $(VERSION_PARTS))

# 3DS CONFIGURATION #

TITLE := $(NAME)
DESCRIPTION := Musica con Cover Flow (fork de ctrmus)
AUTHOR := Aia, basado en ctrmus de Deltabeard
PRODUCT_CODE := CTR-P-CFLW
UNIQUE_ID := 0xFC0F1

SYSTEM_MODE := 64MB
SYSTEM_MODE_EXT := Legacy
# ctrflow: en la New 3DS el .cia arranca ya a 804 MHz con caché L2 (en la
# Old 3DS se ignora). El .3dsx lo pide al iniciar con osSetSpeedupEnable.
CPU_SPEED := 804MHz
ENABLE_L2_CACHE := true

ICON_FLAGS := --flags visible,ratingrequired,recordusage --cero 153 --esrb 153 --usk 153 --pegigen 153 --pegiptr 153 --pegibbfc 153 --cob 153 --grb 153 --cgsrr 153

ROMFS_DIR := romfs
BANNER_AUDIO := meta/audio.wav
BANNER_IMAGE := meta/banner.png
ICON := meta/icon.png

# INTERNAL #

include buildtools/make_base

# ctrflow: "make 3dsx" compila solo el .3dsx (no necesita makerom, bannertool
# ni zip). El resultado queda en output/3ds-arm/3ds/ctrflow/ctrflow.3dsx
.PHONY: 3dsx
3dsx: $(TARGET_OUTPUT_DIR)/3ds/$(STRIPPED_NAME)/$(STRIPPED_NAME).3dsx
	@echo "Listo: $<"

# ctrflow: "make cia" compila el instalable para el menú HOME (necesita
# makerom y bannertool, ver README). Queda en output/3ds-arm/ctrflow.cia
.PHONY: cia
cia: $(TARGET_OUTPUT_DIR)/$(STRIPPED_NAME).cia
	@echo "Listo: $<"

