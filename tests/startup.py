"""Measure time to the first buffered Wayland commit on a private Weston display."""
import argparse
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile
import time


def measure(command, env, image, log):
    # Match the window surface, ignoring cursors and initial bufferless commits.
    surfaces = set()
    attached = set()
    log.seek(0, os.SEEK_END)
    image.seek(0)
    start = time.perf_counter()
    with subprocess.Popen(command, env=env, stdin=image) as client:
        try:
            while time.perf_counter() - start < 10:
                line = log.readline()
                if not line:
                    if client.poll() is not None:
                        raise RuntimeError(f"{command[0]} exited before the first frame")
                    time.sleep(0.0002)
                    continue
                match = re.search(rb"wl_surface[#@](\d+)", line)
                if not match:
                    continue
                surface = match[1]
                if b"get_xdg_surface(" in line:
                    surfaces.add(surface)
                elif b".attach(wl_buffer" in line:
                    attached.add(surface)
                elif b".commit(" in line and surface in surfaces and surface in attached:
                    return (time.perf_counter() - start) * 1000
            raise TimeoutError(f"No buffered commit from {command[0]}")
        finally:
            client.terminate()


def benchmark(editor, root):
    # Keep both clients off the desktop bus and avoid GPU probing on headless Weston.
    env = dict(os.environ, HOME=str(root), XDG_RUNTIME_DIR=str(root),
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={root}/no-session-bus",
               XDG_CACHE_HOME=str(root / "cache"), XDG_CONFIG_HOME=str(root / "config"),
               WAYLAND_DISPLAY="benchmark", QT_QPA_PLATFORM="wayland",
               GDK_BACKEND="wayland", GSK_RENDERER="cairo", GTK_A11Y="none")
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_SOCKET", None)
    commands = [[editor, "--input", "-"], ["satty", "-f", "-"]]
    weston = ["weston", "--backend=headless", "--renderer=pixman", "--shell=kiosk-shell.so",
              "--width=2560", "--height=1440", "--socket=benchmark", "--no-config"]
    trace = root / "weston.log"
    with trace.open("wb") as output, subprocess.Popen(
        weston, env=dict(env, WAYLAND_DEBUG="server"), stderr=output
    ) as server:
        try:
            for _ in range(500):
                if (root / "benchmark").is_socket():
                    break
                if server.poll() is not None:
                    raise RuntimeError(trace.read_text(errors="replace")[-800:])
                time.sleep(0.01)
            else:
                raise TimeoutError("Weston failed to start")
            with trace.open("rb") as log, tempfile.TemporaryFile(dir=root) as image:
                for size in ("640x360", "1920x1080"):
                    image.seek(0)
                    image.truncate()
                    subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                                    f"testsrc=size={size}", "-frames:v", "1",
                                    "-c:v", "ppm", "-f", "image2pipe", "-"],
                                   stdout=image, check=True)
                    samples = [[], []]
                    for trial in range(21):
                        for index in (trial % 2, 1 - trial % 2):
                            elapsed = measure(commands[index], env, image, log)
                            if trial:
                                samples[index].append(elapsed)
                    editor_ms, satty_ms = map(statistics.median, samples)
                    print(f"{size}  editor {editor_ms:.1f} ms  Satty {satty_ms:.1f} ms  "
                          f"ratio {satty_ms/editor_ms:.2f}x", flush=True)
        finally:
            server.terminate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="screenshot-bench-") as directory:
        benchmark(args.editor.resolve(strict=True), Path(directory))
