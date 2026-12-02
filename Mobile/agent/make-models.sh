#!/bin/bash
# Makes the models of the Pokemon GO bot for AIPlaysAll on this Raspberry Pi: the networks of RegiBot (MIT
# license) as ONNX files, which AIPlaysAll on the computer runs. The agent gives them to AIPlaysAll
# (GET /v1/models), so nobody has to copy them by hand. install-agent.sh runs this; it does nothing when the
# models are there already. It takes a few minutes the first time (the tools come from piwheels).
#     bash make-models.sh            (from this folder of the clone)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
MOBILE="$(dirname "$HERE")"
TARGET="$HOME/aiplaysall-agent/models"
WORK="$HOME/.aiplaysall-models-work"
FILES="model_classifier_screen_v5.onnx model_detector_map_v2.onnx model_detector_clickable_v2.onnx model_detector_encounter.onnx
predictor.onnx model_detector_map_v2_anchors.f32 model_detector_clickable_v2_anchors.f32 model_detector_encounter_anchors.f32"

complete(){
  for f in $FILES; do [ -s "$1/$f" ] || return 1; done
  return 0
}
if complete "$TARGET"; then echo "The models are there already ($TARGET)."; exit 0; fi
#  Made by hand before (the steps of 29 Nov 2026 put them in ~/onnx): taken as they are.
if complete "$HOME/onnx"; then
  mkdir -p "$TARGET"
  for f in $FILES; do cp "$HOME/onnx/$f" "$TARGET/"; done
  echo "The models of ~/onnx are put in $TARGET."
  exit 0
fi

echo "== The networks of RegiBot =="
mkdir -p "$WORK/tflite"
base=https://media.githubusercontent.com/media/Juancavr6/RegiBot/main/app/app/src/main/assets
while read -r hash name; do
  [ -n "$name" ] || continue
  if ! echo "$hash  $WORK/tflite/$name" | sha256sum --check --status - 2>/dev/null; then
    curl --fail --silent --show-error --location --retry 3 --output "$WORK/tflite/$name" "$base/$name"
    echo "$hash  $WORK/tflite/$name" | sha256sum --check -
  fi
done <<'LIST'
6ef82b3185b39c1f777ac54db0a1498527c5d26f16eb575c2e21cb246172fa32  model_classifier_screen_v5.tflite
ec4e3aeb614cfaf58e7d5385aad0fc2a8cd97a689eb7e37f7be180771a746027  model_detector_clickable_v2.tflite
02ca77129978855dedb57dbaa01e59b8e48ddcaadff0b5a6944c1e68268633ae  model_detector_encounter.tflite
a6d282845cd09bd4d09d611493b33d87a614174d3baeb2387309710d81b0a352  model_detector_map_v2.tflite
6011bb3529b0726fb700bb82a7d89cb6e1e41bbc955a52f913de230bb0713874  predictor.tflite
LIST

echo "== The tools to convert them (only for this; in $WORK/venv) =="
#  (python3-venv: install-agent.sh installs it.)
[ -x "$WORK/venv/bin/python" ] || python3 -m venv "$WORK/venv" || { echo "python3 -m venv does not work: run install-agent.sh again (it installs python3-venv)."; exit 1; }
#  The versions of the build of AIPlaysAll; ai-edge-litert and flatbuffers read the encounter network (without them
#  the conversion stops after the anchors).
"$WORK/venv/bin/pip" install --disable-pip-version-check --quiet numpy tflite==2.18.0 tflite2onnx==0.4.1 onnx==1.23.2 ai-edge-litert==2.4.1 flatbuffers

echo "== Converting (a few minutes) =="
rm -rf "$WORK/onnx"
"$WORK/venv/bin/python" "$MOBILE/tools/convert_models_to_onnx.py" "$WORK/tflite" "$WORK/onnx" --no-check
complete "$WORK/onnx" || { echo "Not every model was made: see the lines above."; exit 1; }
mkdir -p "$TARGET"
for f in $FILES; do cp "$WORK/onnx/$f" "$TARGET/$f.new" && mv "$TARGET/$f.new" "$TARGET/$f"; done
echo "The models are in $TARGET: AIPlaysAll fetches them from the agent when a program needs them."
