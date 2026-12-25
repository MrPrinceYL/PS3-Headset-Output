# HeadsetRGB (PSL1GHT). In WSL: export PS3DEV=/usr/local/ps3dev PSL1GHT=$PS3DEV; make pkg
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif
include $(PSL1GHT)/ppu_rules

TARGET    := HeadsetRGB
BUILD     := build
TITLE     := HeadsetRGB
APPID     := HSETRGB00
CONTENTID := UP0001-$(APPID)_00-0000000000000000
SFOXML    := $(CURDIR)/sfo.xml
ICON0     := $(CURDIR)/ICON0.PNG
PKGFILES  := $(CURDIR)/build/files

CFLAGS    = -O2 -Wall -Wextra -mcpu=cell $(MACHDEP) $(INCLUDE)
ASFLAGS   = $(MACHDEP) $(INCLUDE) -Wa,-I$(VPATH)
LDFLAGS   = $(MACHDEP) -Wl,-Map,$(notdir $@).map
LIBS      := -laudio -lgcm_sys -lrsx -lsysutil -lio -lnetctl -lnet -lsysmodule -lrt -llv2 -lm

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT   := $(CURDIR)/$(TARGET)
export VPATH    := $(CURDIR)/source
export DEPSDIR  := $(CURDIR)/$(BUILD)
export BUILDDIR := $(CURDIR)/$(BUILD)
export LD       := $(CC)
export OFILES   := main.o ui.o music.o headsets.o font.o
export INCLUDE  := -I$(CURDIR)/source -I$(CURDIR)/../src $(LIBPSL1GHT_INC)
export LIBPATHS := $(LIBPSL1GHT_LIB)

.PHONY: $(BUILD) clean pkg egg

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT)*.pkg

# EGG=1: with the pictures and music of tools/make_egg.py, never for a release
pkg: $(BUILD) $(PKGFILES)/USRDIR/music.wav egg $(OUTPUT).pkg

egg:
	@rm -rf $(PKGFILES)/USRDIR/egg $(BUILD)/pkg $(OUTPUT).pkg   # ppu_rules only adds to build/pkg
	$(if $(EGG),cp -r $(CURDIR)/egg $(PKGFILES)/USRDIR/egg)

$(PKGFILES)/USRDIR/music.wav: music.wav
	@mkdir -p $(dir $@)
	cp $< $@
else
$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)
$(OFILES): $(VPATH)/ui.h $(VPATH)/headsets.h $(VPATH)/music.h $(VPATH)/font.dat $(VPATH)/art.dat $(VPATH)/sounds.dat $(VPATH)/../../src/rgb_file.h
endif
