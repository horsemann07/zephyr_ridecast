# STM32H7B3I-DK monochrome animation

This project plays a 16-frame, 1-bit black-and-white animation on the board's 480x272 LTDC LCD.

## Important source-image note
The uploaded source file is a single-frame PNG (389x219), despite its `.gif` filename. Its original animation frames were not present. The included loop is therefore a synthetic smooth 6% zoom-in/zoom-out effect generated from that still image; it is not the original GIF motion.

## Design
- Zephyr native Display API; no LVGL and no runtime GIF decoder.
- 16 packed monochrome frames in `src/image_bw_frames.h` (MSB-first; 1=white).
- Floyd-Steinberg dithering for 1-bit detail.
- RGB888 scanout format selected for the STM32 LTDC driver.
- Two LTDC framebuffers in the board's external SDRAM; one image-sized RGB888 staging buffer in SRAM.
- One rectangular `display_write()` per animation frame.

## Build
Run from your Zephyr workspace directory:

```powershell
west build -b stm32h7b3i_dk -p always -d ..\build\bw_animation ..\stm32_bw_animation
west flash -d ..\build\bw_animation
```

If your Zephyr checkout is older than v4.4, confirm the STM32 LTDC pixel-format configuration and board devicetree match your checkout before building. The current upstream board devicetree uses `PANEL_PIXEL_FORMAT_RGB_888`.
