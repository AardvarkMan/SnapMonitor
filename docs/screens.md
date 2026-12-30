# SnapMonitor screens

These are **mockups with sample data, not photos or screenshots of hardware.**
They were drawn from the firmware's layout code; colors, fonts and brightness
on the real 320x170 panel may look different. Filenames, readings, network
details and the password are made up, and the cube stands in for your job's
thumbnail. What you see depends on what your printer reports: missing values
show `--` or `?`. See [Display controls](../README.md#display-controls) for
what each value means.

Press **GPIO14** to move through pages 1–12, or briefly press **BOOT** to
return to page 1.

## Print status

| 1. Print | Print Complete (replaces page 1) |
|---|---|
| ![Mockup of the Print page at 63 percent](images/screen-print.svg) | ![Mockup of the Print Complete page with final statistics](images/screen-complete.svg) |

| Paused | Printer offline |
|---|---|
| ![Mockup of the Print page while paused](images/screen-paused.svg) | ![Mockup of the Print page with the printer offline](images/screen-offline.svg) |

## Detail pages

| 2. Temperatures | 3. Print Details |
|---|---|
| ![Mockup of nozzle and bed temperatures](images/screen-temperatures.svg) | ![Mockup of elapsed time, layer, speed and tool](images/screen-details.svg) |

| 4. Health | 5. Temperature History |
|---|---|
| ![Mockup of Wi-Fi and printer health](images/screen-health.svg) | ![Mockup of nozzle and bed temperature graphs](images/screen-history.svg) |

| 6. Tools | 7. Filament |
|---|---|
| ![Mockup of four tool colors with T1 active](images/screen-tools.svg) | ![Mockup of filament sensors and materials with T3 out](images/screen-filament.svg) |

| 8. Environment | 9. AI Settings |
|---|---|
| ![Mockup of chamber temperature and fan speeds](images/screen-environment.svg) | ![Mockup of AI detection settings](images/screen-ai.svg) |

| 10. Exceptions | 11. Nozzles |
|---|---|
| ![Mockup of the Exceptions page with none reported](images/screen-exceptions.svg) | ![Mockup of per-tool temperatures and counts](images/screen-nozzles.svg) |

| 12. Job | |
|---|---|
| ![Mockup of slicer estimates and thumbnail](images/screen-job.svg) | |

## Setup and idle

| Setup hotspot | Idle screen (standby, after three minutes) |
|---|---|
| ![Mockup of the setup hotspot instructions](images/screen-setup.svg) | ![Mockup of the idle screen](images/screen-screensaver.svg) |

The idle screen is dimmed on the device. After an hour of the printer being
idle the backlight turns off completely.
