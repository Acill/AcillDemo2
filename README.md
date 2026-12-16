# AcillDemo2

A multi-scene 50fps Amiga demo running in 640x256 HiRes (4 bitplanes, 16 colors) written in C and 68000 assembly. Designed to showcase advanced copper tricks, 3D textured and vector geometry, and multi-scene transitions while maintaining compatibility from a stock 68000 A500 up to an A4000/060.

**Requirements:** Kickstart 1.3 - 3.2+ | 68000+ CPU | 1MB RAM (512KB Chip + 512KB Fast, or 1MB Chip) | OCS, ECS, or AGA chipset

## Features
* **High-Resolution 640x256 Display:** Ultra-sharp HiRes display with double horizontal resolution and true 2:1 pixel aspect ratio graphics.
* **Curated 16-Color Palette:** 9 undithered FASTOCTREE logo shades plus 6 arcade/hardware/vector colors (gold, royal blue, cyan, purple, lavender, white).
* **Multi-Scene Transitions:** Dynamic stepped Copper sky gradients, horizon bars, full 640px scrolling perspective checkerboard floor, and smooth Copper venetian-blind transitions between scenes.
* **Scene 1 (Bouncing 3D Logo & Parade):** Bouncing 3D-extruded beveled "Acill Classics" logo (256x128 HiRes pixels) with squash-and-stretch physics, accompanied by a cel-animated Retro Hardware Parade (Commodore 64, Atari ST, NES, SNES, Mega Drive).
* **Scene 2 (Textured Cube & Vector Models):** Rotating 3D perspective-textured Cube (160x80 texture) flanked by real-time spinning cel-shaded 3D vector models of iconic retro systems.
* **Scene 3 (Mapped Sphere & Deep Space):** Spinning 3D shaded Sphere mapped with the Acill Classics logo, paired with a full 640px-wide 3-layer parallax starfield.
* **HiRes Scroller:** Full 640px-wide 50fps sine-wave scroller reading text from `scrolltext.txt`.
* **ProTracker Audio:** 4-channel ProTracker playback ("funky world") via Frank Wille's `ptplayer` (`__OSCOMPAT`, 68000–68060 safe).

## Usage / Installation
1. Copy both `AcillDemo2` and `AcillDemo2.info` to any drawer or disk on your Amiga.
2. Launch `AcillDemo2` from Workbench or AmigaShell.
3. Controls:
   * **Right Mouse Button:** Skip forward to the next scene.
   * **Left Mouse Button:** Exit cleanly and restore Workbench.

## Changelog
### v1.0
* Initial release featuring 3 complete 3D scenes (bouncing logo, textured cube with spinning vector consoles, mapped sphere), venetian blind transitions, and HiRes scroller.

---
**Author:** Paul R. Rezendes (Acill)
