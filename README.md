# Big Brother Eye

Native Windows OpenGL 3.3 ASCII eye application inspired by `onto.design`.

Tracks your cursor globally across monitors, blinks naturally, dilates, squints when hovered, and scans autonomously when idle.

## Build

Requires MinGW-w64 (`g++`, `windres`) and Node.js (to generate the `.ico`).

```powershell
.\build.ps1
```

Outputs a standalone `BigBrotherEye.exe`.

## Controls

Right-click the window or system tray icon for all options.

| Key | Action |
|---|---|
| `F11` / Double-click | Fullscreen |
| `B` | Borderless mode (drag anywhere to move) |
| `T` | Always on top |
| `W` | Corner widget mode |
| `G` | Ghost mode (click-through overlay) |
| `L` | Toggle global vs window cursor tracking |
| `M` | Toggle ambient audio |
| `P` | Cycle visual presets |
| `+` / `-` | Adjust ASCII density |
| `S` | Toggle bloom and CRT effects |
| `H` | Toggle status HUD |
| `Space` / Left-click | Blink |
| `Esc` | Exit fullscreen or ghost mode |
