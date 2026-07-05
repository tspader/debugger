#!/bin/bash
# screenshot-pid.sh — Screenshot a window by PID (KDE Wayland)
#
# Activates the window belonging to the PID, then captures the active window
# with spectacle. Uses kdotool when available; otherwise falls back to a
# KWin script over dbus, which matches windows by their pid property.

pid="$1"
output="${2:-screenshot.png}"

if [[ -z "$pid" ]]; then
    echo "Usage: $0 <pid> [output.png]"
    exit 1
fi

if ! kill -0 "$pid" 2>/dev/null; then
    echo "No process found for PID $pid"
    exit 1
fi

activate_kdotool() {
    local proc_name best_wid name wid
    proc_name=$(ps -p "$pid" -o comm=)
    best_wid=""
    for wid in $(kdotool search --pid "$pid"); do
        name=$(kdotool getwindowname "$wid" 2>/dev/null)
        if [[ "$name" == "$proc_name" ]]; then
            best_wid="$wid"
            break
        fi
        best_wid="$wid"
    done

    if [[ -z "$best_wid" ]]; then
        echo "No window found for PID $pid ($proc_name)"
        exit 1
    fi

    kdotool windowactivate "$best_wid"
}

activate_kwin_dbus() {
    local qdbus script name id
    qdbus=$(command -v qdbus6 || command -v qdbus)
    if [[ -z "$qdbus" ]]; then
        echo "Need kdotool or qdbus to activate the window"
        exit 1
    fi

    script=$(mktemp --suffix=.js)
    cat > "$script" <<EOF
const wins = workspace.windowList();
for (var i = 0; i < wins.length; i++) {
    if (wins[i].pid == $pid) {
        workspace.activeWindow = wins[i];
    }
}
EOF

    name="screenshot-pid-$$"
    "$qdbus" org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript "$name" >/dev/null 2>&1
    id=$("$qdbus" org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$script" "$name")
    if [[ -z "$id" || "$id" == "-1" ]]; then
        echo "Failed to load KWin script"
        rm -f "$script"
        exit 1
    fi
    "$qdbus" org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run
    sleep 0.3
    "$qdbus" org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.stop >/dev/null 2>&1
    "$qdbus" org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript "$name" >/dev/null 2>&1
    rm -f "$script"
}

if command -v kdotool >/dev/null; then
    activate_kdotool
else
    activate_kwin_dbus
fi

sleep 0.3
spectacle -a -b -n -o "$output" 2>/dev/null
echo "Saved to $output"
