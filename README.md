# Wifite Studio

Wifite Studio is a native LVGL control panel for running the Kali `wifite2`
wireless auditor from the CardputerZero LCD. It replaces a typed command with an
always-dark 320×170 menu UI: scan nearby access points, choose a target, adjust
the run with wifite2's own option names, watch live output, and review captures
when the run ends. There is no light mode or theme toggle.

> Use this app only on networks you are authorized to assess. Wifite Studio
> does not bypass authorization requirements and does not enable a root
> service. It asks for your sudo password on the LCD when you start a run and
> invokes the packaged `/usr/sbin/wifite` as the normal launcher user.

## Highlights

- Always-dark native 320×170 CardputerZero UI with original icon artwork.
- Settings mirror wifite2 option names (`-i`, `-c`, `-2`/`-5`/`-ab`, `-p`,
  `-pow`, `-ic`, `--nodeauths`, `--num-deauths`, attack filters, and more).
- Scan results use wifite2's `NUM ESSID CH ENCR PWR WPS CLIENT` columns and its
  `Select target(s) (1-N)` prompt wording; live and result text follows
  wifite2's own messages rather than acting as a terminal emulator.
- wifite2-style defaults: quiet output, 2.4 GHz, no pillage, no forced crack
  skip, and deauthentication allowed; passive mode is an explicit opt-in.
- Targets come from `nmcli` (`network-manager` is installed with the package).
- Capture files are written to
  `~/.local/share/wifite-studio/captures` (or `$XDG_DATA_HOME/wifite-studio/captures`).
- Foreground APPLaunch app; no background service and no persistent root process.
- All wifite2 dependencies are installed by apt with the `.deb`.

## Controls

| Input | Action |
| --- | --- |
| `Z` / `C` / `F` / `X` or arrow keys | Move the selection on settings and target screens |
| `OK` / `Enter` | Activate the highlighted row or the screen's primary action |
| `4`–`8` | Press the five action buttons shown at the bottom of each screen |
| `Esc` | Go back; hold to exit the app |
| `Fn+H` | Show/hide the help overlay |
| `Fn+J` | Save an LCD screenshot |

The number keys match the on-screen action labels; no hidden letter shortcut is
used to start a run. When the sudo password dialog is open, printable keys type
the password, `OK`/`Enter` starts the run, and `Esc` cancels it.

## Installed files

- `/usr/share/APPLaunch/bin/wifizero_studio` — executable
- `/usr/share/APPLaunch/applications/wifite-studio.desktop` — launcher
- `/usr/share/APPLaunch/share/images/wifite-studio.png` — launcher icon
- `/usr/share/wifite-studio/{fonts,images}` — runtime assets
- `/etc/wifite-studio.conf` — locked dark-theme config (`dark_mode=yes`)

No sudoers rule, maintainer script, or systemd unit is installed. The app
itself runs as the normal launcher user.

## Dependencies

The ARM64 package declares these apt dependencies:

- Base runtime: `libc6`, `libstdc++6`, `libgcc-s1`, `libfreetype6`,
  `libpng16-16` / `libpng16-16t64`, `libjpeg62-turbo`, `zlib1g`
- Privilege helper: `sudo`
- Wireless audit stack: `wifite`, `aircrack-ng`, `reaver`, `tshark`,
  `ieee-data`, `net-tools`, `python3-chardet`, `bully`, `cowpatty`, `hashcat`,
  `hcxdumptool`, `hcxtools`, `macchanger`
- Scanning: `network-manager`, `iw`

## Build

Desktop simulator:

```sh
cmake --preset linux-x86-64
cmake --build --preset linux-x86-64-dbg -j4
./build/linux-x86-64/Debug/wifizero_studio
```

CardputerZero ARM64 `.deb`:

```sh
cmake --workflow --preset cp0-cross-package
ls -lh dist/*.deb
```

The workflow configures `cp0-cross`, builds `Release`, and runs CPack. CI uses
the same preset and uploads `dist/*.deb` as an artifact.

## Store submission

- Metadata: `app-builder.json`
- Launcher icon: `packaging/icon.png`
- Store screenshots: `screenshot/dashboard.png`, `screenshot/targets.png`,
  `screenshot/live.png` (all 320×170 PNG)
- Publish with `czdev publish --deb dist/wifite-studio_<version>-1_arm64.deb`

The first Store release also needs a physical-device demo video; see
`demo/README.md`.

## Source notes

`src/app/studio_ui.cpp` owns the five LVGL screens, fixed-dark palette, and input handling.
`wifite_config.cpp` builds the wifite2/nmcli argument vectors,
`pty_command.cpp` runs and captures the foreground PTY, and
`target_scan.cpp` parses `nmcli` output. `tools/generate_icons.py` regenerates
the committed PNG artwork.
