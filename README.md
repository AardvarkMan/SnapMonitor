# SnapMonitor

A read-only Wi-Fi status display for the **LILYGO T-Display-S3 1.9-inch
170x320** board and a Snapmaker U1 exposing its Moonraker HTTP API. The display
shows print state, filename, progress, approximate remaining and finish times,
temperatures, tool colors, job details and printer health when available.
It does not send print-control commands.
The [BIGTREETECH PopKnomi](https://neo.bttwiki.com/en/docs/pop-series/popknomi/)
is a similar status display; this is independent firmware, not PopKnomi software.

| Printing | Tools | Print complete |
|---|---|---|
| ![Mockup of the Print page](docs/images/screen-print.svg) | ![Mockup of the Tools page](docs/images/screen-tools.svg) | ![Mockup of the Print Complete page](docs/images/screen-complete.svg) |

*Mockups with sample data, not hardware screenshots.*
[See all screens](docs/screens.md).

## Setup and flashing

**Just installing on a board?** Follow [INSTALL.md](INSTALL.md) to flash a
ready-made image from your browser. The steps below build from source.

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

## Building a release image

Run `pio run -e t-display-s3 -t factory`. It writes
`dist/snapmonitor-t-display-s3-factory.bin` and a matching `.sha256`, and fails
if the layout or image checks do not pass. The image is written at address
`0x0` and contains:

| Offset | Contents |
|---|---|
| `0x0` | ESP32-S3 bootloader (DIO, 80 MHz, 16 MB) |
| `0x8000` | `default_16MB.csv` partition table |
| `0x9000` | NVS (settings), blank `0xFF` |
| `0xE000` | OTA data (`boot_app0.bin`), selects `app0` |
| `0x10000` | SnapMonitor application (`app0`) |

Because it covers NVS, installing this image erases settings with any flashing
tool, not only ESPHome Web. Local directory names are stripped from the binary.
The platform and libraries are version-pinned; two clean builds on one Windows
machine were identical, but identical output across machines is not verified.

To publish, build from a clean checkout of the release commit and attach both
files to a GitHub Release:
`gh release create <tag> dist/snapmonitor-t-display-s3-factory.bin dist/snapmonitor-t-display-s3-factory.bin.sha256`.

The ESPHome Web instructions reflect its local-file install behavior as checked
in December 2026 (erase all, then write the selected file at `0x0`, without
changing flash settings or validating the file). That site can change; recheck
it before a release. Installing this image through the site has not yet been
tested on hardware.

## Display controls

- Press **GPIO14** to cycle Print, Temperatures, Details, Health, Temperature
  History, Tools, Filament, Environment, AI Settings, Exceptions, Nozzles
  and Job.
- Briefly press **BOOT/GPIO0** to return to the Print screen. Hold BOOT for
  five seconds to open setup instead; releasing after a hold does not go home.
  Navigation is paused while the setup screen is visible.

Print shows a progress ring, state, filename, approximate time left, a
filament-color swatch and estimated finish. Beside the swatch, `ACT` means the
tool is confirmed active and `SEL` means selected; `?` indicates an unknown
tool or color. The finish is in UTC, uses the printer HTTP server's `Date`
header and is only shown while printing when both the header and remaining
time are available. `+1d` (or more) indicates a later UTC day. It depends on
the printer server's clock being correct and cannot account for future pauses.
No clock server is contacted. If the printer's clock or `Date` header is
missing or invalid, the finish shows `--`.

When the printer reports `complete` and Klipper is ready (or its state is not
reported), the display switches once to **Print Complete** at 100%, even if
the virtual SD position has reset. It shows the filename, actual print time,
elapsed time including heating and pauses, reported filament used, and the
job thumbnail if available. Missing statistics show `--` and an unavailable
thumbnail shows `NO IMAGE`. Print time excludes initialization and pauses;
filament used is the printer's reported extrusion length, not a weighed
measurement. Long filenames and values are truncated.

GPIO14 still moves to the next page, and BOOT returns to the completion page
while the printer continues reporting completion. The automatic switch occurs
once per observed completion, so it does not interrupt later navigation or
repeat merely because the connection drops and returns. Canceled or errored
jobs do not trigger it. The page is not a permanent job history: it clears
when the printer reports another state or data becomes unavailable or stale.

The other screens use larger text for their main values. Temperatures shows
the bed and the reported extruder, their targets and heater power state.
`HEATING` means the latest reported heater PWM is
nonzero, not that the temperature is necessarily rising; `POWER 0` is an
instantaneous reading, not a guarantee of cooling or holding. Details shows
elapsed wall time including heating and pauses, layer, M220 speed override,
the last G-code F rate, the reported tool number and primary filament color
as an RGB hex value and a large swatch. An unknown color has a neutral `?`.
Health shows the board's Wi-Fi RSSI, its IP,
printer availability and the latest printer message seen since startup. That
message may be old; it is not a printer log.
Temperature History plots recent nozzle and bed readings with separate,
automatically scaled ranges in degrees Celsius; the left labels give the
maximum and minimum for each plot. It stores at most 48 samples and five
minutes in RAM, with actual sample times along the horizontal axis. Gaps are
not joined, the history is cleared on disconnection or a gap over 30 seconds,
and nozzle history is cleared on a tool change or when tool identity is
unavailable. The Tools screen shows the printer-reported primary color for
each U1 tool, with a neutral `?` for unavailable colors. A confirmed active
tool is outlined and marked `ACTIVE`; a selected-only tool is marked `SELECT`.
The additional pages show:

- **Filament:** each tool's motion-sensor result (`OK`, `OUT`, `DIS` for
  disabled, or `--` for unknown), feeder state/error, and reported vendor and
  material. These are printer-reported sensor states, not a guarantee of
  remaining spool quantity.
- **Environment:** chamber temperature and part-cooling and chamber-fan
  commanded speeds, as percentages.
- **AI Settings:** the reported main detection switch and individual
  clean-bed, noodle, nozzle and wraphead switches and sensitivities. These are
  settings, not detections; the page cannot change them.
- **Exceptions:** the reported count and details of the first two exceptions,
  including their ID, index, code, level and message; `+N MORE` indicates
  additional entries not shown. Messages may be truncated.
- **Nozzles:** T0-T3 actual/target temperatures, reported switch counts (`SW`)
  and error counts (`ERR`). Counts are as reported by the printer, not
  necessarily lifetime totals.
- **Job:** slicer-estimated total duration, live filament used and planned
  total filament length (meters), and planned per-tool material weights
  (grams). These are not measurements of the remaining print or live
  per-tool consumption. A thumbnail is shown when a supported image is
  available; otherwise the page says `NO IMAGE`.

The top banner highlights offline, paused, error and completed states on every
monitor screen. These are visual status indications, not audible alarms.
Values not reported by the printer show `--`. Printer data older than 30
seconds is treated as stale rather than displayed as live. The built-in font
displays ASCII only; other filename/message characters are replaced and long
text is truncated.

While the printer is connected and in standby, the screen dims after one
minute without button activity and switches to a moving idle screen after
three minutes. Once the printer has been continuously idle for one hour, the
backlight turns completely off. Standby, completed and canceled jobs count as
idle; switching among them does not restart the hour. The completion screen
stays visible until sleep or navigation. Either button wakes the screen and
still performs its usual action; after waking, it stays on for at least one
minute after the last button activity before sleeping again if still idle.
Printing, paused, reported error or exception, disconnected, stale and setup
states do not sleep, and a new print wakes the display. Because printer state
is polled, sleep and automatic wake may lag a status change. Losing reliable
printer status or restarting the monitor resets the idle timer.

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
objects does not hide core print status. Snapmaker's `extruder_index` is used
for the T0–T3 number; a generic `extruder` name alone is not enough. When
`real_extruder_stats` reports a physically active tool, Details labels it
**ACTIVE TOOL**; otherwise an explicitly indexed Klipper selection is labeled
**SELECTED TOOL**. When the sensor reports no active tool or an invalid state,
the number is unavailable. The displayed nozzle temperature comes from the
reported physical tool when available, otherwise the selected extruder.

If available, the U1's `print_task_config` supplies filament presence,
material and `filament_color_rgba` for that tool. The color is the printer's
configured or RFID-reported *primary* RGB color, not an optical measurement;
multicolor filament, alpha/transparency and inaccurate or default printer
settings cannot be represented faithfully by the swatch. No color is shown
without an explicit tool index, a reported loaded filament, a known material
and a valid color. Tool and color are read in the same Moonraker query; if the
color fields cannot be read, other optional status is retried without them.
Other printer firmware may
not expose these U1-specific fields, or may not report the same semantics.
See Snapmaker's [extruder status implementation](https://github.com/Snapmaker/u1-klipper/blob/main/klippy/kinematics/extruder.py)
and [print task configuration](https://github.com/Snapmaker/u1-klipper/blob/main/klippy/extras/print_task_config.py).
M220 is a speed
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

Additional U1-specific objects are read in a separate optional query:
`filament_motion_sensor e0_filament` through `e3_filament`, `filament_feed
left/right`, `print_task_config`, the extruders, `temperature_sensor cavity`,
`fan`, `fan_generic cavity_fan`, `defect_detection` and `exception_manager`.
Availability and semantics depend on the printer firmware. Unsupported,
invalid or failed optional data is not substituted with a guessed value and
does not prevent core status from being shown. A disabled runout sensor is
distinct from an unknown one. Feeder and filament descriptions come from the
printer, not a separate spool inventory.

The job page retrieves Moonraker file metadata separately and refreshes it at
most once per minute for the current filename. Its slicer estimates can be
missing or inaccurate. Planned weights are grouped by physical tool only when
the U1 provides a valid `extruder_map_table` covering every metadata weight;
otherwise all per-tool weights show `--`. The mapping reflects reported
configuration and may not represent later changes during a print. The preview
supports a non-interlaced **96x96, 8-bit RGB or RGBA PNG**, at most 16 KiB,
without palette or tRNS chunks, referenced by the file metadata; other
sizes/formats, missing images, failed downloads or decode
errors show `NO IMAGE`. A changed filename or lost printer connection clears
the cached image and metadata. No file or printer control is sent.

The display wiring follows LILYGO's
[T-Display-S3 example](https://github.com/Xinyuan-LilyGO/T-Display-S3/blob/main/examples/Arduino_GFXDemo/Arduino_GFXDemo.ino):
8-bit parallel ST7789, GPIO15 power and GPIO38 backlight. This targets the
non-AMOLED T-Display-S3 specifically; other LILYGO displays require different
settings. The latest monitoring additions and individual U1 firmware releases
have not been verified on physical hardware.