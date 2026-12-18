# OpenClaw+ (Captain Claw) — RetroFW 2.3+ Early Port (RS-97 Plus)

> **Status: Early Port** — Runs natively on the RS-97 Plus with Vivante GC200 2D GPU acceleration and 330 MHz AUX-core FM MIDI music, but still an early handheld port. **`CLAW.REZ` is NOT included** — you must supply your own copy of *Captain Claw*'s `CLAW.REZ` archive.

An early native **SDL 2 + Vivante GC200 + AUX Core** port of [**pjasicek/OpenClaw**](https://github.com/pjasicek/OpenClaw) (the open-source C++ reimplementation of Monolith Productions' 1997 platformer *Captain Claw*) for the **Anbernic RS-97 Plus** (Ingenic JZ4760B).

---

## Requirements

- **Firmware:** **RetroFW 2.3+ with native SDL 2 (`libSDL2-2.0.so.0` + `retrofw` video driver), `gc200.ko`, and `jz_aux.ko`** — see [**RetroFW 2.3+**](https://github.com/madcatsowega/retrofw-2.3-plus).
  - *Will **not** run on stock RetroFW 2.3.*
- **Game Data (`CLAW.REZ` — Not Included):** You must provide your own `CLAW.REZ` file from *Captain Claw*. This repository and its Release OPK contain **only** the open-source OpenClaw+ engine and OpenClaw's bundled open-source `ASSETS.ZIP`.

---

## Hardware Acceleration & Port Highlights

- **Vivante GC200 Hardware 2D Rendering (`640×480` IPU-scaled):**
  - Opaque `RGB565` PID tile uploads with `GC200_BLEND_NONE` and empty-tile skipping.
  - Tight non-transparent bounding-box cropping on tiles and sprites, plus lazy horizontal sprite mirroring.
- **330 MHz AUX Core 4-Operator FM MIDI Music:**
  - Offloads Claw's MIDI soundtrack to the JZ4760B's secondary 330 MHz MIPS core (`libjzaux_audio` + `SCHED_IDLE` anti-idle guard at 22.05 kHz stereo, 20-voice polyphony) at **<1% main CPU usage**, while keeping full `SDL2_mixer` 22.05 kHz WAV sound effects.
- **RS-97 Plus Optimizations:**
  - Single-read REZ directory parser + O(1) hash lookup + memoized `ResourceCache::Match()`.
  - Tuned Box2D `(6, 3)` solver with 67 ms delta-time clamp.
  - FAT32-safe zero-symlink launcher with automatic save/config initialization and `ASSETS.ZIP` pairing.

---

## Install (Prebuilt OPK — BYO `CLAW.REZ`)

1. Download **`openclaw-plus.opk`** from [**GitHub Releases**](https://github.com/madcatsowega/openclaw-retrofw-plus/releases) (engine-only, ~2 MB — **does not include `CLAW.REZ`**).
2. Copy `openclaw-plus.opk` to your SD card's games folder (e.g. `/media/RETROFW/game/`).
3. Copy your **`CLAW.REZ`** file into **either** of these folders on your SD card:
   - `/media/RETROFW/.openclaw/CLAW.REZ` *(recommended)*
   - `/media/RETROFW/roms/claw/CLAW.REZ`
4. Launch **OpenClaw+** from GMenuNX+.

On first launch, the launcher automatically copies `config.xml`, `SAVES.XML`, fonts, and `ASSETS.ZIP` next to your `CLAW.REZ`. Logs are saved to `/media/RETROFW/.openclaw/launch.log`.

---

## Handheld Controls

| Button | In-Game Action | Menu Action |
|---|---|---|
| **D-pad** | Move / Climb / Aim | Navigate menu |
| **A** (`LCTRL`) | Melee / Sword attack | Confirm (`Enter`) |
| **B** (`LALT`) | Pistol / Magic / Dynamite | Back (`Escape`) |
| **X** (`Space`) | Jump | — |
| **Y** (`LSHIFT`) | Special / Switch weapon | — |
| **Start** | Pause / Confirm | Confirm |
| **Select** | Menu / Back (`Escape`) | Back |

---

## Building from Source

Requires the RetroFW 2.3+ GCC 11.2 / SDL2 sysroot with `libjzaux.a` and `libjzaux_audio.a` installed (see [**jz4760b-hardware-sdk**](https://github.com/madcatsowega/jz4760b-hardware-sdk)):

```bash
make -j$(nproc)
make opk
```

*(If `data/CLAW.REZ` is not present locally, `make opk` builds the clean engine-only OPK.)*

---

## Credits & License

- Upstream engine: [**pjasicek/OpenClaw**](https://github.com/pjasicek/OpenClaw), licensed under **GPL-3.0**.
- *Captain Claw* and `CLAW.REZ` are property of Monolith Productions / Warner Bros. Games and are **not** distributed in this repository or release.

---

## About This Project

This is a personal hobby project built for my own RS-97 Plus using AI-assisted workflows, with all features and builds tested on real hardware. I'm sharing it as-is in case others find it useful, but I'm not accepting pull requests or providing ongoing support / issue triage. Feel free to fork the repository and adapt it however you like!
