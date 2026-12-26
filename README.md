# SnapMonitor

A read-only Wi-Fi status display for the **LILYGO T-Display-S3 1.9-inch
170x320** board and a Snapmaker U1 exposing its Moonraker HTTP API. The display
shows print state, filename, progress, approximate remaining time, bed
temperature and layer when available. It does not send print-control commands.
The [BIGTREETECH PopKnomi](https://neo.bttwiki.com/en/docs/pop-series/popknomi/)
is a similar status display; this is independent firmware, not PopKnomi software.

## Setup and flashing

1. Install [PlatformIO Core or the VS Code extension](https://platformio.org/install).
2. Copy `include/config.example.h` to `include/snapmonitor_config.h`. Set `CONFIG_READY`
   to `1`, enter your 2.4 GHz Wi-Fi SSID/password and the printer's IP address.
   The printer and board must be able to reach each other on the local network.
   Set `PRINTER_PORT` if needed and optionally `MOONRAKER_API_KEY`.
3. Connect the T-Display-S3 over USB. Run `pio run -e t-display-s3 -t upload`
   from this directory, or use the PlatformIO Upload button. If necessary, hold
   BOOT while plugging in the board to enter the ESP32-S3 download mode.
4. The board reconnects and polls every five seconds by default. Change
   `POLL_INTERVAL_MS` in `snapmonitor_config.h` and reflash to change the interval.

`snapmonitor_config.h` and `.pio` are ignored by Git. Credentials and any API key are
compiled into the firmware and readable by someone with access to the board or
firmware file; do not share it. This client uses **unencrypted HTTP**: an API
key and status data are visible on the network. Use only a trusted LAN; do not
expose Moonraker or the device to the internet. Wi-Fi passwords cannot contain
unescaped C string characters such as `"` or `\` in the configuration file.

## Compatibility and interpretation

Snapmaker publishes its [U1 Moonraker fork](https://github.com/Snapmaker/u1-moonraker).
The [U1 Home Assistant integration](https://github.com/kbaker827/ha-snapmaker-u1)
documents the stock LAN endpoint on port 80 (nginx proxy), with a key optional
for trusted clients; other installations may expose Moonraker on port 7125 or
require an API key/trusted-client configuration. Check your printer's actual
configuration rather than disabling authentication. Configure an existing
Moonraker key via `MOONRAKER_API_KEY` if required. The firmware only implements
HTTP and API-key authentication, not HTTPS or login-token authentication.

The display polls Moonraker's
[`GET /printer/objects/query`](https://github.com/Arksine/moonraker/blob/master/docs/external_api/printer.md)
for `print_stats`, `virtual_sdcard`, `webhooks`, and `heater_bed`. These objects
must be present; different printer firmware/configurations may return an error.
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
settings. Physical hardware and individual U1 firmware releases have not been
verified here.