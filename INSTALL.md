# Install SnapMonitor from your web browser

This puts SnapMonitor on a **LILYGO T-Display-S3 1.9-inch (non-AMOLED,
170x320, ESP32-S3 with 16 MB flash)**. No programming tools are needed.

SnapMonitor is **not ESPHome firmware**. You are only using
[ESPHome Web](https://web.esphome.io/) as a browser-based USB installer. It does
not know about SnapMonitor or download it for you.

> **Installing this way erases the whole device**, including any saved Wi-Fi
> name, password, printer address, API key and the setup-page password. This
> applies to updates and reinstalls too. Afterwards, do the setup below again.

## What you need

- A desktop or laptop computer. ESPHome Web states that it needs Google Chrome,
  Microsoft Edge, another Chromium-based browser, or Firefox 151 or newer.
  Safari does not work, and phones and tablets are not covered by these steps.
  A work or school browser may block USB serial access.
- A USB-C cable that carries **data**. Some cables only charge.
- An internet connection to load ESPHome Web.
- Your 2.4 GHz Wi-Fi name and password, and your Snapmaker U1's IP address.

## 1. Download the firmware

From the [SnapMonitor Releases page](https://github.com/AardvarkMan/SnapMonitor/releases),
download **`snapmonitor-t-display-s3-factory.bin`**. If no release or no such
file is listed, it has not been published yet; ask your seller for it.

Do not use "Source code" archives, `firmware.bin` or any other `.bin` file.
ESPHome Web does not check that the file suits your board: it erases first and
then writes whatever you choose.

Optionally, compare the file with the published `.sha256` value
(Windows: `Get-FileHash <file>`; macOS: `shasum -a 256 <file>`).

## 2. Install it

1. Plug the board into the computer. Close anything else using its serial port
   (Arduino, PlatformIO, 3D-printing software or another browser tab).
2. Open <https://web.esphome.io/> and click **Connect**.
3. Choose the board's port, usually **USB JTAG/serial debug unit**, and confirm.
4. On the **ESP Device** card, click the **Install** button (the upload-arrow
   icon; hover to see its name).
   **Do not click "Prepare for first use"** - that installs ESPHome instead.
5. In **Install your existing ESPHome project**, choose
   `snapmonitor-t-display-s3-factory.bin`, then click **Install**. Ignore the
   instructions there about ESPHome Device Builder.
6. Keep the cable connected while it erases and installs, until it says
   **Installation complete**.
7. Press the board's **RST** button, or unplug it and plug it back in.

Do not use **Configure Wi-Fi** on ESPHome Web; SnapMonitor does not support it.

## 3. Set up SnapMonitor

1. The screen shows a `SnapMonitor-...` hotspot and a page password. Join that
   hotspot from your phone or computer. It has no Wi-Fi password and no
   internet; stay connected.
2. Open <http://192.168.4.1/> and sign in as `admin` with the password shown.
3. Enter your Wi-Fi name and password and the U1's IP address. Keep port 80 and
   leave the API key blank unless your printer needs one. Save.

The setup screen looks like this (mockup with made-up values; see
[all screens](docs/screens.md)):

<img src="docs/images/screen-setup.svg" width="320" alt="Mockup of the setup hotspot screen">

Do this somewhere private: the hotspot is unencrypted. See the
[README](README.md#setup-and-flashing) for details, button controls and
security limits. To change settings later, hold the **BOOT** button for five
seconds while SnapMonitor is running. This does not require reinstalling.

## If something goes wrong

| Problem | What to try |
|---|---|
| No port is listed | Use a data cable, a different USB port and no hub. Then use download mode (below). |
| "Failed to connect" or the port is busy | Close other programs and tabs that use the port, unplug, reconnect, or use download mode. |
| Installation stops part-way | Enter download mode and install the same file again. |
| Screen stays dark after installing | Press RST. SnapMonitor also turns the screen off after an hour of printer idle; press either front button. |
| Wrong file installed or device keeps restarting | Enter download mode and install the factory file. |

**Download mode:** hold **BOOT**, press and release **RST**, then release
**BOOT**. (Or hold BOOT while plugging in USB.) The screen may stay blank; this
is normal. The port may change, so click **Connect** again and reselect it. After
installing, press **RST**.

On Linux, your user may also need permission to use serial ports (commonly the
`dialout` group).

## Updating

Download the newer factory file and repeat the steps above. Your settings will
be erased, so have them ready. There is no over-the-air update.

To keep settings across an update, you need the developer method: install
PlatformIO and run `pio run -e t-display-s3 -t upload` from the source code.
Do not try this by putting an app-only file into ESPHome Web.
