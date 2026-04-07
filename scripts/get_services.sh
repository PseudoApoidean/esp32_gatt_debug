#!/bin/bash

usage() {
    echo "Usage: $0 [-m MAC_ADDRESS]"
    exit 1
}

# --- Parse flags ---
while [[ $# -gt 0 ]]; do
    case "$1" in
        -m|--mac)
            DEVICE="$2"
            shift 2
            ;;
        -h|--help)
            usage
            ;;
        *)
            echo "Unknown option: $1"
            usage
            ;;
    esac
done

# --- Fallback to interactive MAC entry if none provided ---
get_mac() {
    read -p "Enter Bluetooth MAC address (AA:BB:CC:DD:EE:FF): " DEVICE
}

if [[ -z "$DEVICE" ]]; then
    get_mac
fi

check_services() {
    echo
    echo "Attempting connection to $DEVICE..."
    if ! bluetoothctl connect "$DEVICE" >/dev/null 2>&1; then
        echo "Failed to connect to $DEVICE"
        echo
        return 1
    fi

    echo
    echo "----- Device Info & Services for $DEVICE -----"
    echo

    # Force full GATT discovery and print services directly
    echo "Primary services:"
    if ! gatttool -b "$DEVICE" --primary 2>/dev/null; then
        echo "Failed to retrieve primary GATT services from $DEVICE"
        echo
        return 1
    fi
    echo "Secondary services:"
    if ! gatttool -b "$DEVICE" --secondary 2>/dev/null; then
        echo "Failed to retrieve Secondary GATT services from $DEVICE"
        echo
    fi

    echo
}
# --- Initial run ---
check_services

# --- Main loop ---
while true; do
    echo "Choose an option:"
    echo "  1) Check services again"
    echo "  2) Enter a new MAC address"
    echo "  3) Exit"
    read -p "> " choice

    case "$choice" in
        1)
            check_services
            ;;
        2)
            get_mac
            check_services
            ;;
        3)
            exit 0
            ;;
        *)
            echo "Invalid option."
            ;;
    esac
done
