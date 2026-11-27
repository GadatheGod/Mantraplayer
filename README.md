# Mantra Player

A Wi-Fi-controlled mantra player for the **LOLIN/WEMOS D1 mini (ESP8266)**. The full **11:07 Shiva Dhyana Mantra** recording is stored in onboard flash and decoded locally. Each trigger plays it once from the beginning. The default schedule is **07:00 and 19:00 India time (UTC+05:30)**.

You can play or stop the track, change the two daily times, or switch to a repeating interval from a browser. The board can host its own Wi-Fi network or join your home network. Audio goes to a **PCM5102A I²S DAC**, then to powered speakers or an amplifier's AUX input.

## Quick start for a programmed board

1. With power disconnected, [wire the DAC and audio jack](#wiring). Connect powered speakers to the DAC's line output.
2. Power the D1 mini over USB. Join Wi-Fi **`Mantra-OneShot`**, password **`mantra-0720`**.
3. Open **http://192.168.4.1** in a browser. Choose **Play once** to test the output and **Stop** to end playback.
4. For automatic clock synchronization, enter your **2.4 GHz** home Wi-Fi details on that page. Once connected, the setup network closes. Rejoin your home network and open `http://<player-ip>` using the IP shown by your router or in the serial log.
5. To keep using direct Wi-Fi without a router, use **Set clock from this device** after every restart. Check that the local time shown on the page is correct before relying on the schedule.

## Compatible boards

The instructions and included audio assume an **ESP8266 with 4 MB physical flash** and the **4 MB / 3 MB filesystem (`4M3M`)** layout. Use the full Arduino board ID in the table when compiling. Confirm the actual flash capacity of clones and bare modules.

| Board | Arduino board ID | I²S pins on the board: BCK / LRCK / DIN | Verification |
| --- | --- | --- | --- |
| LOLIN/WEMOS D1 mini (4 MB); core profile also covers D1 R2 | `esp8266:esp8266:d1_mini` | `D8` / `D4` / `RX` | Flashed and tested on a 4 MB D1 mini |
| D1 mini clone with 4 MB | `esp8266:esp8266:d1_mini_clone` | `D8` / `D4` / `RX` on clones with the standard layout | Compile-checked |
| NodeMCU 1.0 with 4 MB (ESP-12E, or equivalent ESP-12F dev board) | `esp8266:esp8266:nodemcuv2` | `D8` / `D4` / `RX` (GPIO3) | Compile-checked |
| WEMOS D1 R1 with 4 MB | `esp8266:esp8266:d1` | `D10` / `D9` / `D0` | Compile-checked |
| Generic 4 MB ESP8266 module exposing these pins (e.g., an ESP-12F) | `esp8266:esp8266:generic` | `GPIO15` / `GPIO2` / `GPIO3` | Compile-checked; needs a 3.3 V supply, boot-strapping, and USB–UART hardware |

The **GPIO numbers** are the same for all profiles above; the printed `D` labels are not. The D1 mini Lite and typical ESP-01/ESP8285 boards do not meet the storage or pin requirements. D1 mini Pro variants with 16 MB need a matching flash layout and different filesystem image parameters. **ESP32, ESP32-S2/S3/C3, and Arduino Uno are not targets for this firmware.**

## Wiring

### What you need

- A supported ESP8266 board and a USB **data** cable.
- A **PCM5102A I²S DAC breakout**. Breakouts with a built-in 3.5 mm stereo jack are simplest.
- Jumper wires, plus powered speakers or an amplifier with a line/AUX input.
- If the DAC has only output pads: a 3.5 mm **TRS stereo jack** and its pinout or a continuity meter.

![Wiring diagram: D1 mini to PCM5102A, then to a 3.5 mm stereo line-out](docs/wiring.svg)

### Digital side: ESP8266 outputs to DAC inputs

| D1 mini pin | ESP8266 GPIO | Direction | DAC pin or marking | Function |
| --- | --- | --- | --- | --- |
| `D8` | GPIO15 | ESP → DAC | `BCK`, `BCLK` | I²S bit clock |
| `D4` | GPIO2 | ESP → DAC | `LRCK`, `LCK`, `LRC`, `WS` | Left/right word clock |
| `RX` | GPIO3 | ESP → DAC | `DIN`, `SDIN` | I²S audio data. The header is marked `RX` because the pin normally serves as UART receive. |
| `G` / `GND` | — | Shared ground | `GND` | Connect the two boards' grounds. |
| `3V3` or `5V`, as required | — | Supply → DAC | `VIN`, `VCC`, or `3V3` | Check your specific breakout. Use 5 V only on an input explicitly rated for 5 V; use a regulated 3.3 V supply on a 3.3 V-only input. I²S signals are 3.3 V. |

- **`SCK` / `MCLK`:** The firmware uses three-wire I²S. On a PCM5102A breakout that exposes `SCK` and does not already tie it low, connect `SCK` to GND as documented for that module. `SCK` is separate from `BCK`.
- **`FMT` and mute:** If configurable, select standard I²S (`FMT` low on the PCM5102A) and make sure the output is unmuted (`XSMT` high). Many breakouts already set these with resistors or jumpers.
- **Boot straps:** GPIO15 must read low and GPIO2 high at reset. Keep the dev board's existing pull resistors and avoid DAC breakouts or external circuits that force either pin to the opposite state. GPIO0 should be high for normal boot and low only when entering the serial bootloader.
- **Shared UART:** GPIO3 is also connected to the USB–UART bridge on many dev boards. Don't send serial data during playback. On a bare module with an external adapter, disconnect the adapter's TX wire from GPIO3 after flashing if it drives the line. If an onboard bridge causes distorted audio, check its schematic for isolation on the RX line.
- **Bare modules:** Use a regulated 3.3 V supply with enough current for Wi-Fi and a 3.3 V-logic USB–UART adapter. For flashing, adapter TX goes to ESP GPIO3, adapter RX to ESP GPIO1, and grounds are shared.

### Analog side: DAC outputs to the jack

| TRS contact | DAC output | Signal |
| --- | --- | --- |
| Tip | `LOUT` / `L` | Left |
| Ring | `ROUT` / `R` | Right |
| Sleeve | `AGND` / output ground | Audio ground |

If the DAC already has a jack, just plug in a stereo AUX cable. If wiring a separate jack, confirm its solder lugs against the datasheet or with a continuity meter and a plug inserted. Leave any switched contacts unused. Keep the two audio outputs separate; the included mono recording is sent to both channels. **Never attach a jack or passive speaker directly to the ESP8266 pins.** The DAC output is line level; use powered speakers or an amplifier. Speaker outputs from a bridge-tied amplifier must not be wired to this grounded TRS jack.

## Web controls and scheduling

| Setting | Behavior |
| --- | --- |
| **Play once / Stop** | Play from the beginning or stop the current track. Pressing Play while already playing does not restart it. |
| **Enable automatic playback** | Turns the schedule on or off. Manual playback works either way. |
| **First time / Second time** | Two local times in 24-hour format. Defaults: `07:00` and `19:00`. |
| **Repeat interval** | `0` uses both daily times. A positive interval runs from the first time until midnight and ignores the second time. For example, first time `07:00`, interval `120` runs at `07:00`, `09:00`, `11:00`, and every two hours after that through `23:00`. |
| **UTC offset** | Fixed offset in minutes: `330` for India, `0` for UTC. Change it manually where daylight-saving time applies. |
| **Set clock from this device** | Copies the browser device's current time to the player. Useful when the player cannot reach an internet time server. |

The board does not play just because it powers on. A valid clock is required for scheduled playback, and missed times aren't replayed later. The board does not interrupt a track to start another. Schedule settings are saved in LittleFS; after a restart the clock must sync again because there is no battery-backed RTC.

## Build and flash

The commands below are for a Linux shell. On macOS or Windows, use the matching Arduino CLI, LittleFS tool, and serial port for that platform. In Arduino IDE, the matching board menu option is **Flash Size → 4MB (FS:3MB OTA:~512KB)**.

### 1. Install the build tools

Install [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/), Python 3, and `pyserial` (on Debian/Ubuntu, package `python3-serial`). Then clone this repository and install the pinned board core and libraries:

```sh
git clone https://github.com/GadatheGod/Mantraplayer.git
cd Mantraplayer

url=https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core update-index --additional-urls "$url"
arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls "$url"
arduino-cli lib install ESP8266Audio@2.4.3 ArduinoJson@7.4.3
```

### 2. Build the sketch and filesystem image

Run these commands from the repository root. Substitute your board ID from the compatibility table if needed. If Arduino CLI uses a non-default data directory, adjust `esp` to its `packages/esp8266` directory.

```sh
board=esp8266:esp8266:d1_mini
fqbn="${board}:eesz=4M3M,baud=460800"
build="$(mktemp -d)"
esp="$HOME/.arduino15/packages/esp8266"

arduino-cli compile --fqbn "$fqbn" --output-dir "$build" MantraOneShot
"$esp/tools/mklittlefs/3.1.0-gcc10.3-e5f9fec/mklittlefs" \
  -c MantraOneShot/data -p 256 -b 8192 -s 3121152 "$build/littlefs.bin"
```

### 3. Write both images

Keep the same shell open so the variables remain available. Run `arduino-cli board list` to identify the serial port. A CH340 bridge may show `Unknown` as the board name; this is normal. Close any open serial monitor before flashing.

```sh
port=/dev/ttyUSB0
python3 "$esp/hardware/esp8266/3.1.2/tools/esptool/esptool.py" \
  --chip esp8266 --port "$port" --baud 460800 write_flash \
  --flash_mode dio --flash_size 4MB \
  0x000000 "$build/MantraOneShot.ino.bin" \
  0x100000 "$build/littlefs.bin"
```

The sketch starts at `0x000000`. The LittleFS image starts at `0x100000` and ends immediately before `0x3FA000`. This leaves the reserved settings area intact. **Keep the image size, address, and `4M3M` layout together.** The old upload used a 1 MiB image at `0x300000` with a `4M2M` sketch. That missed the filesystem start and overlapped reserved flash at the end of the chip.

Flashing the LittleFS image replaces the audio and saved schedule. For a firmware-only update, use the same board settings and the already built sketch:

```sh
arduino-cli upload --port "$port" --fqbn "$fqbn" --input-dir "$build" MantraOneShot
```

### 4. Verify startup

```sh
arduino-cli monitor --port "$port" --config baudrate=115200
```

Press reset after opening the monitor. Look for `Mantra OneShot boot`, `Track: ready`, and either `Setup Wi-Fi: Mantra-OneShot` or `Home Wi-Fi: http://…`. Then open the web interface and press **Play once**. The log should report `Playback started`. Pressing **Stop** should return the page to `Idle`.

On the LOLIN D1 mini, clean restart, MP3 mounting, manual playback start/stop, saved settings, and a simulated 07:00 trigger were verified. Audible line-output quality with a physically connected DAC and speaker was not verified.

## Replace the recording

Keep the filename `mantra.mp3` in `MantraOneShot/data/`. The supplied file is mono MP3 at 22,050 Hz and 32 kbit/s (about 2.67 MB). For a similar encode from your own source:

```sh
ffmpeg -i source.wav -ac 1 -ar 22050 -c:a libmp3lame -b:a 32k mantra.mp3
```

Put the new file in `MantraOneShot/data/`, rebuild the LittleFS image and flash it. Leave room for filesystem overhead and settings; use the output of `mklittlefs` to confirm the image fits. The supplied recording is from [Shiva Dhyana Mantra (Mahashivratri Chant)](https://www.youtube.com/watch?v=Jy5o66NXgVs).

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No serial port | Try a known USB data cable in a direct USB port. Check that the USB bridge appears in the OS before changing drivers. |
| `Permission denied` on Linux | Check the serial device's group. On Debian/Ubuntu it is typically `dialout`; after adding your account, sign out and back in to refresh membership. |
| Cannot connect to the bootloader | Close the serial monitor, retry at `115200`, and disconnect the DAC if it changes the states of GPIO2 or GPIO15 at reset. For boards without auto-reset, hold GPIO0 low while resetting to enter flashing mode. |
| `Track: missing` | Verify both images were flashed, the sketch uses `4M3M`, and the LittleFS image was written at `0x100000`. |
| `Playing` but no sound | Confirm `BCK`, `LRCK`, and `DIN` against GPIO numbers, the DAC's power and mute settings, and that the speaker is powered and set to AUX. Check `SCK`/`MCLK` configuration. |
| Setup Wi-Fi not visible | The ESP8266 may already be on the home network. Check the router or serial log. If the saved network is unavailable, allow the board about 15 seconds to fall back to setup mode. |
| Browser can't open `192.168.4.1` | First join `Mantra-OneShot` and stay connected even if the phone reports no internet. Use `http://`, not `https://`. After home Wi-Fi setup, use the player's new IP. |
| Schedule didn't run | Check that automatic playback is enabled and the webpage shows the correct local time. Use the browser clock button after an offline restart. A nonzero interval uses only the first time as its starting point. |

## Repository layout

- [`MantraOneShot/MantraOneShot.ino`](MantraOneShot/MantraOneShot.ino) — Arduino sketch.
- [`MantraOneShot/data/mantra.mp3`](MantraOneShot/data/mantra.mp3) — audio included in the LittleFS image.
- [`docs/wiring.svg`](docs/wiring.svg) — wiring diagram for the D1 mini and PCM5102A.

Hardware references: [LOLIN D1 mini pinout](https://www.wemos.cc/en/latest/d1/d1_mini.html), [ESP8266Audio I²S pin assignments](https://github.com/earlephilhower/ESP8266Audio#i2s-dacs), and [TI PCM5102A datasheet](https://www.ti.com/lit/ds/symlink/pcm5102a.pdf).
