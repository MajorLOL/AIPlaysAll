/*  AIPlaysAll: copies of the saves of a modded Switch (experimental)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <deque>
#include <exception>
#include <memory>
#include <set>
#include <thread>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "miniz-3.1.2/miniz.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_Ftp.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_NetConsoles.h"
#include "AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_SwitchSaves.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SwitchSaves{


namespace{

//  No save of a game is near this.
constexpr size_t MOST_BYTES = 256000000;
//  Of one game and one user.
constexpr qint64 MOST_ON_DISK = 1000000000;

//  The HOME menu: what ftpsrv says when no game is open.
const char* const HOME_MENU = "0100000000001000";
const char* const OF_NO_USER = "device";


//  A zip in memory, closed again at the end.
class ZipReader{
public:
    explicit ZipReader(const std::vector<uint8_t>& zip){
        mz_zip_zero_struct(&m_zip);
        m_ok = !zip.empty() && mz_zip_reader_init_mem(&m_zip, zip.data(), zip.size(), 0);
    }
    ~ZipReader(){
        if (m_ok){
            mz_zip_reader_end(&m_zip);
        }
    }
    ZipReader(const ZipReader&) = delete;
    void operator=(const ZipReader&) = delete;

    bool ok() const{ return m_ok; }
    mz_zip_archive& zip(){ return m_zip; }
    mz_uint files(){ return m_ok ? mz_zip_reader_get_num_files(&m_zip) : 0; }

private:
    mz_zip_archive m_zip;
    bool m_ok;
};

class ZipWriter{
public:
    ZipWriter(){
        mz_zip_zero_struct(&m_zip);
        m_ok = mz_zip_writer_init_heap(&m_zip, 0, 65536);
    }
    ~ZipWriter(){
        mz_zip_writer_end(&m_zip);
    }
    ZipWriter(const ZipWriter&) = delete;
    void operator=(const ZipWriter&) = delete;

    void add(const char* name, const void* data, size_t bytes){
        m_ok = m_ok && mz_zip_writer_add_mem(&m_zip, name, data, bytes, (mz_uint)MZ_DEFAULT_LEVEL);
    }
    //  Empty: it went wrong.
    std::vector<uint8_t> finish(){
        void* data = nullptr;
        size_t bytes = 0;
        std::vector<uint8_t> ret;
        if (m_ok && mz_zip_writer_finalize_heap_archive(&m_zip, &data, &bytes)){
            ret.assign((const uint8_t*)data, (const uint8_t*)data + bytes);
        }
        mz_free(data);
        return ret;
    }

private:
    mz_zip_archive m_zip;
    bool m_ok;
};

}


Contents contents_of(const std::vector<uint8_t>& zip){
    ZipReader reader(zip);
    Contents ret;
    for (mz_uint c = 0; c < reader.files(); c++){
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&reader.zip(), c, &stat)){
            return Contents();
        }
        if (!stat.m_is_directory){
            ret[stat.m_filename] = {(uint64_t)stat.m_uncomp_size, (uint32_t)stat.m_crc32};
        }
    }
    return ret;
}

std::vector<uint8_t> repack(const std::vector<uint8_t>& zip, std::string& error){
    ZipReader reader(zip);
    if (!reader.ok()){
        error = "the zip of the Switch is not whole";
        return {};
    }
    ZipWriter writer;
    size_t files = 0;
    for (mz_uint c = 0; c < reader.files(); c++){
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&reader.zip(), c, &stat)){
            error = "the zip of the Switch is broken";
            return {};
        }
        if (stat.m_is_directory){
            continue;
        }
        size_t bytes = 0;
        //  (This checks the checksum.)
        void* data = stat.m_uncomp_size > MOST_BYTES ? nullptr : mz_zip_reader_extract_to_heap(&reader.zip(), c, &bytes, 0);
        if (data == nullptr && stat.m_uncomp_size != 0){
            error = std::string("\"") + stat.m_filename + "\" in the save did not come over whole";
            return {};
        }
        writer.add(stat.m_filename, data, bytes);
        mz_free(data);
        files++;
    }
    if (files == 0){
        error = "the save has no files in it";
        return {};
    }
    std::vector<uint8_t> ret = writer.finish();
    if (ret.empty()){
        error = "not enough memory for the copy";
    }
    return ret;
}


std::string id_in(const std::string& text, size_t digits, std::string* name){
    const size_t close = text.rfind(']');
    if (close == std::string::npos || close < digits + 1 || text[close - digits - 1] != '['){
        return "";
    }
    std::string id = text.substr(close - digits, digits);
    for (char& ch : id){
        if (ch >= 'a' && ch <= 'f'){
            ch = (char)(ch - 'a' + 'A');
        }
        if (!((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F'))){
            return "";
        }
    }
    if (name != nullptr){
        *name = QString::fromStdString(text.substr(0, close - digits - 1)).trimmed().toStdString();
    }
    return id;
}

QString folder_name(const std::string& name){
    QString ret;
    for (const QChar c : QString::fromStdString(name).simplified()){
        if (c.category() != QChar::Other_Control && !QString("<>:\"/\\|?*").contains(c)){
            ret += c;
        }
    }
    ret = ret.left(40).trimmed();
    //  (Not half of a character of two.)
    if (!ret.isEmpty() && ret.back().isHighSurrogate()){
        ret.chop(1);
    }
    while (ret.endsWith('.') || ret.endsWith(' ')){
        ret.chop(1);
    }
    return ret;
}


namespace{
//  The letters and digits of a name, without accents.
QString letters_of(const std::string& text){
    QString ret;
    for (const QChar c : QString::fromStdString(text).normalized(QString::NormalizationForm_D).toLower()){
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
            ret += c;
        }
    }
    return ret;
}
}
std::string jksv_folder(const std::vector<std::string>& folders, const std::string& game, const std::string& title_id){
    const QString wanted = letters_of(game);
    const QString id = letters_of(title_id);
    std::string ret;
    for (const std::string& folder : folders){
        const QString letters = letters_of(folder);
        if (letters == id){
            return folder;
        }
        if (!wanted.isEmpty() && letters == wanted){
            ret = folder;
        }
    }
    return ret;
}


std::vector<Fetched> fetch(Console& console, const std::string& title_id, const std::vector<std::string>& owners){
    std::vector<Fetched> ret;
    for (const std::string& owner : owners){
        Fetched one;
        one.owner = owner;
        one.zip = console.save(owner, title_id);
        if (!one.zip.empty()){
            ret.push_back(std::move(one));
        }
    }
    return ret;
}


QString copies_folder(){
    return QString::fromStdString(save_copies_folder()) + "Modded Switch/";
}

namespace{

//  "<parent><name> [<id>]/", or the folder that has this id already: a user can
//  take another name, and a game has one in every language.
QString folder_of(const QString& parent, const std::string& name, const std::string& id){
    const QString ending = "[" + QString::fromStdString(id) + "]";
    for (const QString& folder : QDir(parent).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)){
        if (folder.endsWith(ending)){
            return parent + folder + "/";
        }
    }
    const QString own = folder_name(name);
    return parent + (own.isEmpty() ? ending : own + " " + ending) + "/";
}

std::vector<uint8_t> read_file(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > (qint64)MOST_BYTES * 2){
        return {};
    }
    const QByteArray bytes = file.readAll();
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
}

void remove_old(const QDir& folder, size_t keep){
    QDir dir(folder);
    for (const QString& name : save_copies_to_remove(save_copies_in(dir, ".zip"), keep)){
        dir.remove(name);
    }
    QStringList copies = save_copies_in(dir, ".zip");
    qint64 bytes = 0;
    for (const QString& name : copies){
        bytes += QFileInfo(dir.filePath(name)).size();
    }
    while (bytes > MOST_ON_DISK && copies.size() > 3){
        const QString oldest = copies.takeFirst();
        bytes -= QFileInfo(dir.filePath(oldest)).size();
        dir.remove(oldest);
    }
}

}

void store(
    Logger& logger, const QString& folder,
    const std::vector<Fetched>& saves, const std::string& title_id, const std::string& name,
    size_t keep, Stored& result
){
    const QString of_game = folder_of(folder, name, title_id);
    for (const Fetched& save : saves){
        std::string user;
        const std::string uid = id_in(save.owner, 32, &user);
        //  (Eight digits say enough, and keep the path short.)
        const QString of_user = uid.empty()
            ? of_game + folder_name(save.owner) + "/"
            : folder_of(of_game, user, uid.substr(0, 8));

        std::string error;
        const Contents contents = contents_of(save.zip);
        const QDir dir(of_user);
        const QStringList copies = save_copies_in(dir, ".zip");
        if (!contents.empty() && !copies.isEmpty() && contents_of(read_file(dir.filePath(copies.back()))) == contents){
            result.same++;
            continue;
        }
        const std::vector<uint8_t> zip = repack(save.zip, error);
        if (error.empty()){
            QDir().mkpath(of_user);
            QSaveFile out(of_user + QString::fromStdString(now_to_filestring()) + ".zip");
            const bool saved = out.open(QIODevice::WriteOnly) &&
                out.write((const char*)zip.data(), (qint64)zip.size()) == (qint64)zip.size() &&
                out.commit();
            if (!saved){
                error = "it could not be written: " + out.errorString().toStdString();
            }
        }
        if (!error.empty()){
            result.failed++;
            result.error = error;
            logger.log("Modded Switch: no copy of the save of " + name + ": " + error, COLOR_ORANGE);
            continue;
        }
        result.copied++;
        remove_old(dir, keep);
        //  (Without the name of the user: this log is sent to others.)
        logger.log("Modded Switch: a copy of the save of " + name + " (" + tostr_u_commas((uint64_t)zip.size()) + " bytes).", COLOR_BLUE);
    }
}


void ClosedGame::look(const std::string& open_title_id, const std::string& name){
    if (!open_title_id.empty()){
        m_last = open_title_id;
        m_name = name.empty() ? open_title_id : name;
        m_closed.clear();
        m_was_open = true;
        m_looks = 0;
        return;
    }
    if (m_was_open && ++m_looks >= 2){
        m_was_open = false;
        m_closed = m_last;
    }
}


namespace{

//  Codes of an FtpError of our own.
const int CANNOT_TELL_GAME = -2;
const int SHOWS_NO_SAVES = -3;

//  Why it went wrong, for the user.
QString why_text(const FtpError& error){
    switch (error.code){
    case FtpError::GAVE_UP:
        return tr_ui("Stopped.");
    case CANNOT_TELL_GAME:
        return tr_ui("This ftpsrv cannot tell which game is open. Install version 1.2 or newer.");
    case SHOWS_NO_SAVES:
        return tr_ui("ftpsrv does not show the saves. Make its config.ini at \"Set up the modded Switch\", and restart the Switch.");
    case 530:
        return tr_ui("The user or the password is wrong: it is not the one in config.ini on the SD card.");
    case 0:
        return tr_ui("The Switch gives no answer. Is it on and awake, and is the address right? (%1)").arg(error.what());
    default:
        return tr_ui("ftpsrv answers: %1").arg(error.what());
    }
}


//  ftpsrv on the Switch.
class FtpConsole final : public Console{
public:
    explicit FtpConsole(FtpClient& ftp)
        : m_ftp(ftp)
    {}

    virtual std::string open_game(std::string& name) override{
        const FtpClient::Reply reply = m_ftp.command("TID");
        const std::string id = reply.text.substr(0, 16);
        if (reply.code != 200 || id_in("[" + id + "]", 16).empty()){
            throw FtpError(CANNOT_TELL_GAME, "it cannot tell which game is open (is it ftpsrv 1.2 or newer?): " + reply.text);
        }
        name = reply.text.size() > 17 ? reply.text.substr(17) : std::string();
        return id == HOME_MENU ? std::string() : id_in("[" + id + "]", 16);
    }
    virtual std::vector<std::string> owners() override{
        std::vector<std::string> ret;
        std::vector<std::string> folders;
        try{
            folders = m_ftp.names("/save:");
        }catch (const FtpError& e){
            if (e.code <= 0){
                throw;
            }
            throw FtpError(SHOWS_NO_SAVES, "it does not show the saves: \"mount_devices = 1\" is missing in its config.ini");
        }
        for (const std::string& folder : folders){
            if (folder == OF_NO_USER || !id_in(folder, 32).empty()){
                ret.push_back(folder);
            }
        }
        return ret;
    }
    virtual std::map<std::string, std::string> games(const std::string& owner) override{
        std::map<std::string, std::string> ret;
        for (const std::string& file : m_ftp.names(folder_of_owner(owner))){
            std::string name;
            const std::string id = id_in(file, 16, &name);
            if (!id.empty()){
                ret[id] = name.empty() ? id : name;
            }
        }
        return ret;
    }
    virtual std::vector<uint8_t> save(const std::string& owner, const std::string& title_id) override{
        try{
            return m_ftp.get(folder_of_owner(owner) + "/save [" + title_id + "].zip", MOST_BYTES);
        }catch (const FtpError& e){
            if (e.code == 550){
                return {};
            }
            throw;
        }
    }

private:
    //  ftpsrv only looks at what is between the brackets, and a user can have
    //  brackets in their name.
    static std::string folder_of_owner(const std::string& owner){
        const std::string id = id_in(owner, 32);
        return "/save:/" + (id.empty() ? owner : "user [" + id + "]") + "/zips";
    }

    FtpClient& m_ftp;
};


struct Address{
    std::string host;
    uint16_t port = 0;
    std::string user;
    std::string password;
    bool operator==(const Address&) const = default;
};
//  Without a host: none.
Address address_in_settings(){
    const SaveBackupOption& option = *GlobalSettings::instance().SAVE_BACKUPS;
    Address ret;
    ret.host = QString::fromStdString(std::string(option.SWITCH_HOST)).trimmed().toStdString();
    if (ret.host.empty()){
        QString host;
        int port = 0;
        if (sysbot_address(host, port)){
            ret.host = host.toStdString();
        }
    }
    ret.port = option.SWITCH_PORT;
    ret.user = QString::fromStdString(std::string(option.SWITCH_USER)).trimmed().toStdString();
    ret.password = std::string(option.SWITCH_PASSWORD);
    return ret;
}
//  How often, in milliseconds; 0: not.
int64_t every_ms(){
    const SaveBackupOption& option = *GlobalSettings::instance().SAVE_BACKUPS;
    return option.SWITCH_ON ? (int64_t)option.HOURS * 3600 * 1000 : 0;
}
size_t copies_to_keep(){
    return GlobalSettings::instance().SAVE_BACKUPS->KEEP;
}

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}


class Worker{
public:
    Worker()
        : m_logger(global_logger_tagged())
    {
        //  From the pool, not a std::thread: one that ends can hang on Windows
        //  (Qt6.9ThreadBugWorkaround.h).
        m_thread = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); });
    }
    ~Worker(){
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_stopping = true;
        }
        m_cv.notify_all();
        m_thread.wait_and_ignore_exceptions();
        //  Nobody waits for what was not done any more.
        for (const Job& job : m_jobs){
            job.done(Answer{false, tr_ui("Stopped.")});
        }
    }
    Worker(const Worker&) = delete;
    void operator=(const Worker&) = delete;

    Status status(){
        std::lock_guard<Mutex> lg(m_lock);
        return m_status;
    }

    struct Job{
        std::function<Answer(FtpClient& ftp)> work;
        std::function<void(const Answer&)> done;
        //  It reads saves: it stops when a program starts.
        bool reads_saves = false;
    };
    void add(Job job){
        {
            std::lock_guard<Mutex> lg(m_lock);
            if (!m_stopping){
                m_jobs.push_back(std::move(job));
                m_cv.notify_all();
                return;
            }
        }
        job.done(Answer{false, tr_ui("Stopped.")});
    }
    Answer copy_all(FtpClient& ftp);

    void wait_for_copy(Logger& logger, CancellableScope& scope);

private:
    void run();
    bool connect(bool now);
    void look();
    void copy_closed_game();
    void copy_for_program();
    void do_job(const Job& job);
    bool give_up();

    void set_status(State state, const QString& text = QString(), size_t at = 0, size_t of = 0){
        std::lock_guard<Mutex> lg(m_lock);
        m_status = Status{state, text, at, of};
    }
    void no_connection(const FtpError& error);

    //  While it lives, a save is being read from the Switch.
    class Reading{
    public:
        explicit Reading(Worker& worker)
            : m_worker(worker)
        {
            std::lock_guard<Mutex> lg(m_worker.m_lock);
            m_worker.m_reading = true;
        }
        ~Reading(){
            {
                std::lock_guard<Mutex> lg(m_worker.m_lock);
                m_worker.m_reading = false;
            }
            m_worker.m_cv.notify_all();
        }
        Reading(const Reading&) = delete;
        void operator=(const Reading&) = delete;
    private:
        Worker& m_worker;
    };

    Logger& m_logger;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    Status m_status;
    std::deque<Job> m_jobs;
    //  The program that waits (wait_for_copy()).
    bool m_asked = false;
    bool m_reading = false;
    std::string m_last_game;            //  the last one that was open
    std::map<std::string, int64_t> m_next_copy;     //  title id -> when a program waits for a copy again
    bool m_abort = false;               //  the program that asked does not wait any more

    //  Only the thread.
    std::unique_ptr<FtpClient> m_ftp;
    Address m_address;
    ClosedGame m_closed;
    int m_tries = 0;                    //  to copy the game that was closed
    int m_failures = 0;                 //  to connect, in a row
    int64_t m_next_connect = 0;
    std::string m_logged;               //  the last failure in the log
    bool m_stops_for_program = false;

    AsyncTask m_thread;
};


bool Worker::give_up(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_stopping || m_abort){
            return true;
        }
    }
    return m_stops_for_program && program_run().running;
}

void Worker::no_connection(const FtpError& error){
    m_ftp->close();
    if (error.code == FtpError::GAVE_UP){
        m_next_connect = 0;
        return;
    }
    const std::string why = error.what();
    //  15 seconds, 30, 1 minute... at most 5 minutes: a Switch that is off or
    //  asleep gives no answer either.
    m_next_connect = now_ms() + std::min<int64_t>((int64_t)15000 << std::min(m_failures, 5), 300000);
    m_failures++;
    set_status(State::NO_CONNECTION, why_text(error));
    if (m_logged != why){
        m_logged = why;
        m_logger.log("Modded Switch: no copies of the saves: " + why, COLOR_ORANGE);
    }
}

//  "now": also when the last try was just before.
bool Worker::connect(bool now){
    const Address address = address_in_settings();
    if (address.host.empty()){
        m_ftp->close();
        set_status(State::WITHOUT_ADDRESS);
        return false;
    }
    if (!(address == m_address)){
        m_ftp->close();
        m_address = address;
        m_next_connect = 0;
        m_failures = 0;
    }
    if (m_ftp->connected()){
        return true;
    }
    if (!now && now_ms() < m_next_connect){
        return false;
    }
    if (m_failures == 0){
        set_status(State::CONNECTING);
    }
    try{
        m_ftp->connect(address.host, address.port, address.user, address.password);
    }catch (const FtpError& e){
        no_connection(e);
        return false;
    }
    if (m_failures > 0 || m_logged.empty()){
        m_logger.log("Modded Switch: connected to ftpsrv; a save is copied when its game is closed.");
        //  (Another failure after this is a new one.)
        m_logged = " ";
    }
    m_failures = 0;
    return true;
}

void Worker::look(){
    if (every_ms() == 0){
        m_ftp->close();
        set_status(State::OFF);
        return;
    }
    if (!connect(false)){
        return;
    }
    std::string name;
    const std::string open = FtpConsole(*m_ftp).open_game(name);
    m_closed.look(open, name);
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_last_game = m_closed.last_title_id();
    }
    if (!open.empty()){
        m_tries = 0;
        set_status(State::PLAYING, QString::fromStdString(name.empty() ? open : name));
        return;
    }
    set_status(State::READY);
    if (!m_closed.title_id().empty() && !program_run().running){
        copy_closed_game();
    }
}

//  The player closed a game.
void Worker::copy_closed_game(){
    //  (Not for ever: the next look tries again.)
    if (++m_tries > 3){
        m_closed.done();
        return;
    }
    const std::string title_id = m_closed.title_id();
    const std::string name = m_closed.name();
    set_status(State::COPYING, QString::fromStdString(name));
    FtpConsole console(*m_ftp);
    std::vector<Fetched> saves;
    {
        const Reading reading(*this);
        m_stops_for_program = true;
        saves = fetch(console, title_id, console.owners());
        m_stops_for_program = false;
    }
    m_closed.done();
    if (saves.empty()){
        m_logger.log("Modded Switch: " + name + " has no save.");
    }
    Stored stored;
    store(m_logger, copies_folder(), saves, title_id, name, copies_to_keep(), stored);
    set_status(State::READY);
}

//  A program closed the game and waits.
void Worker::copy_for_program(){
    int64_t next = now_ms() + 600000;       //  after a failure
    std::string title_id;
    std::vector<Fetched> saves;
    try{
        if (every_ms() > 0 && connect(false)){
            FtpConsole console(*m_ftp);
            //  The Switch takes a moment to close it.
            const int64_t started = now_ms();
            int closed = 0;
            while (closed < 2 && now_ms() - started < 8000 && !give_up()){
                if (closed > 0){
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                }
                std::string name;
                const std::string open = console.open_game(name);
                m_closed.look(open, name);
                closed = open.empty() ? closed + 1 : 0;
                if (!open.empty()){
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                }
            }
            if (closed >= 2){
                title_id = m_closed.last_title_id();
            }
            if (!title_id.empty()){
                set_status(State::COPYING, QString::fromStdString(m_closed.name()));
                saves = fetch(console, title_id, console.owners());
                next = now_ms() + every_ms();
                m_closed.done();
            }
        }
    }catch (const FtpError& e){
        no_connection(e);
    }
    //  The program goes on as soon as nothing is read any more.
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_next_copy[title_id.empty() ? m_last_game : title_id] = next;
        m_asked = false;
        m_abort = false;
    }
    m_cv.notify_all();
    if (!saves.empty()){
        Stored stored;
        store(m_logger, copies_folder(), saves, title_id, m_closed.name(), copies_to_keep(), stored);
    }
    if (m_ftp->connected()){
        set_status(State::READY);
    }
}

void Worker::wait_for_copy(Logger& logger, CancellableScope& scope){
    const WallClock deadline = current_time() + std::chrono::seconds(60);
    {
        std::lock_guard<Mutex> lg(m_lock);
        const bool connected = m_status.state == State::READY || m_status.state == State::PLAYING || m_status.state == State::COPYING;
        if (!connected || m_last_game.empty()){
            return;
        }
        const auto next = m_next_copy.find(m_last_game);
        const bool due = next == m_next_copy.end() || now_ms() >= next->second;
        //  (A save that is being read for another reason: the game cannot start
        //  before that is over, which is soon now that a program runs.)
        if (!due && !m_reading){
            return;
        }
        if (due){
            m_asked = true;
            logger.log("Modded Switch: a copy of the save, before the game starts again...");
        }
    }
    m_cv.notify_all();
    try{
        while (true){
            scope.throw_if_cancelled();
            std::unique_lock<Mutex> lg(m_lock);
            if (m_cv.wait_for(lg, std::chrono::milliseconds(100), [this]{ return (!m_asked && !m_reading) || m_stopping; })){
                return;
            }
            if (current_time() > deadline){
                if (!m_asked || m_abort){
                    return;
                }
                m_abort = true;
                logger.log("Modded Switch: the copy of the save takes too long; the game starts again without it.", COLOR_ORANGE);
            }
        }
    }catch (...){
        std::lock_guard<Mutex> lg(m_lock);
        m_abort = m_asked;
        throw;
    }
}

Answer Worker::copy_all(FtpClient& ftp){
    FtpConsole console(ftp);
    std::string name;
    if (!console.open_game(name).empty()){
        return {false, tr_ui("Close %1 on the Switch first: the save of an open game cannot be read.").arg(QString::fromStdString(name))};
    }
    //  Each game with the users that have a save of it.
    std::map<std::string, std::pair<std::string, std::vector<std::string>>> games;
    for (const std::string& owner : console.owners()){
        for (const auto& [title_id, title] : console.games(owner)){
            games[title_id].first = title;
            games[title_id].second.push_back(owner);
        }
    }
    Stored stored;
    size_t at = 0;
    for (const auto& [title_id, game] : games){
        set_status(State::COPYING, QString::fromStdString(game.first), ++at, games.size());
        if (!console.open_game(name).empty()){
            return {false, tr_ui("%1 was opened on the Switch, so the rest was not copied.").arg(QString::fromStdString(name))};
        }
        std::vector<Fetched> saves;
        {
            const Reading reading(*this);
            saves = fetch(console, title_id, game.second);
        }
        store(m_logger, copies_folder(), saves, title_id, game.first, copies_to_keep(), stored);
    }
    QString text = tr_ui("Done. New copies: %1. Not changed since the last copy: %2.").arg(stored.copied).arg(stored.same);
    if (stored.failed > 0){
        text += " " + tr_ui("Failed: %1 (%2).").arg(QString::number(stored.failed), QString::fromStdString(stored.error));
    }
    return {stored.failed == 0, text};
}

void Worker::do_job(const Job& job){
    Answer answer;
    if (job.reads_saves && program_run().running){
        answer.text = tr_ui("A program is running. Stop it first.");
    }else if (!connect(true)){
        const Status now = status();
        answer.text = now.state == State::WITHOUT_ADDRESS
            ? tr_ui("Fill in the address of the modded Switch first.")
            : now.text;
    }else{
        try{
            m_stops_for_program = job.reads_saves;
            answer = job.work(*m_ftp);
        }catch (const FtpError& e){
            answer = Answer{false, why_text(e)};
            m_logger.log(std::string("Modded Switch: ") + e.what(), COLOR_ORANGE);
        }
        m_stops_for_program = false;
        set_status(m_ftp->connected() ? State::READY : State::CONNECTING);
    }
    job.done(answer);
}

void Worker::run(){
    try{
        m_ftp = std::make_unique<FtpClient>([this]{ return give_up(); });
        while (true){
            std::deque<Job> jobs;
            bool asked = false;
            {
                std::unique_lock<Mutex> lg(m_lock);
                //  A game that was just closed is looked at again soon.
                const bool soon = m_status.state == State::READY && m_closed.just_closed();
                (void)m_cv.wait_for(lg, std::chrono::seconds(soon ? 3 : 15), [this]{
                    return m_stopping || m_asked || !m_jobs.empty();
                });
                if (m_stopping){
                    break;
                }
                asked = m_asked;
                if (!asked){
                    jobs.swap(m_jobs);
                }
            }
            m_stops_for_program = false;
            if (asked){
                copy_for_program();
                continue;
            }
            for (const Job& job : jobs){
                do_job(job);
            }
            if (jobs.empty()){
                try{
                    look();
                }catch (const FtpError& e){
                    no_connection(e);
                }
            }
        }
        m_ftp.reset();
    }catch (const std::exception& e){
        m_logger.log(std::string("Modded Switch: no copies of the saves are made any more: ") + e.what(), COLOR_RED);
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
        m_cv.notify_all();
    }
}


struct Holder{
    Mutex lock;
    std::shared_ptr<Worker> worker;
};
Holder& holder(){
    static Holder instance;
    return instance;
}
std::shared_ptr<Worker> running_worker(){
    Holder& h = holder();
    std::lock_guard<Mutex> lg(h.lock);
    return h.worker;
}

}


void start(){
    Holder& h = holder();
    std::lock_guard<Mutex> lg(h.lock);
    if (!h.worker){
        h.worker = std::make_shared<Worker>();
    }
}
void stop(){
    std::shared_ptr<Worker> worker;
    {
        Holder& h = holder();
        std::lock_guard<Mutex> lg(h.lock);
        worker = std::move(h.worker);
    }
}

void game_was_closed(Logger& logger, CancellableScope& scope){
    if (const std::shared_ptr<Worker> worker = running_worker()){
        worker->wait_for_copy(logger, scope);
    }
}

Status status(){
    const std::shared_ptr<Worker> worker = running_worker();
    return worker ? worker->status() : Status();
}

void copy_all(std::function<void(const Answer&)> done){
    const std::shared_ptr<Worker> worker = running_worker();
    if (!worker){
        done(Answer{false, tr_ui("Stopped.")});
        return;
    }
    Worker& it = *worker;
    worker->add(Worker::Job{[&it](FtpClient& ftp){ return it.copy_all(ftp); }, std::move(done), true});
}


namespace{

Answer send_copy(
    FtpClient& ftp, const QString& file, const std::string& game, const std::string& title_id, const QString& owner
){
    const QString name = QString::fromStdString(game);
    const std::vector<uint8_t> zip = read_file(file);
    if (contents_of(zip).empty()){
        return {false, tr_ui("This copy cannot be read.")};
    }
    const std::string root = "/sdmc:/JKSV";
    std::vector<std::string> folders;
    try{
        folders = ftp.names(root);
    }catch (const FtpError& e){
        if (e.code <= 0){
            throw;
        }
        return {false, tr_ui("There is no folder JKSV on the SD card. Install JKSV on the Switch, open it once, and try again.")};
    }
    const std::string folder = jksv_folder(folders, game, title_id);
    if (folder.empty()){
        return {false, tr_ui("JKSV has no folder for %1 yet. Choose the game once in JKSV on the Switch, and try again.").arg(name)};
    }
    //  Plain letters only: JKSV shows this name in its list.
    const QString stamp = QFileInfo(file).fileName();
    const QString user = letters_of(owner.toStdString());
    const QString shown = QString("AIPlaysAll %1-%2-%3 %4.%5%6").arg(
        stamp.mid(0, 4), stamp.mid(4, 2), stamp.mid(6, 2), stamp.mid(9, 2), stamp.mid(11, 2),
        user.isEmpty() ? QString() : " " + user
    );
    const std::string path = root + "/" + folder + "/" + shown.toStdString() + ".zip";
    ftp.put(path, zip);
    const FtpClient::Reply size = ftp.command("SIZE " + path);
    if (size.code != 213 || QString::fromStdString(size.text).trimmed().toULongLong() != zip.size()){
        return {false, tr_ui("The copy did not arrive whole on the SD card. Is the card full?")};
    }
    return {true, tr_ui(
        "The copy is on the SD card. Now on the Switch: close the game, open JKSV, choose the user and then %1. "
        "Go to \"%2\", press Y and hold A. From then on the game has this save."
    ).arg(name, shown)};
}

}

void send_to_jksv(
    const QString& file, const std::string& game, const std::string& title_id, const QString& owner,
    std::function<void(const Answer&)> done
){
    const std::shared_ptr<Worker> worker = running_worker();
    if (!worker){
        done(Answer{false, tr_ui("Stopped.")});
        return;
    }
    worker->add(Worker::Job{[=](FtpClient& ftp){ return send_copy(ftp, file, game, title_id, owner); }, std::move(done), false});
}


std::string ftpsrv_config(const std::string& user, const std::string& password, uint16_t port){
    return
        "# Made by AIPlaysAll, for the copies of your saves.\n"
        "# On the SD card of the modded Switch: config/ftpsrv/config.ini\n"
        "\n"
        "[Login]\n"
        "anon = 0\n"
        "user = \"" + user + "\"\n"
        "pass = \"" + password + "\"\n"
        "\n"
        "[Network]\n"
        "port = " + std::to_string(port) + "\n"
        "timeout = 60\n"
        "\n"
        "# mount_devices shows the saves. They can only be read.\n"
        "[Nx]\n"
        "mount_devices = 1\n"
        "save_writable = 0\n"
        "mount_bis = 0\n"
        "led = 0\n";
}
std::string make_password(){
    //  Without signs that look alike.
    const std::string signs = "abcdefghjkmnpqrstuvwxyz23456789";
    std::string ret;
    for (int c = 0; c < 16; c++){
        ret += signs[QRandomGenerator::system()->bounded((quint32)signs.size())];
    }
    return ret;
}



namespace{

//  A Switch with two users.
class TestConsole final : public Console{
public:
    std::string open;
    //  owner -> title id -> the files of the save
    std::map<std::string, std::map<std::string, std::map<std::string, std::string>>> saves;

    virtual std::string open_game(std::string& name) override{
        name = "Game";
        return open;
    }
    virtual std::vector<std::string> owners() override{
        std::vector<std::string> ret;
        for (const auto& [owner, games] : saves){
            ret.push_back(owner);
        }
        return ret;
    }
    virtual std::map<std::string, std::string> games(const std::string& owner) override{
        std::map<std::string, std::string> ret;
        for (const auto& [title_id, files] : saves[owner]){
            ret[title_id] = "Game";
        }
        return ret;
    }
    virtual std::vector<uint8_t> save(const std::string& owner, const std::string& title_id) override{
        const auto& games = saves[owner];
        const auto found = games.find(title_id);
        if (found == games.end()){
            return {};
        }
        ZipWriter zip;
        for (const auto& [name, text] : found->second){
            zip.add(name.c_str(), text.data(), text.size());
        }
        return zip.finish();
    }
};

class Test_SwitchSaves : public UnitTest{
public:
    Test_SwitchSaves()
        : UnitTest("AIPlaysAll::SwitchSaves")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + std::string(what);
            }
        };

        //  Names.
        std::string name;
        check(id_in("Pok\xc3\xa9mon Violet [01008f6008c5e000].zip", 16, &name) == "01008F6008C5E000" && name == "Pok\xc3\xa9mon Violet", "the id of a game");
        check(id_in("a [b] [00112233445566778899AABBCCDDEEFF]", 32, &name) == "00112233445566778899AABBCCDDEEFF" && name == "a [b]", "the id of a user");
        check(id_in("device", 32).empty() && id_in("[12]", 16).empty() && id_in("x [0100000000001xyz]", 16).empty() && id_in("]", 16).empty(), "no id");
        check(folder_name("Pok\xc3\xa9mon: Let's Go? ...") == QString::fromUtf8("Pok\xc3\xa9mon Let's Go"), "a name as a folder");
        check(folder_name(std::string(90, 'x')).size() == 40 && folder_name("???").isEmpty(), "a long name, and none");
        const std::vector<std::string> folders{"Pokemon Violet", "Pokemon Scarlet", "0100ABF008968000"};
        check(jksv_folder(folders, "Pok\xc3\xa9mon\xe2\x84\xa2 Violet", "01008F6008C5E000") == "Pokemon Violet", "the folder of JKSV by its name");
        check(jksv_folder(folders, "Pok\xc3\xa9mon\xe2\x84\xa2 Sword", "0100ABF008968000") == "0100ABF008968000", "the folder of JKSV by its id");
        check(jksv_folder(folders, "\xe3\x83\x9d", "0000000000000001").empty(), "no folder of JKSV");

        //  Which game was closed.
        {
            ClosedGame closed;
            closed.look("", "");
            closed.look("", "");
            check(closed.title_id().empty(), "no game was open");
            closed.look("A", "First");
            closed.look("", "");
            check(closed.title_id().empty() && closed.just_closed(), "closed at one look");
            closed.look("", "");
            check(closed.title_id() == "A" && closed.name() == "First" && !closed.just_closed(), "closed at two");
            closed.done();
            closed.look("", "");
            check(closed.title_id().empty(), "once");
            closed.look("A", "First");
            closed.look("", "");
            closed.look("B", "");
            closed.look("", "");
            closed.look("", "");
            check(closed.title_id() == "B" && closed.name() == "B", "another game after it");
            closed.look("A", "First");
            check(closed.title_id().empty() && closed.last_title_id() == "A", "open again: nothing to copy");
        }

        //  Copies.
        QTemporaryDir temp;
        if (!temp.isValid()){
            return "There is no temporary folder.";
        }
        const QString folder = temp.path() + "/Modded Switch/";
        const std::string red = "Red [00112233445566778899AABBCCDDEEFF]";
        const std::string blue = "Blue: [x] [FF112233445566778899AABBCCDDEEFF]";
        TestConsole console;
        console.saves[red]["0100000000000001"] = {{"main", "one"}, {"backup/main", std::string(100000, 'x')}};
        console.saves[blue]["0100000000000002"] = {{"main", "other game"}};
        console.saves["device"]["0100000000000001"] = {{"shared", ""}};
        auto copy = [&](const std::string& title_id, const std::string& game, size_t keep){
            Stored stored;
            store(logger, folder, fetch(console, title_id, console.owners()), title_id, game, keep, stored);
            return stored;
        };
        Stored stored = copy("0100000000000001", "Game One", 2);
        check(stored.copied == 2 && stored.same == 0 && stored.failed == 0, "a copy of each owner");
        const QDir of_red(folder + "Game One [0100000000000001]/Red [00112233]");
        QStringList copies = save_copies_in(of_red, ".zip");
        check(copies.size() == 1 && save_copies_in(QDir(folder + "Game One [0100000000000001]/device"), ".zip").size() == 1, "where they are");
        if (!copies.isEmpty()){
            const std::vector<uint8_t> zip = read_file(of_red.filePath(copies.back()));
            const Contents contents = contents_of(zip);
            check(contents.size() == 2 && contents.count("backup/main") == 1 && contents.at("main").first == 3, "what is in it");
            check(zip.size() < 5000, "it is compressed");
        }
        stored = copy("0100000000000001", "Game One", 2);
        check(stored.copied == 0 && stored.same == 2, "no second copy of the same save");
        //  The game in another language, and the user with another name.
        console.saves["Rood [00112233445566778899AABBCCDDEEFF]"] = console.saves[red];
        console.saves.erase(red);
        console.saves["Rood [00112233445566778899AABBCCDDEEFF]"]["0100000000000001"]["main"] = "two";
        stored = copy("0100000000000001", "Spel Een", 2);
        check(stored.copied == 1 && stored.same == 1 && save_copies_in(of_red, ".zip").size() == 2, "the same folder after another name");
        console.saves["Rood [00112233445566778899AABBCCDDEEFF]"]["0100000000000001"]["main"] = "three";
        (void)copy("0100000000000001", "Spel Een", 2);
        copies = save_copies_in(of_red, ".zip");
        check(copies.size() == 2, "the oldest goes");
        check(QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() == 1, "only the game that was closed");
        stored = copy("0100000000000002", "", 2);
        check(stored.copied == 1 && QDir(folder + "[0100000000000002]/Blue [x] [FF112233]").exists(), "without a name of the game");

        //  Zips that are not whole.
        {
            std::vector<uint8_t> zip = console.save("device", "0100000000000001");
            std::string error;
            check(!repack(zip, error).empty() && error.empty(), "an empty file is a file");
            zip = console.save(blue, "0100000000000002");
            std::vector<uint8_t> half(zip.begin(), zip.begin() + (ptrdiff_t)(zip.size() / 2));
            check(repack(half, error).empty() && !error.empty() && contents_of(half).empty(), "half a zip");
            error.clear();
            zip[40]++;
            check(repack(zip, error).empty() && !error.empty(), "a broken zip");
            error.clear();
            check(repack({}, error).empty() && !error.empty(), "no zip");
        }

        const std::string config = ftpsrv_config("me", "secret", 2121);
        check(config.find("\nuser = \"me\"\npass = \"secret\"\n") != std::string::npos && config.find("\nport = 2121\n") != std::string::npos, "the config.ini");
        check(make_password().size() == 16 && make_password() != make_password(), "a password");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_SwitchSaves>();
}


}
}
}
