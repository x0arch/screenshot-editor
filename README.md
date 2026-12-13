# screenshot-editor

Fast native screenshot annotation & redaction editor for Linux (Wayland and X11), written in C++20 and Qt 6 with direct clipboard integration and stdin PPM piping.

![screenshot-editor UI](docs/screenshots/ui.png)

## Features

- **Direct clipboard & stdin input:** Load from file (`--input FILE`), raw `stdin` streams (`--input -`, e.g., `grim -t ppm -`), or directly from the system clipboard (`--clipboard` / `-c`). Copies lossless PNG data directly to `QClipboard`.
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

This installs the `screenshot-editor` binary (`~344 KiB`), `io.github.x0arch.ScreenshotEditor.desktop`, and the vector application icon.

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

## License

[MIT](LICENSE)
