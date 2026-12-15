RETRO68?=/home/dolbeau/Retro68/build/toolchain
AS=${RETRO68}/bin/m68k-apple-macos-as
CC=${RETRO68}/bin/m68k-apple-macos-gcc
LD=${RETRO68}/bin/m68k-apple-macos-ld
STRIP=${RETRO68}/bin/m68k-apple-macos-strip
OBJCOPY=${RETRO68}/bin/m68k-apple-macos-objcopy
HOSTCC=gcc
HOSTCFLAGS=-O2

ARCHFLAGS=-march=68020 -mcpu=68020
CFLAGS=-O2 -mpcrel
FEATURES=

#TARGET=NUBUSFPGA
#
#ifeq (${TARGET},NUBUSFPGA)
#	FEATURES+=-DNUBUSFPGA -DENABLE_RAMDSK -DENABLE_HDMIAUDIO # -DENABLE_SDCARD
#endif
#ifeq (${TARGET},IISIFPGA)
#	FEATURES+=-DIISIFPGA -DENABLE_HDMIAUDIO
#endif
#ifeq (${TARGET},QUADRAFPGA)
#	FEATURES+=-DQUADRAFPGA -DENABLE_HDMIAUDIO
#endif

include ../../decl_rom_config.mak

CFLAGS+=${FEATURES}
HOSTCFLAGS+=${FEATURES}
# the assembler doesn't see -D: mirror the optional features it needs as symbols
ASFEATURES=$(if $(findstring -DENABLE_SDCARD,${FEATURES}),--defsym ENABLE_SDCARD=1)

NS816DECLROMDIR=./ns816-declrom
# plain C equivalent of ${NS816DECLROMDIR}/nubus_checksum (no C++/Abseil/gflags/glog needed)
DECLROM_CHECKSUM=./declrom_checksum
PROCESS_ROM=${NS816DECLROMDIR}/process_rom

APPLEINCS=${NS816DECLROMDIR}/atrap.inc ${NS816DECLROMDIR}/declrom.inc ${NS816DECLROMDIR}/globals.inc

#HRES=1920
#VRES=1080
QEMU=no
ifeq ($(QEMU),yes)
	CFLAGS+=-DQEMU
endif

CSRC_VIDEO=NuBusFPGADrvr_OpenClose.c NuBusFPGADrvr_Ctrl.c NuBusFPGADrvr_Status.c NuBusFPGAPrimaryInit_Primary.c NuBusFPGAPrimaryInit_RamInit.c NuBusFPGASecondaryInit_Secondary.c
CSRC_RAMDSK=NuBusFPGARAMDskDrvr_OpenClose.c NuBusFPGARAMDskDrvr_Ctrl.c NuBusFPGARAMDskDrvr_Prime.c NuBusFPGARAMDskDrvr_Status.c myrle.c
CSRC_SDCARD=NuBusFPGASDCardDrvr_OpenClose.c NuBusFPGASDCardDrvr_Ctrl.c NuBusFPGASDCardDrvr_Prime.c NuBusFPGASDCardDrvr_Status.c
CSRC=${CSRC_VIDEO} ${CSRC_RAMDSK} ${CSRC_SDCARD}
CSRC_ASM=${CSRC:.c=.s}

GEN_ASM=VidRomDef.s VidRomDir.s VidRomName.s VidRomRes.s VidRomRsrcDir.s

all: vid_decl_rom.bin

gen_mode: gen_mode.c
	$(HOSTCC) -Wall ${HOSTCFLAGS} $^ -o $@

${GEN_ASM}: gen_mode
	./gen_mode ${HRES} ${VRES}

$(DECLROM_CHECKSUM): declrom_checksum.c
	$(HOSTCC) -Wall -O2 $< -o $@

vid_decl_rom.o: vid_decl_rom.s NuBusFPGADrvr.s NuBusFPGARAMDskDrvr.s ${APPLEINCS} DepVideo.inc ${GEN_ASM} goblin_param.inc
	rm -f res.inc
	/bin/echo -e "HRES=${HRES}\nVRES=${VRES}\n" | tee res.inc
	${AS} ${ARCHFLAGS} ${ASFEATURES} -I${NS816DECLROMDIR} $< -o $@ -a > vid_decl_rom.l

myrle.o: myrle.c
	${CC} ${ARCHFLAGS} ${CFLAGS} $< -c -o $@ -DSKIP_MAIN

dump_cpr.s: dump_cpr.c
	${CC} ${ARCHFLAGS} ${CFLAGS} $< -S -o $@ -DSKIP_MAIN
	sed -i -e 's/^\([^a-zA-Z0-9_]*\.globl.*\)/# --- \1/' $@
	sed -i -e 's/\.\(L[0-9][0-9]*\)/.dump_cpr_\1/g' $@

%.o: %.c NuBusFPGADrvr.h
	${CC} ${CFLAGS} $< -c -o $@ -DHRES=${HRES} -DVRES=${VRES}

vid_decl_rom.elf: linker.ld vid_decl_rom.o ${CSRC:.c=.o} # linker script must be first
	${LD} -o $@ -T $^

vid_decl_rom.raw: vid_decl_rom.elf
	${OBJCOPY} $^ $@ --input-target=elf32-m68k --output-target=binary

vid_decl_rom.bin: vid_decl_rom.raw $(DECLROM_CHECKSUM)
	${DECLROM_CHECKSUM} --input_file $< --output_file $@ --output_size 32768
	dd if=dump.cpr of=vid_decl_rom.bin bs=1 conv=notrunc

goblin_param.inc: ../../csr.csv
	./gen_goblin_audio_param.sh

clean:
	rm -f res.inc ${CSRC_ASM} *.o vid_decl_rom.srec vid_decl_rom.raw vid_decl_rom.dir vid_decl_rom.l VidRom*.s gen_mode goblin_param.inc declrom_checksum

append_romdir: append_romdir.c
	${HOSTCC} $< -o $@
