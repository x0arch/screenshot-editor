#!/bin/sh
# Run under xvfb-run without a clipboard manager.
set -eu
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
export QT_QPA_PLATFORM=xcb XDG_CONFIG_HOME="$tmp"
"$1" --self-test --self-test-output "$tmp/source.png"
"$1" --input "$tmp/source.png" --save-after-copy --output "$tmp/saved.png" &
pid=$!
window=$(xdotool search --sync --all --onlyvisible --pid "$pid" --name 'Screenshot Editor' | head -1)
xdotool windowfocus --sync "$window" key ctrl+c
wait "$pid"
xclip -selection clipboard -t image/png -out > "$tmp/pasted.png"
cmp "$tmp/saved.png" "$tmp/pasted.png"
