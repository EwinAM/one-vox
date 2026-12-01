<div align="center">

# ONEVOX

### One-fader vocal compressor

**Drag one line. Get a thick, upfront, finished vocal.**

<img src="docs/screenshot.png" width="360" alt="OneVox plugin screenshot">

[**⬇ Download for Windows (VST3)**](https://github.com/EwinAM/one-vox/releases/latest)

`VST3` · `Windows 64-bit` · `Free` · `v1.0`

</div>

---

## What it is

OneVox is a vocal compressor you control with one move. Pull the **COMP** line down, and the plugin takes care of the rest:
ratio, release, tone and level all follow automatically. It's inspired by the classic one-knob vocal compressor
idea from Waves Renaissance Vox, with its own sound and a clean hardware-style panel.

## Features

| | |
|---|---|
| 🎚️ **COMP** | One threshold line. Ratio rises and release adapts as you go deeper, so light settings stay natural and deep settings stay smooth. |
| 🟥 **Hit meter** | The red block inside the COMP window shows exactly how hard the compressor is working. |
| 🔊 **Integrated auto gain** | Built in, no switch. The deeper you compress, the **louder** and more upfront the vocal gets. Trim with GAIN. |
| 🔥 **Built-in body** | Low-mid weight plus tube-style saturation (2x oversampled), always on, tuned for main vocals. |
| 🚪 **GATE** | Mutes noise and breaths between phrases. All the way down is off. The input level shows inside the fader, so you can see where the noise sits. |
| 📶 **GAIN** | Final output level, with a stereo output meter inside the fader. |
| 🛡️ **Soft clip** | A safety soft clipper at the very end keeps peaks from clipping. |
| 🅰️🅱️ **A/B + Presets** | Compare two settings instantly. Quick starting points: Gentle Polish, Pop Lead, Rap / Spoken, Live Mic, Heavy Glue. |
| 💬 **Tips** | Hover any control for a short explanation in English. Turn them off with the Tips switch. |
| ↘️ **Resizable** | Drag the corner to scale the window from 80% to 300%. |

## Signal flow

```
Input → Gate → Compressor → Body (low-mid + tube) → Auto gain → Gain → Soft clip → Output
```

## Install (Windows)

1. Download the zip from [**Releases**](https://github.com/EwinAM/one-vox/releases/latest) and unzip it.
2. Copy the `OneVox.vst3` folder to `C:\Program Files\Common Files\VST3`.
3. Rescan plugins in your DAW (Cubase: *Studio > VST Plug-in Manager > Rescan*).
4. Find **OneVox** under *Effects > Dynamics*.

## Quick start

1. Put OneVox on your vocal track.
2. Pull the **COMP** line down until the red block moves with the vocal (around −10 to −20 is a good start).
3. It gets louder as you go deeper. Pull **GAIN** down to match the level you want.
4. If there's noise or breath between lines, raise **GATE** until it's just above the blue input bar in the gaps.

**Controls:** drag to change · **Shift**-drag for fine control · **double-click** to reset · mouse wheel works too.

## Build from source

```bash
cmake -B build -A x64
cmake --build build --config Release --target OneVox_VST3
```

JUCE 7.0.12 is downloaded automatically. Every push to `main` builds the Windows VST3 with GitHub Actions;
tagging `v*` publishes a release.

---

<div align="center">

**Developed by Ewin** · Made with Claude, inspired by Waves Renaissance Vox

Font: Baloo 2 (SIL Open Font License) · Built with JUCE · Licensed under GPLv3

<sub>Waves and Renaissance Vox are trademarks of their respective owners. OneVox is an independent project and is not affiliated with Waves.</sub>

</div>
