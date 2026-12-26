#!/usr/bin/env bash
# Puts the repairs for the screens of the games on their release
# (docs/RECOGNITION.md; .github/workflows/aiplaysall-recognition.yml).
#
#   publish_recognition.sh names <file>     the files that are on the release, one name a line
#   publish_recognition.sh prepare <dir>    what is new into <dir>, signed; new=true in GITHUB_OUTPUT
#   publish_recognition.sh publish <dir>    <dir> onto the release, and old numbers off it
#
# Each file is there under its number ("pokemon-go-3.json") and never changes:
# the program fetches a higher number than it has, checks the file against the
# SHA-256 that GitHub gives for it and, in a build with a public key, against
# its signature ("pokemon-go-3.json.sig", .github/scripts/sign_update.sh). So a
# file that changed without a higher number is an error here, and going back to
# how it was is done with a higher number as well.
#
# Needs gh with GH_TOKEN, REPO (owner/name) and jq.

set -euo pipefail

TAG="${TAG:-recognition-1}"
FOLDER="${FOLDER:-SerialPrograms/Source/AIPlaysAll/Resources/recognition}"
#  The program only looks at the highest number; the others are there to look back.
KEEP=10

if [ $# -ne 2 ]; then
  echo "usage: $0 names|prepare|publish <file or directory>" >&2
  exit 2
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

#  What GitHub says of the release into $WORK/release.json; a release that is
#  not there is an empty one. Anything else that goes wrong is an error: a
#  release that could not be read must not be taken for an empty one.
read_release() {
  local try
  for try in 1 2 3; do
    if gh api "repos/$REPO/releases/tags/$TAG" > "$WORK/release.json" 2> "$WORK/error.txt"; then
      return 0
    fi
    if grep -q 'HTTP 404' "$WORK/error.txt"; then
      echo '{"assets": []}' > "$WORK/release.json"
      return 0
    fi
    sleep "${RETRY_SECONDS:-10}"
  done
  echo "::error::GitHub does not say what is on $TAG: $(cat "$WORK/error.txt")"
  return 1
}

#  The numbers of a game on the release, the highest first.
numbers_of() {
  jq -r --arg game "$1" '.assets[].name | capture("^" + $game + "-(?<n>[1-9][0-9]{0,5})\\.json$") | .n' "$WORK/release.json" | sort -rn
}

digest_of() {
  jq -r --arg name "$1" 'first(.assets[] | select(.name == $name and .state == "uploaded") | .digest) // empty' "$WORK/release.json"
}

names() {
  read_release
  jq -r '.assets[].name' "$WORK/release.json" > "$1"
}

prepare() {
  local out="$1" file game number name digest sha newest
  local new=()
  mkdir -p "$out"
  read_release
  for file in "$FOLDER"/*.json; do
    game=$(basename "$file" .json)
    number=$(jq -r .number "$file")
    name="$game-$number.json"
    sha="sha256:$(sha256sum "$file" | cut -d' ' -f1)"
    digest=$(digest_of "$name")
    newest=$(numbers_of "$game" | head -n 1)
    if [ -n "$digest" ] && [ "$digest" != "$sha" ]; then
      echo "::error::$name is on $TAG already with other repairs in it, and the programs that have it do not fetch it again. Give $file a higher number than $newest."
      return 1
    fi
    if [ -z "$digest" ] && [ "$number" -lt "${newest:-0}" ]; then
      echo "::error::$TAG has number $newest of $game already: the programs that have it do not go back to number $number. Give $file a higher number than $newest, also to go back to how it was."
      return 1
    fi
    if [ -n "$digest" ] && [ -n "$(digest_of "$name.sig")" ]; then
      echo "$name is on $TAG with its signature: nothing to do."
      continue
    fi
    cp "$file" "$out/$name"
    new+=("$out/$name")
  done
  if [ ${#new[@]} -eq 0 ]; then
    return 0
  fi
  bash "$(dirname "$0")/sign_update.sh" "$TAG" "${new[@]}"
  #  (what is there already without a signature, and could not be signed now either, stays as it is)
  local left=0
  for file in "${new[@]}"; do
    if [ ! -f "$file.sig" ] && [ -n "$(digest_of "$(basename "$file")")" ]; then
      echo "$(basename "$file") is on $TAG: nothing to do."
      rm "$file"
    else
      left=1
    fi
  done
  if [ $left -eq 1 ]; then
    ls -l "$out"
    echo "new=true" >> "${GITHUB_OUTPUT:-/dev/null}"
  fi
}

retry() {
  local try
  for try in 1 2 3 4; do
    if "$@"; then return 0; fi
    echo "::warning::Try $try of 4 failed: $*"
    sleep $((try * ${RETRY_SECONDS:-10}))
  done
  return 1
}

publish() {
  local out="$1" file game number
  read_release
  if [ "$(jq -r '.tag_name // empty' "$WORK/release.json")" != "$TAG" ]; then
    {
      echo "Repairs for the screens of the games that AIPlaysAll plays: when a game changes a screen, the program fetches the newest file from here by itself while it plays, so that nobody has to wait for a new build. What is in such a file and how one is made: docs/RECOGNITION.md."
      echo
      echo "This is not a build of AIPlaysAll, and there is nothing to download by hand here."
    } > "$WORK/notes.md"
    #  (without --target: GitHub refuses a release on a commit that is no longer the newest when a workflow changed since)
    gh release create "$TAG" \
      --repo "$REPO" \
      --prerelease \
      --latest=false \
      --title "Repairs for the screens of games (not a build)" \
      --notes-file "$WORK/notes.md"
  fi
  #  The signatures first: a program that sees the new number needs its signature with it.
  for file in "$out"/*.json.sig "$out"/*.json; do
    if [ -f "$file" ]; then
      retry gh release upload "$TAG" "$file" --repo "$REPO" --clobber
      echo "$(basename "$file") is on $TAG."
    fi
  done
  read_release
  for file in "$FOLDER"/*.json; do
    game=$(basename "$file" .json)
    for number in $(numbers_of "$game" | tail -n +$((KEEP + 1))); do
      for name in "$game-$number.json" "$game-$number.json.sig"; do
        if [ -n "$(jq -r --arg name "$name" '.assets[] | select(.name == $name) | .name' "$WORK/release.json")" ]; then
          gh release delete-asset "$TAG" "$name" --repo "$REPO" --yes || echo "::warning::$name could not be taken off $TAG."
        fi
      done
    done
  done
}

case "$1" in
  names) names "$2" ;;
  prepare) prepare "$2" ;;
  publish) publish "$2" ;;
  *) echo "$0: what is $1?" >&2; exit 2 ;;
esac
