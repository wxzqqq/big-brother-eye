<div align="center">

<img src="assets/logo.png" alt="Big Brother Eye" width="128" height="128" />

# Big Brother Eye

A 3D ASCII eye for Windows that follows your mouse across the screen.  
It blinks, squints when you get close, and looks around when you go AFK.

<p>
  <img src="https://img.shields.io/badge/version-1.0.0-d9262e?style=flat-square" alt="Version" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-3fb950?style=flat-square" alt="License" /></a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078d4?style=flat-square" alt="Platform" />
  <img src="https://img.shields.io/badge/OpenGL-3.3-555555?style=flat-square" alt="OpenGL 3.3" />
</p>

<p>
  <a href="https://github.com/wxzqqq/big-brother-eye/releases/latest">Download for Windows</a> •
  <a href="#what-it-does">What it does</a> •
  <a href="#controls">Controls</a> •
  <a href="#build-from-source">Build from source</a>
</p>

<br />

<img src="assets/preview.png" alt="Big Brother Eye Preview" width="820" />

</div>

---

## What it does

- Follows your cursor everywhere on Windows (works across multiple monitors and while using other apps)
- 3D eyeball and eyelids rendered in OpenGL 3.3 and turned into live ASCII characters
- Reacts to what you do:
  - `[ WATCHING ]` normal tracking with random single and double blinks
  - `[ TARGET LOCKED ]` narrows its eyes and dilates the pupil when your mouse gets close
  - `[ ALERT // WATCHING ]` widens and glitches briefly if you flick the mouse fast or click it
  - `[ SCANNING... ]` starts looking around on its own after ~7.5s of no input, then snaps back when you move
- Desktop modes: Fullscreen, Borderless, Always on Top, Corner Widget, and Ghost mode (click-through overlay)
- Optional ambient drone and blink sound (off by default, press `M`)

## Controls

Right-click the window or the tray icon for the menu, or use shortcuts:

| Key | Action |
|---|---|
| `F11` / Double-click | Fullscreen |
| `B` | Borderless (drag anywhere to move) |
| `T` | Always on top |
| `W` | Pin to bottom-right corner as a small widget |
| `G` | Ghost mode (click-through) |
| `L` | Switch between whole screen or window-only tracking |
| `M` | Mute / unmute ambient sound |
| `P` | Switch color preset (`Classic`, `Crimson Overdrive`, `Cold Surveillance`, `Raw ASCII`) |
| `+` / `-` | Change ASCII grid size |
| `S` | Toggle bloom and scanlines |
| `H` | Hide / show the bottom status text |
| `Space` / Left-click | Blink |
| `Esc` | Exit fullscreen or ghost mode |

## Build from source

You'll need:
- MinGW-w64 (`g++` and `windres`) from [MSYS2](https://www.msys2.org/) or [WinLibs](https://winlibs.com/)
- [Node.js](https://nodejs.org/) (runs the icon script)

Then run:

```powershell
.\build.ps1
```

It builds a single `BigBrotherEye.exe` file with everything static-linked.
