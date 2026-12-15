#!/usr/bin/env bash
# Signs the packages of a release for the program's own updater
# (SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateSignature.h).
#
#   sign_update.sh <release> <file>...
#
# For each file it writes <file>.sig next to it: one line, the Ed25519
# signature (base64) of
#   "AIPlaysAll update signature 1\n<release>\n<name of the file>\n<sha256>\n"
# made with the private key in the environment variable AIPLAYSALL_SIGNING_KEY
# (the repository secret of that name: a PEM key from
# "openssl genpkey -algorithm ed25519"; docs/DEVELOPING.md, "Signing the
# updates"). Each signature is checked with the public key before it is kept.
#
# The public key that the program has in it is read from
# AIPlaysAll_UpdateKey.h (KEY_HEADER, the path from the top of the repository):
#   - no secret, no key in the program: nothing is signed (a notice); the
#     builds before the key was made install on the SHA-256 alone.
#   - no secret, but a key in the program: fails. A build with a key installs
#     only signed builds, so an unsigned one must not be published.
#   - a secret whose public key is not the program's: fails, for the same
#     reason.
#   - a secret and no key in the program yet: signs (so that the releases are
#     signed before a build asks for it) and says which key to put in.
#
# Needs openssl 3 (the runners of GitHub have it).

set -euo pipefail

if [ $# -lt 2 ]; then
  echo "usage: $0 <release> <file>..." >&2
  exit 2
fi
RELEASE="$1"
shift

KEY_HEADER="${KEY_HEADER:-SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateKey.h}"
if [ ! -f "$KEY_HEADER" ]; then
  echo "::error::$KEY_HEADER is not there: check it out before signing."
  exit 1
fi
PROGRAM_KEY=$(sed -n 's/^#define AIPLAYSALL_UPDATE_PUBLIC_KEY "\([0-9a-fA-F]*\)".*/\1/p' "$KEY_HEADER" | tr -d '\r' | tr 'A-F' 'a-f' | head -n 1)
if [ -n "$PROGRAM_KEY" ] && ! [[ "$PROGRAM_KEY" =~ ^[0-9a-f]{64}$ ]]; then
  echo "::error::The public key in $KEY_HEADER is not 64 hexadecimal digits."
  exit 1
fi

if [ -z "${AIPLAYSALL_SIGNING_KEY:-}" ]; then
  if [ -n "$PROGRAM_KEY" ]; then
    echo "::error::This build asks for signed updates (a public key in $KEY_HEADER), but the secret AIPLAYSALL_SIGNING_KEY is not set: it is not published unsigned."
    exit 1
  fi
  echo "::notice::The secret AIPLAYSALL_SIGNING_KEY is not set: $RELEASE is not signed (docs/DEVELOPING.md, \"Signing the updates\")."
  exit 0
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
umask 077
printf '%s\n' "$AIPLAYSALL_SIGNING_KEY" | tr -d '\r' > "$WORK/key.pem"
if ! openssl pkey -in "$WORK/key.pem" -noout 2> /dev/null; then
  echo "::error::The secret AIPLAYSALL_SIGNING_KEY is not a private key in PEM (-----BEGIN PRIVATE KEY-----)."
  exit 1
fi
openssl pkey -in "$WORK/key.pem" -pubout -out "$WORK/public.pem"
# The last 32 bytes of the DER of an Ed25519 public key are the key itself.
SECRET_KEY=$(openssl pkey -pubin -in "$WORK/public.pem" -outform DER | tail -c 32 | od -An -v -tx1 | tr -d ' \n')
if ! openssl pkey -pubin -in "$WORK/public.pem" -text -noout | grep -q 'ED25519'; then
  echo "::error::The secret AIPLAYSALL_SIGNING_KEY is not an Ed25519 key."
  exit 1
fi
echo "The public key of the secret: $SECRET_KEY"
if [ -z "$PROGRAM_KEY" ]; then
  echo "::notice::$RELEASE is signed, but this build does not ask for signatures yet. To make the next builds ask for them, put this in $KEY_HEADER: #define AIPLAYSALL_UPDATE_PUBLIC_KEY \"$SECRET_KEY\""
elif [ "$PROGRAM_KEY" != "$SECRET_KEY" ]; then
  echo "::error::The secret AIPLAYSALL_SIGNING_KEY is not the key whose public key is in $KEY_HEADER ($PROGRAM_KEY): a build signed with it could not be installed by the program."
  exit 1
fi

for FILE in "$@"; do
  NAME=$(basename "$FILE")
  SHA=$(sha256sum "$FILE" | cut -d' ' -f1)
  printf 'AIPlaysAll update signature 1\n%s\n%s\n%s\n' "$RELEASE" "$NAME" "$SHA" > "$WORK/text"
  openssl pkeyutl -sign -inkey "$WORK/key.pem" -rawin -in "$WORK/text" -out "$WORK/sig"
  if [ "$(stat -c %s "$WORK/sig")" != 64 ] || \
     ! openssl pkeyutl -verify -pubin -inkey "$WORK/public.pem" -rawin -in "$WORK/text" -sigfile "$WORK/sig" > /dev/null; then
    echo "::error::The signature of $NAME could not be made or checked."
    exit 1
  fi
  base64 -w0 "$WORK/sig" > "$FILE.sig"
  echo >> "$FILE.sig"
  echo "Signed $NAME of $RELEASE (SHA-256 $SHA): $(cat "$FILE.sig")"
done
