# Physical-device demo

`device-demo.mp4` is a screen recording of the Wifite Studio 0.2.0 ARM64 build
running on a CardputerZero with the ST7789 320x170 panel. The capture reads the
device's `/dev/fb_lcd` framebuffer while physical uinput key events drive the
native LVGL UI through Dashboard, Targets (with wifite2's
`NUM ESSID CH ENCR PWR WPS CLIENT` columns), Settings (with wifite2 option
names), Live output (with wifite2's wording), Results and Help.

The app was launched as the normal `kali` user with the screenshot fixtures
`WIFIZERO_DEMO_TARGETS=1` and `WIFIZERO_DEMO_LIVE=1`; no wifite2 scan or attack
was executed for this recording. The frame was captured with the DarkCard
launcher's user service stopped so the app owns the framebuffer cleanly; the
service was restarted afterwards.
