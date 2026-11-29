#!/bin/bash
# Installs the Claude GG agent on a Raspberry Pi: the hands and eyes of an Android phone.
# Run it from this folder on the Pi:   bash install-agent.sh
# The phone is on the Pi's USB cable with USB debugging on (see README.md in this folder).
# To update an agent that is installed already: git pull in the folder of the clone, then run this again
# (the token stays the same).
# A quicker live picture with scrcpy's server (2.0 or newer) in place of screenrecord: download the file
# scrcpy-server-vX.Y.Z of a scrcpy release (github.com/Genymobile/scrcpy/releases) to the Pi and run
#   bash install-agent.sh --scrcpy ~/Downloads/scrcpy-server-v3.3.1
# (the version is taken from the file name; give it after the file when the name has none).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="$HOME/claudegg-agent"
VIDEO_ARGS=""
if [ "${1:-}" = "--scrcpy" ]; then
  SCRCPY_FILE="${2:?--scrcpy needs the file scrcpy-server-vX.Y.Z}"
  SCRCPY_VERSION="${3:-$(basename "$SCRCPY_FILE" | sed -n 's/^scrcpy-server-v\([0-9][0-9.]*\)$/\1/p')}"
  if [ ! -f "$SCRCPY_FILE" ] || ! echo "$SCRCPY_VERSION" | grep -Eq '^[0-9]+\.[0-9]+(\.[0-9]+)?$'; then
    echo "Give the file scrcpy-server-vX.Y.Z of a scrcpy release (2.0 or newer), and its version when its name has none."
    exit 1
  fi
fi

echo "== Packages =="
#  The lists of packages first: old ones point at versions that are gone ("404 Not Found"). Tried three times.
for i in 1 2 3; do
  sudo apt-get update && sudo apt-get install -y --fix-missing adb python3 ffmpeg && break
  if [ "$i" = 3 ]; then echo "The packages could not be installed: is the Pi on the network, and is its date right? $(date)"; exit 1; fi
  echo "Trying the packages again in 20 seconds..."; sleep 20
done

echo "== Permission to use the phone over USB (udev) =="
#  Without a udev rule, adb on Linux says "insufficient permissions for device: missing udev rules?". This rule gives the
#  group plugdev (which the user of Raspberry Pi OS is in) any USB device with an adb interface (class ff, subclass 42,
#  protocol 01), whatever its make.
sudo apt-get install -y android-sdk-platform-tools-common >/dev/null 2>&1 || true
sudo tee /etc/udev/rules.d/51-claudegg-adb.rules >/dev/null <<'RULES'
SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ENV{ID_USB_INTERFACES}=="*:ff4201:*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
RULES
getent group plugdev >/dev/null && sudo usermod -aG plugdev "$USER" || true
sudo udevadm control --reload-rules || true
sudo udevadm trigger --subsystem-match=usb || true
#  An adb server that was started before the rule keeps its old view of the phone.
adb kill-server >/dev/null 2>&1 || true
echo "Written: /etc/udev/rules.d/51-claudegg-adb.rules"

echo "== The agent =="
mkdir -p "$TARGET"
cp "$HERE/claudegg_agent.py" "$TARGET/"
chmod 755 "$TARGET/claudegg_agent.py"
if [ -n "${SCRCPY_FILE:-}" ]; then
  cp "$SCRCPY_FILE" "$TARGET/scrcpy-server"
  VIDEO_ARGS=" --video-source scrcpy --scrcpy-server $TARGET/scrcpy-server --scrcpy-version $SCRCPY_VERSION"
  echo "The live picture comes from scrcpy's server $SCRCPY_VERSION."
fi

echo "== Permission to start and stop the bot (for these three commands only) =="
#  Claude GG starts the Pokemon GO bot (the service spin-stop) through this agent. The agent runs as
#  you, so it needs sudo for exactly these three commands, without a password; nothing else.
RULE="$USER ALL=(root) NOPASSWD: /usr/bin/systemctl start spin-stop, /usr/bin/systemctl stop spin-stop, /usr/bin/systemctl restart spin-stop"
RULE_FILE="$(mktemp)"
echo "$RULE" > "$RULE_FILE"
if sudo visudo -cf "$RULE_FILE" >/dev/null; then
  sudo install -m 0440 -o root -g root "$RULE_FILE" /etc/sudoers.d/claudegg-agent
  echo "Written: /etc/sudoers.d/claudegg-agent"
else
  echo "visudo did not accept the rule, so nothing was written: add the rule of the Installation page of the bot yourself."
fi
rm -f "$RULE_FILE"

echo "== The service (starts by itself, restarts when it stops) =="
sudo tee /etc/systemd/system/claudegg-agent.service >/dev/null <<UNIT
[Unit]
Description=Claude GG agent (the hands and eyes of an Android phone)
After=network-online.target
Wants=network-online.target

[Service]
User=$USER
WorkingDirectory=$TARGET
ExecStart=/usr/bin/python3 $TARGET/claudegg_agent.py$VIDEO_ARGS
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
UNIT
sudo systemctl daemon-reload
sudo systemctl enable claudegg-agent
#  restart, not start: an agent that runs already (an update) must load the new file.
sudo systemctl restart claudegg-agent
sleep 2
echo "Agent $(python3 "$TARGET/claudegg_agent.py" --version 2>/dev/null || echo '?') runs."

echo
echo "== The phone =="
adb start-server >/dev/null 2>&1 || true
adb devices
echo "(A line with 'device' is a phone that works; 'unauthorized': accept the question on the phone.)"

echo
echo "== What to enter in Claude GG =="
echo "Address: $(hostname -I | awk '{print $1}')   Port: 8765"
if [ -n "${CLAUDEGG_HIDE_TOKEN:-}" ]; then
  # Run by the first start of a card that Claude GG prepared: this goes to install.log on the card,
  # which any computer can read. Claude GG has the token already.
  echo "Token:   (not shown here; on the Pi: python3 $TARGET/claudegg_agent.py --print-token)"
else
  echo "Token:   $(python3 "$TARGET/claudegg_agent.py" --print-token)"
fi
echo "Anyone who has the token can use the phone: keep it to yourself."

echo
echo "== The models of the Pokemon GO bot for Claude GG =="
#  Claude GG fetches them from the agent; made once (a few minutes), after that this does nothing.  A failure does not
#  stop the agent: Claude GG says that the models are missing, and this can be run again.
bash "$HERE/make-models.sh" || echo "The models could not be made (see above). Run again later:  bash $HERE/make-models.sh"
