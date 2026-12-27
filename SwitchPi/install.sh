#!/bin/sh
# AIPlaysAll: makes this Raspberry Pi the controller of a Nintendo Switch (experimental).
#
#   sudo sh install.sh              installs it, or a newer version of it
#   sudo sh install.sh --uninstall  takes it away again
#
# What it does, and nothing else:
#   1. asks apt for Bluetooth and for Python's D-Bus (bluez, python3-dbus, python3-gi, python3-venv)
#   2. puts the program and the library NUXBT in /opt/aiplaysall-switch-pi
#   3. shows the address and the token to type in AIPlaysAll
#   4. makes it a service that starts with the Pi

set -eu

NAME=aiplaysall-switch-pi
FOLDER=/opt/$NAME
UNIT=/etc/systemd/system/$NAME.service
HERE=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)

if [ "$(id -u)" -ne 0 ]; then
    echo "Start this with sudo: sudo sh install.sh" >&2
    exit 1
fi

if [ "${1:-}" = "--uninstall" ]; then
    systemctl disable --now "$NAME" || true
    rm -rf "$FOLDER" "$UNIT" "/var/lib/$NAME"
    systemctl daemon-reload
    echo "Gone. The packages of apt stayed; the Switch still knows this Pi as a controller."
    exit 0
fi

echo "1. Packages"
apt-get update
apt-get install -y bluez python3-dbus python3-gi python3-venv

echo "2. The program and NUXBT, in $FOLDER"
mkdir -p "$FOLDER"
# NUXBT also has a web page and a window of its own. Those bring many packages
# that are not needed here, so only NUXBT itself (--no-deps); the two that it
# does need came from apt.
python3 -m venv --system-site-packages "$FOLDER/venv"
"$FOLDER/venv/bin/pip" install --no-deps --require-hashes -r "$HERE/requirements.txt"
install -m 644 "$HERE/aiplaysall_switch_pi.py" "$FOLDER/"

echo "3. For AIPlaysAll"
# (Before the service starts: whoever is first makes the token.)
"$FOLDER/venv/bin/python" -I "$FOLDER/aiplaysall_switch_pi.py" --show-token

echo "4. The service"
install -m 644 "$HERE/$NAME.service" "$UNIT"
systemctl daemon-reload
systemctl enable "$NAME"
systemctl restart "$NAME"
echo "It runs. How it goes: journalctl -u $NAME -f"
