#!/bin/bash
# Installs gamebot (image recognition with LiteRT) on the Raspberry Pi.
# Run it from the folder of this repository:   bash install.sh
# Prerequisite packages (adb, tesseract, ffmpeg, OpenCV, ...): see the wiki page "Requirements".
set -e
REPO="$(cd "$(dirname "$0")" && pwd)"
cd ~

echo "== Python environment =="
[ -d ~/gbvenv ] || python3 -m venv --system-site-packages ~/gbvenv
~/gbvenv/bin/pip uninstall -y mediapipe opencv-contrib-python 2>/dev/null || true   # does not work on the Pi 4
~/gbvenv/bin/pip install ai-edge-litert==2.4.1     # the version of the tests in CI (mobile-python.yml)

echo "== Models from RegiBot (MIT license) =="
mkdir -p ~/models
cd ~/models
#  Each file is checked against its SHA-256 (the same list as agent/make-models.sh): another file is not used.
while read -r hash m; do
  [ -n "$m" ] || continue
  if ! echo "$hash  $m.tflite" | sha256sum --check --status - 2>/dev/null; then
    curl -fL -o "$m.tflite.download" \
      "https://media.githubusercontent.com/media/Juancavr6/RegiBot/main/app/app/src/main/assets/$m.tflite"
    if echo "$hash  $m.tflite.download" | sha256sum --check --status -; then
      mv "$m.tflite.download" "$m.tflite"
    else
      rm -f "$m.tflite.download"
      echo "$m.tflite is not the file it should be (SHA-256): it is not used."
      exit 1
    fi
  fi
done <<'LIST'
6ef82b3185b39c1f777ac54db0a1498527c5d26f16eb575c2e21cb246172fa32  model_classifier_screen_v5
ec4e3aeb614cfaf58e7d5385aad0fc2a8cd97a689eb7e37f7be180771a746027  model_detector_clickable_v2
02ca77129978855dedb57dbaa01e59b8e48ddcaadff0b5a6944c1e68268633ae  model_detector_encounter
a6d282845cd09bd4d09d611493b33d87a614174d3baeb2387309710d81b0a352  model_detector_map_v2
LIST
cp "$REPO"/models/*.npz ~/models/     # anchors + throw predictor weights (derived from RegiBot, see NOTICE.md)
cp "$REPO"/models/battle_data.json ~/models/     # battle data (from PvPoke, MIT, see NOTICE.md)
ls -la ~/models

echo "== Program files =="
if [ "$REPO" != "$HOME" ]; then
  cp "$REPO"/gamebot.py "$REPO"/spin_stop.py "$REPO"/web.py "$REPO"/device_check.py "$REPO"/battle_engine.py "$REPO"/battle_nav.py "$REPO"/battle_vision.py "$REPO"/battle_fight.py "$REPO"/battle_stream.py "$REPO"/battle_minigame.py "$REPO"/chapters.py "$REPO"/claude_chat.py "$REPO"/bag_rules.py "$REPO"/extras.py "$REPO"/collection.py ~/
fi
ls -la ~/gamebot.py ~/spin_stop.py ~/web.py ~/device_check.py ~/battle_engine.py ~/battle_nav.py ~/battle_vision.py ~/battle_fight.py ~/battle_stream.py ~/battle_minigame.py ~/chapters.py ~/claude_chat.py ~/bag_rules.py ~/extras.py ~/collection.py

echo "== Test =="
cd ~
~/gbvenv/bin/python -c "from ai_edge_litert.interpreter import Interpreter; import cv2, numpy; print('LiteRT ok, OpenCV', cv2.__version__)"
command -v ffmpeg >/dev/null || echo "WARNING: ffmpeg is not installed (sudo apt install ffmpeg): fights then use slow screenshots instead of the live video"
echo
echo "Done. Test with:  ~/gbvenv/bin/python gamebot.py test"
echo "Updating an existing installation? The running services still use the old files. Restart them:"
echo "    sudo systemctl restart gamebot-web spin-stop     (then reload the web page with Ctrl+F5)"
echo "Testing by hand (gamebot.py fight / battle)? Then the bot itself must stay stopped:"
echo "    sudo systemctl stop spin-stop && sudo systemctl restart gamebot-web"
echo "Next: install the services and the sudoers rule (wiki page 'Installation'). The web interface makes its own"
echo "password at its first start if there is none: cat ~/.gamebot_web_password (login name admin)."
