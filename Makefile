Q = @
CC_ = gcc
CC_win32 = i686-w64-mingw32-gcc
CC_raspi = arm-linux-gnueabihf-gcc
CC = ${CC_${PLAT}}
HOSTCC = ${CC}

SDL_CONFIG = sdl-config
SLIRP_INC =
SLIRP_LIB = -lslirp

CFLAGS_PLAT_ =
CFLAGS_PLAT_raspi = -march=armv6zk -mfpu=vfp -mfloat-abi=hard -marm -DNO_SLIRP -DNO_ALSA

OPT_LEVEL_ = -O3
OPT_LEVEL_raspi = -O2
CFLAGS = -I . -Wall ${OPT_LEVEL_${PLAT}} -ffunction-sections -fdata-sections -g -Wl,--gc-sections ${SLIRP_INC} ${CFLAGS_PLAT_${PLAT}}
# MMX/SSE only for x86 builds
CFLAGS_X86_ = -DI386_ENABLE_MMX -DI386_ENABLE_SSE
CFLAGS_X86_win32 = -DI386_ENABLE_MMX -DI386_ENABLE_SSE
CFLAGS_X86_raspi =
CFLAGS += ${CFLAGS_X86_${PLAT}}
CFLAGS_SDL = ${CFLAGS} `${SDL_CONFIG} --cflags`

LDFLAGS_ =
LDFLAGS_win32 = -mconsole
LDFLAGS_raspi = -static
LDFLAGS = ${LDFLAGS_${PLAT}}

LIBS_ = -lm ${SLIRP_LIB}
LIBS_win32 = -lm ${SLIRP_LIB} -lws2_32 -liphlpapi
LIBS = ${LIBS_${PLAT}}

LIBS_SDL_ = `${SDL_CONFIG} --libs` ${LIBS}
LIBS_SDL_win32 = `${SDL_CONFIG} --libs` ${LIBS}
LIBS_SDL = ${LIBS_SDL_${PLAT}}

LIBS_RAWDRAW_ = -lX11 -lasound ${LIBS}
LIBS_RAWDRAW_win32 = -lgdi32 -lwinmm ${LIBS}
LIBS_RAWDRAW = ${LIBS_RAWDRAW_${PLAT}}

LIBS_RASPI = -lm -lpthread

#USE_SDL = y/n
USE_SDL = n

SUFF_SDL_SDL_y =
SUFF_SDL_SDL_n = _sdl
SUFF_RAWDRAW_SDL_y = _rawdraw
SUFF_RAWDRAW_SDL_n =
SUFF_SDL = ${SUFF_SDL_SDL_${USE_SDL}}
SUFF_RAWDRAW = ${SUFF_RAWDRAW_SDL_${USE_SDL}}

PROGS_ = tiny386 tiny386_nosdl tiny386_kvm wifikbd initnet
PROGS_win32 = tiny386 tiny386_nosdl wifikbd
PROGS_raspi = tiny386_raspi
PROGS = ${PROGS_${PLAT}}

SRCS = ini.c i386.c fpu.c i8259.c i8254.c ide.c vga.c i8042.c misc.c fmopl.c adlib.c ne2000.c i8257.c sb16.c pcspk.c
SRCS += pci.c
SRCS += win32.c
# OSD
SRCS += osd/microui.c osd/osd.c

OBJS = ${SRCS:.c=.o}

.PHONY: all clean dep prepare win32 raspi circle
.SUFFIXES: .c
.c.o:
	@/bin/echo -e " \e[1;32mCC\e[0m\t\e[1;37m$<\e[0m \e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${CFLAGS} -c $< -o $@

all: ${PROGS}

win32:
	make -C . PLAT=win32

raspi:
	make -C . PLAT=raspi

# Circle bare metal port (Raspberry Pi Zero/1)
# Prerequisites: lib/circle built with ./configure -r 1 && ./makeall
circle:
	$(MAKE) -C circle

clean:
	rm -f ${OBJS} .depends ${PROGS}

prepare: fmopl.inc

fmopl.inc: fmopl.c
	${HOSTCC} -DGENTABLE $^$> -o fmoplgen -lm && ./fmoplgen > $@ && rm -f ./fmoplgen

tiny386${SUFF_SDL}: sdl/main.c pc.c ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS_SDL} -o $@ $^$> ${LIBS_SDL}

tiny386${SUFF_RAWDRAW}: rawdraw/main.c pc.c ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS} -o $@ $^$> ${LIBS_RAWDRAW}

tiny386_nosdl: main.c pc.c ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS} -o $@ $^$> ${LIBS}

tiny386_kvm${SUFF_SDL}: sdl/main.c kvm.c pc.c ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} -DUSEKVM ${LDFLAGS} ${CFLAGS_SDL} -o $@ $^$> ${LIBS_SDL}

tiny386_kvm${SUFF_RAWDRAW}: rawdraw/main.c kvm.c pc.c ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} -DUSEKVM ${LDFLAGS} ${CFLAGS} -o $@ $^$> ${LIBS_RAWDRAW}

wifikbd${SUFF_SDL}: tools/wifikbd.c win32.c
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS_SDL} -o $@ $^$> ${LIBS_SDL}

wifikbd${SUFF_RAWDRAW}: rawdraw/wifikbd.c win32.c
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS} -o $@ $^$> ${LIBS_RAWDRAW}

initnet: tools/initnet.c
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} -o $@ $^$>

# Raspberry Pi Zero (Linux framebuffer + evdev + ALSA)
RASPI_SRCS = raspi/fb.c raspi/input.c
ifeq ($(PLAT),raspi)
# Cross-compile: -DNO_ALSA, no audio.c
LIBS_RASPI = -lm -lpthread
else
# Native build on Pi (make tiny386_raspi): ALSA audio enabled
RASPI_SRCS += raspi/audio.c
LIBS_RASPI = -lm -lpthread -lasound
endif
tiny386_raspi: raspi/main.c pc.c ${RASPI_SRCS} ${OBJS}
	@/bin/echo -e " \e[1;32mCCLD\e[0m\t\e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}${CC} ${LDFLAGS} ${CFLAGS} -o $@ $^$> ${LIBS_RASPI}

.depends: ${SRCS}
	@/bin/echo -e " \e[1;32mDEP\e[0m\t\e[1;37m$^$>\e[0m \e[1;32m->\e[0m \e[1;37m$@\e[0m"
	${Q}rm -f $@
	${Q}for i in $^$>; do ${CC} ${CFLAGS} -MT $$(dirname $$i)/$$(basename -s .c $$i).o -MM $$i 2> /dev/null >> $@ || exit 0; done

dep: .depends
-include .depends
