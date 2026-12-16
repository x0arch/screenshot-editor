<p align="center">
  <img src="resources/io.github.x0arch.ScreenshotEditor.svg" width="96" height="96" alt="Screenshot Editor icon">
</p>

<h1 align="center">Screenshot Editor</h1>

<p align="center">
  Annotate a screenshot and copy the result with a right-click.
</p>

<p align="center">
  <a href="https://github.com/x0arch/screenshot-editor/releases/latest/download/screenshot-editor-x86_64.pkg.tar.zst"><b>Arch Linux</b></a> ·
  <a href="https://github.com/x0arch/screenshot-editor/releases/latest/download/screenshot-editor-ubuntu-24.04-amd64.deb"><b>Ubuntu 24.04</b></a> ·
  <a href="https://github.com/x0arch/screenshot-editor/releases/latest/download/screenshot-editor-debian-13-amd64.deb"><b>Debian 13</b></a> ·
  <a href="https://github.com/x0arch/screenshot-editor/releases/latest/download/screenshot-editor-fedora-44-x86_64.rpm"><b>Fedora 44</b></a><br>
  <a href="https://github.com/x0arch/screenshot-editor/releases">All&nbsp;downloads</a>
</p>

<p align="center">
  <a href="#build--install">Build</a> ·
  <a href="#startup-time">Benchmarks</a> ·
  <a href="LICENSE">License</a> ·
  <a href="https://github.com/x0arch/screenshot-editor/issues">Issues</a>
</p>

![Screenshot editor with the Airport Express row outlined and an arrow pointing to platform 12](docs/screenshots/editor-preview.png)

On Wayland, start a selection with `slurp` and pipe it straight into the editor.

```bash
area=$(slurp) && grim -g "$area" -t ppm - | screenshot-editor --input - --output annotated.png --save-after-copy
```

**Clipboard after exit.** Install `wl-clipboard` on Wayland or `xclip` on X11. The helper keeps the PNG available after the window closes. If the helper is missing or fails, the Qt fallback needs a running clipboard manager for persistence.

## Install

Download the x86_64 package for your distribution. In the directory containing the download, run the matching command.

| Distribution | Install |
| --- | --- |
| Arch Linux | `sudo pacman -U ./screenshot-editor-x86_64.pkg.tar.zst` |
| Ubuntu 24.04 | `sudo apt install ./screenshot-editor-ubuntu-24.04-amd64.deb` |
| Debian 13 | `sudo apt install ./screenshot-editor-debian-13-amd64.deb` |
| Fedora 44 | `sudo dnf install ./screenshot-editor-fedora-44-x86_64.rpm` |

## Open and save

Copy an image, then launch **Screenshot Editor** from the app menu. Save opens a file picker with `screenshot.png` suggested. To edit an existing file and save a separate copy, run

```bash
screenshot-editor --input screenshot.png --output annotated.png --save-after-copy
```

Replace `screenshot.png` with your own image. Draw an arrow and right-click to copy the PNG and save it as `annotated.png`.

The right side of the toolbar has **Undo**, **Redo**, **Copy**, **Save** and **Close**. Hover over a button to see its shortcut.

**Where files go**

- `--output PATH` saves to that path. Relative paths start in the working directory.
- Without `--output`, Save **overwrites the input file** or asks for a filename when the image came from the clipboard or standard input.
- Copy exits without saving a file unless you pass `--save-after-copy`.

## Startup time

In a [headless Wayland benchmark](tests/startup.py), screenshot-editor sent its first frame in **about half the time of Satty 0.23.0** at both input sizes.

| PPM input | screenshot-editor | Satty 0.23.0 |
| --- | ---: | ---: |
| 640 × 360 | **51.8 ms** | 105.3 ms |
| 1920 × 1080 | **60.1 ms** | 118.0 ms |

<details>
<summary>Measurement method and reproduction</summary>

Each value is the median of 20 launches after one warm-up per application and size. The test alternates launch order and feeds both programs the same pre-generated PPM through standard input. Timing starts at process launch and ends when Weston receives the first window surface commit with a buffer attached.

This measures startup only. It excludes screen capture, display scanout, drawing and clipboard export. Results will vary with the hardware, compositor and renderer.

The run used a Release build on an Intel Core i5-11400F with Weston 15.0.1 (headless, Pixman, 2560 × 1440), Qt Wayland and GTK's Cairo renderer. The benchmark uses a private display without a desktop session bus.

After building, install Python 3, FFmpeg, Satty and Weston with its kiosk shell, then run from the project root.

```bash
python3 tests/startup.py ./build/screenshot-editor
```

</details>

## Features

- **Direct clipboard & stdin input:** Load from file (`--input FILE`), raw `stdin` streams (`--input -`, e.g., `grim -t ppm -`), or directly from the system clipboard (`--clipboard` / `-c`). Copies lossless PNG data.
- **Annotation & redaction tools:** Pointer/move, Crop, Brush, Highlighter, Line, Arrow, Rectangle, Ellipse, Text, Numbered Markers, fast separable in-place Blur, and block Pixelate.
- **Precision controls:** Hold `Shift` to snap lines/arrows to 45° increments or lock rectangles/ellipses to squares/circles. Color, stroke width, and fill toggle persist across sessions.
- **Bounded image decoding:** Configures Qt's image allocation limit (`256 MiB`), rejects oversized image dimensions (`> 16384px`) prior to pixel allocation, and caps `stdin` reads at `128 MiB`.
- **Fast PNG export:** Lossless zlib-1 compression offloaded to a background `QtConcurrent` thread; `--save-after-copy` writes atomically to `--output` when copying.
- **Keyboard shortcuts:** `Enter` saves and exits, `Ctrl+C` (or right-click) copies and exits, `Ctrl+Z` / `Ctrl+Shift+Z` undo/redo, mouse wheel zooms, `I` activates the eyedropper (works on Latin & Cyrillic keyboard layouts).

## Dependencies

### Arch Linux
```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base zlib
```

### Debian / Ubuntu (24.04+)
```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev zlib1g-dev
```

### Fedora
```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel zlib-devel
```

**Optional runtime:** `grim` and `slurp` for capturing Wayland screenshots and piping them into the editor.

## Build & Install

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

This installs the `screenshot-editor` binary, `io.github.x0arch.ScreenshotEditor.desktop`, and the vector application icon.

## Usage

```bash
# Edit an existing file
screenshot-editor --input image.png --output edited.png --save-after-copy

# Edit the current clipboard image
screenshot-editor --clipboard

# Pipe directly from grim on Wayland
grim -t ppm - | screenshot-editor --input - --output edited.png --save-after-copy

# Run built-in offscreen self-tests
QT_QPA_PLATFORM=offscreen screenshot-editor --self-test --self-test-output /tmp/render-check.png
QT_QPA_PLATFORM=offscreen screenshot-editor --ui-self-test --ui-self-test-output /tmp/ui-check.png
```

<details>
<summary>Test clipboard persistence</summary>

The [X11 regression test](tests/clipboard-x11.sh) runs in Xvfb without a clipboard manager. It compares the pasted bytes with the saved PNG after the editor exits.

```bash
timeout 30s xvfb-run -a sh tests/clipboard-x11.sh ./build/screenshot-editor
```

For Wayland, use an isolated session without a clipboard manager. Run the selection example above, draw a mark and right-click. After the editor exits, run `wl-paste -t image/png | cmp annotated.png -`. A successful comparison produces no output.

</details>

## License

[MIT](LICENSE)
