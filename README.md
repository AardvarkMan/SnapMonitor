# SnapMonitor

A read-only Wi-Fi status display for the **LILYGO T-Display-S3 1.9-inch
170x320** board and a Snapmaker U1 exposing its Moonraker HTTP API. The display
shows print state, filename, progress, approximate remaining time, bed
and active-nozzle temperatures, job details and printer health when available.
It does not send print-control commands.
The [BIGTREETECH PopKnomi](https://neo.bttwiki.com/en/docs/pop-series/popknomi/)
is a similar status display; this is independent firmware, not PopKnomi software.

## Setup and flashing

1. Install [PlatformIO Core or the VS Code extension](https://platformio.org/install).
   Connect the board via USB and run `pio run -e t-display-s3 -t upload`.
   To select a port explicitly, add `--upload-port COM5` (or your device's port).
   If necessary, hold BOOT while plugging in the board to enter download mode.
2. On first startup, join the `SnapMonitor-...` Wi-Fi hotspot shown on the
   display. **The hotspot has no Wi-Fi password.** Your phone may say this
   network has no internet; remain connected. Open **http://192.168.4.1/** in
   a browser and sign in with username `admin` and the separate page password
   shown on the display.
3. Enter the 2.4 GHz Wi-Fi SSID and password and the U1's IP address. Start
   with port 80 and leave the API key blank unless required. For an open
   network select the open-network checkbox. Save; the device restarts.
4. Once connected, the device shows its LAN IP address on the Health screen.
   Open `http://<device-ip>/` on that LAN to change settings, using the same
   `admin` login. Password fields are never filled with stored values: leave
   them blank to keep them, or use the checkboxes to clear them. The device
   polls the printer approximately every five seconds after each poll completes.

## Display controls

- Press **GPIO14** to cycle Print, Temperatures, Details and Health.
- Briefly press **BOOT/GPIO0** to toggle the larger-text view. Hold BOOT for
  five seconds to open setup instead; releasing after a hold does not toggle
  the view. Navigation is paused while the setup screen is visible.

Print shows a progress ring, state, filename and approximate time left.
Temperatures shows the bed and the *reported active* extruder, their targets,
and heater power state. `HEATING` means the latest reported heater PWM is
nonzero, not that the temperature is necessarily rising; `POWER 0` is an
instantaneous reading, not a guarantee of cooling or holding. Details shows
elapsed wall time including heating and pauses, layer, M220 speed override,
the last G-code F rate, and the active tool name. Health shows the board's
Wi-Fi RSSI, its IP, printer availability and up to two recent printer messages
seen since startup. Those messages may be old; they are not a printer log.
Values not reported by the printer show `--`. Printer data older than 30
seconds is treated as stale rather than displayed as live. The built-in font
displays ASCII only; other filename/message characters are replaced and long
text is truncated.

To reveal the login password again or recover after changing Wi-Fi, hold the
board's **BOOT/GPIO0 button** for five seconds while it is running. The setup
hotspot and password appear on screen. If configured Wi-Fi cannot connect for
30 seconds, the hotspot also starts automatically while the device continues
retrying. The hotspot closes after ten minutes whether or not Wi-Fi connects;
hold BOOT again to reopen it. Saving settings restarts the board.
No automatic captive-portal redirect is provided: enter the URL explicitly.

The setup hotspot is **open and unencrypted**. Nearby people can connect and
intercept traffic, including the page login, home Wi-Fi password and API key.
Use it only in a private place; the ten-minute timeout limits its availability,
not the risk while it is active. The settings page uses a separate generated
password, including on the LAN, but its HTTP login does not encrypt traffic.
Anyone with physical access can reveal the password. The printer connection is
also **unencrypted HTTP**. Use only a trusted LAN and never expose either
service to the internet.
Credentials are stored in the ESP32's nonvolatile storage, not encrypted by
this firmware; someone with physical/flash access can extract them. Erase
device flash before giving it away. Open networks are supported but provide no
Wi-Fi encryption. Only 2.4 GHz Wi-Fi is supported.

This version uses device storage rather than the earlier compile-time
`snapmonitor_config.h`; previous compile-time settings are not imported.

## Compatibility and interpretation

Snapmaker publishes its [U1 Moonraker fork](https://github.com/Snapmaker/u1-moonraker).
The [U1 Home Assistant integration](https://github.com/kbaker827/ha-snapmaker-u1)
documents the stock LAN endpoint on port 80 (nginx proxy), with a key optional
for trusted clients; other installations may expose Moonraker on port 7125 or
require an API key/trusted-client configuration. Check your printer's actual
configuration rather than disabling authentication. Configure an existing
Moonraker key in the configuration page if required. The firmware only implements
HTTP and API-key authentication, not HTTPS or login-token authentication.

The display polls Moonraker's
[`GET /printer/objects/query`](https://github.com/Arksine/moonraker/blob/master/docs/external_api/printer.md)
for `print_stats`, `virtual_sdcard`, `webhooks`, and `heater_bed`. These objects
must be present; different printer firmware/configurations may return an error.
The firmware separately discovers optional objects using `/printer/objects/list`
and reads `toolhead.extruder`, `gcode_move`, `display_status.message`, and
available `extruder` through `extruder3` objects. Failure to read optional
objects does not hide core print status. Active-nozzle data is shown only when
the reported active tool matches one of those extruder names. M220 is a speed
override, not measured motion speed. On the U1 Klipper source, `gcode_move.speed`
is the last G-code F value in mm/min; it is a commanded rate, not actual speed.
See Snapmaker's [Klipper status reference](https://github.com/Snapmaker/u1-klipper/blob/main/docs/Status_Reference.md)
and [G-code move implementation](https://github.com/Snapmaker/u1-klipper/blob/main/klippy/extras/gcode_move.py).
Optional or missing fields appear as `--`. On disconnection, authentication
failure or bad data the screen shows an error rather than stale print data.
Layer information depends on the slicer/printer reporting it. Progress uses
virtual SD file position, not necessarily slicer time progress. Remaining time
is a rough extrapolation from print duration and file progress, not the
printer's official ETA; early prints, pauses, tool changes and nonuniform
G-code can make it very inaccurate. It is omitted until at least 1% progress
and 60 seconds of print time, and while paused means remaining time after
resuming. A non-ready Klipper state overrides the displayed print state.

The display wiring follows LILYGO's
[T-Display-S3 example](https://github.com/Xinyuan-LilyGO/T-Display-S3/blob/main/examples/Arduino_GFXDemo/Arduino_GFXDemo.ino):
8-bit parallel ST7789, GPIO15 power and GPIO38 backlight. This targets the
non-AMOLED T-Display-S3 specifically; other LILYGO displays require different
settings. The multi-screen firmware and individual U1 firmware releases have
not been verified on physical hardware.