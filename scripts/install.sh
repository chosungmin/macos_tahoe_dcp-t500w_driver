#!/bin/bash
# install.sh - Brother DCP-T500W driver installer for macOS
#
# Strategy:
#   1. Auto-discover the printer on the local network (Bonjour / IP scan)
#   2. Install the PPD into CUPS' model directory
#   3. Register the printer queue via lpadmin
#
# Requirements: macOS 12+, CUPS (pre-installed), sudo access

set -euo pipefail

PRINTER_NAME="BrotherDCPT500W"
PRINTER_DISPLAY="Brother DCP-T500W"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(dirname "$SCRIPT_DIR")"
PPD_SRC="$REPO_DIR/ppd/Brother-DCP-T500W.ppd"
PPD_DEST="/Library/Printers/PPDs/Contents/Resources/Brother-DCP-T500W.ppd"

# ---- Colours ---------------------------------------------------------------
RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; NC='\033[0m'
info()    { echo -e "${GREEN}[+]${NC} $*"; }
warn()    { echo -e "${YELLOW}[!]${NC} $*"; }
error()   { echo -e "${RED}[✗]${NC} $*" >&2; }

# ---- Privilege check -------------------------------------------------------
require_sudo() {
    if [ "$EUID" -ne 0 ]; then
        warn "This script needs sudo to install the printer."
        exec sudo "$0" "$@"
    fi
}

# ---- Network discovery -----------------------------------------------------
discover_printer() {
    local found_ip=""

    info "Searching for Brother DCP-T500W on the network…"

    # 1. Try Bonjour/DNS-SD (fastest, no scan needed)
    local bonjour_result
    bonjour_result=$(dns-sd -B _ipp._tcp local. 2>/dev/null &
        local pid=$!
        sleep 3
        kill $pid 2>/dev/null
        wait $pid 2>/dev/null) || true

    # Resolve via ippfind if available
    if command -v ippfind &>/dev/null; then
        found_ip=$(ippfind --name "DCP-T500W" --exec echo '{service.host}' \; 2>/dev/null | head -1 | tr -d '\n') || true
    fi

    # 2. Probe common subnet for IPP port 631 and raw port 9100
    if [ -z "$found_ip" ]; then
        # Determine local subnet
        local gateway
        gateway=$(route -n get default 2>/dev/null | awk '/gateway:/{print $2}' | head -1)
        local subnet
        subnet=$(echo "$gateway" | cut -d. -f1-3)

        if [ -n "$subnet" ]; then
            info "Scanning subnet $subnet.0/24 for printer ports (this may take ~30s)…"
            local candidates=()
            for i in $(seq 1 254); do
                local ip="$subnet.$i"
                # Quick ping then port check
                if ping -c 1 -W 300 "$ip" &>/dev/null 2>&1; then
                    if nc -z -w 1 "$ip" 631 &>/dev/null 2>&1 || \
                       nc -z -w 1 "$ip" 9100 &>/dev/null 2>&1; then
                        candidates+=("$ip")
                    fi
                fi &
            done
            wait

            for ip in "${candidates[@]}"; do
                local model
                model=$(ipptool -tv "ipp://$ip/ipp/print" get-printer-attributes.test 2>/dev/null \
                        | grep "printer-make-and-model" | grep -i "T500W" || true)
                if [ -n "$model" ]; then
                    found_ip="$ip"
                    break
                fi
            done
        fi
    fi

    echo "$found_ip"
}

# ---- PPD installation ------------------------------------------------------
install_ppd() {
    local ppd_dest="$1"
    info "Installing PPD to $ppd_dest"
    mkdir -p "$(dirname "$ppd_dest")"
    cp "$PPD_SRC" "$ppd_dest"
    chmod 644 "$ppd_dest"
}

# ---- Printer queue registration --------------------------------------------
register_printer() {
    local printer_ip="$1"
    local printer_uri="ipp://$printer_ip/ipp/print"
    local ppd_dest="$2"

    info "Registering printer queue '$PRINTER_NAME' → $printer_uri"

    # Remove existing queue if any
    if lpstat -p "$PRINTER_NAME" &>/dev/null 2>&1; then
        warn "Queue '$PRINTER_NAME' already exists — removing and re-creating."
        lpadmin -x "$PRINTER_NAME" 2>/dev/null || true
    fi

    lpadmin \
        -p "$PRINTER_NAME" \
        -E \
        -v "$printer_uri" \
        -P "$ppd_dest" \
        -D "$PRINTER_DISPLAY" \
        -L "" \
        -o media=iso_a4_210x297mm \
        -o print-color-mode=color \
        -o print-quality=4

    # Set as default printer
    lpoptions -d "$PRINTER_NAME"

    info "Printer '$PRINTER_NAME' registered and set as default."
}

# ---- Try driverless (IPP Everywhere) first ---------------------------------
try_driverless() {
    local printer_ip="$1"
    local printer_uri="ipp://$printer_ip/ipp/print"

    info "Attempting IPP Everywhere (driverless) setup…"

    if lpadmin -p "$PRINTER_NAME" -E -v "$printer_uri" -m everywhere \
               -D "$PRINTER_DISPLAY" 2>/dev/null; then
        lpoptions -d "$PRINTER_NAME"
        info "Driverless IPP Everywhere setup succeeded."
        return 0
    fi
    warn "Driverless setup failed, falling back to custom PPD."
    return 1
}

# ---- Main ------------------------------------------------------------------
main() {
    echo ""
    echo "========================================="
    echo " Brother DCP-T500W Installer for macOS"
    echo "========================================="
    echo ""

    require_sudo "$@"

    # Allow manual IP override: ./install.sh 192.168.1.50
    local printer_ip="${1:-}"

    if [ -z "$printer_ip" ]; then
        printer_ip=$(discover_printer)
    fi

    if [ -z "$printer_ip" ]; then
        error "Could not find Brother DCP-T500W on the network."
        echo ""
        echo "  Troubleshooting:"
        echo "  • Make sure the printer is powered on and connected to Wi-Fi."
        echo "  • Try: $0 <printer-ip>   (e.g. $0 192.168.0.62)"
        echo "  • Or connect via USB and run: $0 usb"
        exit 1
    fi

    if [ "$printer_ip" = "usb" ]; then
        printer_ip="localhost"
        local usb_uri
        usb_uri=$(lpinfo -v 2>/dev/null | grep -i "brother\|04f9" | head -1 | awk '{print $2}')
        if [ -z "$usb_uri" ]; then
            error "No Brother USB device found. Is the printer connected and powered on?"
            exit 1
        fi
        info "Using USB URI: $usb_uri"
        install_ppd "$PPD_DEST"
        lpadmin -p "$PRINTER_NAME" -E -v "$usb_uri" -P "$PPD_DEST" \
                -D "$PRINTER_DISPLAY" \
                -o media=iso_a4_210x297mm -o print-color-mode=color
        lpoptions -d "$PRINTER_NAME"
        info "USB printer queue registered."
    else
        info "Found printer at: $printer_ip"

        # Try driverless first (preferred)
        if ! try_driverless "$printer_ip"; then
            # Fallback: custom PPD
            install_ppd "$PPD_DEST"
            register_printer "$printer_ip" "$PPD_DEST"
        fi
    fi

    echo ""
    info "Installation complete."
    echo ""
    echo "  Printer name : $PRINTER_NAME"
    echo "  To print     : lp -d $PRINTER_NAME <file.pdf>"
    echo "  To test      : lp -d $PRINTER_NAME /usr/share/cups/data/testprint"
    echo "  Remove       : sudo lpadmin -x $PRINTER_NAME"
    echo ""
}

main "$@"
