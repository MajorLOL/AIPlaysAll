#!/bin/sh
# AIPlaysAll: puts back the udev rule that lets adb use the phone (any USB device with an adb interface, for the group
# plugdev). Run as root by the service aiplaysall-usb, which the agent starts when adb has no permission for the
# phone. The same rule as install-agent.sh writes.
set -e
cat > /etc/udev/rules.d/51-aiplaysall-adb.rules <<'RULES'
SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ENV{ID_USB_INTERFACES}=="*:ff4201:*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
RULES
udevadm control --reload-rules
udevadm trigger --subsystem-match=usb --action=add
