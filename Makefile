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

NAME := Nagare3DS

BUILD_DIR := build
OUTPUT_DIR := output
INCLUDE_DIRS := include
SOURCE_DIRS := source

EXTRA_OUTPUT_FILES :=

LIBRARY_DIRS := $(DEVKITPRO)/libctru $(DEVKITPRO)/portlibs/armv6k $(DEVKITPRO)/portlibs/3ds
# Nagare3DS: citro2d/citro3d para la interfaz (deben ir antes de ctru)
LIBRARIES := citro2d citro3d sidplay mpg123 vorbisidec opusfile opus ogg ctru m

BUILD_FLAGS := -Wall -Wextra -I$(DEVKITPRO)/portlibs/armv6k/include/opus -I$(DEVKITPRO)/portlibs/3ds/include/opus -O3 -g3 -ffunction-sections -fdata-sections
# -O0 -g3 -fstack-protector-strong -fsanitize=undefined -fsanitize-trap
RUN_FLAGS :=

# Nagare3DS: la versión se escribe aquí (súbela en cada versión nueva y crea la
# etiqueta vX.Y.Z igual en GitHub). No se lee de git para que los .zip y las
# compilaciones de GitHub Actions salgan con el mismo número.
APP_VERSION := 1.1.0
VERSION_PARTS := $(subst ., ,$(APP_VERSION))

VERSION_MAJOR := $(word 1, $(VERSION_PARTS))
VERSION_MINOR := $(word 2, $(VERSION_PARTS))
VERSION_MICRO := $(word 3, $(VERSION_PARTS))

# 3DS CONFIGURATION #

# Nagare3DS: en el menú HOME se ve como "Nagare". UNIQUE_ID es el mismo que
# usaba ctrflow, así el .cia nuevo reemplaza al viejo en vez de duplicarlo.
TITLE := Nagare
DESCRIPTION := Musica con portadas en 3D (basado en ctrmus)
AUTHOR := Aia, basado en ctrmus de Deltabeard
PRODUCT_CODE := CTR-P-NGRE
UNIQUE_ID := 0xFC0F1

SYSTEM_MODE := 64MB
SYSTEM_MODE_EXT := Legacy
# Nagare3DS: en la New 3DS el .cia arranca ya a 804 MHz con caché L2 (en la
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

# Nagare3DS: "make 3dsx" compila solo el .3dsx (no necesita makerom, bannertool
# ni zip). El resultado queda en output/3ds-arm/3ds/Nagare3DS/Nagare3DS.3dsx
.PHONY: 3dsx
3dsx: $(TARGET_OUTPUT_DIR)/3ds/$(STRIPPED_NAME)/$(STRIPPED_NAME).3dsx
	@echo "Listo: $<"

# Nagare3DS: "make cia" compila el instalable para el menú HOME (necesita
# makerom y bannertool, ver README). Queda en output/3ds-arm/Nagare3DS.cia
.PHONY: cia
cia: $(TARGET_OUTPUT_DIR)/$(STRIPPED_NAME).cia
	@echo "Listo: $<"

