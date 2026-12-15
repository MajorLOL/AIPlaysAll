/*  AIPlaysAll Update Signature
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The signature of a package of a release: proof that it was made by this
 *  repository's own release workflow, and not only that it is the file the
 *  release lists (its SHA-256, which whoever can change the release can change
 *  along with the file).
 *
 *  -   Next to each package of a release ("AIPlaysAll-Windows.zip") the
 *      workflow puts "<package>.sig": one line, the Ed25519 signature (64
 *      bytes, base64) of signed_text() of that package. The private key is a
 *      secret of the repository (.github/scripts/sign_update.sh).
 *  -   The text names the release and the file as well as the SHA-256, so a
 *      signature of one package cannot be used for another, nor an older
 *      signed build be passed off as a newer one.
 *  -   This program has the public key in it (AIPlaysAll_UpdateKey.h). When
 *      it has one, UpdateDownload (AIPlaysAll_Updater.h) downloads the .sig
 *      after the package and installs nothing without a right signature.
 *      Without one (the builds before the key was made) only the SHA-256 is
 *      checked, as before.
 *
 *  Ed25519 (RFC 8032) is checked with Monocypher 4.0.2 (3rdParty/, BSD-2 or
 *  CC0), the same signature that "openssl pkeyutl -sign -rawin" makes.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UpdateSignature_H
#define PokemonAutomation_AIPlaysAll_UpdateSignature_H

#include <QByteArray>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  AIPlaysAll.exe --check-update-signature <package> <signature file> <release> [<public key>]:
//  for the workflow's test. Exit code 0: the signature is right; 1: it is
//  not; 2: wrong arguments. Without a public key, the one of this build.
extern const char* const CHECK_UPDATE_SIGNATURE_OPTION;     //  --check-update-signature
bool is_check_update_signature(int argc, char* argv[]);
int run_check_update_signature(int argc, char* argv[]);

//  The file next to a package that holds its signature: "<package>.sig".
extern const char* const SIGNATURE_SUFFIX;                  //  ".sig"

//  The public key of this build (32 bytes), or empty when it has none: then
//  updates are not asked to be signed.
QByteArray update_public_key();
bool update_signature_required();

//  A public key as 64 hexadecimal digits: its 32 bytes; empty when it is not
//  one.
QByteArray public_key_of_hex(const QString& hex);

//  What is signed: "AIPlaysAll update signature 1\n<release>\n<file>\n<sha256>\n"
//  ("v0.3.10.4", "AIPlaysAll-Windows.zip", 64 digits in lower case).
QByteArray signed_text(const QString& release, const QString& file, const QString& sha256);

//  The release and the file of the address of a package
//  (".../releases/download/<release>/<file>"). False when it is not one.
bool release_and_file_of_url(const QString& url, QString& release, QString& file);

enum class SignatureCheck{
    VALID,
    UNREADABLE,     //  The .sig file is not one line of base64 of 64 bytes.
    WRONG,          //  It is a signature, but not of this package with this key.
};

//  Checks "signature_file" (the text of a .sig) against "public_key" (32
//  bytes) for the package "file" of "release" whose SHA-256 is "sha256".
SignatureCheck check_update_signature(
    const QByteArray& signature_file, const QByteArray& public_key,
    const QString& release, const QString& file, const QString& sha256
);

//  For the self-test: signs "text" with the key made from "seed" (32 bytes)
//  and gives the signature as a .sig file has it, and the public key.
QByteArray sign_for_test(const QByteArray& seed, const QByteArray& text, QByteArray& public_key);

//  For the self-test: another public key than the one of this build (empty:
//  none, signatures are not asked for), until reset.
void set_update_public_key_for_test(const QByteArray& public_key);
void reset_update_public_key_for_test();


}
}
#endif
