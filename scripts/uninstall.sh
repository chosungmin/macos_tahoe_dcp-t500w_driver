#!/bin/bash
# uninstall.sh - Remove Brother DCP-T500W printer queue and PPD

set -euo pipefail

PRINTER_NAME="BrotherDCPT500W"
PPD_DEST="/Library/Printers/PPDs/Contents/Resources/Brother-DCP-T500W.ppd"

if [ "$EUID" -ne 0 ]; then
    exec sudo "$0" "$@"
fi

if lpstat -p "$PRINTER_NAME" &>/dev/null 2>&1; then
    lpadmin -x "$PRINTER_NAME"
    echo "Removed printer queue: $PRINTER_NAME"
else
    echo "Queue '$PRINTER_NAME' not found (already removed)."
fi

if [ -f "$PPD_DEST" ]; then
    rm -f "$PPD_DEST"
    echo "Removed PPD: $PPD_DEST"
fi

echo "Uninstall complete."
