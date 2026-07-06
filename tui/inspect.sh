#!/bin/bash
# inspect.sh — run the TUI headlessly in tmux, optionally feed a key script,
# and capture the pane for visual inspection.
#
#   ./inspect.sh -s "<space>ffmodel<cr>jjjb" -o /tmp/out
#
# Writes <out>.txt (plain text) and <out>.ansi (with colors). Analogous to
# tools/screenshot-pid.sh for the desktop app; keys use the same vim-style
# notation as dbg --script.

set -euo pipefail

dir="$(cd "$(dirname "$0")" && pwd)"

keys=""
out="/tmp/dbg-tui-inspect"
width=140
height=40
wait=2
keep=0
root="$(dirname "$dir")"

while [[ $# -gt 0 ]]; do
    case "$1" in
        -s) keys="$2"; shift 2 ;;
        -o) out="$2"; shift 2 ;;
        -w) width="$2"; shift 2 ;;
        -h) height="$2"; shift 2 ;;
        -d) wait="$2"; shift 2 ;;
        -r) root="$2"; shift 2 ;;
        --keep) keep=1; shift ;;
        *) echo "unknown arg: $1"; exit 1 ;;
    esac
done

session="dbg-tui-$$"

cmd=(bun run "$dir/src/index.tsx" --root "$root")
if [[ -n "$keys" ]]; then
    cmd+=(--script "$keys")
fi

tmux new-session -d -s "$session" -x "$width" -y "$height" "cd ${dir@Q} && ${cmd[*]@Q}"

sleep "$wait"

tmux capture-pane -t "$session" -p > "$out.txt"
tmux capture-pane -t "$session" -pe > "$out.ansi"

if [[ "$keep" == 1 ]]; then
    echo "session: $session (attach with: tmux attach -t $session)"
else
    tmux kill-session -t "$session" 2>/dev/null || true
fi

echo "captured: $out.txt $out.ansi"
