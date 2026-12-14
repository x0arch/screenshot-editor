# screenshot-editor

A C++20 and Qt 6 screenshot editor for Linux. Select an area, mark the detail and right-click to copy it. With `--save-after-copy` the same action also saves your edit to disk.

![Screenshot editor with the Airport Express row outlined and an arrow pointing to platform 12](docs/screenshots/editor-preview.png)

On Wayland, start a selection with `slurp` and pipe it straight into the editor.

```bash
area=$(slurp) && grim -g "$area" -t ppm - | screenshot-editor --input - --output annotated.png --save-after-copy
```

**Clipboard after exit.** Install `wl-clipboard` on Wayland or `xclip` on X11. The helper keeps the PNG available after the window closes. If the helper is missing or fails, the Qt fallback needs a running clipboard manager for persistence.

## Startup time

In a [headless Wayland benchmark](tests/startup.py), screenshot-editor sent its first frame in **about half the time of Satty 0.23.0** at both input sizes.

| PPM input | screenshot-editor | Satty 0.23.0 |
| --- | ---: | ---: |
| 640 × 360 | **51.8 ms** | 105.3 ms |
| 1920 × 1080 | **60.1 ms** | 118.0 ms |

Each value is the median of 20 launches after one warm-up per application and size. The test alternates launch order and feeds both programs the same pre-generated PPM through standard input. Timing starts at process launch and ends when Weston receives the first window surface commit with a buffer attached.

This measures startup only. It excludes screen capture, display scanout, drawing and clipboard export. Results will vary with the hardware, compositor and renderer.

<details>
<summary>Reproduce the comparison</summary>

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

## Testing the clipboard

The [X11 regression test](tests/clipboard-x11.sh) runs in Xvfb without a clipboard manager. It compares the pasted bytes with the saved PNG after the editor exits.

```bash
timeout 30s xvfb-run -a sh tests/clipboard-x11.sh ./build/screenshot-editor
```

For Wayland, use an isolated session without a clipboard manager. Run the selection example above, draw a mark and right-click. After the editor exits, run `wl-paste -t image/png | cmp annotated.png -`. A successful comparison produces no output.

## License

[MIT](LICENSE)
