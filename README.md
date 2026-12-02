# Dino Run DX: Endless Extinction

A C++ / Qt 6 endless-world recreation of **Dino Run DX** with no separate levels—featuring continuous procedural sloped terrain, dynamic biome transitions, the chasing Wall of Doom, hazards, DNA upgrades, crisp pixel-art rendering, and synthesized 8-bit audio.

## Opening in Qt Creator (Qt IDE)

1. Launch **Qt Creator**.
2. Choose **File -> Open File or Project...** and select `CMakeLists.txt`.
3. Select your Qt 6 Desktop kit, configure the project, and press **Run** (`Ctrl+R`).

## Building from Terminal

```bash
cmake -S . -B build
cmake --build build -j
./build/DinoRunEndless
```

To run the automated engine tests:

```bash
ctest --test-dir build --output-on-failure
```

## Controls

- **Space / Up / W**: Jump (variable height; press on Title/Game Over to start)
- **Down / S**: Duck (dodge swooping pterosaurs) / Fast-Fall in mid-air
- **Right / D**: Accelerate forward
- **Left / A**: Brake / slow down
- **Shift / K**: Dash / Sprint (uses Stamina; smashing boulders at high speed)
- **1 / 2 / 3 / 4** (or click): Buy DNA Upgrades between runs
- **F**: Toggle between **DOOM** mode and **FREE** run mode (no Wall of Doom)
- **P / Esc**: Pause / Resume
- **M**: Mute / Unmute synthesized retro audio
- **F11**: Toggle Fullscreen
