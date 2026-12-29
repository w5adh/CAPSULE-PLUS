<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (c) 2026 Capsule+ (W5ADH) -->

# Capsule+

Firmware for the Baofeng DM-32UV with a dashboard (HUD) interface: raised cut-corner panels, a round signal meter
and the Michroma typeface. Readability comes first: large text, few items per screen.

**Status: in development.** Test builds only. Flash at your own risk, keep a backup of your radio, and transmit only
where you are licensed.

## What's here

| Path | What it is |
|---|---|
| `src/` | Capsule+'s own source: the interface (`core/ui/hud_ui.inc`), the Michroma faces, the version header |
| `patches/` | Capsule+'s small changes to the base firmware's files (where its screens hook in, its name on the About page) |
| `base.lock` | The base firmware commit Capsule+ builds on |
| `tools/build.py` | Fetches the base at that commit, adds `src/` and `patches/`, builds and packages the image |
| `tools/michromaconv.py` | Turns `fonts/Michroma-Regular.ttf` into `src/core/ui/fonts/michroma.inc` |
| `emulator/` | The Capsule+ web emulator: the interface's designs, previewed before they are written as firmware |
| `fonts/` | Michroma and its license (SIL OFL 1.1) |

## Screens

- **Home, listening:** the talkgroup large in the top window, the last station heard bottom left, the signal meter bottom right.
- **Home, receiving:** the caller's call sign (or DMR ID when it isn't in the database), name and location in the top
  window; the talkgroup and the call's time bottom left.
- **Dual watch:** one window per channel, each with its own meter.
- **Menus and Quick settings:** raised panels, five menu rows to a screen.

Screens Capsule+ doesn't draw yet use the base firmware's layouts in Capsule+'s colors.

## Channels

The DM-32UV holds 4,096 channels; the other radios hold 1,024.

## Building

The build needs `csky-elf-gcc`. GitHub Actions builds every push (`.github/workflows/build.yml`) in a public image
that has it; the run's **capsule-plus-dm32** artifact holds the image. To build locally with the compiler on your
PATH:

```
python3 tools/build.py --board dm32 --version 0.1
```

The image goes to `dist/capsule-plus-dm32-<version>.bin` with its manifest. It holds no AMBE codec: flashing it
keeps the codec already on the radio.

## Licenses

Capsule+ is licensed under the GNU General Public License, version 3 or later (`LICENSE`). System Fusion, D-STAR,
M17 and MDC1200 come from Capsule, by lyra XE1POC and Henri Lavikainen OH6HL (GPL-3.0-or-later). M17 voice uses
Codec 2 by David Rowe (LGPL-2.1). The base firmware is MIT licensed, and its files keep their copyright notices. Every
image ships with these license texts, and `NOTICE` lists who wrote what. Michroma is Copyright 2011 Vernon Adams,
SIL Open Font License 1.1 (`fonts/OFL.txt`).
