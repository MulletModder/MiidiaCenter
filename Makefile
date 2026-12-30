# Mii-dia Center - devkitARM build. Libraries (FFmpeg, MuPDF, libwebp) are built by tools/build_libs.sh into $(W).
ifeq ($(strip $(DEVKITARM)),)
$(error set DEVKITARM)
endif
include $(DEVKITARM)/3ds_rules
W ?= /w
O := build
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -O2 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation -Wno-unused-function -mword-relocations -ffunction-sections -fdata-sections -ffast-math $(ARCH) -D__3DS__ -D_GNU_SOURCE \
 -Isource -I$(O) -I$(CTRULIB)/include -I$(PORTLIBS)/include -I$(W)/ff3b/out/include -I$(W)/src/mu3/include -I$(W)/src/libwebp-1.5.0/src
LIBS := -L$(W)/ff3b/out/lib -lavformat -lavcodec -lavutil $(W)/src/mu3/build/release/libmupdf.a $(W)/src/mu3/build/release/libmupdf-third.a $(W)/src/libwebp-1.5.0/o3/libwebpdec.a -L$(PORTLIBS)/lib -ljpeg -lpng -lz -L$(CTRULIB)/lib -lcitro3d -lctru -lm
OBJS := $(patsubst source/%.c,$(O)/%.o,$(wildcard source/*.c)) $(O)/vshader.shbin.o
all: MiidiaCenter.3dsx
$(O)/vshader.shbin: source/vshader.v.pica
	@mkdir -p $(O)
	picasso -o $@ $<
$(O)/vshader.shbin.o: $(O)/vshader.shbin
	cd $(O) && bin2s vshader.shbin > vs.s && $(CC) $(ARCH) -c vs.s -o vshader.shbin.o
	printf 'extern const u8 vshader_shbin[];\nextern const u8 vshader_shbin_end[];\n#define vshader_shbin_size ((u32)(vshader_shbin_end-vshader_shbin))\n' > $(O)/vshader_shbin.h
$(O)/%.o: source/%.c source/app.h $(O)/vshader.shbin.o
	$(CC) $(CFLAGS) -c $< -o $@
MiidiaCenter.elf: $(OBJS)
	$(CXX) -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -Wl,-Map,$(O)/app.map $(OBJS) $(LIBS) -o $@
MiidiaCenter.smdh: cia/icon48.png
	smdhtool --create "Mii-dia Center" "Books, comics, films and music in a revolving room" "MulletModder" $< $@
MiidiaCenter.3dsx: MiidiaCenter.elf MiidiaCenter.smdh $(shell find romfs -type f | sed 's/ /\\ /g')
	3dsxtool MiidiaCenter.elf $@ --smdh=MiidiaCenter.smdh --romfs=romfs
