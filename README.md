# LightOS for ESP32

![Firmware](https://img.shields.io/badge/firmware-~40%25%20of%204MB%20flash-blue)
![License](https://img.shields.io/badge/license-MIT-green)
![Platform](https://img.shields.io/badge/board-ESP32%20devkit-red)
![Dependencies](https://img.shields.io/badge/external%20libs-0%20(default)-brightgreen)

A **super-lightweight operating system for the ESP32** that turns any ESP32
dev board into a tiny computer: a kernel with a process table, the
**`lightsh`** interactive shell, a persistent **LittleFS** filesystem,
built-in programs (text editor, calculator, snake, system monitor,
settings), Wi-Fi management and a tiny web server — all in one small
firmware image with **zero required external libraries**.

Connect it over USB serial (115200 baud) and you get a prompt:

```
guest@lightos:~$ help
guest@lightos:~$ neofetch
guest@lightos:~$ ls
guest@lightos:~$ run snake
```

---

## What you get

| Layer | What it does |
|---|---|
| **Kernel** | Boot sequence, process table (`ps`/`kill`), foreground/background task management, soft wall clock, system services |
| **`lightsh` shell** | Line editing, **Up/Down history**, **Tab completion**, Ctrl-C, output redirection (`>`, `>>`), ~40 commands |
| **Filesystem** | LittleFS in flash partition (survives reboots) with directories, `cd`/`ls`/`cat`/`cp`… plus an automatic RAM fallback |
| **Apps** | `editor` (text editor), `calc` (expression calculator), `snake` (game), `top` (live monitor), `settings` (hostname/user/Wi-Fi) |
| **Services** | LED heartbeat, clock service (persisted to NVS), Wi-Fi auto-connect/reconnect manager |
| **Web server** | `web start` serves your files + system info at `http://<esp32-ip>/` |
| **Display** | Serial VT100 terminal is the main display; optional SSD1306 OLED status screen (`esp32-oled` env) |

## What you need

- Any **ESP32 dev board** (ESP32-WROOM-32 based boards work best, classic `esp32dev`)
- A USB cable
- A serial terminal: PlatformIO monitor, PuTTY, `screen`, or Arduino Serial Monitor at **115200 baud**
- *Optional:* an SSD1306 128×64 OLED I²C display (see wiring below)

No display is required — the serial terminal **is** the monitor and keyboard.

---

## Quick start (PlatformIO)

```bash
git clone https://github.com/fairooz-rubayet/LightOS-ESP32.git
cd LightOS-ESP32

pio run -t upload            # flash the OS
pio run -t uploadfs          # (optional) flash files from data/ into the filesystem
pio device monitor           # open the shell - press Enter to get a prompt
```

> The first build downloads the ESP32 Arduino core (~a few minutes), later
> builds take seconds. The default `esp32dev` env has **no external
> libraries** — everything else is in this repo.

### With an OLED display

```bash
pio run -e esp32-oled -t upload
pio device monitor
```

Wiring (default pins, change them in `include/lightos_config.h`):

| OLED (SSD1306 I2C) | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

The OLED shows hostname, uptime, free heap and IP address, updated once a second.

### Arduino IDE

1. Install the **esp32 by Espressif** board core (Boards Manager).
2. Copy the contents of `src/` plus `include/lightos_config.h` into a sketch folder with a `main.ino`-style entry — easiest is to open this project with PlatformIO. If you use the IDE directly, rename `src/main.cpp` to the sketch name and select a partition scheme with a large SPIFFS/LittleFS partition (e.g. *Minimal SPIFFS*).
3. Select your ESP32 board, upload, open Serial Monitor at 115200 baud.

PlatformIO is the recommended path — it wires up the custom
`partitions.csv` (3 MB app + ~896 KB filesystem) automatically.

---

## Sample session

```
   _     _       _     ___  ____
  | |   (_) __ _| |_  / _ \/ ___|
  | |   | |/ _` | __|| | | \___ \
  | |___| | (_| | |_ | |_| |___) |
  |_____|_|\__,_|\__| \___/|____/

LightOS 1.0.0 ("Feather")  shell: lightsh
Chip: ESP32-D0WD-V3 (rev v3.0)  Flash: 4 MB  CPU: 240 MHz
Heap free: 301232 bytes   Filesystem: LittleFS (8/896 KB)
Type 'help' for commands, 'apps' for programs, 'neofetch' for system info.
guest@lightos:~$ neofetch
        _     _       _     guest@lightos
       | |   (_) __ _| |_   --------------------------
  _    | |   | |/ _` | __|  OS: LightOS 1.0.0 (Feather) ESP32-D0WD-V3 (rev v3.0)
 | |___| |___| | (_| | |_  Kernel: lightos-kernel 1.0
 |_____|_|\__,_|\__| \___|  Shell: lightsh
                             Uptime: 42s   Date: 2026-12-15 12:34:56
                             Heap free: 298140 bytes
                             Programs: 4 processes running
guest@lightos:~$ ls
        412  about.txt
        655  welcome.txt
guest@lightos:~$ cat welcome.txt
Welcome to LightOS for ESP32!
...
guest@lightos:~$ echo hello from lightsh > hello.txt
written to hello.txt
guest@lightos:~$ run snake
```

## Shell command reference

| Command | Description |
|---|---|
| `help` | Show all commands |
| `about`, `version`, `uname` | OS / chip information |
| `neofetch`, `sysinfo` | System summary with ASCII logo |
| `date [epoch]`, `uptime` | Clock (set with a unix timestamp) and uptime |
| `free`, `df` | Heap and filesystem usage |
| `ps`, `kill <id\|name>` | Process table and process control |
| `apps`, `run <app> [arg]` | List and launch programs |
| `ls [dir]`, `cd <dir>`, `pwd` | Directory navigation |
| `cat <file>`, `echo <text>`, `touch <file>` | Read/print/create files |
| `mkdir`, `rm`, `rmdir`, `mv`, `cp` | File operations |
| `edit <file>` | Built-in text editor (`.save` / `.quit` / `.list`) |
| `grep <pat> <file>`, `wc <file>`, `hexdump <file>` | Inspect files |
| `calc [expr]` | Calculator — interactive, or one-shot: `calc 12*(3+4)` |
| `top`, `snake`, `settings` | Launch those apps directly |
| `wifi scan`, `wifi connect <ssid> [pass]`, `wifi disconnect` | Wi-Fi manager |
| `web start\|stop\|status` | Browser file server at `http://<ip>/` |
| `led on\|off`, `hostname [name]`, `whoami` | LED, hostname, user |
| `history`, `clear`, `exit` | Shell utilities |
| `reboot`, `format`, `factory` | Restart / erase filesystem (+ settings) |

Shell tricks: **Tab** completes commands and filenames, **↑/↓** browse
history, **Ctrl-C** cancels a line, and `echo hi > file.txt` /
`cat a.txt >> b.txt` redirection works for `echo`, `cat` and `ls`.

## Built-in programs

| Program | Run with | Description |
|---|---|---|
| Text editor | `edit notes.txt` | Line editor; existing files load for appending, `.save` writes, `.quit`/Ctrl-C discards |
| Calculator | `calc` | Full expression parser: `+ - * / %`, parentheses, unary minus |
| Snake | `snake` | Playable in the terminal (WASD or arrow keys, `Q` quits) |
| System monitor | `top` | Live uptime, heap, Wi-Fi, filesystem and process table |
| Settings | `settings` | Set hostname, username and Wi-Fi credentials (saved to NVS) |

## Web UI

After `wifi connect <ssid> [password]`:

```
guest@lightos:~$ web start
[web] http://192.168.1.42/  (browse files, /sys for system info)
```

Open that address in any browser on the same network to browse and
download files from the ESP32, and visit `/sys` for live system info.

## Architecture / source layout

```
include/lightos_config.h   pins, feature flags, versions - start here
src/main.cpp               entry point: kernel_init() -> shell_run()
src/kernel.{h,cpp}         boot banner, process table, spawn/kill, soft clock
src/console.{h,cpp}        serial console + ANSI/VT100 helpers + line editor
src/shell.{h,cpp}          lightsh: history, Tab completion, ~40 commands
src/vfs.{h,cpp}            virtual FS over LittleFS (+ RAM fallback), cwd, paths
src/settings.{h,cpp}       NVS-persisted hostname/user/Wi-Fi/clock
src/services.{h,cpp}       LED heartbeat, clock, Wi-Fi auto-connect services
src/apps.{h,cpp}           editor, calc, snake, top, settings programs
src/webserv.{h,cpp}        HTTP server: file browser + /sys
src/display.{h,cpp}        optional SSD1306 OLED status screen (U8g2)
data/                      files flashed with `pio run -t uploadfs`
partitions.csv             3 MB app + ~896 KB LittleFS partition (4 MB flash)
platformio.ini             esp32dev (serial) + esp32-oled (with display) envs
```

How it works: the shell (`lightsh`, PID 1) runs on the main task. Programs
launched with `run` become kernel-managed FreeRTOS tasks in the process
table; *foreground* apps own the console until they exit, *background*
services (LED, clock, Wi-Fi, web server) keep running underneath — just
like a real computer. User settings live in NVS flash; your files live in
the LittleFS partition and survive reboots.

## Configuration

- `include/lightos_config.h` — LED pin, OLED pins/address, buffer sizes,
  default hostname/username.
- `platformio.ini` — build environments; `-DLIGHTOS_OLED=1` enables the OLED.
- `partitions.csv` — flash layout for 4 MB boards. For 8/16 MB boards just
  enlarge the `spiffs` partition (and `app0` if you add big features).

## Troubleshooting

- **No prompt in the monitor:** make sure it's 115200 baud and press Enter.
  Some terminals need `pio device monitor` (PlatformIO) rather than the
  Arduino monitor for the ANSI colours.
- **Boot loop / filesystem errors after flashing:** run
  `pio run -t upload partitions` is not needed — the firmware auto-formats
  a blank filesystem on first boot. If you previously used a different
  partition scheme, erase flash once: `pio run -t erase`.
- **OLED stays blank:** you must build/flash the `esp32-oled` env and check
  the SDA/SCL wiring (GPIO 21/22, address `0x3C`).
- **`web start` says Wi-Fi first:** connect with
  `wifi connect <ssid> [password]` — credentials are then auto-reconnected
  at every boot.

## Roadmap

- [ ] TFT (SPI) display driver behind the same display abstraction
- [ ] `install` — load `.bin` apps from `apps/` folder over serial/web
- [ ] User accounts with passwords (`login`)
- [ ] NTP time sync when Wi-Fi is connected
- [ ] Upload files from the browser (web file manager writes)

Contributions welcome — open an issue or a pull request. The build CI
compiles both environments on every push.

## License

MIT — see [LICENSE](LICENSE). Free to use, modify and ship, with attribution.
