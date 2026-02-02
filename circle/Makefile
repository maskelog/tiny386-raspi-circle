#
# tiny386 Circle bare metal port - Makefile
#
# Build: cd circle && make
# Prerequisites: Circle library built at ../lib/circle
#   cd ../lib/circle && ./configure -r 1 && ./makeall
#   cd ../lib/circle/addon/linux && make
#   cd ../lib/circle/addon/SDCard && make
#

CIRCLEHOME = ../lib/circle

# Raspberry Pi model: 1 = Pi Zero / Pi 1
RASPPI = 1
AARCH = 32

# Full newlib stdio support (enables fopen/fread/fwrite for ide.c, ini.c)
STDLIB_SUPPORT = 3

# Circle port C++ sources
OBJS = main.o kernel.o hal.o display.o input.o syscalls.o

# Emulator core C sources (from parent directory)
OBJS += ini.o i386.o fpu.o i8259.o i8254.o ide.o vga.o i8042.o misc.o
OBJS += fmopl.o adlib.o ne2000.o i8257.o sb16.o pcspk.o pci.o win32.o
OBJS += pc.o

# OSD
OBJS += osd_microui.o osd_osd.o

# Circle libraries (order matters for linker)
LIBS = $(CIRCLEHOME)/addon/SDCard/libsdcard.a \
       $(CIRCLEHOME)/addon/fatfs/libfatfs.a \
       $(CIRCLEHOME)/addon/linux/liblinuxemu.a \
       $(CIRCLEHOME)/lib/usb/libusb.a \
       $(CIRCLEHOME)/lib/input/libinput.a \
       $(CIRCLEHOME)/lib/fs/fat/libfatfs.a \
       $(CIRCLEHOME)/lib/fs/libfs.a \
       $(CIRCLEHOME)/lib/sched/libsched.a \
       $(CIRCLEHOME)/lib/libcircle.a

include $(CIRCLEHOME)/Rules.mk

# newlib C library and math library (not auto-linked by Circle for STDLIB_SUPPORT=3)
EXTRALIBS += "$(shell $(PREFIX)gcc $(ARCHCPU) -print-file-name=libc.a)"
EXTRALIBS += "$(shell $(PREFIX)gcc $(ARCHCPU) -print-file-name=libm.a)"

# Extra flags for emulator core
# _USE_LONG_TIME_T: make newlib time_t = long, matching Circle's time_t
CFLAGS += -DNO_SLIRP -DNO_ALSA -D_USE_LONG_TIME_T -DCLOCK_MONOTONIC=1 -I ..
CPPFLAGS += -I ..

# Compile emulator core C files from parent directory
%.o: ../%.c
	@echo "  CC    $<"
	$(CC) $(CFLAGS) -c -o $@ $<

# OSD files need special naming to avoid path issues
osd_microui.o: ../osd/microui.c
	@echo "  CC    $<"
	$(CC) $(CFLAGS) -c -o $@ $<

osd_osd.o: ../osd/osd.c
	@echo "  CC    $<"
	$(CC) $(CFLAGS) -c -o $@ $<
