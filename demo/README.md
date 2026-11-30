# Physical-device demo

`device-demo.mp4` is a screen recording of the Wifite Studio ARM64 build
running on a CardputerZero with the ST7789 320x170 panel. The capture reads the
device's `/dev/fb_lcd` framebuffer while physical uinput key events drive the
native LVGL UI through Dashboard, Targets, Live, Results, Config and Help.

The app was launched as the normal `kali` user with the screenshot fixtures
`WIFIZERO_DEMO_TARGETS=1` and `WIFIZERO_DEMO_LIVE=1`; no wifite2 scan or attack
was executed for this recording.
