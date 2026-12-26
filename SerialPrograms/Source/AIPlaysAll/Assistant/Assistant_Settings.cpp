/*  AIPlaysAll Assistant: Settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <mutex>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSaveFile>
#include "AIPlaysAll/AIPlaysAll_Scrub.h"
#include "Assistant_ChatGpt.h"
#include "Assistant_Settings.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#ifdef _MSC_VER
#pragma comment(lib, "crypt32.lib")
#endif
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const SECRET_NAMES[SECRET_COUNT] = {"claude_api_key", "github_token", "mobile_token", "mcp_token", "twitch_token", "obs_password", "twitch_refresh", "twitch_stream_key", "phone_feed_key", "local_model_key", "second_stream_key", "openrouter_key", "openai_key", "chatgpt_account"};

#ifdef _WIN32

const char* const PROTECTION = "windows-dpapi";

//  Encrypted for the Windows account that runs the program, and with
//  "entropy" (from a passphrase) when it is not empty.
bool protect(const QByteArray& plain, QByteArray& stored, const QByteArray& entropy = QByteArray()){
    DATA_BLOB in;
    in.pbData = (BYTE*)plain.data();
    in.cbData = (DWORD)plain.size();
    DATA_BLOB extra;
    extra.pbData = (BYTE*)entropy.data();
    extra.cbData = (DWORD)entropy.size();
    DATA_BLOB out;
    out.pbData = nullptr;
    out.cbData = 0;
    if (!CryptProtectData(&in, L"AIPlaysAll assistant key", entropy.isEmpty() ? nullptr : &extra, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)){
        return false;
    }
    stored = QByteArray((const char*)out.pbData, (qsizetype)out.cbData);
    LocalFree(out.pbData);
    return true;
}
bool unprotect(const QByteArray& stored, QByteArray& plain, const QByteArray& entropy = QByteArray()){
    DATA_BLOB in;
    in.pbData = (BYTE*)stored.data();
    in.cbData = (DWORD)stored.size();
    DATA_BLOB extra;
    extra.pbData = (BYTE*)entropy.data();
    extra.cbData = (DWORD)entropy.size();
    DATA_BLOB out;
    out.pbData = nullptr;
    out.cbData = 0;
    if (!CryptUnprotectData(&in, nullptr, entropy.isEmpty() ? nullptr : &extra, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)){
        return false;
    }
    plain = QByteArray((const char*)out.pbData, (qsizetype)out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

#else

const char* const PROTECTION = "file-permissions";

//  (No passphrase here: passphrase_supported() is false.)
bool protect(const QByteArray& plain, QByteArray& stored, const QByteArray& entropy = QByteArray()){
    if (!entropy.isEmpty()){
        return false;
    }
    stored = plain;
    return true;
}
bool unprotect(const QByteArray& stored, QByteArray& plain, const QByteArray& entropy = QByteArray()){
    if (!entropy.isEmpty()){
        return false;
    }
    plain = stored;
    return true;
}

#endif

//  What the passphrase gives, once it was given in this program: for one
//  salt (the salt of the file it opened or set).
const char* const CHECK_TEXT = "AIPlaysAll passphrase check";
const int PBKDF2_ROUNDS = 310000;
struct Unlocked{
    std::mutex lock;
    QByteArray salt;
    QByteArray entropy;
};
Unlocked& unlocked(){
    static Unlocked value;
    return value;
}
QByteArray entropy_for(const QByteArray& salt){
    Unlocked& u = unlocked();
    std::lock_guard<std::mutex> guard(u.lock);
    return !salt.isEmpty() && u.salt == salt ? u.entropy : QByteArray();
}
void remember_entropy(const QByteArray& salt, const QByteArray& entropy){
    Unlocked& u = unlocked();
    std::lock_guard<std::mutex> guard(u.lock);
    u.salt = salt;
    u.entropy = entropy;
}
QByteArray derive(const QString& passphrase, const QByteArray& salt){
    return QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, passphrase.toUtf8(), salt, PBKDF2_ROUNDS, 32
    );
}

//  No text that leaves the program has this key in it from now on.
void hide_key(Secret secret, const QString& value){
    //  (Two of them are JSON, with things that are not secret next to it.)
    const QJsonObject object = QJsonDocument::fromJson(value.toUtf8()).object();
    if (secret == Secret::TWITCH_REFRESH){
        scrub_secret(object.value("refresh_token").toString());
    }else if (secret == Secret::CHATGPT_ACCOUNT){
        scrub_secret(object.value("access").toString());
        scrub_secret(object.value("refresh").toString());
    }else{
        scrub_secret(value);
    }
}

}


bool forget_copied_sign_in(const QString& settings_folder, QString& error){
    const QDir folder(settings_folder);
    //  The copy gets a name of its own for OpenAI too.
    const QString file = folder.filePath("AIPlaysAll-Assistant.json");
    if (QFileInfo::exists(file)){
        Settings settings;
        settings.load(file);
        if (!settings.chatgpt_host.isEmpty()){
            settings.chatgpt_host.clear();
            settings.save(file);
        }
    }
    SecretStore store(folder.filePath("AIPlaysAll-Assistant-Keys.json"));
    //  (Empty also when it cannot be read here: then there may have been one.)
    const QString kept = store.get(Secret::CHATGPT_ACCOUNT);
    return store.forget(Secret::CHATGPT_ACCOUNT, error) && (kept.isEmpty() || ChatGptAccount::read(kept).signed_in());
}

void hide_kept_keys(const QString& settings_folder){
    const QDir folder(settings_folder);
    for (const QString& name : folder.entryList(
        {"AIPlaysAll-*Key.json", "AIPlaysAll-*Keys.json", "AIPlaysAll-*Token.json"}, QDir::Files
    )){
        //  (Reading them is enough: see the constructor.)
        const SecretStore store(folder.filePath(name));
    }
}


QString SecretStore::protection_text() const{
    if (!m_remember){
        return "Kept in memory only, until you close the program. Nothing of it is written to the disk.";
    }
#ifdef _WIN32
    if (has_passphrase()){
        return
            "Saved on this computer, encrypted with your Windows account and your passphrase. Never written to "
            "the settings file or the log. Another program that runs as you also needs the passphrase; one that "
            "reads the memory of AIPlaysAll while it runs does not.";
    }
    return
        "Saved on this computer, encrypted with your Windows account. Never written to the settings file or the "
        "log. Other programs that run as you can decrypt it too: to rule that out, do not remember the key.";
#else
    return
        "Saved on this computer in a file only your account can read. Never written to the settings file or the "
        "log. Other programs that run as you can read it too: to rule that out, do not remember the key.";
#endif
}

SecretStore::SecretStore(const QString& file_path)
    : m_path(file_path)
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    const bool same_protection = object.value("protection").toString() == QLatin1String(PROTECTION);
    m_remember = object.value("remember").toBool(true);
    const QJsonObject passphrase = object.value("passphrase").toObject();
    m_salt = QByteArray::fromBase64(passphrase.value("salt").toString().toLatin1());
    m_check = QByteArray::fromBase64(passphrase.value("check").toString().toLatin1());
    if (m_salt.isEmpty() || m_check.isEmpty()){
        m_salt.clear();
        m_check.clear();
    }
    const QByteArray entropy = entropy_for(m_salt);
    m_locked = m_remember && has_passphrase() && entropy.isEmpty() && passphrase_supported();
    for (int index = 0; index < SECRET_COUNT && m_remember; index++){
        const QString text = object.value(QLatin1String(SECRET_NAMES[index])).toString();
        if (text.isEmpty()){
            continue;
        }
        if (m_locked){
            m_sealed[index] = text;
            continue;
        }
        QByteArray plain;
        if (same_protection && unprotect(QByteArray::fromBase64(text.toLatin1()), plain, entropy) && !plain.isEmpty()){
            m_values[index] = QString::fromUtf8(plain);
            hide_key((Secret)index, m_values[index]);
        }else{
            m_unreadable[index] = true;
        }
    }
}

const QString& SecretStore::get(Secret secret) const{
    return m_values[(int)secret];
}

bool SecretStore::unreadable(Secret secret) const{
    return m_unreadable[(int)secret];
}

bool SecretStore::set(Secret secret, const QString& value, QString& error){
    if (m_locked){
        error = "The keys are locked with a passphrase: unlock them first (AI Assistant, Settings).";
        return false;
    }
    m_values[(int)secret] = value.trimmed();
    hide_key(secret, m_values[(int)secret]);
    m_unreadable[(int)secret] = false;
    return write(error);
}

bool SecretStore::forget(Secret secret, QString& error){
    if (m_values[(int)secret].isEmpty() && m_sealed[(int)secret].isEmpty() && !m_unreadable[(int)secret]){
        return false;
    }
    m_values[(int)secret].clear();
    m_sealed[(int)secret].clear();
    m_unreadable[(int)secret] = false;
    write(error);
    return true;
}

QString SecretStore::in_file(Secret secret) const{
    return m_remember && !m_locked ? SecretStore(m_path).get(secret) : QString();
}

bool SecretStore::set_remembers(bool remember, QString& error){
    if (!remember){
        //  Nothing on the disk: no passphrase either (and keys that were
        //  still locked are gone with the file's content).
        m_salt.clear();
        m_check.clear();
        m_locked = false;
        for (QString& sealed : m_sealed){
            sealed.clear();
        }
    }
    m_remember = remember;
    if (!write(error)){
        if (!remember){
            error = "The keys that were saved could not be removed from the disk (" + error + ").";
        }
        return false;
    }
    return true;
}

bool SecretStore::passphrase_supported(){
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

bool SecretStore::unlock(const QString& passphrase, QString& error){
    if (!m_locked){
        return true;
    }
    const QByteArray entropy = derive(passphrase, m_salt);
    QByteArray plain;
    if (!unprotect(m_check, plain, entropy) || plain != CHECK_TEXT){
        error = "That is not the passphrase.";
        return false;
    }
    remember_entropy(m_salt, entropy);
    m_locked = false;
    for (int index = 0; index < SECRET_COUNT; index++){
        if (m_sealed[index].isEmpty()){
            continue;
        }
        QByteArray value;
        if (unprotect(QByteArray::fromBase64(m_sealed[index].toLatin1()), value, entropy) && !value.isEmpty()){
            m_values[index] = QString::fromUtf8(value);
            hide_key((Secret)index, m_values[index]);
        }else{
            m_unreadable[index] = true;
        }
        m_sealed[index].clear();
    }
    //  The other files that the same passphrase opens.
    hide_kept_keys(QFileInfo(m_path).path());
    error.clear();
    return true;
}

bool SecretStore::set_passphrase(const QString& passphrase, QString& error){
    if (m_locked){
        error = "The keys are locked: unlock them with the passphrase first.";
        return false;
    }
    if (!m_remember){
        error = "The keys are not remembered, so there is nothing on the disk to lock.";
        return false;
    }
    if (passphrase.isEmpty()){
        m_salt.clear();
        m_check.clear();
        return write(error);
    }
    if (!passphrase_supported()){
        error = "A passphrase is only for Windows.";
        return false;
    }
    if (passphrase.size() < 8){
        error = "Choose a passphrase of at least 8 characters.";
        return false;
    }
    QByteArray salt(16, 0);
    QRandomGenerator::system()->fillRange((quint32*)salt.data(), 4);
    const QByteArray entropy = derive(passphrase, salt);
    QByteArray check;
    if (!protect(CHECK_TEXT, check, entropy)){
        error = "The keys could not be locked (encryption failed).";
        return false;
    }
    const QByteArray old_salt = m_salt;
    const QByteArray old_check = m_check;
    const QByteArray old_entropy = entropy_for(old_salt);
    remember_entropy(salt, entropy);
    m_salt = salt;
    m_check = check;
    if (!write(error)){
        m_salt = old_salt;
        m_check = old_check;
        remember_entropy(old_salt, old_entropy);
        return false;
    }
    return true;
}

void SecretStore::lock_again(){
    remember_entropy(QByteArray(), QByteArray());
}

bool SecretStore::forget_locked(QString& error){
    for (int index = 0; index < SECRET_COUNT; index++){
        m_sealed[index].clear();
        m_values[index].clear();
        m_unreadable[index] = false;
    }
    m_salt.clear();
    m_check.clear();
    m_locked = false;
    return write(error);
}

bool SecretStore::write(QString& error) const{
    QJsonObject object;
    object["protection"] = QLatin1String(PROTECTION);
    object["remember"] = m_remember;
    const QByteArray entropy = m_locked ? QByteArray() : entropy_for(m_salt);
    if (m_remember && has_passphrase()){
        if (!m_locked && entropy.isEmpty()){
            error = "The passphrase is not known in this program: the keys were not saved.";
            return false;
        }
        QJsonObject passphrase;
        passphrase["salt"] = QString::fromLatin1(m_salt.toBase64());
        passphrase["check"] = QString::fromLatin1(m_check.toBase64());
        object["passphrase"] = passphrase;
    }
    for (int index = 0; index < SECRET_COUNT; index++){
        if (m_remember && m_locked && !m_sealed[index].isEmpty()){
            object[QLatin1String(SECRET_NAMES[index])] = m_sealed[index];
            continue;
        }
        if (!m_remember || m_values[index].isEmpty()){
            continue;
        }
        QByteArray stored;
        if (!protect(m_values[index].toUtf8(), stored, entropy)){
            error = "The key could not be encrypted, so it was not saved. It is kept until the program closes.";
            return false;
        }
        object[QLatin1String(SECRET_NAMES[index])] = QString::fromLatin1(stored.toBase64());
    }
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)){
        error = "The key could not be saved (" + file.errorString() + "). It is kept until the program closes.";
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    if (!file.commit()){
        error = "The key could not be saved (" + file.errorString() + "). It is kept until the program closes.";
        return false;
    }
    //  For the user alone. (On Windows the content is encrypted for the
    //  account as well.)
    QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    error.clear();
    return true;
}



namespace{

struct ServiceName{
    AiService service;
    const char* name;
};
const ServiceName SERVICE_NAMES[] = {
    {AiService::CLAUDE, "claude"},
    {AiService::OPENAI, "openai"},
    {AiService::CHATGPT, "chatgpt"},
    {AiService::OPENROUTER, "openrouter"},
    {AiService::LOCAL, "local"},
};

QString service_name(AiService service){
    for (const ServiceName& entry : SERVICE_NAMES){
        if (entry.service == service){
            return entry.name;
        }
    }
    return QString();
}

//  False: there is none. (One that this build does not know is not Claude
//  either: it was chosen in a later build.)
bool read_service(const QJsonValue& value, AiService& service, QString& not_known){
    const QString name = value.toString();
    not_known.clear();
    if (name.isEmpty()){
        return false;
    }
    for (const ServiceName& entry : SERVICE_NAMES){
        if (name == QLatin1String(entry.name)){
            service = entry.service;
            return true;
        }
    }
    service = AiService::NOT_KNOWN;
    not_known = name;
    return true;
}

QJsonObject model_object(const ChosenModel& model){
    return QJsonObject{
        {"id", model.id},
        {"name", model.name},
        {"input_usd", model.facts.input_usd},
        {"output_usd", model.facts.output_usd},
        {"cache_read_usd", model.facts.cache_read_usd},
        {"cache_write_usd", model.facts.cache_write_usd},
        {"context", model.facts.context},
        {"max_output", model.facts.max_output},
        {"pictures", model.facts.pictures},
        {"effort", model.facts.effort},
    };
}

ChosenModel read_model(const QJsonObject& object){
    ChosenModel model;
    model.id = object.value("id").toString().trimmed();
    model.name = object.value("name").toString().trimmed();
    model.facts.input_usd = object.value("input_usd").toDouble(-1);
    model.facts.output_usd = object.value("output_usd").toDouble(-1);
    model.facts.cache_read_usd = object.value("cache_read_usd").toDouble(-1);
    model.facts.cache_write_usd = object.value("cache_write_usd").toDouble(-1);
    model.facts.context = std::max(0, object.value("context").toInt());
    model.facts.max_output = std::max(0, object.value("max_output").toInt());
    model.facts.pictures = object.value("pictures").toBool(true);
    model.facts.effort = object.value("effort").toBool(false);
    return model;
}

}

void Settings::load(const QString& file_path){
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly)){
        return;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    const auto text = [&](const char* name, QString& value){
        const QJsonValue entry = object.value(QLatin1String(name));
        if (entry.isString()){
            value = entry.toString().trimmed();
        }
    };
    text("chat_model", chat_model);
    text("chat_effort", chat_effort);
    text("repository_owner", repository_owner);
    text("repository_name", repository_name);
    text("base_branch", base_branch);
    text("api_workspace_id", api_workspace_id);
    api_workspace_id = clean_workspace_id(api_workspace_id);
    text("chatgpt_host", chatgpt_host);
    text("local_url", local_url);
    text("local_model", local_model);
    //  (A build from before OpenRouter only had "use_local_model", and asked
    //  Claude as long as the address or the name of the model was missing.)
    if (!read_service(object.value("service"), service, service_not_known)){
        service = object.value("use_local_model").toBool() && !local_url.isEmpty() && !local_model.isEmpty()
            ? AiService::LOCAL
            : AiService::CLAUDE;
    }
    play_apart = read_service(object.value("play_service"), play_service, play_service_not_known);
    text("openai_model", openai_model.id);
    text("openai_play_model", openai_play_model.id);
    if (openai_model.id.isEmpty()){
        openai_model = Settings().openai_model;
    }
    chatgpt_model = read_model(object.value("chatgpt_model").toObject());
    chatgpt_play_model = read_model(object.value("chatgpt_play_model").toObject());
    openrouter_model = read_model(object.value("openrouter_model").toObject());
    openrouter_play_model = read_model(object.value("openrouter_play_model").toObject());
    if (object.value("local_input_usd").isDouble()){
        local_input_usd = std::clamp(object.value("local_input_usd").toDouble(), -1.0, 10000.0);
    }
    if (object.value("local_output_usd").isDouble()){
        local_output_usd = std::clamp(object.value("local_output_usd").toDouble(), -1.0, 10000.0);
    }
    if (object.value("ask_at_usd").isDouble()){
        ask_at_usd = std::clamp(object.value("ask_at_usd").toDouble(), 0.0, 1000.0);
    }
    if (object.value("day_limit_usd").isDouble()){
        day_limit_usd = std::clamp(object.value("day_limit_usd").toDouble(), 0.0, 10000.0);
    }
    if (object.value("month_limit_usd").isDouble()){
        month_limit_usd = std::clamp(object.value("month_limit_usd").toDouble(), 0.0, 100000.0);
    }
    if (object.value("watch_minutes").isDouble()){
        watch_minutes = std::clamp(object.value("watch_minutes").toInt(), 0, 24 * 60);
    }
    if (object.value("panel_open").isBool()){
        panel_open = object.value("panel_open").toBool();
    }
    if (object.value("panel_width").isDouble()){
        panel_width = std::clamp(object.value("panel_width").toInt(), 320, 1200);
    }
    if (chat_model.isEmpty()){
        chat_model = Settings().chat_model;
    }
    //  Chosen from the list of an earlier build: its version of now, once.
    //  (Whoever picks the earlier version after that keeps it.)
    if (object.value("chat_model_list").toString() != QLatin1String(Models::LIST)){
        for (const Models::Earlier& earlier : Models::EARLIER){
            if (chat_model == QLatin1String(earlier.id)){
                chat_model = QLatin1String(earlier.now);
                break;
            }
        }
    }
    if (chat_effort != "low" && chat_effort != "medium" && chat_effort != "high"){
        chat_effort.clear();
    }
}

bool Settings::save(const QString& file_path) const{
    QJsonObject object{
        {"chat_model", chat_model},
        {"chat_model_list", QString(Models::LIST)},
        {"chat_effort", chat_effort},
        {"ask_at_usd", ask_at_usd},
        {"day_limit_usd", day_limit_usd},
        {"month_limit_usd", month_limit_usd},
        {"watch_minutes", watch_minutes},
        {"api_workspace_id", api_workspace_id},
        {"service", service == AiService::NOT_KNOWN ? service_not_known : service_name(service)},
        {"play_service",
            !play_apart ? QString() :
            play_service == AiService::NOT_KNOWN ? play_service_not_known : service_name(play_service)
        },
        {"openai_model", openai_model.id},
        {"openai_play_model", openai_play_model.id},
        {"chatgpt_model", model_object(chatgpt_model)},
        {"chatgpt_play_model", model_object(chatgpt_play_model)},
        {"chatgpt_host", chatgpt_host},
        {"openrouter_model", model_object(openrouter_model)},
        {"openrouter_play_model", model_object(openrouter_play_model)},
        //  (For a build from before OpenRouter.)
        {"use_local_model", service == AiService::LOCAL},
        {"local_url", local_url},
        {"local_model", local_model},
        {"local_input_usd", local_input_usd},
        {"local_output_usd", local_output_usd},
        {"repository_owner", repository_owner},
        {"repository_name", repository_name},
        {"base_branch", base_branch},
        {"panel_open", panel_open},
        {"panel_width", panel_width},
    };
    QDir().mkpath(QFileInfo(file_path).absolutePath());
    QSaveFile file(file_path);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return file.commit();
}

QString clean_workspace_id(const QString& entered){
    QString id;
    for (const QChar character : entered){
        const char16_t code = character.unicode();
        if (
            (code >= u'0' && code <= u'9') || (code >= u'A' && code <= u'Z') || (code >= u'a' && code <= u'z') ||
            code == u'_' || code == u'-'
        ){
            id += character;
        }
    }
    return id.left(128);
}

void move_files_of_older_builds(const QString& folder){
    const struct{
        const char* from;
        const char* to;
    } FILES[] = {
        {"PocketPilot-Assistant-Keys.json", "AIPlaysAll-Assistant-Keys.json"},
        {"PocketPilot-Assistant.json", "AIPlaysAll-Assistant.json"},
    };
    const QDir directory(folder);
    for (const auto& file : FILES){
        const QString from = directory.filePath(file.from);
        const QString to = directory.filePath(file.to);
        if (QFile::exists(from) && !QFile::exists(to)){
            QFile::rename(from, to);
        }
    }
}



}
}
}
