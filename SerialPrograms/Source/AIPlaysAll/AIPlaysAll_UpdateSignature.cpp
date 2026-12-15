/*  AIPlaysAll Update Signature
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string.h>
#include <optional>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include "Monocypher-4.0.2/monocypher.h"
#include "Monocypher-4.0.2/monocypher-ed25519.h"
#include "AIPlaysAll_UpdateKey.h"
#include "AIPlaysAll_UpdateSignature.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const CHECK_UPDATE_SIGNATURE_OPTION = "--check-update-signature";
const char* const SIGNATURE_SUFFIX = ".sig";

namespace{

std::optional<QByteArray>& test_public_key(){
    static std::optional<QByteArray> key;
    return key;
}

}


QByteArray public_key_of_hex(const QString& hex){
    static const QRegularExpression digits("^[0-9a-fA-F]{64}$");
    const QString trimmed = hex.trimmed();
    if (!digits.match(trimmed).hasMatch()){
        return QByteArray();
    }
    return QByteArray::fromHex(trimmed.toLatin1());
}

QByteArray update_public_key(){
    if (test_public_key().has_value()){
        return *test_public_key();
    }
    static const QByteArray key = public_key_of_hex(QString::fromLatin1(AIPLAYSALL_UPDATE_PUBLIC_KEY));
    return key;
}
bool update_signature_required(){
    return update_public_key().size() == 32;
}
void set_update_public_key_for_test(const QByteArray& public_key){
    test_public_key() = public_key;
}
void reset_update_public_key_for_test(){
    test_public_key().reset();
}


QByteArray signed_text(const QString& release, const QString& file, const QString& sha256){
    return QString(
        "AIPlaysAll update signature 1\n" + release + "\n" + file + "\n" + sha256.toLower() + "\n"
    ).toUtf8();
}

bool release_and_file_of_url(const QString& url, QString& release, QString& file){
    const QStringList parts = QUrl(url).path().split('/', Qt::SkipEmptyParts);
    if (parts.size() < 3 || parts[parts.size() - 3] != "download"){
        return false;
    }
    release = parts[parts.size() - 2];
    file = parts[parts.size() - 1];
    return !release.isEmpty() && !file.isEmpty();
}


SignatureCheck check_update_signature(
    const QByteArray& signature_file, const QByteArray& public_key,
    const QString& release, const QString& file, const QString& sha256
){
    static const QRegularExpression base64("^[A-Za-z0-9+/]{86}==$");
    const QString line = QString::fromLatin1(signature_file).trimmed();
    if (!base64.match(line).hasMatch()){
        return SignatureCheck::UNREADABLE;
    }
    const QByteArray signature = QByteArray::fromBase64(line.toLatin1());
    if (signature.size() != 64 || public_key.size() != 32){
        return SignatureCheck::UNREADABLE;
    }
    static const QRegularExpression hash("^[0-9a-f]{64}$");
    if (!hash.match(sha256.toLower()).hasMatch()){
        return SignatureCheck::WRONG;
    }
    const QByteArray text = signed_text(release, file, sha256);
    const int result = crypto_ed25519_check(
        (const uint8_t*)signature.constData(),
        (const uint8_t*)public_key.constData(),
        (const uint8_t*)text.constData(), (size_t)text.size()
    );
    return result == 0 ? SignatureCheck::VALID : SignatureCheck::WRONG;
}


QByteArray sign_for_test(const QByteArray& seed, const QByteArray& text, QByteArray& public_key){
    if (seed.size() != 32){
        return QByteArray();
    }
    uint8_t seed_copy[32];
    uint8_t secret_key[64];
    uint8_t public_bytes[32];
    uint8_t signature[64];
    memcpy(seed_copy, seed.constData(), 32);
    crypto_ed25519_key_pair(secret_key, public_bytes, seed_copy);  //  Wipes seed_copy.
    crypto_ed25519_sign(signature, secret_key, (const uint8_t*)text.constData(), (size_t)text.size());
    crypto_wipe(secret_key, sizeof(secret_key));
    public_key = QByteArray((const char*)public_bytes, 32);
    return QByteArray((const char*)signature, 64).toBase64() + "\n";
}


bool is_check_update_signature(int argc, char* argv[]){
    return argc > 1 && strcmp(argv[1], CHECK_UPDATE_SIGNATURE_OPTION) == 0;
}

int run_check_update_signature(int argc, char* argv[]){
    QCoreApplication application(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() < 5){
        return 2;
    }
    const QByteArray key = arguments.size() > 5 ? public_key_of_hex(arguments[5]) : update_public_key();
    if (key.size() != 32){
        return 2;
    }
    QFile package(arguments[2]);
    QFile signature(arguments[3]);
    if (!package.open(QIODevice::ReadOnly) || !signature.open(QIODevice::ReadOnly)){
        return 2;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&package)){
        return 2;
    }
    const SignatureCheck check = check_update_signature(
        signature.read(4096), key, arguments[4], QFileInfo(arguments[2]).fileName(),
        QString::fromLatin1(hash.result().toHex())
    );
    return check == SignatureCheck::VALID ? 0 : 1;
}


}
}
