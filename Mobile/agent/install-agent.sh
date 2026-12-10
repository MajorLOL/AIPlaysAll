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
# It runs as root: started as yourself it asks sudo for your password once (none on an SD card of AIPlaysAll, which
# runs it as root). Everything of the agent is set up for you (AIPLAYSALL_USER: another user).
# The code that root runs for updates is a clone of its own in /opt/aiplaysall, owned by root. After the installation
# you have sudo without a password only for the few commands the agent needs (the bot, an update, the USB rule); any
# other sudo asks for your password (AIPLAYSALL_KEEP_SUDO=1 keeps sudo as it was).
# Without --scrcpy, scrcpy's server is downloaded anyway (the version below, checked against its SHA-256): it gives
# the sound of the phone for the stream in OBS (GET /v1/audio, Android 11+), and since agent 0.5.3 the live picture
# too (the phone makes it small and repeats it when the screen stands still; screenrecord when it gives none).
set -e
SCRCPY_DEFAULT_VERSION="3.3.3"
SCRCPY_DEFAULT_SHA256="7e70323ba7f259649dd4acce97ac4fefbae8102b2c6d91e2e7be613fd5354be0"
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO=/opt/aiplaysall
GITHUB=https://github.com/MajorLOL/AIPlaysAll

#  As yourself: the same script again as root, for you. With a terminal sudo may ask for your password; without one
#  (an update of an older agent) it may not.
if [ "$(id -u)" != 0 ]; then
  if [ -t 0 ]; then SUDO=(sudo); else SUDO=(sudo -n); fi
  exec "${SUDO[@]}" env AIPLAYSALL_USER="$USER" AIPLAYSALL_HIDE_TOKEN="${AIPLAYSALL_HIDE_TOKEN:-}" \
    AIPLAYSALL_KEEP_SUDO="${AIPLAYSALL_KEEP_SUDO:-}" bash "$HERE/install-agent.sh" "$@"
fi
U="${AIPLAYSALL_USER:-${SUDO_USER:-}}"
if [ -z "$U" ] || [ "$U" = root ] || ! getent passwd "$U" >/dev/null; then
  echo "Run this as the user of the phone (not as root), or as root with AIPLAYSALL_USER=<that user>."
  exit 1
fi
H="$(getent passwd "$U" | cut -d: -f6)"
G="$(id -gn "$U")"
as_user(){ sudo -u "$U" -H "$@"; }
TARGET="$H/aiplaysall-agent"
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
  apt-get update && apt-get install -y --fix-missing adb python3 python3-venv ffmpeg curl git openssl && break
  if [ "$i" = 3 ]; then echo "The packages could not be installed: is the Pi on the network, and is its date right? $(date)"; exit 1; fi
  echo "Trying the packages again in 20 seconds..."; sleep 20
done

echo "== Permission to use the phone over USB (udev) =="
#  Without a udev rule, adb on Linux says "insufficient permissions for device: missing udev rules?". This rule gives the
#  group plugdev (which the user of Raspberry Pi OS is in) any USB device with an adb interface (class ff, subclass 42,
#  protocol 01), whatever its make.
apt-get install -y android-sdk-platform-tools-common >/dev/null 2>&1 || true
tee /etc/udev/rules.d/51-aiplaysall-adb.rules >/dev/null <<'RULES'
SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ENV{ID_USB_INTERFACES}=="*:ff4201:*", MODE="0660", GROUP="plugdev", TAG+="uaccess"
RULES
getent group plugdev >/dev/null && usermod -aG plugdev "$U" || true
udevadm control --reload-rules || true
udevadm trigger --subsystem-match=usb || true
#  An adb server that was started before the rule keeps its old view of the phone.
as_user adb kill-server >/dev/null 2>&1 || true
echo "Written: /etc/udev/rules.d/51-aiplaysall-adb.rules"

echo "== The code that root runs for updates ($REPO) =="
#  A clone owned by root, so that nothing the user (or a program of the user) can change is ever run as root. It
#  is set to the commit of the clone this script came from, fetched from GitHub (git checks the files against it).
SOURCE_DIR="$(cd "$HERE/../.." && pwd)"
if [ "$SOURCE_DIR" != "$REPO" ]; then
  WANT="$(as_user git -C "$SOURCE_DIR" rev-parse HEAD 2>/dev/null || true)"
  echo "$WANT" | grep -Eq '^[0-9a-f]{40}$' || WANT=""
  if [ ! -d "$REPO/.git" ]; then
    rm -rf "$REPO.new"
    git clone --depth 1 "$GITHUB" "$REPO.new" && mv "$REPO.new" "$REPO" || rm -rf "$REPO.new"
  fi
  if [ -d "$REPO/.git" ]; then
    if git -C "$REPO" fetch --depth 1 origin "${WANT:-main}" && git -C "$REPO" checkout --detach --force FETCH_HEAD; then
      echo "$REPO is at $(git -C "$REPO" rev-parse HEAD)${WANT:+ (the commit of $SOURCE_DIR)}."
    else
      echo "$REPO could not be set to ${WANT:-main}: it stays at $(git -C "$REPO" rev-parse HEAD)."
    fi
  fi
fi
ROOT_OK=""
if [ -f "$REPO/Mobile/agent/aiplaysall-update.sh" ] && [ -f "$REPO/Mobile/agent/aiplaysall-usb.sh" ]; then
  chown -R root:root "$REPO"
  chmod -R go-w "$REPO"
  ROOT_OK=1
else
  echo "$REPO could not be made (is the Pi on the network?): sudo stays as it is. Run this again later."
fi

echo "== The agent =="
as_user mkdir -p "$TARGET"
as_user cp "$HERE/aiplaysall_agent.py" "$TARGET/"
#  As the user, like everything in the folder of the user: root never changes a file there (it could be a link to a file
#  of the system by then).
as_user chmod 755 "$TARGET/aiplaysall_agent.py"
#  Where the clone is that the agent is updated from (POST /v1/update), no login on the Pi.
if [ -n "$ROOT_OK" ]; then echo "$REPO"; else echo "$SOURCE_DIR"; fi | as_user tee "$TARGET/source" >/dev/null
if [ -n "${SCRCPY_FILE:-}" ]; then
  as_user cp "$SCRCPY_FILE" "$TARGET/scrcpy-server"
  VIDEO_ARGS=" --video-source scrcpy --scrcpy-server $TARGET/scrcpy-server --scrcpy-version $SCRCPY_VERSION"
  echo "The live picture comes from scrcpy's server $SCRCPY_VERSION."
else
  #  The sound of the phone: scrcpy's server of a fixed version, downloaded once and checked. A failure does not stop
  #  the agent: it works without sound, and this can be run again.
  SERVER="$TARGET/scrcpy-server"
  if [ -f "$SERVER" ] && echo "$SCRCPY_DEFAULT_SHA256  $SERVER" | sha256sum -c --status; then
    echo "scrcpy's server $SCRCPY_DEFAULT_VERSION is there already (the sound of the phone)."
  elif as_user curl -fsSL --retry 3 -o "$SERVER.download" \
      "https://github.com/Genymobile/scrcpy/releases/download/v$SCRCPY_DEFAULT_VERSION/scrcpy-server-v$SCRCPY_DEFAULT_VERSION" \
      && echo "$SCRCPY_DEFAULT_SHA256  $SERVER.download" | sha256sum -c --status; then
    as_user mv "$SERVER.download" "$SERVER"
    echo "Downloaded scrcpy's server $SCRCPY_DEFAULT_VERSION (the sound of the phone)."
  else
    as_user rm -f "$SERVER.download"
    echo "scrcpy's server could not be downloaded: the agent works, without the sound of the phone. Run this again later."
  fi
  if [ -f "$SERVER" ] && echo "$SCRCPY_DEFAULT_SHA256  $SERVER" | sha256sum -c --status; then
    VIDEO_ARGS=" --scrcpy-server $SERVER --scrcpy-version $SCRCPY_DEFAULT_VERSION"
  fi
fi

echo "== The services that do what needs root, for the agent (an update, the USB rule) =="
if [ -n "$ROOT_OK" ]; then
  #  The update: the agent writes the commit it wants in $TARGET/update-commit and starts this service. Root reads
  #  only 40 hex digits of that file (as the user), and runs the code of $REPO, never of the user's folders.
  tee /etc/systemd/system/aiplaysall-update.service >/dev/null <<UNIT
[Unit]
Description=AIPlaysAll: update the agent of the phone (started by the agent)
After=network-online.target
Wants=network-online.target

[Service]
Type=oneshot
Environment=AIPLAYSALL_USER=$U
ExecStart=/bin/bash $REPO/Mobile/agent/aiplaysall-update.sh
TimeoutStartSec=1h
UNIT
  #  The udev rule for adb, put back when the phone has no permission (the agent asks for it).
  tee /etc/systemd/system/aiplaysall-usb.service >/dev/null <<UNIT
[Unit]
Description=AIPlaysAll: the udev rule that lets adb use the phone

[Service]
Type=oneshot
ExecStart=/bin/sh $REPO/Mobile/agent/aiplaysall-usb.sh
UNIT
  systemctl daemon-reload
  echo "Written: aiplaysall-update.service, aiplaysall-usb.service"
fi

echo "== Permission for the agent: sudo without a password for these commands only =="
#  AIPlaysAll starts the Pokemon GO bot (the service spin-stop) through this agent, and asks it for an update and
#  for the USB rule. The agent runs as you, so it needs sudo for exactly these commands, without a password.
RULE="$U ALL=(root) NOPASSWD: /usr/bin/systemctl start spin-stop, /usr/bin/systemctl stop spin-stop, /usr/bin/systemctl restart spin-stop"
if [ -n "$ROOT_OK" ]; then
  RULE="$RULE, /usr/bin/systemctl start --no-block aiplaysall-update.service, /usr/bin/systemctl start aiplaysall-usb.service"
fi
RULE_FILE="$(mktemp)"
echo "$RULE" > "$RULE_FILE"
if visudo -cf "$RULE_FILE" >/dev/null; then
  install -m 0440 -o root -g root "$RULE_FILE" /etc/sudoers.d/aiplaysall-agent
  echo "Written: /etc/sudoers.d/aiplaysall-agent"
else
  echo "visudo did not accept the rule, so nothing was written: add the rule of the Installation page of the bot yourself."
fi
rm -f "$RULE_FILE"

#  Sudo without a password for everything (Raspberry Pi OS gives its first user that, and cards of AIPlaysAll before
#  December 2026 did too) is turned off: a line "$U ALL=(ALL) NOPASSWD: ALL" in /etc/sudoers.d becomes a comment.
#  Only when the agent has what it needs, the user has a password and is in the group sudo (so sudo still works,
#  with the password), and visudo accepts the result.
if [ -n "$ROOT_OK" ] && [ "${AIPLAYSALL_KEEP_SUDO:-}" != 1 ] && [ -f /etc/sudoers.d/aiplaysall-agent ]; then
  if ! id -nG "$U" | tr ' ' '\n' | grep -qx sudo; then
    echo "$U is not in the group sudo: sudo without a password stays as it is."
  elif [ "$(passwd -S "$U" 2>/dev/null | awk '{print $2}')" != P ]; then
    echo "$U has no password: sudo without a password stays as it is (set one with passwd, then run this again)."
  else
    for f in /etc/sudoers.d/*; do
      [ -f "$f" ] && [ "$f" != /etc/sudoers.d/aiplaysall-agent ] || continue
      grep -Eq "^[[:space:]]*$U[[:space:]]+ALL[[:space:]]*=[[:space:]]*\(ALL(:ALL)?\)[[:space:]]+NOPASSWD:[[:space:]]*ALL[[:space:]]*$" "$f" || continue
      NEW="$(mktemp)"
      sed -E "s/^([[:space:]]*$U[[:space:]]+ALL[[:space:]]*=[[:space:]]*\(ALL(:ALL)?\)[[:space:]]+NOPASSWD:[[:space:]]*ALL[[:space:]]*)$/# AIPlaysAll: sudo asks for the password now. Was: \1/" "$f" > "$NEW"
      if visudo -cf "$NEW" >/dev/null; then
        install -m 0440 -o root -g root "$NEW" "$f"
        echo "$f: sudo without a password for everything is off (sudo asks for the password of $U)."
      fi
      rm -f "$NEW"
    done
  fi
  visudo -c >/dev/null || echo "WARNING: visudo -c does not accept the sudo rules: check /etc/sudoers.d"
fi

echo "== The service (starts by itself, restarts when it stops) =="
tee /etc/systemd/system/aiplaysall-agent.service >/dev/null <<UNIT
[Unit]
Description=AIPlaysAll agent (the hands and eyes of an Android phone)
After=network-online.target
Wants=network-online.target

[Service]
User=$U
WorkingDirectory=$TARGET
ExecStart=/usr/bin/python3 $TARGET/aiplaysall_agent.py$VIDEO_ARGS
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable aiplaysall-agent
#  restart, not start: an agent that runs already (an update) must load the new file.
systemctl restart aiplaysall-agent
sleep 2
echo "Agent $(as_user python3 "$TARGET/aiplaysall_agent.py" --version 2>/dev/null || echo '?') runs."

echo
echo "== The phone =="
as_user adb start-server >/dev/null 2>&1 || true
as_user adb devices
echo "(A line with 'device' is a phone that works; 'unauthorized': accept the question on the phone.)"

echo
echo "== What to enter in AIPlaysAll =="
echo "Address: $(hostname -I | awk '{print $1}')   Port: 8765 (TLS: 8768, pinned by AIPlaysAll)"
if [ -n "${AIPLAYSALL_HIDE_TOKEN:-}" ]; then
  # Run by the first start of a card that AIPlaysAll prepared: this goes to install.log on the card,
  # which any computer can read. AIPlaysAll has the token already.
  echo "Token:   (not shown here; on the Pi: python3 $TARGET/aiplaysall_agent.py --print-token)"
else
  echo "Token:   $(as_user python3 "$TARGET/aiplaysall_agent.py" --print-token)"
fi
echo "Anyone who has the token can use the phone: keep it to yourself."

echo
echo "== The models of the Pokemon GO bot for AIPlaysAll =="
#  AIPlaysAll fetches them from the agent; made once (a few minutes), after that this does nothing.  A failure does not
#  stop the agent: AIPlaysAll says that the models are missing, and this can be run again.
as_user bash "$HERE/make-models.sh" || echo "The models could not be made (see above). Run again later:  bash $HERE/make-models.sh"
