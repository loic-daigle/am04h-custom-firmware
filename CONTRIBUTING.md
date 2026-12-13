# Contributing

Thanks for helping! You don't need to write code to contribute: a test report from another
microscope is just as useful.

## Ways to help

* **Test it on another microscope.** The firmware is only tested on one Annlov AM04H with a
  **DM9H-MAIN-V7** board (see [Compatibility](README.md#compatibility)). If yours has the same
  board, open an issue with the brand and model, a photo of the board marking, what worked and
  what didn't. Dump your flash with an SPI programmer first.
* **Report a bug.** Open an issue with what you did, what happened and what you expected. Attach
  `LOG.TXT` from the root of the SD card (the firmware's own log) and say what **Setup > Version**
  shows.
* **Pick an open issue.** Issues labelled `help wanted` or `good first issue` are good places to
  start. Say in the issue that you're on it, so work isn't done twice.
* **Suggest a feature** in an issue first, so we can agree on how it fits before you build it.

## Building

You need Python 3 (GitHub Actions uses 3.12), `arm-none-eabi-gcc` and a dump of the stock flash (the repo has one:
`firmware/stock_dump.bin`).

```
pip install -r requirements.txt
python build.py firmware/stock_dump.bin
```

This writes `out/gp_cardvr_upgrade.bin` (SD card update), `out/FW_full.bin` (SPI programmer) and
`out/stock_gp_cardvr_upgrade.bin` (back to stock). For quick iterations on our code only:

```
python mod/make.py firmware/FW_v7e_full.bin out/dev_full.bin
```

[`mod/README.md`](mod/README.md) explains the code layout, how hooks work, and how to add a
feature or a menu item.

## Checks

Every change must pass the PC checks. They run the real firmware code, with our code inside, in
an ARM emulator, so most mistakes are caught before anything touches a microscope:

```
F=out/FW_full.bin
python mod/verify.py $F
python mod/test_system.py $F /tmp/ts.png
python mod/test_menu.py $F
python mod/test_motion.py $F
python mod/test_zoom.py $F
python mod/test_remote.py $F
python mod/test_uvc.py $F
python mod/test_power.py $F
python mod/test_dashcam.py $F
python mod/test_usb.py $F
python mod/audit.py $F          # layout rules on every screen
```

GitHub Actions runs the same build and checks on every push and pull request. When you change
behaviour, add a check for it to the matching `mod/test_*.py`.

## Rules of the code

* **Never brick a device.** Hooks only retarget existing `BL` / `B.W` call sites (`mod/hooks.py`),
  each with the address it must call today, so a mismatch stops the build. Every hook falls back
  to the stock code when it doesn't know what to do. Don't write to flash outside the SD update
  area.
* **Prove new code caves are dead.** Extra space comes only from stock code that can never run;
  `docs/dead_code.md` and `tools/deadcode/` show how that is checked.
* **Test on a device before calling it done**, if you have one. Say in the pull request what you
  tested on the device and what only in the emulator.
* **Keep docs true.** Update `CHANGELOG.md` for anything a user notices, and only describe what
  was actually checked.

## Pull requests

* One topic per pull request, with a short description of what changed and why.
* For a fix, say how you found the cause (log line, address in the stock code, test).
* By contributing you agree that your work is licensed under the project's
  **GPL-3.0-or-later** license (`LICENSE`).
