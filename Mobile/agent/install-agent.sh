#!/bin/bash
# Installs the AIPlaysAll agent on a Raspberry Pi: the hands and eyes of an Android phone.
# Run it from this folder on the Pi:   bash install-agent.sh
# The phone is on the Pi's USB cable with USB debugging on (see README.md in this folder).
# To update an agent that is installed already: git pull in the folder of the clone, then run this again
# (the token stays the same).
# A quicker live picture with scrcpy's server (2.0 or newer) in place of screenrecord: download the file
# scrcpy-server-vX.Y.Z of a scrcpy release (github.com/Genymobile/scrcpy/releases) to the Pi and run
#   bash install-agent.sh --scrcpy ~/Downloads/scrcpy-server-v3.3.1
# (the version is taken from the file name; give it after the file when the name has none).
# Without --scrcpy, scrcpy's server is downloaded anyway (the version below, checked against its SHA-256): it gives
# the sound of the phone for the stream in OBS (GET /v1/audio, Android 11+). The picture stays screenrecord's.
set -e
SCRCPY_DEFAULT_VERSION="3.3.3"
SCRCPY_DEFAULT_SHA256="7e70323ba7f259649dd4acce97ac4fefbae8102b2c6d91e2e7be613fd5354be0"
HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="$HOME/aiplaysall-agent"
TOKEN_FOLDER="$HOME/.aiplaysall-agent"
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
  sudo apt-get update && sudo apt-get install -y --fix-missing adb python3 ffmpeg curl && break
  if [ "$i" = 3 ]; then echo "The packages could not be installed: is the Pi on the network, and is its date right? $(date)"; exit 1; fi
  echo "Trying the packages again in 20 seconds..."; sleep 20
done

echo "== From the old name (claudegg-agent) =="
#  Until agent 0.5.0 (December 2026) the agent was called claudegg-agent. A Pi that has it is moved over here, by its
#  own update or by running this again: the old service stops and goes, its folder (scrcpy's server, the models)
#  becomes ~/aiplaysall-agent, and the token moves along, so AIPlaysAll keeps the token it has. A card that an older
#  AIPlaysAll prepared writes the token to the old place too. The clone keeps its folder (~/ClaudeGG on such a Pi).
OLD_TARGET="$HOME/claudegg-agent"
OLD_TOKEN_FOLDER="$HOME/.claudegg-agent"
moved=""
if [ -f /etc/systemd/system/claudegg-agent.service ]; then
  sudo systemctl disable --now claudegg-agent >/dev/null 2>&1 || true
  sudo rm -f /etc/systemd/system/claudegg-agent.service
  sudo systemctl daemon-reload || true
  moved="$moved service"
fi
for old in /etc/sudoers.d/claudegg-agent /etc/udev/rules.d/51-claudegg-adb.rules; do
  if [ -e "$old" ]; then sudo rm -f "$old"; moved="$moved $old"; fi
done
if [ -d "$OLD_TARGET" ] && [ ! -e "$TARGET" ]; then
  mv "$OLD_TARGET" "$TARGET"
  rm -f "$TARGET/claudegg_agent.py"
  moved="$moved folder"
fi
if [ -f "$OLD_TOKEN_FOLDER/token" ] && [ ! -f "$TOKEN_FOLDER/token" ]; then
  install -d -m 700 "$TOKEN_FOLDER"
  mv "$OLD_TOKEN_FOLDER/token" "$TOKEN_FOLDER/token"
  rmdir "$OLD_TOKEN_FOLDER" 2>/dev/null || true
  moved="$moved token"
fi
if [ -n "$moved" ]; then echo "Taken over from claudegg-agent:$moved"; else echo "Nothing of the old name here."; fi

echo "== Permission to use the phone over USB (udev) =="
#  Without a udev rule, adb on Linux says "insufficient permissions for device: missing udev rules?". This rule gives the
#  group plugdev (which the user of Raspberry Pi OS is in) any USB device with an adb interface (class ff, subclass 42,
#  protocol 01), whatever its make.
sudo apt-get install -y android-sdk-platform-tools-common >/dev/null 2>&1 || true
sudo tee /etc/udev/rules.d/51-aiplaysall-adb.rules >/dev/null <<'RULES'
SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ENV{ID_USB_INTERFACES}=="*:ff4201:*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
RULES
getent group plugdev >/dev/null && sudo usermod -aG plugdev "$USER" || true
sudo udevadm control --reload-rules || true
sudo udevadm trigger --subsystem-match=usb || true
#  An adb server that was started before the rule keeps its old view of the phone.
adb kill-server >/dev/null 2>&1 || true
echo "Written: /etc/udev/rules.d/51-aiplaysall-adb.rules"

echo "== The agent =="
mkdir -p "$TARGET"
cp "$HERE/aiplaysall_agent.py" "$TARGET/"
chmod 755 "$TARGET/aiplaysall_agent.py"
#  Where this clone is: the agent updates itself from it when AIPlaysAll asks (POST /v1/update), no login on the Pi.
( cd "$HERE/../.." && pwd ) > "$TARGET/source"
if [ -n "${SCRCPY_FILE:-}" ]; then
  cp "$SCRCPY_FILE" "$TARGET/scrcpy-server"
  VIDEO_ARGS=" --video-source scrcpy --scrcpy-server $TARGET/scrcpy-server --scrcpy-version $SCRCPY_VERSION"
  echo "The live picture comes from scrcpy's server $SCRCPY_VERSION."
else
  #  The sound of the phone: scrcpy's server of a fixed version, downloaded once and checked. A failure does not stop
  #  the agent: it works without sound, and this can be run again.
  SERVER="$TARGET/scrcpy-server"
  if [ -f "$SERVER" ] && echo "$SCRCPY_DEFAULT_SHA256  $SERVER" | sha256sum -c --status; then
    echo "scrcpy's server $SCRCPY_DEFAULT_VERSION is there already (the sound of the phone)."
  elif curl -fsSL --retry 3 -o "$SERVER.download" \
      "https://github.com/Genymobile/scrcpy/releases/download/v$SCRCPY_DEFAULT_VERSION/scrcpy-server-v$SCRCPY_DEFAULT_VERSION" \
      && echo "$SCRCPY_DEFAULT_SHA256  $SERVER.download" | sha256sum -c --status; then
    mv "$SERVER.download" "$SERVER"
    echo "Downloaded scrcpy's server $SCRCPY_DEFAULT_VERSION (the sound of the phone)."
  else
    rm -f "$SERVER.download"
    echo "scrcpy's server could not be downloaded: the agent works, without the sound of the phone. Run this again later."
  fi
  if [ -f "$SERVER" ] && echo "$SCRCPY_DEFAULT_SHA256  $SERVER" | sha256sum -c --status; then
    VIDEO_ARGS=" --scrcpy-server $SERVER --scrcpy-version $SCRCPY_DEFAULT_VERSION"
  fi
fi

echo "== Permission to start and stop the bot (for these three commands only) =="
#  AIPlaysAll starts the Pokemon GO bot (the service spin-stop) through this agent. The agent runs as
#  you, so it needs sudo for exactly these three commands, without a password; nothing else.
RULE="$USER ALL=(root) NOPASSWD: /usr/bin/systemctl start spin-stop, /usr/bin/systemctl stop spin-stop, /usr/bin/systemctl restart spin-stop"
RULE_FILE="$(mktemp)"
echo "$RULE" > "$RULE_FILE"
if sudo visudo -cf "$RULE_FILE" >/dev/null; then
  sudo install -m 0440 -o root -g root "$RULE_FILE" /etc/sudoers.d/aiplaysall-agent
  echo "Written: /etc/sudoers.d/aiplaysall-agent"
else
  echo "visudo did not accept the rule, so nothing was written: add the rule of the Installation page of the bot yourself."
fi
rm -f "$RULE_FILE"

echo "== The service (starts by itself, restarts when it stops) =="
sudo tee /etc/systemd/system/aiplaysall-agent.service >/dev/null <<UNIT
[Unit]
Description=AIPlaysAll agent (the hands and eyes of an Android phone)
After=network-online.target
Wants=network-online.target

[Service]
User=$USER
WorkingDirectory=$TARGET
ExecStart=/usr/bin/python3 $TARGET/aiplaysall_agent.py$VIDEO_ARGS
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
UNIT
sudo systemctl daemon-reload
sudo systemctl enable aiplaysall-agent
#  restart, not start: an agent that runs already (an update) must load the new file.
sudo systemctl restart aiplaysall-agent
sleep 2
echo "Agent $(python3 "$TARGET/aiplaysall_agent.py" --version 2>/dev/null || echo '?') runs."

echo
echo "== The phone =="
adb start-server >/dev/null 2>&1 || true
adb devices
echo "(A line with 'device' is a phone that works; 'unauthorized': accept the question on the phone.)"

echo
echo "== What to enter in AIPlaysAll =="
echo "Address: $(hostname -I | awk '{print $1}')   Port: 8765"
#  AIPLAYSALL_HIDE_TOKEN; CLAUDEGG_HIDE_TOKEN is the same from an agent or a card of before 0.5.0.
if [ -n "${AIPLAYSALL_HIDE_TOKEN:-}${CLAUDEGG_HIDE_TOKEN:-}" ]; then
  # Run by the first start of a card that AIPlaysAll prepared: this goes to install.log on the card,
  # which any computer can read. AIPlaysAll has the token already.
  echo "Token:   (not shown here; on the Pi: python3 $TARGET/aiplaysall_agent.py --print-token)"
else
  echo "Token:   $(python3 "$TARGET/aiplaysall_agent.py" --print-token)"
fi
echo "Anyone who has the token can use the phone: keep it to yourself."

echo
echo "== The models of the Pokemon GO bot for AIPlaysAll =="
#  AIPlaysAll fetches them from the agent; made once (a few minutes), after that this does nothing.  A failure does not
#  stop the agent: AIPlaysAll says that the models are missing, and this can be run again.
bash "$HERE/make-models.sh" || echo "The models could not be made (see above). Run again later:  bash $HERE/make-models.sh"
