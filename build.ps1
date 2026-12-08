$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

node assets\gen_icon.mjs
New-Item -ItemType Directory -Force -Path build | Out-Null
windres assets\resource.rc -O coff -o build\resource.res

g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter `
    src\main.cpp `
    src\gl_loader.cpp `
    src\glyph_atlas.cpp `
    src\eye_behavior.cpp `
    src\audio_engine.cpp `
    build\resource.res `
    -o BigBrotherEye.exe `
    -mwindows -static -static-libgcc -static-libstdc++ `
    -lopengl32 -lgdi32 -luser32 -ldwmapi -lwinmm -lshell32
