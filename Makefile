DISC ?= 1
TARGET = funkin_disc$(DISC)
BINDIR ?= bin/
OBJDIR ?= build/disc$(DISC)
TYPE = ps-exe
TLOAD_ADDR ?= 0x80010000
RAM_ORIGIN ?= 0x80010000
# Main RAM available after the PS-X EXE load address (0x80010000..0x80200000).
# The linker reserves STACK_SIZE below STACK_ADDR before exposing the heap.
RAM_LENGTH ?= 0x1A0000
STACK_SIZE ?= 0x400 
GFX_OTLEN ?= 6
GFX_PRIBUFF_LEN ?= 16384 # Keep the 32 KiB primitive buffer
USE_LIBSND ?= 0
# Maximum RAM/perf default: memcard libraries consume RAM/code. Set USE_MEMCARD=1 only if this disc needs saving.
USE_MEMCARD ?= 1
BUILD ?= Release
OPTIMIZE_HOT ?= 1
USE_LTO ?= true

# Hot gameplay/render code: size-optimized (-Os) to preserve RAM heap,
# while src/gfx.c (LZ4 decompressor) receives -O2 separately for max speed.
HOT_CFLAGS ?= -Os -fomit-frame-pointer -fno-common -fno-builtin -fno-strict-aliasing -fno-unwind-tables -fno-asynchronous-unwind-tables -fmerge-all-constants -fipa-icf

ifeq ($(BUILD),Debug)
ENABLE_DEBUG ?= 1
else
ENABLE_DEBUG ?= 0
endif

# Real hardware defaults: keep debug/printf/debug movement compiled out unless explicitly enabled.
VOLTEX_ENABLE_DEBUG ?= 0

# Fix 1: Enable SMALL_BUILD across ALL discs so unused stages/characters are stripped on every disc.
SMALL_BUILD ?= 1
STACK_ADDR ?= 0x801FFFF0
# Fail the link unless the allocator receives at least this full usable span.
# All discs must stay above 0x1B0000 (disc 2 was stuck at ~0x1A07F0).
MIN_HEAP_SIZE ?= 0x1A0000

SRCS = src/main.c \
       src/mutil.c \
       src/random.c \
       src/archive.c \
       src/font.c \
       src/trans.c \
       src/loadscr.c \
       src/menu.c \
       src/stage.c \
	   src/stage_enhanced_draw.c \
       src/songswap.c \
       src/event.c \
       src/events.c \
       src/debug.c \
       src/save.c \
       src/psx.c \
       src/disc_swap_disc$(DISC).c \
       src/str.c \
       src/io.c \
       src/gfx.c \
       src/audio.c \
        src/pad.c \
        src/timer.c \
        src/tween.c \
        src/note_def.c \
        src/modchart.c \
		src/mechanics.c \
        src/stage/dummy.c \
       src/stage/bvoid.c \
       src/stage/week1.c \
       src/stage/week2.c \
       src/stage/week3.c \
       src/stage/trio.c \
	   src/stage/stars.c \
	   src/stage/hill.c \
       src/stage/kitchen.c \
       src/animation.c \
       src/character.c \
       src/character/bf.c \
       src/character/3dbf.c \
	   src/character/gabf.c \
       src/character/speaker.c \
       src/character/dad.c \
       src/character/spook.c \
       src/character/pico.c \
       src/character/monster.c \
       src/character/gf.c \
       src/character/exep3.c \
       src/character/ultram.c \
	   src/character/ticking.c \
	   src/character/javier.c \
       src/character/apple.c \
	   src/character/marvin.c \
       src/character/orange.c \
       src/character/jerry.c \
       src/character/logan.c \
       src/character/abot_speaker.c \
       src/character/menuo.c \
       src/character/menup.c \
       src/character/menugf.c \
       src/object.c \
       src/object/combo.c \
       src/object/splash.c \
       src/pause.c \
       src/psn00b/vlc.c \
       src/psn00b/vlc2.s \
       mips/common/crt0/crt0.s 

# Small-build include lists: files always included plus per-disc used extras
EVERYWHERE_LIST = \
       src/main.c \
       src/mutil.c \
       src/random.c \
       src/archive.c \
       src/font.c \
       src/trans.c \
       src/loadscr.c \
       src/stage.c \
	   src/stage_enhanced_draw.c \
       src/songswap.c \
       src/event.c \
       src/events.c \
       src/debug.c \
       src/save.c \
       src/psx.c \
       src/str.c \
       src/io.c \
       src/gfx.c \
       src/audio.c \
        src/pad.c \
        src/timer.c \
        src/tween.c \
        src/note_def.c \
        src/modchart.c \
		src/mechanics.c \
        src/animation.c \
       src/character.c \
       src/object.c \
       src/object/combo.c \
       src/object/splash.c \
       src/pause.c \
       src/psn00b/vlc.c \
       src/psn00b/vlc2.s \
       mips/common/crt0/crt0.s \
       src/disc_swap_disc$(DISC).c

# Disc1 extras (used on disc1)
DISC1_INCLUDE = \
       src/menu.c \
       src/stage/dummy.c \
       src/stage/bvoid.c \
       src/stage/week1.c \
       src/character/bf.c \
       src/character/speaker.c \
       src/character/dad.c \
       src/character/gf.c \
       src/character/menuo.c \
       src/character/menup.c \
       src/character/menugf.c \
       src/character/spook.c \
       src/character/pico.c \
       src/character/monster.c \
       src/stage/week2.c \
       src/stage/week3.c

# Disc2 extras (used on disc2: Dummy + Trio only; week1/stars unused so they
# are left out and the linker drops those objects - this is what keeps the
# disc-2 heap above 0x1B0000)
DISC2_INCLUDE = \
       src/menu.c \
       src/stage/dummy.c \
       src/stage/bvoid.c \
       src/character/bf.c \
	   src/character/3dbf.c \
	   src/character/gabf.c \
       src/character/speaker.c \
       src/character/dad.c \
       src/character/gf.c \
       src/character/menuo.c \
       src/character/menup.c \
       src/character/menugf.c \
       src/character/exep3.c \
       src/character/ultram.c \
	   src/character/ticking.c \
       src/stage/trio.c \
       src/stage/stars.c

# Disc3 extras (used on disc3: Dummy only; week1/3dbf unused)
DISC3_INCLUDE = \
       src/menu.c \
	   src/stage/week1.c \
       src/stage/dummy.c \
       src/stage/bvoid.c \
	   src/stage/hill.c \
       src/character/bf.c \
	   src/character/gabf.c \
       src/character/speaker.c \
       src/character/dad.c \
	   src/character/javier.c \
       src/character/gf.c \
       src/character/menuo.c \
       src/character/menup.c \
       src/character/menugf.c

# Disc4 extras (used on disc4)
DISC4_INCLUDE = \
       src/menu.c \
       src/stage/dummy.c \
       src/stage/bvoid.c \
       src/stage/week1.c \
       src/character/bf.c \
       src/character/speaker.c \
       src/character/dad.c \
       src/character/gf.c \
       src/character/menuo.c \
       src/character/menup.c \
       src/character/menugf.c \
       src/character/apple.c \
	   src/character/marvin.c \
       src/character/orange.c \
       src/character/jerry.c \
       src/character/logan.c \
       src/stage/kitchen.c

# Per-disc filtering: each disc keeps EVERYWHERE plus only its own extras.
ifeq ($(SMALL_BUILD),1)
ifeq ($(DISC),1)
SRCS := $(filter $(EVERYWHERE_LIST) $(DISC1_INCLUDE), $(SRCS))
else ifeq ($(DISC),2)
SRCS := $(filter $(EVERYWHERE_LIST) $(DISC2_INCLUDE), $(SRCS))
else ifeq ($(DISC),3)
SRCS := $(filter $(EVERYWHERE_LIST) $(DISC3_INCLUDE), $(SRCS))
else ifeq ($(DISC),4)
SRCS := $(filter $(EVERYWHERE_LIST) $(DISC4_INCLUDE), $(SRCS))
endif
endif
ifneq ($(ENABLE_DEBUG),1)
SRCS := $(filter-out src/debug.c,$(SRCS))
endif

# Force GNU99: the psyq headers and this codebase use old-style `()` decls
# which GCC 15's default C23 mode reads as `(void)` (breaks strlen, chart
# constructors, etc.). GNU99 restores the historic semantics.
CPPFLAGS += -std=gnu99 -Wall -Wextra -pedantic -mno-check-zero-division -DDISC$(DISC)_ONLY
CPPFLAGS += -DNDEBUG -DVOLTEX_ENABLE_DEBUG=$(VOLTEX_ENABLE_DEBUG)
CPPFLAGS += -DGFX_OTLEN_DEFAULT=$(GFX_OTLEN) -DGFX_PRIBUFF_LEN_DEFAULT=$(GFX_PRIBUFF_LEN)
ifeq ($(USE_LIBSND),1)
CPPFLAGS += -DUSE_LIBSND
endif
ifeq ($(USE_MEMCARD),1)
CPPFLAGS += -DUSE_MEMCARD
endif
ifeq ($(ENABLE_DEBUG),1)
CPPFLAGS += -DENABLE_DEBUG
else
# Optimize for size by default.
CFLAGS += -Os -fomit-frame-pointer -fno-common -fno-builtin -fno-strict-aliasing -fno-unwind-tables -fno-asynchronous-unwind-tables -fmerge-all-constants -fipa-icf -ffunction-sections -fdata-sections
endif
LDFLAGS += -Wl,--defsym=TLOAD_ADDR=$(TLOAD_ADDR) -Wl,--defsym=RAM_ORIGIN=$(RAM_ORIGIN) -Wl,--defsym=RAM_LENGTH=$(RAM_LENGTH) -Wl,--defsym=STACK_ADDR=$(STACK_ADDR) -Wl,--defsym=__stack_size=$(STACK_SIZE) -Wl,--defsym=MIN_HEAP_SIZE=$(MIN_HEAP_SIZE)
LDFLAGS += -Wl,--start-group
# TODO: remove unused libraries
LDFLAGS += -lapi
LDFLAGS += -lc
LDFLAGS += -lc2
LDFLAGS += -lcd
#LDFLAGS += -lcomb
LDFLAGS += -lds
LDFLAGS += -letc
LDFLAGS += -lgpu
LDFLAGS += -lgcc
#LDFLAGS += -lgs
#LDFLAGS += -lgte
#LDFLAGS += -lgun
#LDFLAGS += -lhmd
#LDFLAGS += -lmath
#LDFLAGS += -lmcx
# Link optional PSX libraries required by some features
LDFLAGS += -lpad
ifeq ($(USE_MEMCARD),1)
LDFLAGS += -lcard
LDFLAGS += -lmcrd
endif
LDFLAGS += -lpress
#LDFLAGS += -lsio
LDFLAGS += -lspu
#LDFLAGS += -ltap
ifeq ($(USE_LIBSND),1)
LDFLAGS += -lsnd
endif
ifeq ($(USE_LTO),true)
LDFLAGS += -flto
endif
LDFLAGS += -Wl,--gc-sections -Wl,--end-group -s

ifeq ($(OPTIMIZE_HOT),1)
# Fix 3: Apply -Os HOT_CFLAGS to gameplay/render files to prevent -O2 code bloat,
# and give -O2 strictly to src/gfx.c so LZ4 decompression stays at max speed.
HOT_SRCS = src/stage.c src/stage_enhanced_draw.c src/character.c src/animation.c src/modchart.c src/note_def.c src/timer.c src/pad.c src/object.c src/object/combo.c src/object/splash.c src/mutil.c src/menu.c src/trans.c src/tween.c
HOT_OBJECTS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(basename $(HOT_SRCS))))

$(HOT_OBJECTS): CFLAGS += $(HOT_CFLAGS)
$(OBJDIR)/src/gfx.o: CFLAGS += $(HOT_CFLAGS) -O2
endif

include mips/common.mk

# Stage texture archives.  Keep the TIMs as individual build inputs so a
# changed texture rebuilds only the affected archive.
iso/stages/week1/back.arc: iso/stages/week1/back0.tim iso/stages/week1/back1.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/week2/back.arc: iso/stages/week2/back0.tim iso/stages/week2/back1.tim iso/stages/week2/back2.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/week3/back.arc: iso/stages/week3/back0.tim iso/stages/week3/back1.tim iso/stages/week3/back2.tim iso/stages/week3/back3.tim iso/stages/week3/back4.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/trio/back.arc: $(addprefix iso/stages/trio/,$(addsuffix .tim,back0 back1 back2 back3 back4 back5 back6 back7 back8 back9 back10))
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/kitchen/back.arc: iso/stages/kitchen/back0.tim iso/stages/kitchen/back1.tim iso/stages/kitchen/bg0.tim iso/stages/kitchen/bg1.tim iso/stages/kitchen/bg2.tim iso/stages/kitchen/cut0.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/kitchen/handa.arc: iso/stages/kitchen/handa.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/kitchen/handb.arc: iso/stages/kitchen/handb.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/kitchen/handc.arc: iso/stages/kitchen/handc.tim
	tools/funkinarcpak/funkinarcpak.exe $@ $^

# Stars' four acts are generated from their complete TIM directories.
iso/stages/stars/act1.arc: $(wildcard iso/stages/stars/act1/*.tim)
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/stars/act2.arc: $(wildcard iso/stages/stars/act2/*.tim)
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/stars/act3.arc: $(wildcard iso/stages/stars/act3/*.tim)
	tools/funkinarcpak/funkinarcpak.exe $@ $^

iso/stages/stars/act4.arc: $(wildcard iso/stages/stars/act4/*.tim)
	tools/funkinarcpak/funkinarcpak.exe $@ $^

