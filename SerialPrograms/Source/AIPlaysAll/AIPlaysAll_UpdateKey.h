/*  AIPlaysAll Update Key
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The public key that the packages of a release are signed with
 *  (AIPlaysAll_UpdateSignature.h): 64 hexadecimal digits, the 32 bytes of an
 *  Ed25519 public key. Its private key is the secret AIPLAYSALL_SIGNING_KEY
 *  of the repository, which only the release workflows read
 *  (.github/scripts/sign_update.sh; docs/DEVELOPING.md, "Signing the updates").
 *
 *  Empty: this build does not ask for a signature yet, and installs a newer
 *  build on its SHA-256 alone, as the builds before 15 December 2026 did. With
 *  a key, it installs only a package whose signature is right; and the
 *  workflows refuse to publish a build without one (or signed with another
 *  key), so that a build with a key never offers a build it cannot install.
 *
 *  The workflows read the line below as it is: keep it one line.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UpdateKey_H
#define PokemonAutomation_AIPlaysAll_UpdateKey_H

#define AIPLAYSALL_UPDATE_PUBLIC_KEY ""

#endif
