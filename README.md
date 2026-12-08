<div align="center">

<img src="assets/logo.png" alt="Big Brother Eye" width="128" height="128" />

# Big Brother Eye

A real-time 3D ASCII eye that watches your cursor across Windows.  
Blinks, dilates, squints when hovered, and scans on its own when idle.

<p>
  <img src="https://img.shields.io/badge/version-1.0.0-d9262e?style=flat-square" alt="Version" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-3fb950?style=flat-square" alt="License" /></a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078d4?style=flat-square" alt="Platform" />
  <img src="https://img.shields.io/badge/renderer-OpenGL%203.3-555555?style=flat-square" alt="OpenGL 3.3" />
</p>

<p>
  <a href="https://github.com/wxzqqq/big-brother-eye/releases/latest">Download for Windows</a> •
  <a href="#features">Features</a> •
  <a href="#controls">Controls</a> •
  <a href="#build-from-source">Build from source</a>
</p>

<br />

<img src="assets/preview.png" alt="Big Brother Eye Preview" width="820" />

</div>

---

## Features

- **Global cursor tracking** across all monitors, even when working in other windows.
- **Real-time 3D eyeball & eyelids** rendered in OpenGL 3.3 and quantized into crisp ASCII glyphs.
- **Surveillance behaviors**:
  - `[ WATCHING ]` — smooth saccadic tracking with natural single and double blinks.
  - `[ TARGET LOCKED ]` — suspicious squint and pupil dilation when the cursor gets close.
  - `[ ALERT // WATCHING ]` — startle reflex, crimson surge, and brief static glitch on sudden movement or click.
  - `[ SCANNING... ]` — autonomous room scanning after ~7.5 seconds of inactivity, snapping back on return.
- **Desktop modes**: Fullscreen, Borderless drag-anywhere, Always on Top, Corner Widget, and Ghost (click-through overlay).
- **Procedural ambient audio** with subtle surveillance drone and blink cues (muted by default).

## Controls

Right-click the window or system tray icon at any time to open the menu, or use the keyboard shortcuts below:

| Key | Action |
|---|---|
| `F11` / Double-click | Toggle fullscreen |
| `B` | Toggle borderless mode (drag anywhere to move) |
| `T` | Toggle always on top |
| `W` | Toggle corner widget mode |
| `G` | Toggle ghost mode (click-through overlay) |
| `L` | Toggle global vs window-only cursor tracking |
| `M` | Toggle ambient audio |
| `P` | Cycle visual presets (`Classic`, `Crimson Overdrive`, `Cold Surveillance`, `Raw ASCII`) |
| `+` / `-` | Adjust ASCII character density |
| `S` | Toggle bloom and CRT scanline effects |
| `H` | Show / hide bottom status HUD |
| `Space` / Left-click | Trigger blink |
| `Esc` | Exit fullscreen or ghost mode |

## Build from source

### Requirements

- **MinGW-w64** (`g++` with C++17 and `windres`) — available via [MSYS2](https://www.msys2.org/) or [WinLibs](https://winlibs.com/)
- **Node.js** (to generate the `.ico` and `.png` assets) — available at [nodejs.org](https://nodejs.org/)

### Compile

```powershell
.\build.ps1
```

This produces a standalone `BigBrotherEye.exe` with no external runtime dependencies.
