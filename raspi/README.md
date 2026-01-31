# tiny386 Raspberry Pi Zero 1 Porting Guide

## Overview

ESP32-S3용 x86 PC 에뮬레이터 tiny386을 Raspberry Pi Zero 1에 포팅하는 프로젝트.

- **Target**: Raspberry Pi Zero 1 (BCM2835, ARM1176JZF-S, 512MB RAM)
- **Display**: HDMI (/dev/fb0 Linux framebuffer)
- **Input**: USB keyboard/mouse (evdev)
- **Audio**: ALSA (크로스컴파일 시 비활성화, Pi에서 네이티브 빌드 시 활성화)
- **Network**: 비활성화 (NO_SLIRP)

---

## Project Structure

```
raspi/
├── main.c      # Entry point, HAL functions, main loop
├── fb.c / fb.h       # Linux framebuffer display driver
├── input.c / input.h # evdev keyboard/mouse input
├── audio.c / audio.h # ALSA audio output (optional)
└── README.md         # This file

conf/
└── raspi.ini         # Default Pi Zero configuration
```

### Architecture

```
┌─────────────────────────────────────────────┐
│  raspi/main.c (entry point)                 │
│  - get_uticks()    : clock_gettime          │
│  - bigmalloc()     : malloc (512MB RAM)     │
│  - load_rom()      : fopen (SD card)        │
│  - main loop       : single-threaded        │
├─────────────┬──────────────┬────────────────┤
│ raspi/fb.c  │ raspi/input.c│ raspi/audio.c  │
│ /dev/fb0    │ /dev/input/* │ ALSA           │
│ mmap        │ evdev        │ pthread        │
└─────────────┴──────────────┴────────────────┘
        │              │              │
┌───────┴──────────────┴──────────────┴───────┐
│  Portable Core (unchanged)                  │
│  i386.c, fpu.c, pc.c, vga.c, ide.c,       │
│  i8042.c, i8259.c, i8254.c, pci.c, ...    │
└─────────────────────────────────────────────┘
```

### Modified Files (from original project)

| File | Change |
|------|--------|
| `Makefile` | Added `raspi` target, ARM cross-compile flags, `.PHONY raspi` |
| `ne2000.c` | Added `NO_SLIRP` guard to disable libslirp dependency |

---

## Build Instructions

### Cross-Compile (WSL Ubuntu on Windows)

```bash
# 1. Install ARM cross-compiler
sudo apt update
sudo apt install -y gcc-arm-linux-gnueabihf make

# 2. Generate fmopl.inc (host compiler, once only)
cd /mnt/c/Users/sh953/Documents/code/tiny386
make prepare

# 3. Build SeaBIOS (once only)
mkdir -p out build && cd build
git clone https://github.com/coreboot/seabios.git
cd seabios
patch -p1 < ../../seabios/patch
cp ../../seabios/config ./.config
make oldconfig
make
cp out/bios.bin out/vgabios.bin ../../out/
cd ../..

# 4. Build linuxstart (once only)
cd linuxstart && make && cd ..
cp linuxstart/linuxstart.bin out/

# 5. Cross-compile for Pi Zero
make clean PLAT=raspi
make raspi

# 6. Collect output
cp tiny386_raspi conf/raspi.ini out/
```

### Native Build (on Pi Zero directly)

```bash
sudo apt install gcc libasound2-dev make
cd ~/tiny386
make prepare
make tiny386_raspi
```

Native build includes ALSA audio support automatically.

### Build Flags

| Flag | Purpose |
|------|---------|
| `-march=armv6zk` | ARM11 architecture (Pi Zero) |
| `-mfpu=vfp` | VFPv2 floating point |
| `-mfloat-abi=hard` | Hardware float ABI |
| `-marm` | Force ARM mode (not Thumb-1, avoids hard-float VFP ABI error) |
| `-DNO_SLIRP` | Disable libslirp network dependency |
| `-DNO_ALSA` | Disable ALSA audio (cross-compile only) |

---

## Pi Zero Setup

### 1. Install Raspberry Pi OS

Use [Raspberry Pi Imager](https://www.raspberrypi.com/software/):
- OS: **Raspberry Pi OS Lite (32-bit)**
- Set username/password
- Enable SSH

### 2. USB Gadget Mode (PC <-> Pi Zero via USB)

SD card `bootfs` partition:

**config.txt** - add at the end:
```
dtoverlay=dwc2
```

**cmdline.txt** - add after `rootwait`:
```
modules-load=dwc2,g_ether
```

Full example:
```
console=serial0,115200 console=tty1 root=PARTUUID=xxxxx-02 rootfstype=ext4 fsck.repair=yes rootwait modules-load=dwc2,g_ether
```

**ssh** - create empty file (no extension) in bootfs root.

### 3. Connect

1. Insert SD card into Pi Zero
2. Connect **inner USB port** (not PWR) to PC
3. Wait for boot (first boot is slow)
4. Windows: check Device Manager for "RNDIS" / "USB Ethernet Gadget"
5. PuTTY: `raspberrypi.local` port 22, SSH

### 4. Transfer Files

Using `pscp` (PuTTY):
```cmd
pscp -r C:\Users\sh953\Documents\code\tiny386\out\* pi@raspberrypi.local:/home/pi/tiny386/
```

Or WinSCP GUI.

### 5. Run

```bash
cd ~/tiny386
chmod +x tiny386_raspi
sudo ./tiny386_raspi raspi.ini
```

`sudo` required for `/dev/fb0` and `/dev/input/event*` access.

---

## Configuration (raspi.ini)

```ini
[pc]
bios = bios.bin
vga_bios = vgabios.bin
mem_size = 32M          # Pi has 512MB, can allocate more
vga_mem_size = 4M
hda = win95.img         # Disk image path
fill_cmos = 1

[display]
width = 720
height = 480

[cpu]
gen = 4                 # 486
fpu = 1                 # Enable x87 FPU
```

---

## Troubleshooting

| Problem | Solution |
|---------|----------|
| `raspberrypi.local` not found | Install RNDIS driver, or find IP in Device Manager |
| `/dev/fb0` permission denied | Run with `sudo` |
| No keyboard input | Check `/dev/input/event*` exists, run with `sudo` |
| Black screen on HDMI | Check `raspi.ini` width/height matches display |
| Build error: Thumb-1 hard-float | Ensure `-marm` flag is in CFLAGS |
| Build error: `slirp/libslirp.h` not found | Ensure `-DNO_SLIRP` is set |
| Build error: `RaspiAudio` unknown type | Ensure `-DNO_ALSA` is set for cross-compile |

---

## Output Files

```
out/
├── tiny386_raspi    (1.9MB - ARM executable)
├── raspi.ini        (configuration)
├── bios.bin         (128KB - SeaBIOS ROM)
├── vgabios.bin      (39KB - VGA BIOS ROM)
└── linuxstart.bin   (876B - Linux boot stub)
```

Add a disk image (e.g., `win95.img`) to run Windows 9x.
