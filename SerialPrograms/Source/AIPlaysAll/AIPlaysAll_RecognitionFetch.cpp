/*  AIPlaysAll Recognition Fetch (where the repairs come from)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_RecognitionFetch.h.
 *
 */

#include <stdexcept>
#include <utility>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QTimer>
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_UpdateSignature.h"
#include "AIPlaysAll_RecognitionFetch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Recognition{


const char* const RELEASE = "recognition-1";

namespace{

constexpr qint64 MOST_LIST = 4 * 1024 * 1024;       //  what GitHub says of the release
constexpr qint64 MOST_FILE = 512 * 1024;            //  a file of repairs
constexpr qint64 MOST_SIGNATURE = 4096;
constexpr int DOWNLOAD_MSEC = 30000;

QSettings settings(){
    return QSettings(QString::fromStdString(settings_store("Updates")), QSettings::IniFormat);
}

QByteArray read_file(const QString& path, qint64 most){
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly) || file.size() > most){
        return QByteArray();
    }
    return file.readAll();
}

bool write_file(const QString& path, const QByteArray& data){
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

QString name_of(const Game& game, int number){
    return QString("%1-%2.json").arg(game.id).arg(number);
}

}


QString release_url(){
    return QString("https://api.github.com/repos/MajorLOL/AIPlaysAll/releases/tags/%1").arg(RELEASE);
}
QString file_url(const QString& name){
    return QString("https://github.com/MajorLOL/AIPlaysAll/releases/download/%1/%2").arg(RELEASE, name);
}

bool fetch_repairs(){
    return settings().value("repairs", true).toBool();
}
void set_fetch_repairs(bool on){
    QSettings store = settings();
    store.setValue("repairs", on);
}

QByteArray built_in(const QString& game){
    return read_file(":/aiplaysall/recognition/" + game + ".json", MOST_FILE);
}


QByteArray download(const QString& url, qint64 most, const std::function<bool()>& stop){
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);    //  (some proxies and virus scanners hold HTTP/2 back)
    request.setRawHeader("User-Agent", "AIPlaysAll");                       //  (GitHub's API answers nothing without one)
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QTimer whole;
    QTimer watch;
    QString stopped;
    const auto end = [&](const QString& why){
        if (stopped.isEmpty()){
            stopped = why;
            reply->abort();
        }
    };
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::downloadProgress, &loop, [&](qint64 received, qint64 size){
        if (received > most || size > most){
            end("it is bigger than such a file can be");
        }
    });
    whole.setSingleShot(true);
    QObject::connect(&whole, &QTimer::timeout, &loop, [&]{ end(QString("nothing came in %1 s").arg(DOWNLOAD_MSEC / 1000)); });
    QObject::connect(&watch, &QTimer::timeout, &loop, [&]{
        if (stop && stop()){
            end("the program stopped");
        }
    });
    whole.start(DOWNLOAD_MSEC);
    watch.start(100);
    if (!reply->isFinished()){
        loop.exec();
    }
    const bool ok = stopped.isEmpty() && reply->error() == QNetworkReply::NoError;
    const QByteArray data = ok ? reply->readAll() : QByteArray();
    const bool missing = stopped.isEmpty() && reply->error() == QNetworkReply::ContentNotFoundError;
    const QString error = !stopped.isEmpty() ? stopped : reply->errorString();
    delete reply;
    if (missing){
        throw NotThere(error.toStdString());
    }
    if (!ok){
        throw std::runtime_error(error.toStdString());
    }
    if (data.size() > most){
        throw std::runtime_error("it is bigger than such a file can be");
    }
    return data;
}


Keeper::Keeper(KeeperOptions options)
    : m_options(std::move(options))
{
    if (!m_options.download){
        m_options.download = download;
    }
    m_best.date = "-";
    QString error;
    if (!m_options.in_the_program.isEmpty()){
        if (std::optional<Book> book = read_book(m_options.in_the_program, m_options.game, m_options.build, error)){
            m_best = std::move(*book);
        }else{
            log("the repairs in the program cannot be used: " + error, true);
        }
    }
    read_cache();
    read_own();
    publish();
    if (m_best.number > 0){
        log(QString("repairs for %1: %2").arg(m_options.game.name, m_best.about())
            + (m_best.done > 0 ? QString(", %1 more are in this build itself").arg(m_best.done) : QString()));
    }
    tell_left_out(m_best, "the repairs");
}

Keeper::~Keeper(){
    {
        std::lock_guard<Mutex> lock(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_thread.wait_and_ignore_exceptions();
}

bool Keeper::stopping() const{
    std::lock_guard<Mutex> lock(m_lock);
    return m_stopping;
}

void Keeper::log(const QString& line, bool warning) const{
    if (m_options.log){
        m_options.log("recognition: " + line, warning);
    }
}

void Keeper::tell_left_out(const Book& book, const QString& file) const{
    for (const QString& line : book.left_out){
        log(QString("not used of %1: %2").arg(file, line), true);
    }
}

QString Keeper::cache_file() const{
    return m_options.folder.isEmpty() ? QString() : m_options.folder + "/" + m_options.game.id + ".json";
}
QString Keeper::own_file() const{
    return m_options.folder.isEmpty() ? QString() : m_options.folder + "/own.json";
}

std::shared_ptr<const Book> Keeper::book() const{
    std::lock_guard<Mutex> lock(m_lock);
    return m_now;
}

void Keeper::publish(){
    std::shared_ptr<const Book> now = std::make_shared<const Book>(joined(m_own, m_best));
    std::lock_guard<Mutex> lock(m_lock);
    m_now = std::move(now);
}

QString Keeper::not_signed(const QByteArray& data, const QByteArray& signature, const QString& name) const{
    const QByteArray key = update_public_key();
    if (key.size() != 32){
        return QString();                       //  (the builds before the key was made: the SHA-256 alone, as for the updates)
    }
    const QString sha256 = QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
    switch (check_update_signature(signature, key, RELEASE, name, sha256)){
    case SignatureCheck::VALID:
        return QString();
    case SignatureCheck::UNREADABLE:
        return "it has no signature that can be read";
    case SignatureCheck::WRONG:
        break;
    }
    return "its signature is not right";
}

void Keeper::read_cache(){
    const QByteArray data = read_file(cache_file(), MOST_FILE);
    if (data.isEmpty()){
        return;
    }
    QString error;
    std::optional<Book> book = read_book(data, m_options.game, m_options.build, error);
    if (book.has_value()){
        error = not_signed(data, read_file(cache_file() + SIGNATURE_SUFFIX, MOST_SIGNATURE), name_of(m_options.game, book->number));
    }
    if (!error.isEmpty()){
        log("the repairs that were fetched before are not used: " + error, true);
        return;
    }
    if (book->number > m_best.number){          //  (a newer build can have newer ones in it)
        m_best = std::move(*book);
    }
}

bool Keeper::read_own(){
    const QFileInfo info(own_file());
    const bool there = !own_file().isEmpty() && info.exists();
    const QDateTime time = there ? info.lastModified() : QDateTime();
    const qint64 size = there ? info.size() : -1;
    if (time == m_own_time && size == m_own_size){
        return false;
    }
    m_own_time = time;
    m_own_size = size;
    if (!there){
        m_own = Book();
        log("own.json is gone: its repairs are not used any more");
        publish();
        return true;
    }
    QString error;
    //  (build 0: a repair that is tried counts, whatever "until" says)
    std::optional<Book> book = read_book(read_file(own_file(), MOST_FILE), m_options.game, 0, error);
    if (book.has_value()){
        m_own = std::move(*book);
        log(QString("own.json: %1 repair%2 of your own, before the others").arg(m_own.size()).arg(m_own.size() == 1 ? "" : "s"));
        tell_left_out(m_own, "own.json");
    }else{
        m_own = Book();
        log("own.json cannot be used: " + error, true);
    }
    publish();
    return true;
}

bool Keeper::look(){
    const auto stop = [this]{ return stopping(); };
    const auto failed = [&](const QString& what){
        if (!stopping() && what != m_told){     //  (not the same line every half hour)
            m_told = what;
            log(what + QString(" - %1").arg(m_best.number > 0 ? QString("number %1 is used").arg(m_best.number) : QString("the program plays without repairs")), true);
        }
        return false;
    };

    QByteArray list;
    try{
        list = m_options.download(release_url(), MOST_LIST, stop);
    }catch (const NotThere&){                   //  (no repair was published yet: as an empty release)
    }catch (const std::exception& e){
        return failed("GitHub could not be asked for newer repairs (" + QString::fromUtf8(e.what()) + ")");
    }
    static const QRegularExpression digest_pattern("^sha256:([0-9a-fA-F]{64})$");
    const QRegularExpression name_pattern("^" + QRegularExpression::escape(m_options.game.id) + "-([1-9][0-9]{0,5})\\.json$");
    int newest = 0;
    QString sha256;
    for (const QJsonValue& value : QJsonDocument::fromJson(list).object().value("assets").toArray()){
        const QJsonObject asset = value.toObject();
        const QRegularExpressionMatch name = name_pattern.match(asset.value("name").toString());
        const QRegularExpressionMatch digest = digest_pattern.match(asset.value("digest").toString());
        const int number = name.hasMatch() ? name.captured(1).toInt() : 0;
        if (digest.hasMatch() && number > newest && !m_refused.contains(number)){
            newest = number;
            sha256 = digest.captured(1).toLower();
        }
    }
    if (newest <= m_best.number){
        if (!m_looked){
            log("there are no newer repairs on GitHub");
        }
        m_looked = true;
        m_told.clear();
        return false;
    }

    const QString name = name_of(m_options.game, newest);
    QByteArray data;
    QByteArray signature;
    try{
        data = m_options.download(file_url(name), MOST_FILE, stop);
        if (update_signature_required()){
            signature = m_options.download(file_url(name) + SIGNATURE_SUFFIX, MOST_SIGNATURE, stop);
        }
    }catch (const std::exception& e){
        return failed(name + " could not be fetched (" + QString::fromUtf8(e.what()) + ")");
    }
    //  From here on it is not a matter of the connection: this file is not asked for again in this run.
    const auto wrong = [&](const QString& why){
        m_refused.insert(newest);
        return failed(name + " is not used: " + why);
    };
    if (QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()) != sha256){
        return wrong("it is not the file that GitHub names (its SHA-256 is another one; a proxy or virus scanner may have changed it)");
    }
    QString error = not_signed(data, signature, name);
    if (!error.isEmpty()){
        return wrong(error);
    }
    std::optional<Book> book = read_book(data, m_options.game, m_options.build, error);
    if (!book.has_value()){
        return wrong(error);
    }
    if (book->number != newest){
        return wrong(QString("it says that it is number %1").arg(book->number));
    }
    m_best = std::move(*book);
    m_looked = true;
    m_told.clear();
    publish();
    log(QString("newer repairs for %1 are used from now on: %2").arg(m_options.game.name, m_best.about()));
    tell_left_out(m_best, name);
    if (!m_options.folder.isEmpty()){
        //  (the signature first: a file with the one of another file is not used the next time)
        const bool kept = QDir().mkpath(m_options.folder)
            && (signature.isEmpty() || write_file(cache_file() + SIGNATURE_SUFFIX, signature))
            && write_file(cache_file(), data);
        if (!kept){
            log("they could not be kept in " + m_options.folder + ": they are fetched again the next time", true);
        }
    }
    return true;
}

void Keeper::start(){
    if (!m_thread){
        m_thread = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); });
    }
}

void Keeper::ask_now(){
    {
        std::lock_guard<Mutex> lock(m_lock);
        m_asked = true;
    }
    m_cv.notify_all();
}

void Keeper::run() noexcept{
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> last;
    while (true){
        try{
            bool asked;
            {
                std::lock_guard<Mutex> lock(m_lock);
                if (m_stopping){
                    return;
                }
                asked = m_asked;
            }
            const Clock::time_point now = Clock::now();
            if (m_options.fetch && (!last.has_value() || now - *last >= LOOK_EVERY || (asked && now - *last >= LOOK_AGAIN))){
                {
                    std::lock_guard<Mutex> lock(m_lock);
                    m_asked = false;
                }
                last = now;
                look();
                if (!m_told.isEmpty()){         //  (it went wrong: once more in 5 minutes)
                    std::lock_guard<Mutex> lock(m_lock);
                    m_asked = true;
                }
            }
            read_own();
        }catch (const std::exception& e){
            log("the look for repairs failed: " + QString::fromUtf8(e.what()), true);
        }catch (...){
            log("the look for repairs failed", true);
        }
        std::unique_lock<Mutex> lock(m_lock);
        m_cv.wait_for(lock, POLL, [this]{ return m_stopping; });
    }
}


}
}
}
