# Open Firenet

<p align="center">
  <img src="assets/brand-logo.png" alt="Open Firenet Logo" width="420">
</p>

Local WiFi bridge for RIKA and ANIMO pellet stoves — replaces the proprietary Firenet 2.0 cloud dongle (sold as "Wi-Fire" by ANIMO) with an ESP32-S3 that exposes a local REST API and web interface.

No cloud account. No internet dependency. Works on your LAN.

> **Disclaimer** — This project is not affiliated with or endorsed by RIKA Innovative Ofentechnik GmbH. The protocol was reverse-engineered for interoperability purposes only. Use at your own risk. No warranty of any kind is provided.

---

## What it does

RIKA stoves use a USB CDC dongle (the "Firenet 2.0" stick) to connect to RIKA's cloud. This project replaces that dongle with an ESP32-S3 that:

- Speaks the same USB CDC protocol as the original dongle, and detects by itself which protocol generation your stove uses (see [Stove compatibility](#stove-compatibility))
- Connects to your home Wi-Fi, or to your network by cable on a board with a W5500 Ethernet chip (see [Wired Ethernet](#wired-ethernet-waveshare-esp32-s3-eth))
- Shows its Wi-Fi status on the Wi-Fi icon of the stove panel (firmware 2.28 and 2.29; with the measured signal strength since bridge firmware 5.4)
- Exposes a responsive local web interface at `http://open-firenet.local` with direct controls, weekly heating schedule, and live diagnostics
- Controls **MultiAir 1 & 2** forced-air convection fans on stoves that have them (see [MultiAir compatibility](#multiair-compatibility))
- Manages the **7-day heating schedule** (14 time slots) and setback / maintenance temperature locally
- Reads every value the stove reports (88 records, named after the official RIKA names) and the stove settings, including frost protection, the thermostat settings (room sensor calibration, power level), eco mode, warnings and air flaps
- Exposes a comprehensive REST API for home automation (Home Assistant, Node-RED, etc.)
- Rejoins your Wi-Fi by itself after a drop, and answers only its own page and programs on your network, not pages of other websites (see [Who can call the API](#who-can-call-the-api))
- Stores all state locally — no cloud account, no internet dependency, 100% private

---

## Hardware

> **ESP32-S3 only** — The firmware is built for the ESP32-S3 only. Other ESP32 chips (ESP32, ESP32-S2, ESP32-C3, ...) are not supported.

### Required

| Part | Notes |
|---|---|
| ESP32-S3 dev board with native USB | The board must expose the S3's USB OTG pins (GPIO19/20 = D+/D−) on its USB connector. Any connector type works (USB-A, USB-C, Micro-B) as long as it is wired to the S3's native USB, not to a UART bridge chip. |
| Cable to stove | The stove has a USB-A socket. Use whatever cable or adapter connects your board's USB port to USB-A Male (e.g. USB-C to USB-A, or USB-A to USB-A). |

### How it connects

The stove acts as USB host; the ESP32-S3 acts as USB device (CDC class, VID `0x303A` / PID `0x819A`). The stove does not check the VID/PID: it only needs a CDC data interface, which the firmware provides.

### What to look for when buying

- The board **must** have the ESP32-S3 chip (not ESP32, S2, or C3)
- The board **must** expose native USB OTG — **not** a UART bridge (CH340, CP2102, etc.)
- Check the schematic or product page: the native USB port is labeled "USB OTG", "USB", or connects to GPIO19/20; the UART port is labeled "UART", "COM", or connects to a bridge chip

---

## Flashing & Installation

### Option 1 — Open Firenet Installer (GUI & CLI — Recommended)

The easiest and recommended way to install, flash, configure, and wirelessly update your Open Firenet bridge on **Windows**, **macOS**, and **Linux** without needing Python, `arduino-cli`, or `esptool`.

Download the standalone executable for your operating system from [**Open Firenet Installer Releases**](https://github.com/openfirenet/open-firenet-installer/releases):

| Operating System & Architecture | File | Description |
|---|---|---|
| **Linux (Universal)** | `open-firenet-installer-linux-x86_64.AppImage` | AppImage, for all Linux distributions |
| **Linux (Debian / Ubuntu / Mint)** | `open-firenet-installer-linux-amd64.deb` | Debian package (menu entry and icon) |
| **Linux (command line)** | `open-firenet-installer-linux-x86_64` | Standalone program |
| **Windows (x86_64)** | `open-firenet-installer-windows-x86_64.exe` | Standalone `.exe` program |
| **macOS Apple Silicon (M1/M2/M3/M4)** | `open-firenet-installer-macos-arm64.dmg` | Disk image with the app (recommended) |
| **macOS Intel (x86_64)** | `open-firenet-installer-macos-x86_64.dmg` | Disk image with the app (recommended) |
| **macOS Apple Silicon (M1/M2/M3/M4)** | `open-firenet-installer-macos-arm64` | Standalone program |
| **macOS Intel (x86_64)** | `open-firenet-installer-macos-x86_64` | Standalone program |

The Linux builds need glibc 2.35 or later (Ubuntu 22.04, Debian 12, Linux Mint 21 or later). The installer is not signed with a paid publisher certificate: Windows and macOS warn at the first start, see the [installer's README](https://github.com/openfirenet/open-firenet-installer#-downloads--releases) for what to click.

**Key Capabilities:**
- 🔍 **Auto-detection**: Automatically discovers connected ESP32-S3 serial ports and scans your local network for existing bridges.
- 📦 **Automated Downloads & Verification**: Pulls official release binaries and validates integrity via **Minisign** cryptographic signatures and SHA-256 checksums.
- ⚡ **1-Click Flash**: Safe flashing with choice between *Update* (keeps stored Wi-Fi config) and *Full Factory Reset*.
- 🧠 **PSRAM detection**: reads the board's PSRAM and installs the PSRAM version of the firmware on boards with 8 or 16 MB of octal PSRAM (see [PSRAM version](#psram-version)).
- 📶 **USB Wi-Fi Configuration**: Easily set your home Wi-Fi SSID and password over serial.
- 📡 **Wireless OTA Updates**: Update the bridge remotely over Wi-Fi when already installed on your stove.
- 🔑 **Update password** (optional, firmware 4.0): set over USB, then asked for at each wireless update. Since firmware 6.0 the same password can also protect the page and the API (see [Password](#password)).

👉 Full documentation and source code: [**openfirenet/open-firenet-installer**](https://github.com/openfirenet/open-firenet-installer)

### PSRAM version

Since firmware 5.0, each release has two versions of the firmware: the standard one (`open-firenet-factory.bin`, `open-firenet-ota.bin`) and a PSRAM one (`open-firenet-factory-psram.bin`, `open-firenet-ota-psram.bin`) for boards with 8 or 16 MB of octal PSRAM, such as the ESP32-S3 Pocket Dongle. The PSRAM version keeps the exchange log in the PSRAM (256 kB by default), which leaves more of the internal memory free for the screen, MQTT and the secure connections used for updates.

You do not have to choose: the installer, the firmware update of the bridge's page and the Home Assistant integration install the PSRAM version on such a board, and the standard one on the others. Boards with quad PSRAM (2 MB, such as the ESP32-S3FH4R2 chips) keep the standard version; the Diagnostics tab shows their PSRAM as "quad, not supported". `/api/state` tells which version runs in `device.firmware_variant` (`standard` or `psram`).

---

### Option 2 — Manual flashing scripts (Developers / Advanced users)

#### Linux

**Requirements:** `arduino-cli`, `esptool`, ESP32 Arduino core 3.x, the `VL53L0X` library by Pololu (`arduino-cli lib install VL53L0X`; or build with `-DFIRENET_EXT_PELLET=0` to leave the pellet level sensor out)

```bash
chmod +x flash.sh
./flash.sh                       # serial flash via /dev/ttyACM0
./flash.sh /dev/ttyACM1          # specify serial port
./flash.sh --ota 192.168.1.x     # OTA flash via WiFi (once already running)
OTA_PASSWORD=secret ./flash.sh --ota 192.168.1.x   # if the bridge has an update password
```

The script compiles then flashes bootloader + partition table + app. The NVS partition (WiFi credentials) is **preserved** across flashes.

> **Building from the Arduino IDE?** Select **Tools > Partition Scheme > "Minimal SPIFFS (1.9MB APP with OTA)"**, the scheme the releases and `flash.sh` use. With the default scheme the firmware no longer fits (limit 1,310,720 bytes), and a board flashed that way cannot take wireless updates of recent versions: flash it once over USB with the [Installer](https://github.com/openfirenet/open-firenet-installer) in "Full Reset (Factory Image)" mode to fix it (the "Update" mode keeps the old partition table).

---

#### macOS

**Requirements:** [arduino-cli](https://arduino.github.io/arduino-cli/installation/), [esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32/installation.html), ESP32 Arduino core 3.x

Install dependencies via Homebrew:

```bash
brew install arduino-cli esptool
arduino-cli core install esp32:esp32
```

The serial port is named differently on macOS — find it with:

```bash
ls /dev/cu.usbmodem*
```

Then flash:

```bash
chmod +x flash.sh
./flash.sh /dev/cu.usbmodem14101   # adjust to your port
./flash.sh --ota 192.168.1.x       # or OTA if already running
```

---

#### Windows

The `flash.sh` script requires a bash shell. Two options:

**Option A — WSL (Windows Subsystem for Linux)**

Install WSL2 then follow the Linux instructions above. To forward the USB serial port to WSL, use [usbipd](https://github.com/dorssel/usbipd-win):

```powershell
# In PowerShell (admin)
usbipd list                     # find the ESP32 busid
usbipd attach --wsl --busid <busid>
```

Then inside WSL:
```bash
./flash.sh /dev/ttyACM0
```

**Option B — Flash a pre-built binary with esptool**

1. Install [Python](https://python.org) and esptool:
   ```powershell
   pip install esptool
   ```
2. Download `open-firenet-factory.bin` from the latest [release](../../releases) (`open-firenet-factory-psram.bin` for a board with 8 or 16 MB of octal PSRAM, see [PSRAM version](#psram-version)).
3. Find your COM port in Device Manager (e.g. `COM4`).
4. Flash it at address `0x0`:
   ```powershell
   esptool --chip esp32s3 --port COM4 --baud 460800 `
     --before default_reset --after hard_reset `
     write_flash 0x0 open-firenet-factory.bin
   ```
   (With esptool 4 from pip, the command is `esptool.py`.) The factory image holds the bootloader, the partition table and the firmware, and covers the whole 4 MB flash: it erases the saved settings, so the bridge starts in [Wi-Fi setup](#first-boot--wifi-provisioning).

> **OTA is the easiest path on Windows** — flash once via serial (Option A or B), then all subsequent updates work over Wi-Fi, with the [Installer](https://github.com/openfirenet/open-firenet-installer) or `./flash.sh --ota <ip>`.

---

## First boot — WiFi provisioning

On first boot (or if credentials were reset), the bridge enters **provisioning mode** with its own Wi-Fi Access Point: **`Open-Firenet-Setup`** (open network, no password).

Two ways to provision:

### Option A — Captive Portal (smartphone or PC, recommended)
1. Connect your phone or laptop to the Wi-Fi network **`Open-Firenet-Setup`**.
2. The captive portal opens automatically (or browse to `http://open-firenet.local` or `http://192.168.4.1`).
3. Select your 2.4 GHz home Wi-Fi from the scanned networks list, enter your Wi-Fi password, and click **Save & Reboot**.
4. The bridge restarts, connects to your LAN, and becomes available at **`http://open-firenet.local`**.

### Option B — Serial command (for lab / debugging)
Connect to the ESP32-S3 serial port (`115200 baud`) and send:
```
SETWIFI:YourSSID:YourPassword
```
The SSID ends at the first `:`; everything after it is the password (so a password containing `:` is accepted). Credentials are saved to NVS and the bridge reboots into STA mode.

### Small screen (LilyGO T-Dongle-S3, ESP32-S3 Pocket Dongle)
The firmware can drive the screen of the LilyGO T-Dongle-S3 (160x80) and of the ESP32-S3 Pocket Dongle (0.96", since firmware 5.0): animated logo, then one value per screen. It is **off by default**: other boards may have something else on the pins it uses. Switch it on in **Bridge > Screen** by choosing the board (the page asks twice, then offers to restart the bridge); there you also choose which screens are shown, in which order and for how long. The BOOT button shows the next screen. The firmware cannot drive the backlight of the Pocket Dongle: there the brightness setting has no effect, and dimming darkens the picture instead (0% gives a black screen, with the backlight still on). On one of these boards, an owner who does not want the screen should turn the "Screen on" switch off (`tdongle_off`, `pocket_dongle_off`): the screen is switched off (the T-Dongle-S3's backlight too) and the screen settings are locked. With `none` the firmware leaves the pins alone (on a T-Dongle-S3 the panel then stays lit grey). To change the choice without the page, send `SETDISPLAY:none`, `SETDISPLAY:tdongle`, `SETDISPLAY:tdongle_off`, `SETDISPLAY:pocket_dongle` or `SETDISPLAY:pocket_dongle_off` on the serial port and restart.

---

## Pellet level sensor (VL53L0X)

The bridge can measure the level of pellets in the hopper with a VL53L0X distance sensor (the common purple
"VL53L0X V2" I2C breakout board, a few euros) mounted above the pellets. It is part of the release firmware and
**off by default**. Contributed by @eisi484.

**Wiring**: four wires between the breakout board and the ESP32-S3 board.

| Sensor | Bridge |
|---|---|
| `VIN` | `3.3V` |
| `GND` | `GND` |
| `SDA` | any free GPIO |
| `SCL` | any free GPIO |

`GPIO1` and `XSHUT` of the sensor stay unconnected. Mount the sensor at the top of the hopper, pointing down at the
pellets, for example in a small flat housing on the hinge of the lid.

**Setting up**: in **Bridge > Extensions**, enter the two GPIO numbers of the shared I2C bus and save, then enable the
"Pellet level sensor (VL53L0X)" and set:

- **Tank height**: distance from the sensor to the bottom of the hopper (cm);
- **Distance when full**: distance from the sensor to the pellets when the hopper is full (cm);
- **Tank capacity**: pellets in a full hopper (kg);
- **Low level alert below**: level (%) under which the "Pellet level low" alert is on.

The sensor is read every 10 seconds (average of the last 5 readings). The page shows a card with the distance, the
level, the pellets left and the alert. The values are in `/api/state` under `extensions.pellet_level.values`,
described at `/api/extensions`, and are published over MQTT, with Home Assistant discovery when it is ticked. After 5
failed readings in a row the sensor is shown as faulty and the bridge tries again later.

---

## Pellet level sensor (HC-SR04)

The sensor is off by default. In **Bridge → Extensions**, configure **HC-SR04 Hopper Level** and enable it. Connect TRIG and ECHO to two distinct free GPIOs, with a common ground. Use a level shifter or voltage divider between a 5 V ECHO output and the ESP32-S3. The extension reserves its pins through the same registry as the display, Ethernet and I2C bus.

Set **Distance when empty** to the sensor-to-bottom distance and **Distance when full** to the sensor-to-pellets distance at full capacity. The full distance must be at least 2 cm and less than the empty distance, which can be up to 400 cm. The fill reading ranges from 0% at the empty distance to 100% at the full distance. The low-level alert is active when the displayed fill is at or below **Low level threshold**, which defaults to 10%.

The bridge samples once a second and uses the median of the last seven echoes for distance, fill and the alert. Once the filter is full, a sustained change takes about four seconds to appear. A missing or out-of-range echo clears the filter immediately. The next valid echo starts a new series.

Configure the extension through `/api/extensions` using ID `hcsr04` and settings `trigger_pin`, `echo_pin`, `empty_dist_cm`, `full_dist_cm` and `alert_percent`. Its `distance_cm`, `fill_percent` and `low_level` values appear under `extensions.hcsr04.values` in `/api/state` and on MQTT under `<base>/ext/hcsr04/`, with Home Assistant discovery. Without a valid echo the values are `null` in the API.

## Wired Ethernet (Waveshare ESP32-S3-ETH)

The onboard W5500 is supported through the ESP32 core's Ethernet/lwIP driver. Enable it explicitly;
other ESP32-S3 boards may use its pins for different peripherals. No additional library is needed.

After flashing this firmware, open Bridge > Network, select **Ethernet (Waveshare ESP32-S3-ETH)**
in the Connection selector and press **Save & Reboot**. Confirm the board type twice. Or use the current Wi-Fi address:

```sh
curl -X POST http://open-firenet.local/api/ethernet -d board=waveshare_s3_eth
curl -X POST http://open-firenet.local/api/restart
```

Alternatively, send `SETETH:waveshare_s3_eth` at 115200 baud over serial, then restart.
Connect the RJ45 port to your LAN; the bridge obtains its address through DHCP. The web interface,
REST API, MQTT, mDNS and OTA use the wired interface. Bridge > Network reports `ETH` when connected;
`/api/state` exposes `network_mode` and `ethernet_connected`. The factory Wi-Fi MAC remains the stable
bridge identifier used by the installer and MQTT; the Ethernet interface has its own MAC address.

Ethernet mode disables the Wi-Fi station, retaining its saved credentials. After 20 seconds without a
wired IP address (including after unplugging the cable), `Open-Firenet-Setup` opens for recovery.
It closes automatically when Ethernet obtains an address. The Ethernet driver keeps running so a
reconnected cable can recover without a restart. The board selection persists across firmware updates
that include Ethernet support. Older official firmware does not support this setting.

To return to Wi-Fi, POST `board=none` to `/api/ethernet`, or send `SETETH:none`, then restart.
Saving Wi-Fi credentials through `/api/wifi` or `SETWIFI` also selects Wi-Fi for the next restart,
including when provisioning through the installer.
The existing “forget Wi-Fi” action resets all preferences, including the Ethernet board selection.

Pin mapping: W5500 SCLK=GPIO13, MISO=GPIO12, MOSI=GPIO11, CS=GPIO14, INT=GPIO10, RST=GPIO9.
See [Waveshare's board documentation](https://docs.waveshare.com/ESP32-S3-ETH/Development-Environment-Setup-Arduino#10_eth_dhcp).
Display profiles are inactive in Ethernet mode because their pins can overlap the W5500's pins.

## Web interface

Once connected, open **`http://open-firenet.local`** in any web browser (or use the device IP assigned by your router).

<p align="center">
  <img src="assets/ui-desktop-controls.png" alt="Open Firenet Web UI - Direct Controls & MultiAir" width="760">
</p>

- **Modern glassmorphism UI**: mobile-first, responsive dark theme.
- **Language selector with flags**: 🇬🇧 English / 🇫🇷 Français / 🇮🇹 Italiano / 🇩🇪 Deutsch / 🇪🇸 Español instant toggle.
- **Live stove status header**: operational state (Off, Standby, Ignition, Start, Regulation, Cleaning, Burnoff, Splitlog), the start / stop button, the stove model and mainboard firmware once linked, room temperature, flame temperature, Wi-Fi RSSI. A red banner at the top of the page shows the stove errors by name (a bit the page does not know is shown as the code), and an amber one shows the stove's warnings by name: pellet lid or door open, flue gas flap open, not enough low pressure... (a bit the page does not know is shown as the code).
- **Your own layout of the Stove page**: *Customize the cards* lets you move every block (the state, each metric card, the controls) by dragging it or with arrows, make it narrower or wider, hide the metric cards, and choose 4 to 8 columns. The page is a list of lines, each with its own columns where blocks stack, so cards can sit beside the controls (which keep at least their usual width). While you arrange, the rest of the page is locked so a stray tap changes nothing. The layout is kept in your browser only: nothing is stored on the bridge.
- **Control Deck ("Stove Controls")** with segmented navigation:
  - **🔥 Direct Controls**:
    - Power **ON / OFF** toggle
    - **Operating Mode**: Manual, Auto (Thermostat), Comfort
    - **Target Room Temperature**: slider & stepper 14.0°C – 28.0°C (in Comfort mode)
    - **Heating Power**: slider & stepper 30% – 100% (in Manual / Auto modes)
    - **MultiAir 1 & 2** (dynamically displayed for MultiAir-equipped models):
      - Fan On / Off toggle
      - Speed regulation: **Auto** mode vs **Manual** levels 1 to 5
      - Convection trim / correction slider: **-30% to +30%**
    - Without a RIKA room sensor, the room temperature is shown as `--` (the stove reports a "no sensor" value)

<p align="center">
  <img src="assets/ui-desktop-schedule.png" alt="Open Firenet Web UI - Weekly Heating Schedule" width="760">
</p>

  - **📅 Weekly Heating Schedule**:
    - Independent schedule activation toggle (**Heating schedule active**) — works across all heating modes
    - **Setback Temperature (Eco)**: setback temperature applied outside scheduled heating slots (10.0°C – 25.0°C)
    - **14 Weekly time slots** (2 slots per day, Monday to Sunday; a stove with firmware 2.25 takes one slot a day, so the second one is hidden):
      - Native HTML5 time pickers (`HH:MM` start and end)
      - Quick copy actions (e.g. Monday $\rightarrow$ Weekdays or Full Week)
      - Per-day clear button (quick reset)
      - Single-click bulk apply with immediate CDC synchronization
  - **⚙️ Settings**:
    - **Eco mode** switch (enabled only when the stove reports that eco mode is possible)
    - **Frost protection** on/off and target temperature (4 – 10 °C)
    - **Thermostat**: room sensor calibration offset (-4.0 – +4.0 °C) and, on firmware 2.25, 2.28 and 2.29, the thermostat power level (1 – 4)
    - **Baking oven** target temperature (DOMO BACK only)

<p align="center">
  <img src="assets/ui-desktop-bridge.png" alt="Open Firenet Web UI - Bridge tab, Network: Wi-Fi, power saving, access to the page" width="760">
</p>

- **Bridge tab** (`/#bridge`), in four tabs:
  - **Network**: the **Connection** setting (Wi-Fi, or Ethernet on a Waveshare ESP32-S3-ETH, see [Wired Ethernet](#wired-ethernet-waveshare-esp32-s3-eth)); IP, signal strength, Wi-Fi scan, Wi-Fi reconfiguration & reset; **Wi-Fi power saving** (on by default; switch it off if the bridge often loses the Wi-Fi or should answer faster); **access to the page**, the extra names under which the bridge accepts to answer (see [Who can call the API](#who-can-call-the-api))
  - **MQTT**: broker settings and connection status (see [MQTT](#mqtt))
  - **System**: firmware version, uptime, cause of the last restart, free memory and chip temperature; **firmware update** from the latest release (check, install, optional automatic check; installation only while the stove is off); delay between frames sent to the stove (50 – 600 ms, default 150 ms); size of the history of the exchanges with the stove (16 or 32 kB, 256 kB on the [PSRAM version](#psram-version)); **restart** of the bridge
  - **Screen** (after System): the board with a screen (LilyGO T-Dongle-S3 or ESP32-S3 Pocket Dongle), the screens shown and their order, the time per screen, rotating the picture by 180°, the language of the texts, the backlight level and its dimming after inactivity (T-Dongle-S3 only: the Pocket Dongle's backlight is not driven by the firmware) (see [Small screen](#small-screen-lilygo-t-dongle-s3-esp32-s3-pocket-dongle))

<p align="center">
  <img src="assets/ui-desktop-bridge-screen.png" alt="Open Firenet Web UI - Bridge tab, Screen: hardware, display settings and the screens shown" width="760">
</p>

<p align="center">
  <img src="assets/ui-desktop-diagnostics.png" alt="Open Firenet Web UI - Diagnostics tab: link with the stove, exchange log, all values" width="760">
</p>

- **Diagnostics tab** (`/#diagnostics`):
  - **Bridge health**: cause of the last restart, free memory and PSRAM, chip temperature, Wi-Fi disconnections, time since the stove's last message
  - **Diagnostic file**: one button downloads a single file to attach to a report (Wi-Fi name and MAC address masked); it includes the delay between frames
  - **Link with the stove**: USB CDC state, packet counters, protocol revision
  - **Exchange log**: real-time console of the raw frames exchanged with the stove, with sanitized WiFi credentials (identical consecutive lines are merged), and its download button
  - **All values**: every value reported by the stove, with its name (temperatures, pellet consumption, auger & exhaust fan, air flaps, runtime hours, service countdown, error and warning codes, error counters, versions...)

### Mobile Interface

<p align="center">
  <img src="assets/ui-mobile.png" alt="Open Firenet - Mobile Interface, Stove tab" width="320">
  <img src="assets/ui-mobile-bridge.png" alt="Open Firenet - Mobile Interface, Bridge tab" width="320">
</p>

---

## Stove compatibility

What matters is the **mainboard firmware version** of the stove (menu Info on the stove screen), not the model: each firmware generation speaks its own variant of the protocol. At startup the bridge tries each variant in turn and keeps the one the stove answers (about 6 seconds on the first boot, immediate afterwards).

| Mainboard firmware | Status | Notes |
|:---:|:---|:---|
| **2.30** (e.g. INDUO) | ✅ Supported | All values and settings, wood operation included (bridge firmware 4.1 or later). Reported working on one stove so far, an INDUO, in pellet and in split log operation ([#89](https://github.com/openfirenet/open-firenet/issues/89)) |
| **2.29** (e.g. DOMO, DOMO BACK, PRIMO MULTIAIR, SUMO) | ✅ Supported | All values and settings. A SUMO can be on 2.25 or on 2.29: check its menu Info ([#145](https://github.com/openfirenet/open-firenet/issues/145)) |
| **2.28** (e.g. LIVO, INDUO II, SONO) | ✅ Supported | All values and settings, MultiAir included (no baking oven on these stoves) |
| **2.26 / 2.27** (e.g. INDUO) | ✅ Supported | All values and settings (no MultiAir / baking oven on these stoves) |
| **2.25** (e.g. SUMO) | ✅ Supported | Few reports so far. Bridge firmware 4.9 or later; the stove model, versions and counters from 5.3; the error names, the warnings and the external request from 5.4. The bridge reads the state, temperatures, inputs (pellet lid, external request), warnings and errors, stove model and version, and the counters (pellets burnt, hours, ignitions, errors), and sets the mode, the manual power, the room set point, the reduced set point, the frost protection, the thermostat power level and the weekly schedule (one time range a day, no per-day switch), and starts and stops the stove. Tried on stoves: the mode, the manual power, the room set point, the reduced set point, the frost protection switch, the start, the stop and the weekly schedule. **Not tried on a stove:** the frost protection temperature and the thermostat power level. No MultiAir on 2.25: the bridge has no code to read or set the MultiAir fans of these stoves. Room temperature in whole degrees. Please send the diagnostic file if you try it. Protocol notes in [PROTOCOL.md](PROTOCOL.md) |
| **Older than 2.25** | ❌ Not supported | No support is planned: have the stove's mainboard updated to 2.25 or later |

### ANIMO stoves

ANIMO is RIKA's second make: same mainboards and same firmware, so the table above applies to them too, and the bridge works in the same way. The stove tells which make it is set to, and the bridge shows ANIMO and the ANIMO model name on its page, in the API (`stove.brand`, `stove.model_name`) and over MQTT. ANIMO numbers its models on its own:

| Model ID | Model Name | MultiAir |
|:---:|:---|:---|
| **`1`** | **ANIMO AVITO** | MultiAir 1 & 2 (option) |
| **`2`** | **ANIMO AVITO SLIM** |  |
| **`3`** | **ANIMO AVITO RAO** |  |
| **`4`** | **ANIMO ADEVO** |  |
| **`5`** | **ANIMO PURE** ([#112](https://github.com/openfirenet/open-firenet/issues/112), firmware 2.29) | MultiAir 1 & 2 (option) |
| **`6`** | **ANIMO ADUO** | MultiAir 1 & 2 (option) |
| **`7`** | **ANIMO AMITO** |  |
| **`8`** | **ANIMO ARONDO** |  |
| **`9`** | **ANIMO ADUO 2** |  |

---

## MultiAir Compatibility

The MultiAir settings are displayed in the Web UI when the stove reports one of these models, which RIKA sells with MultiAir:

| Model ID | Model Name | MultiAir Hardware |
|:---:|:---|:---|
| **`4`** | **RIKA ROCO MULTIAIR** | MultiAir 1 & 2 |
| **`13`** | **RIKA DOMO** | MultiAir 1 & 2 |
| **`17`** | **RIKA PARO** | MultiAir 1 & 2 |
| **`22`** | **RIKA SONO** | MultiAir 1 & 2 |
| **`23`** | **RIKA DOMO BACK** | MultiAir 1 & 2 |
| **`25`** | **RIKA SUMO MULTIAIR** | MultiAir 1 & 2 |
| **`26`** | **RIKA CONNECT** | MultiAir 1 & 2 |
| **`29`** | **RIKA PRIMO MULTIAIR** | MultiAir 1 & 2 |

ANIMO numbers its models on its own: on an ANIMO stove the card shows for the AVITO (1), PURE (5) and ADUO (6), which ANIMO sells with MultiAir as an option. On any other model the card is hidden, and a link "My stove has MultiAir: show its settings" brings it up: use it if your stove is equipped and not in this list, and tell us so that we add it.

On a stove with firmware 2.25 the bridge cannot read or set the MultiAir fans (no numeric code for them is known): the commands are ignored.

---

## REST API V2

The API is described in [`openapi.yaml`](openapi.yaml) (OpenAPI 3.0): endpoints, fields, types, units and ranges. A test (`test/openapi_test.py`) keeps it in line with the firmware.

Open Firenet V2 provides a clean, unified REST JSON API with natural units (temperatures in °C as floats, power as percentage integers, clean mode strings):

| Endpoint | Method | Description |
|---|---|---|
| `/api/state` | GET | **V2 Unified state**: device info, stove telemetry, sensors, controls, and MultiAir / schedule status |
| `/api/controls` | GET | Current controls in JSON format |
| `/api/controls` | POST | **Set controls**: accepts clean JSON payload (partial updates supported). `/api/control` is accepted too |
| `/api/schedule` | GET | **Weekly schedule**: active toggle, setback temperature, and 14 time slots |
| `/api/schedule` | POST | Update weekly schedule, slot timings, and setback temperature |
| `/api/version` | GET | Firmware version, build date, and target platform |
| `/api/update` | GET / POST | Firmware update from the latest release: status, `{"action": "check"}`, `{"action": "install"}` (only while the stove is off), automatic check settings |
| `/api/restart` | POST | Software restart of the ESP32 bridge |
| `/api/scan` | GET | Wi-Fi networks seen by the bridge (the first call starts a scan and answers `202`) |
| `/api/wifi` | POST | Set the Wi-Fi network (`ssid`, `pass`, form fields), then restart; also selects Wi-Fi instead of Ethernet |
| `/api/ethernet` | GET / POST | Ethernet board (`none` or `waveshare_s3_eth`), applied after a restart |
| `/api/extensions` | GET / POST / PUT | Extension settings, values, and shared I2C pins |
| `/api/access` | GET / POST | Extra names under which the bridge accepts to answer; set, change or remove the password |
| `/api/wifi_power_saving` | GET / POST | Wi-Fi power saving, on or off |
| `/api/mqtt` | GET / POST | MQTT settings and connection status |
| `/api/txgap` | GET / POST | Delay between frames sent to the stove, in ms (50–600, default 150) |
| `/api/log_size` | GET / POST | Size of the history of the exchanges with the stove, in kB (16 or 32; 256 on the PSRAM version), applied at the next restart |
| `/api/display` | GET / POST | Small screen of the bridge (boards that have one): the board, which screens, in which order, seconds per screen |
| `/api/forget` | POST | Erase the saved settings (Wi-Fi network, MQTT, frame delay, Ethernet board...; the password stays) and restart into the `Open-Firenet-Setup` network |
| `/log` | GET | Plain-text log of the exchanges with the stove |

### Who can call the API

Since firmware 4.0 the bridge answers its own page and programs on your network (Home Assistant, the installer, scripts, `curl`), and refuses a page of another website opened in a browser.

- It answers at its **IP address**, at `open-firenet.local`, and at a name without a dot. Under any other name, for example the one your router gives it, it answers `403` with a JSON that says so (`refused`, `host`, `ip`), until you add that name in the Bridge tab, section "Access to the page".
- Commands are only accepted on `POST` and `PUT`.
- **Password** (optional, off by default, firmware 6.0): once you set one, the page and the API ask for it, user name `admin`. See [Password](#password).
- Until the stove has sent its settings, a few seconds after the bridge starts, a command is refused with `503` (`stove_not_ready`, with a `Retry-After` header): send it again.
- On a stove with firmware 2.25, a command with nothing the bridge can send to such a stove is refused with `422` (`not_accepted`).

### Password

The page and the API can ask for a password, so that other devices on your network cannot read the stove or change its settings. It is off by default.

- **Setting it**: in the Bridge tab, section "Access to the page" (or with `POST /api/access`, field `password`; an empty one removes it). Once a password is set, changing or removing it asks for the current one. On a bridge that has an update password (set with the installer) and no page password yet, the page asks for the update password first. Over USB, the installer or the serial command `SETWEBPASS:<password>` sets one too. Removing the password from the page restarts the bridge, so that wireless updates stop asking for it; removed over USB, they ask for it until the bridge is unplugged and plugged in again.
- **One password**: it is also the password of wireless updates.
- **Clients**: browsers ask for it once and remember it. Home Assistant asks for it when you add the bridge, and again if it changes. For scripts: `curl --digest -u admin:PASSWORD http://open-firenet.local/api/state`, or `HTTPDigestAuth("admin", password)` with Python `requests`.
- **How**: HTTP Digest authentication, so the password itself never crosses the network. The bridge speaks plain HTTP: the data you read and the commands you send still travel in clear on your network, but a captured request cannot be sent again. `/api/version` stays open (it tells whether a password is asked, `auth`). After 5 wrong passwords from one address, that address waits 30 seconds, then longer.
- **Forgotten password**, or one set by someone else on your network: plug the bridge into a computer by USB and set a new one with the installer, or send `SETWEBPASS:` (empty) to remove it. "Forget WiFi" in the Bridge tab keeps it.

### `GET /api/state` example

```json
{
  "device": {
    "name": "Open Firenet",
    "version": "x.y.z",
    "ip": "192.168.1.93",
    "mac": "34:85:18:XX:XX:XX",
    "wifi_ssid": "MyWiFi",
    "wifi_rssi": -43,
    "uptime_seconds": 3600,
    "free_heap": 118000,
    "connected": true
  },
  "stove": {
    "state": "standby",
    "state_code": 1,
    "state_label": "Standby",
    "sub_state": 0,
    "is_burning": false,
    "has_error": false,
    "error_code": 0,
    "error_sub": 0,
    "warning_code": 0,
    "model": 13,
    "model_name": "DOMO",
    "brand": "RIKA",
    "mainboard_version": "2.29",
    "firmware_build": "58512"
  },
  "sensors": {
    "room_temperature": 23.4,
    "room_sensor_connected": true,
    "combustion_temperature": 19.0,
    "board_temperature": 28.0,
    "pellets_total_kg": 7065,
    "pellet_hours": 4354,
    "log_runtime": 0,
    "log_runtime_hours": 0,
    "service_countdown_kg": 699,
    "fan_speed_rpm": 0,
    "auger_speed_rpm": 0,
    "power_actual_percent": 0,
    "air_flaps_percent": 0.0,
    "air_flaps_target_percent": 0.0,
    "external_request": true,
    "ignition_count": 1671,
    "on_off_cycles": 122
  },
  "controls": {
    "on": false,
    "mode": "comfort",
    "mode_code": 2,
    "target_temperature": 21.0,
    "power_percent": 70,
    "heating_times_active": false,
    "setback_temperature": 16.0,
    "convection_fan1_active": true,
    "convection_fan1_level": 0,
    "convection_fan1_area": 10,
    "convection_fan2_active": false,
    "convection_fan2_level": 0,
    "convection_fan2_area": 0,
    "frost_protection_active": true,
    "frost_protection_temperature": 8.0,
    "bake_target_temperature": 180,
    "room_temperature_offset": 0.0,
    "thermostat_power_level": 3,
    "eco_mode": false,
    "eco_mode_possible": false
  },
  "version_ack": true,
  "version_frame": "V3",
  "generation": 1,
  "raw_sensors": { "roomTemp": 234, "flame": 19, "statusWarning": 0, "airFlaps": 0, "...": "every stove record by name" }
}
```

- `room_temperature` is `null` and `room_sensor_connected` is `false` when no RIKA room sensor is connected.
- `external_request` is the stove's external request input (the contact a room thermostat or an interlock is wired to), as the stove reports it. Over MQTT it is `openfirenet/sensors/external_request`. On firmware 2.25 it is read from the stove's code `017`.
- `ignition_count` and `on_off_cycles` are the stove's lifetime counters of ignitions and of on / off cycles, as in its Info menu (`null` until the stove has sent them). Over MQTT: `openfirenet/sensors/ignition_count` and `openfirenet/sensors/on_off_cycles`, with Home Assistant discovery entities.
- `stove.model`, `stove.model_name`, `stove.brand`, `stove.mainboard_version` and `stove.firmware_build` are `null` until the stove has sent them (the bridge is not linked yet).
- `usb.host_connected` is `true` once a USB host (the stove) has detected the bridge on the board's native USB port, and `usb.rx_bytes` counts the bytes received from the stove since boot. `false` / `0` usually means the stove is plugged into the wrong port of the board (UART / COM), a charge-only cable, or a stove that is off.
- `numeric_link` is `true` for a stove on firmware 2.25 or older, which speaks numeric frames. Its `error_code` has its own bit layout ([PROTOCOL.md](PROTOCOL.md)).
- `version_frame` tells which protocol variant the stove answered: `V3` (firmware 2.29), `V28` (2.28), `V1` (2.26 / 2.27). It is `?` as long as no text version frame was acknowledged, which is the case of a stove on firmware 2.25 (it speaks numeric frames, see [PROTOCOL.md](PROTOCOL.md)).
- `raw_sensors` holds every value reported by the stove under its name; the names follow the official RIKA ones (`statusWarning`, `airFlaps`, `errCount0`...), see [PROTOCOL.md](PROTOCOL.md).

### `POST /api/controls` (Direct controls & MultiAir)

Send a JSON object with `Content-Type: application/json`. Partial updates are fully supported:

```bash
# Set target temperature to 21.0 °C in Comfort mode
curl -X POST http://open-firenet.local/api/controls \
  -H "Content-Type: application/json" \
  -d '{"target_temperature": 21.0, "mode": "comfort"}'

# Turn the stove ON at 80% power
curl -X POST http://open-firenet.local/api/controls \
  -H "Content-Type: application/json" \
  -d '{"on": true, "power_percent": 80}'

# Configure MultiAir Fan 1: turn ON in Auto mode with +10% convection trim
curl -X POST http://open-firenet.local/api/controls \
  -H "Content-Type: application/json" \
  -d '{
    "convectionFan1Active": true,
    "convectionFan1Level": 0,
    "convectionFan1Area": 10
  }'
```

Supported fields:
- **Power & Mode**:
  - `on` (or `onOff`): boolean or `0`/`1`
  - `mode`: string (`"manual"`, `"auto"`, `"comfort"`) or integer (`0`, `1`, `2`)
  - `power_percent` (or `power`, `heatingPower`, `targetStage`): integer (`30` – `100`)
  - `target_temperature` (or `temperature`, `roomTarget`): float in °C (`14.0` – `28.0`)
- **MultiAir Fans (1 & 2)**:
  - `convectionFan1Active` / `convectionFan2Active`: boolean or `0`/`1`
  - `convectionFan1Level` / `convectionFan2Level`: integer (`0` = Auto, `1`–`5` = manual speed level)
  - `convectionFan1Area` / `convectionFan2Area`: integer (`-30` to `+30`%)
- **Frost Protection (Hors-Gel)**:
  - `frostProtectionActive` (or `frost_protection_active`): boolean or `0`/`1`
  - `frostProtectionTemp` (or `frost_protection_temperature`, `frost_protection_temp`): integer in °C (`4` – `10` °C, step 1, or ×10 `40` – `100`)
- **Baking Oven (DOMO BACK)**:
  - `bakeTarget` (or `bake_target_temperature`, `bake_target`, `bakeTemp`, `bake`): integer in °C (`130` – `340` °C, DOMO BACK model 23)
- **Room Temperature Offset Calibration**:
  - `roomTempOffset` (or `room_temperature_offset`, `room_temp_offset`, `tempOffset`): float in °C (`-4.0` – `+4.0` °C, step 0.1) or integer in tenths (`-40` – `+40`)
- **Eco mode** (when `eco_mode_possible` is `true`):
  - `ecoMode` (or `eco_mode`): boolean or `0`/`1`
- **Thermostat power level** (firmware 2.25, 2.28 and 2.29; read back as `thermostat_power_level`):
  - `thermostat_power_level` (or `roomSensorPower`, `room_sensor_power`, `power_request`): integer `1` – `4`

On firmware 2.26 / 2.27 the settings are sent in the order of their own record table (no baking oven record).
On firmware 2.28 the settings are sent as on 2.26 / 2.27.

---

### Weekly Heating Schedule API (`/api/schedule`)

The heating schedule controls heating windows across the 7 days of the week (2 slots per day; 1 on a stove with firmware 2.25, see below). Time slots are encoded over the wire as decimal integers: `(StartHH * 100 + StartMM) * 10000 + (EndHH * 100 + EndMM)`. For example, `06:00` to `08:30` is encoded as `6000830`, and `0` indicates a disabled slot.

#### `GET /api/schedule`

```bash
curl http://open-firenet.local/api/schedule
```

Example response:
```json
{
  "ok": true,
  "active": true,
  "heatingTimesActive": 1,
  "setback_temperature": 16.0,
  "setBackTemp": 160,
  "slots": {
    "heatTimeMon1": 6000800,
    "heatTimeMon2": 17002200,
    "heatTimeTue1": 6000800,
    "heatTimeTue2": 17002200,
    "heatTimeWed1": 6000800,
    "heatTimeWed2": 17002200,
    "heatTimeThu1": 6000800,
    "heatTimeThu2": 17002200,
    "heatTimeFri1": 6000800,
    "heatTimeFri2": 23002330,
    "heatTimeSat1": 7302300,
    "heatTimeSat2": 0,
    "heatTimeSun1": 8002230,
    "heatTimeSun2": 0
  }
}
```

#### `POST /api/schedule`

Partial updates are supported. You can activate/deactivate the schedule, adjust the setback temperature, and modify individual slots:

```bash
# Enable schedule, set setback temperature to 16.5 °C, and program Monday slot 1 (06:30 -> 08:30)
curl -X POST http://open-firenet.local/api/schedule \
  -H "Content-Type: application/json" \
  -d '{
    "heatingTimesActive": true,
    "setback_temperature": 16.5,
    "heatTimeMon1": 6300830
  }'

# Disable Tuesday slot 2
curl -X POST http://open-firenet.local/api/schedule \
  -H "Content-Type: application/json" \
  -d '{"heatTimeTue2": 0}'
```

Supported fields:
- `heatingTimesActive` (or `scheduleActive`): boolean or `0`/`1`
- `setback_temperature` (or `setBackTemp`): float in °C (e.g. `16.5`) or raw integer ×10 (`165`)
- `heatTimeMon1`, `heatTimeMon2`, `heatTimeTue1`, ..., `heatTimeSun2`: integer slot encoding (`0` = disabled)

**Stoves with firmware 2.25** take one range a day: only `heatTime<Day>1` is used and the second slot is always `0`. `GET /api/schedule` and `GET /api/state` tell it with `slots_per_day` / `schedule_slots_per_day` (`1` instead of `2`), and `GET /api/schedule` adds `day_ranges`: the range of each weekday (`Sun` ... `Sat`) as `start` and `end` in minutes since midnight, as the stove holds it. The switch of each day cannot be read or set on these stoves. A save writes only the days that changed.


---

## MQTT

Optional and off by default. The bridge can publish the stove state to an MQTT broker and accept commands from it, for home automation systems other than Home Assistant (Jeedom, openHAB, Node-RED, Domoticz...). Set it up in the **Bridge** tab of the web page (broker address, port, user, password, base topic), or with `POST /api/mqtt`.

| Topic | Direction | Content |
|---|---|---|
| `openfirenet/availability` | bridge → broker | `online` / `offline` (retained; `offline` is the last will, sent by the broker when the bridge disappears) |
| `openfirenet/state` | bridge → broker | JSON with the `device`, `stove`, `sensors`, `controls` and `schedule` objects (retained). Published when something changes, at most every 5 s and at least every 60 s |
| `openfirenet/<section>/<name>` | bridge → broker | The same values, one per topic (retained), e.g. `openfirenet/sensors/room_temperature`, `openfirenet/stove/state`, `openfirenet/controls/on`, `openfirenet/schedule/heatTimeMon1`. Published when the value changes |
| `openfirenet/set` | broker → bridge | A command as JSON, same fields as `POST /api/controls`, e.g. `{"on": true, "target_temperature": 21}` |
| `openfirenet/set/<name>` | broker → bridge | One value, e.g. `openfirenet/set/target_temperature` with payload `21` (whole degrees), `openfirenet/set/on` with `true` / `false` / `ON` / `OFF`, `openfirenet/set/mode` with `manual` / `auto` / `comfort`, `openfirenet/set/power_percent` with `70` |

`openfirenet` is the default base topic; change it if you have several bridges. `openfirenet/device/connected` tells whether the bridge is linked to the stove; until it is, only the `device` values are published.

Notes:
- Commands must not be published with the retain flag: a retained command is ignored, as the broker would replay it at every reconnection.
- Commands are ignored while the stove is not linked.
- MQTT 3.1.1, over plain TCP or over TLS (see below). Values are published with QoS 0; commands are subscribed with QoS 1.
- If the broker is unreachable the bridge retries on its own, every 10 s (every 30 s with TLS). The link with the stove is not affected.

### Encrypted connection (TLS)

Tick **Encrypted connection (TLS)** in the MQTT card for a broker that listens with TLS, usually on port 8883. The bridge then checks the broker's certificate:

- **Without anything else**, the certificate must be signed by a public authority, for the name you entered as broker address: this fits a hosted broker, or a home broker with a Let's Encrypt certificate.
- **With the certificate of your own authority** pasted in the field below (PEM text, starting with `-----BEGIN CERTIFICATE-----`), the broker's certificate must be signed by that authority. This fits a home broker with a self-made certificate. The name in the certificate is then not checked, as such a broker is usually reached by its IP address.

Encryption is demanding for this small chip: it takes about 50 kB of its memory while connected, and more for a few seconds at each connection attempt, which are therefore made every 30 seconds instead of every 10. On a broker of your local network, plain MQTT remains the simplest choice; use TLS when the broker requires it or is outside your network.

The status says "Certificate not trusted" when that check fails, and "Secure connection failed" when the TLS dialogue fails for another reason (for example TLS ticked on the plain port).

### Home Assistant discovery

With **Home Assistant discovery** ticked in the MQTT card (off by default), the bridge also publishes the configuration messages of Home Assistant's MQTT integration, under `homeassistant/`: the stove then appears by itself in Home Assistant, as one device with a thermostat (on/off, target temperature, manual / auto / comfort presets), the heating power, setback temperature, frost protection temperature and room temperature offset settings, the heating schedule, frost protection and eco mode switches, the sensors (room, combustion chamber and board temperatures, pellets consumed, pellet operating hours, split log operating time, service countdown, ignitions, on / off cycles, flue draft fan and pellet auger speeds, actual heating power, air flaps and their target, stove state, error code and sub-code, warning code) and the binary sensors (combustion active, stove error, external request, connected to the stove). Home Assistant needs its MQTT integration connected to the same broker.

Leave it off if you already use the [Open Firenet integration](#home-assistant-integration): you would get the stove twice. The integration remains the most complete way (MultiAir fans, weekly schedule slots, external temperature sensor). Unticking the option removes the entities from Home Assistant.

`GET /api/mqtt` returns the settings (never the password) and the connection status:

```json
{"enabled": true, "host": "192.168.1.10", "port": 1883, "user": "openfirenet", "password_set": true, "base_topic": "openfirenet", "discovery": false, "tls": false, "ca_set": false, "connected": true, "status": "connected"}
```

`POST /api/mqtt` accepts `enabled`, `host`, `port`, `user`, `password`, `base_topic`, `discovery`, `tls` and `ca_certificate` (JSON or form); a field left out keeps its value.

## Home Assistant Integration

For Home Assistant, use the official custom integration repository:  
**[openfirenet/open-firenet-ha](https://github.com/openfirenet/open-firenet-ha)**

Features:
- Single-step setup via UI Config Flow (enter `http://open-firenet.local` or IP)
- Native **Climate** entity with target temperature, presets (`manual`, `auto`, `comfort`) and heating power
- **Power** switch to start and stop the stove
- **MultiAir 1 & 2** fans, frost protection, room sensor calibration and bake temperature entities
- **Weekly schedule**: drawn as a Home Assistant schedule and copied to the stove with one button
- Sensors and binary sensors for temperatures, state, pellet consumption, errors and warnings
- **Firmware update** of the bridge from Home Assistant (with the PSRAM version on boards that take it)
- Local polling of the bridge API, no cloud

See the integration's README for the full list of entities.

---

## Contributing

Reports from your stove, tests, translations, documentation and code are all welcome: see [CONTRIBUTING.md](CONTRIBUTING.md) and the [Contribute page](https://openfirenet.github.io/contribute.html) of the website.

## Translations

The web page, the Home Assistant integration and the installer are in English, French, Italian, German and Spanish. Adding a language needs no programming: see [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Development

- **Web interface**: the page source is [`open-firenet/web/index.html`](open-firenet/web/index.html). It is stored gzip-compressed in the firmware: after editing it, run `python3 tools/gen_web_ui.py` and commit both `web/index.html` and the regenerated `open-firenet/web_ui.h` (CI checks that they match).
- **Tests**: `./test/build_and_test.sh` builds and runs the host tests (protocol, link, API command parsing) and the stove simulator; no hardware needed.
- **Protocol notes**: see [PROTOCOL.md](PROTOCOL.md).

---

## License

GNU Affero General Public License v3.0 or later (AGPL-3.0-or-later) — see [LICENSE](LICENSE)

Any derivative work, including commercial forks, must be distributed under the same license with the full source code made available.
