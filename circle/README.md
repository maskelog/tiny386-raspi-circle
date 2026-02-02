# tiny386 Circle Bare Metal Port

Raspberry Pi Zero / Pi 1 베어메탈 포트. [Circle](https://github.com/rsta2/circle) 프레임워크를 사용하여 OS 없이 하드웨어에서 직접 실행됩니다.

## Architecture

```
┌──────────────────────────────────────────────┐
│  CKernel (kernel.cpp)                        │
│  - Circle 초기화 (USB, SD, Timer, Display)   │
│  - 에뮬레이터 설정 (tiny386.ini)             │
│  - 메인 루프: pc_step()                      │
├──────────────────────────────────────────────┤
│ Display            │ Input                   │
│ ───────────────────┼─────────────────────────│
│ display.cpp        │ input.cpp               │
│ CBcmFrameBuffer    │ CUSBKeyboardDevice      │
│ 32bpp HDMI output  │ CUSBMouseDevice          │
│                    │ HID → AT scancode       │
├──────────────────────────────────────────────┤
│ HAL (hal.cpp)                                │
│ get_uticks() = CTimer::GetClockTicks()       │
│ bigmalloc()  = malloc()                      │
│ load_rom()   = fopen/fread (newlib+FAT)      │
├──────────────────────────────────────────────┤
│ Emulator Core (unchanged C files)            │
│ i386.c, pc.c, vga.c, ide.c, i8042.c, ...    │
└──────────────────────────────────────────────┘
```

## Prerequisites

- ARM cross-compiler: `arm-none-eabi-gcc` (GCC 12+)
- Circle library (included as git submodule)

### Install Toolchain

```bash
# Ubuntu/Debian
sudo apt install gcc-arm-none-eabi

# macOS
brew install arm-none-eabi-gcc
```

## Build

### 1. Clone with submodules

```bash
git clone --recursive https://github.com/user/tiny386.git
cd tiny386

# Or if already cloned:
git submodule update --init --recursive
```

### 2. Build Circle library

```bash
cd lib/circle
./configure -r 1        # Pi Zero / Pi 1
./makeall clean
./makeall

# Build required addons
cd addon/linux && make clean && make
cd ../SDCard && make clean && make
cd ../../..
```

### 3. Build tiny386

```bash
cd circle
make clean
make
```

Output: `kernel.img` (~2MB)

## SD Card Setup

FAT32 formatted SD card with the following files:

```
SD Card Root/
├── bootcode.bin          Pi firmware (from lib/circle/boot/)
├── start.elf             Pi GPU firmware (from lib/circle/boot/)
├── config.txt            Pi configuration (see below)
├── kernel.img            tiny386 binary (build output)
├── tiny386.ini           Emulator config
├── bios.bin              SeaBIOS ROM (128KB)
├── vgabios.bin           VGA BIOS ROM (39KB)
├── linuxstart.bin        Linux boot stub (optional)
└── win95.img             Disk image (guest OS)
```

### config.txt

```
# HDMI settings
hdmi_force_hotplug=1
hdmi_group=2
hdmi_mode=87
hdmi_cvt=720 480 60

# Memory split (give more to ARM, less to GPU)
gpu_mem=64

# Kernel
kernel=kernel.img
```

### Pi Firmware Files

Copy from `lib/circle/boot/`:
- `bootcode.bin`
- `start.elf`
- `fixup.dat`
- `LICENCE.broadcom`

Or download from https://github.com/raspberrypi/firmware/tree/master/boot

## Configuration (tiny386.ini)

```ini
[pc]
bios = bios.bin          # SeaBIOS ROM file
vga_bios = vgabios.bin   # VGA BIOS ROM file
mem_size = 32M           # Emulator RAM (max ~64M on Pi Zero)
vga_mem_size = 4M        # VGA memory
hda = win95.img          # Hard disk image
fill_cmos = 1            # Win95 memory detection workaround
enable_serial = 0        # Serial port emulation

[display]
width = 720              # Emulated display width
height = 480             # Emulated display height

[cpu]
gen = 4                  # CPU generation (4 = 486)
fpu = 1                  # Enable x87 FPU
```

## Input

- **USB Keyboard**: Detected automatically at boot. Hotplug supported.
- **USB Mouse**: Detected automatically. Hotplug supported.
- **Ctrl+[**: Toggle OSD (On-Screen Display) for disk swapping
- **Ctrl+Alt+Del**: Reboot guest OS

## Differences from raspi/ Port

| Feature | raspi/ (Linux) | circle/ (Bare Metal) |
|---------|----------------|---------------------|
| OS | Raspberry Pi OS | None (bare metal) |
| Display | /dev/fb0 (Linux FB) | CBcmFrameBuffer |
| Input | evdev (/dev/input) | USB HID (Circle) |
| Audio | ALSA | Not yet implemented |
| Storage | Linux filesystem | Circle FAT filesystem |
| Timer | clock_gettime() | CTimer::GetClockTicks() |
| Boot | Linux userspace app | Direct hardware boot |

## Troubleshooting

| Problem | Solution |
|---------|---------|
| No HDMI output | Check config.txt hdmi settings, try hdmi_safe=1 |
| No keyboard | Ensure USB keyboard is plugged in before boot |
| Can't read files | Check SD card is FAT32, filenames are 8.3 or VFAT |
| Kernel panic | Check serial output (115200 baud) for error messages |
| Out of memory | Reduce mem_size in tiny386.ini (try 16M) |
