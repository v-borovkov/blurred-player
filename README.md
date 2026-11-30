# Blurred Player

Frosted superellipse GTK4 video player for the **Blurred Desktop Suite**.

## Features
- Translucent superellipse frosted-glass frame with concave header bar and live `~/.config/blurred/theme.ini` synchronization.
- Hardware-accelerated GStreamer playback with drag-and-drop file/folder support and natural-sorted directory playlists.
- Auto-hiding floating frosted transport bar (hides 2 seconds after playback starts; reveals on mouse move, pause, Spacebar, or left-click).
- Live `Loop` toggle and pitch-corrected playback speed (`1.0x`, `1.25x`, `1.5x`, `2.0x`, `0.5x`).

## Build & Test
```bash
make -j"\$(nproc)"
sudo make install
make sanitize && make test
```
