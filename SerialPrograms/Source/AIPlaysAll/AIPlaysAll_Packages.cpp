/*  AIPlaysAll Packages
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string.h>
#include <thread>
#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "CommonFramework/Tools/FileHash.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Packages.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const PACKAGES_TEST_OPTION = "--packages-test";
const char* const PACKAGES_MANIFEST_FILE = "PackagesManifest.json";


namespace{

//  How many files are fetched at the same time.
const size_t PARALLEL_DOWNLOADS = 6;
//  How often a file may come in and not be right (or break off half way) before
//  it counts as failed: each time costs a whole download. A file that was
//  refused is tried much more often, see FetchLine.
const size_t WRONG_FILES = 3;
//  Less than this is not a file that broke off, but what a server says when it
//  refuses one.
const uint64_t REFUSAL_BYTES = 64 * 1024;
//  After a refusal, before the next request: a server that is too busy (or no
//  internet at all) is not asked as fast as the program can.
const std::chrono::milliseconds AFTER_REFUSAL(100);
//  When every try was refused for this long, the rest does not come in either
//  (no internet, for example).
const std::chrono::seconds GIVE_UP(60);
//  The same for the one file that a running program waits for: Stop waits too.
const std::chrono::seconds GIVE_UP_IN_A_PROGRAM(30);

QString qpath(const std::string& path){
    return QString::fromStdString(path);
}

std::string lower(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return (char)std::tolower(c); });
    return text;
}

QString megabytes(uint64_t bytes){
    return QString::number((bytes + 500000) / 1000000);
}

//  What the downloads are cancelled with.
class PackagesScope : public CancellableScope{
public:
    PackagesScope() = default;
    ~PackagesScope(){
        this->cancel();
    }
};

//  How far a batch of downloads is.
struct Progress{
    std::atomic<uint64_t> bytes_done{0};
    std::atomic<uint64_t> bytes_total{0};
    std::atomic<size_t> files_done{0};
    std::atomic<size_t> files_total{0};
    std::mutex lock;
    std::vector<std::string> failed;     //  "path: why"

    void prepare(const std::vector<PackageFile>& files){
        uint64_t bytes = 0;
        for (const PackageFile& file : files){
            bytes += file.size;
        }
        bytes_done.store(0);
        files_done.store(0);
        bytes_total.store(bytes);
        files_total.store(files.size());
        std::lock_guard<std::mutex> lg(lock);
        failed.clear();
    }
    std::vector<std::string> failures(){
        std::lock_guard<std::mutex> lg(lock);
        return failed;
    }
};

//  The files that still have to come in: which one is next, and when it is no
//  use any more.
//
//  raw.githubusercontent.com is too busy now and then: for ten minutes and
//  longer it refuses half of the requests or more ("Backend.max_conn reached"),
//  whichever file they are for, and the same request may be fine a moment later.
//  All eight builds that failed from 25 to 27 December 2026 failed on that:
//  with three tries for each file, 102 to 244 of the 734 did not come in, or
//  the test ran out of its ten minutes. So a file that was refused goes to the
//  end of the line, and is tried again as long as anything comes in.
//
//  Times are given to it, and it is not thread safe.
class FetchLine{
public:
    using Time = std::chrono::steady_clock::time_point;
    static constexpr size_t NONE = (size_t)0 - 1;

    //  Before a file that was refused is tried again: first this long, then
    //  twice as long, and so on up to the longest.
    static constexpr std::chrono::milliseconds FIRST_PAUSE{500};
    static constexpr std::chrono::milliseconds LONGEST_PAUSE{2000};
    //  A server that says nothing is a refusal after 30 seconds. More than this
    //  between two refusals: the computer slept.
    static constexpr std::chrono::seconds SLEPT{45};

    FetchLine(size_t files, Time now, std::chrono::seconds give_up_after)
        : m_files(files, File{now})
        , m_give_up_after(give_up_after)
    {}

    //  Every file is in, or was given up.
    bool done() const{
        return std::all_of(m_files.begin(), m_files.end(), [](const File& file){ return file.state == State::DONE; });
    }
    size_t refusals() const{
        return m_refusals;
    }
    //  Why a file was given up; empty: it was not.
    const std::string& failure(size_t index) const{
        return m_files[index].failure;
    }

    //  The file to try now: the one that is waiting the longest. NONE: they are
    //  all in, being tried, or refused just now.
    size_t next(Time now){
        size_t ret = NONE;
        for (size_t c = 0; c < m_files.size(); c++){
            const File& file = m_files[c];
            if (file.state == State::WAITS && file.from <= now && (ret == NONE || file.from < m_files[ret].from)){
                ret = c;
            }
        }
        if (ret != NONE){
            m_files[ret].state = State::TRIED;
        }
        return ret;
    }

    //  What became of the file from next():
    void data_came_in(){
        m_refused.reset();
    }
    void is_in(size_t index){
        m_files[index].state = State::DONE;
        data_came_in();
    }
    void was_refused(size_t index, Time now, const std::string& why){
        m_refusals++;
        m_files[index].why = why;
        if (!m_refused || now - m_refused->last > SLEPT){
            m_refused = Refused{now, now};
        }
        m_refused->last = now;
        if (now - m_refused->since < m_give_up_after){
            wait(m_files[index], now);
            return;
        }
        for (File& file : m_files){
            if (file.state == State::WAITS){
                give_up(file, why);
            }
        }
        give_up(m_files[index], why);
    }
    void was_wrong(size_t index, Time now, const std::string& why){
        File& file = m_files[index];
        file.why = why;
        file.wrong++;
        if (file.wrong < WRONG_FILES){
            file.pause = LONGEST_PAUSE;     //  (a virus scanner may have it, for example)
            wait(file, now);
        }else{
            give_up(file, why);
        }
    }

private:
    enum class State{
        WAITS,
        TRIED,
        DONE,
    };
    struct File{
        Time from;      //  not tried before this
        State state = State::WAITS;
        std::chrono::milliseconds pause{0};
        size_t wrong = 0;
        std::string why;        //  of its last try
        std::string failure;
    };
    //  Refusals in a row, with no data in between.
    struct Refused{
        Time since;
        Time last;
    };

    static void wait(File& file, Time now){
        file.pause = std::min(std::max(file.pause * 2, FIRST_PAUSE), LONGEST_PAUSE);
        file.from = now + file.pause;
        file.state = State::WAITS;
    }
    //  Its own reason, if it was tried.
    static void give_up(File& file, const std::string& why){
        file.state = State::DONE;
        file.failure = !file.why.empty() ? file.why : !why.empty() ? why : "it could not be fetched.";
    }

    std::vector<File> m_files;
    const std::chrono::seconds m_give_up_after;
    std::optional<Refused> m_refused;
    size_t m_refusals = 0;
};

//  A file that is refused is no news: fetch_all() says how many there were.
class NoLogger final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string&, Color, LogLevel) override{}
};

//  What became of one try for a file.
enum class Fetched{
    IN_PLACE,
    REFUSED,    //  nothing of it came in
    WRONG,      //  it did, but it is not right, or it broke off
    STOPPED,
};

//  Tries once to fetch a file into place, checked.
Fetched fetch_one(
    PackagesScope& scope,
    const std::string& url, const std::string& base, const PackageFile& file,
    Progress& progress, const std::function<void()>& data_came_in, std::string& why
){
    const std::string target = base + file.path;
    const std::string part = target + ".part";
    QDir().mkpath(QFileInfo(qpath(target)).absolutePath());

    NoLogger logger;
    uint64_t counted = 0;
    bool whole = false;
    try{
        FileDownloader::download_file_to_disk(
            scope, logger, url, part, file.size,
            [&](uint64_t done, uint64_t){
                if (done > counted){
                    progress.bytes_done.fetch_add(done - counted);
                    counted = done;
                    if (counted >= REFUSAL_BYTES){
                        data_came_in();
                    }
                }
            }
        );
        whole = true;
        const std::string hash = lower(hash_file(&scope, part));
        if (hash != file.sha256){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "its SHA-256 is " + hash + ", not " + file.sha256 + "."
            );
        }
        QFile::remove(qpath(target));
        if (!QFile::rename(qpath(part), qpath(target))){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "it could not be written to " + target + "."
            );
        }
        //  It counts as its listed size, whatever the progress said.
        if (counted < file.size){
            progress.bytes_done.fetch_add(file.size - counted);
        }else if (counted > file.size){
            progress.bytes_done.fetch_sub(counted - file.size);
        }
        progress.files_done.fetch_add(1);
        return Fetched::IN_PLACE;
    }catch (Exception& e){
        //  (Also OperationCancelledException, when it is stopped: that is not a
        //  std::exception, and ended the whole program from this thread.)
        why = e.message();
    }catch (const std::exception& e){
        why = e.what();
    }
    progress.bytes_done.fetch_sub(counted);
    QFile::remove(qpath(part));
    if (scope.cancelled()){
        return Fetched::STOPPED;
    }
    return whole || counted >= REFUSAL_BYTES ? Fetched::WRONG : Fetched::REFUSED;
}

//  Fetches the files, PARALLEL_DOWNLOADS at a time, in their order. Blocks
//  until all are done or failed (or the scope is cancelled). Returns how often
//  a file was refused.
size_t fetch_all(
    PackagesScope& scope, Logger& logger,
    const std::string& commit, const std::string& base, const std::vector<PackageFile>& files,
    Progress& progress, std::chrono::seconds give_up_after = GIVE_UP
){
    using Clock = std::chrono::steady_clock;
    std::mutex lock;
    FetchLine line(files.size(), Clock::now(), give_up_after);
    Clock::time_point said = Clock::now();
    auto work = [&]{
        while (!scope.cancelled()){
            size_t index;
            {
                std::lock_guard<std::mutex> lg(lock);
                if (line.done()){
                    return;
                }
                index = line.next(Clock::now());
            }
            if (index == FetchLine::NONE){
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            std::string why;
            const Fetched fetched = fetch_one(
                scope, package_file_url(commit, files[index].path), base, files[index], progress,
                [&]{
                    std::lock_guard<std::mutex> lg(lock);
                    line.data_came_in();
                },
                why
            );
            if (fetched == Fetched::STOPPED){
                return;
            }
            {
                std::lock_guard<std::mutex> lg(lock);
                const Clock::time_point now = Clock::now();
                if (fetched == Fetched::IN_PLACE){
                    line.is_in(index);
                    continue;
                }
                if (fetched == Fetched::WRONG){
                    line.was_wrong(index, now, why);
                    continue;
                }
                line.was_refused(index, now, why);
                if (now - said >= std::chrono::seconds(10)){
                    said = now;
                    logger.log(
                        "Pokemon Automation's files: a file was refused " + std::to_string(line.refusals()) +
                        " times so far. They are tried again. The last one: " + files[index].path + ": " + why,
                        COLOR_ORANGE
                    );
                }
            }
            std::this_thread::sleep_for(AFTER_REFUSAL);
        }
    };
    std::vector<PoolThread> threads;
    for (size_t c = 0; c < std::min(PARALLEL_DOWNLOADS, files.size()); c++){
        threads.emplace_back(work);
    }
    for (PoolThread& thread : threads){
        thread.join();
    }
    std::lock_guard<std::mutex> lg(progress.lock);
    for (size_t c = 0; c < files.size(); c++){
        if (!line.failure(c).empty()){
            progress.failed.push_back(files[c].path + ": " + line.failure(c));
        }
    }
    return line.refusals();
}



//  The download in the background, from the start of the program.
struct Background{
    std::mutex lock;
    PoolThread thread;
    std::unique_ptr<PackagesScope> scope;
    Progress progress;
    std::atomic<bool> running{false};
    bool started = false;           //  main thread
    bool declined = false;          //  "go on without them": not asked again
    bool stopped = false;           //  cancelled by the user

    ~Background(){
        if (scope){
            scope->cancel();
        }
        if (thread.joinable()){
            thread.join();
        }
    }
};
Background& background(){
    static Background data;
    return data;
}

void run_in_background(Logger& logger, Background& state){
    const std::string base = packages_base_folder();
    //  One installation at a time downloads into this folder. The others
    //  wait for it, then see what is still missing.
    QLockFile lock(qpath(base) + "PackagesDownload.lock");
    lock.setStaleLockTime(0);   //  Only a lock of a process that is gone is stale.
    bool said_waiting = false;
    while (!lock.tryLock(500)){
        if (state.scope->cancelled()){
            return;
        }
        if (!said_waiting){
            logger.log("Pokemon Automation's files: another start of the program downloads them; waiting for it.", COLOR_BLUE);
            said_waiting = true;
        }
    }

    const PackagesManifest manifest = read_packages_manifest(base);
    const std::vector<PackageFile> missing = missing_package_files(manifest, base, false);
    state.progress.prepare(missing);
    if (missing.empty()){
        return;
    }
    logger.log(
        "Pokemon Automation's files: " + std::to_string(missing.size()) + " of " + std::to_string(manifest.files.size()) +
        " are missing (" + megabytes(state.progress.bytes_total.load()).toStdString() +
        " MB); downloading them from Packages at " + manifest.commit + ", in the background.",
        COLOR_BLUE
    );
    const auto start = std::chrono::steady_clock::now();
    const size_t refusals = fetch_all(*state.scope, logger, manifest.commit, base, missing, state.progress);
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count();

    const std::vector<std::string> failed = state.progress.failures();
    if (state.scope->cancelled()){
        logger.log("Pokemon Automation's files: the download was stopped.", COLOR_ORANGE);
    }else if (failed.empty()){
        logger.log(
            "Pokemon Automation's files: all " + std::to_string(missing.size()) + " downloaded and checked, in " +
            std::to_string(seconds) + " s" +
            (refusals == 0 ? "." : " (refused " + std::to_string(refusals) + " times, and tried again)."),
            COLOR_BLUE
        );
    }
    for (const std::string& line : failed){
        logger.log("Pokemon Automation's files: " + line, COLOR_RED);
    }
}

}



std::string packages_base_folder(){
    return QDir::cleanPath(qpath(RESOURCE_PATH()) + "/..").toStdString() + "/";
}

PackagesManifest read_packages_manifest(const std::string& base_folder){
    PackagesManifest manifest;
    QFile file(qpath(base_folder) + "Resources/" + PACKAGES_MANIFEST_FILE);
    if (!file.open(QIODevice::ReadOnly)){
        return manifest;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    const QJsonObject root = document.object();
    manifest.commit = root.value("Commit").toString().toStdString();
    const QJsonArray files = root.value("Files").toArray();
    for (const QJsonValue& value : files){
        const QJsonObject object = value.toObject();
        PackageFile entry;
        entry.path = object.value("Path").toString().toStdString();
        const double size = object.value("Size").toDouble(-1);
        entry.sha256 = lower(object.value("SHA256").toString().toStdString());
        entry.on_demand = object.value("OnDemand").toBool(false);
        //  Only files under the folder of the program.
        if (entry.path.empty() || size < 0 || entry.sha256.size() != 64 ||
            entry.path.find("..") != std::string::npos || entry.path.find('\\') != std::string::npos ||
            entry.path.find(':') != std::string::npos || entry.path[0] == '/'
        ){
            continue;
        }
        entry.size = (uint64_t)size;
        manifest.files.push_back(std::move(entry));
    }
    manifest.valid = manifest.commit.size() == 40 && !manifest.files.empty();
    return manifest;
}

std::string package_file_url(const std::string& commit, const std::string& path){
    QString encoded;
    for (const QString& part : qpath(path).split('/')){
        encoded += "/" + QString::fromLatin1(QUrl::toPercentEncoding(part));
    }
    return "https://raw.githubusercontent.com/PokemonAutomation/Packages/" + commit + encoded.toStdString();
}

std::vector<PackageFile> missing_package_files(
    const PackagesManifest& manifest, const std::string& base_folder, bool include_on_demand
){
    std::vector<PackageFile> missing;
    for (const PackageFile& file : manifest.files){
        if (file.on_demand && !include_on_demand){
            continue;
        }
        const QFileInfo info(qpath(base_folder + file.path));
        if (!info.isFile() || (uint64_t)info.size() != file.size){
            missing.push_back(file);
        }
    }
    //  The small ones first: the icons of the setup are there at once.
    std::stable_sort(missing.begin(), missing.end(), [](const PackageFile& a, const PackageFile& b){
        return a.size < b.size;
    });
    return missing;
}



void start_packages_download(Logger& logger){
    Background& state = background();
    if (state.running.load()){
        return;
    }
    if (state.thread.joinable()){
        state.thread.join();
    }
    const std::string base = packages_base_folder();
    const PackagesManifest manifest = read_packages_manifest(base);
    if (!manifest.valid){
        return;
    }
    const std::vector<PackageFile> missing = missing_package_files(manifest, base, false);
    if (missing.empty()){
        logger.log("Pokemon Automation's files: all " + std::to_string(manifest.files.size()) + " are there (Packages at " + manifest.commit + ").");
        return;
    }
    state.progress.prepare(missing);
    state.scope = std::make_unique<PackagesScope>();
    state.started = true;
    state.stopped = false;
    state.running.store(true);
    //  The logger of the whole program: it outlives the thread.
    state.thread = PoolThread([&state]{
        try{
            run_in_background(global_logger_tagged(), state);
        }catch (...){
            std::lock_guard<std::mutex> lg(state.progress.lock);
            state.progress.failed.push_back("the download stopped on an error.");
        }
        state.running.store(false);
    });
}

void stop_packages_download(){
    Background& state = background();
    if (state.scope){
        state.scope->cancel();
    }
    if (state.thread.joinable()){
        state.thread.join();
    }
    //  Not left for the very end of the program: what a scope needs may be gone by then.
    state.scope.reset();
}

bool wait_for_packages(bool offer_close){
    Background& state = background();
    //  Its window runs an event loop: a call from within it (a timer of the
    //  setup) does not open a second one.
    static bool waiting = false;
    if (waiting){
        return true;
    }
    waiting = true;
    struct Reset{
        ~Reset(){ waiting = false; }
    } reset;
    while (true){
        if (!state.started || state.declined){
            return true;
        }
        if (state.running.load()){
            Progress& progress = state.progress;
            QProgressDialog dialog;
            dialog.setWindowTitle(tr_ui("AIPlaysAll"));
            //  Over the screen of the setup, which is full screen.
            dialog.setWindowFlag(Qt::WindowStaysOnTopHint, true);
            dialog.setWindowModality(Qt::ApplicationModal);
            dialog.setCancelButtonText(tr_ui("Stop"));
            dialog.setRange(0, 1000);
            dialog.setMinimumDuration(0);
            dialog.setMinimumWidth(520);
            dialog.setAutoClose(false);
            dialog.setAutoReset(false);
            auto update = [&]{
                const uint64_t total = progress.bytes_total.load();
                const uint64_t done = std::min(progress.bytes_done.load(), total);
                dialog.setLabelText(
                    tr_ui("Downloading the files of Pokémon Automation that its programs read the games with. This happens once.") +
                    "\n\n" +
                    tr_ui("%1 of %2 MB, %3 of %4 files").arg(
                        megabytes(done), megabytes(total),
                        QString::number(progress.files_done.load()), QString::number(progress.files_total.load())
                    )
                );
                dialog.setValue(total == 0 ? 0 : (int)(done * 1000 / total));
            };
            update();
            dialog.show();
            dialog.raise();

            QEventLoop loop;
            QTimer timer;
            QObject::connect(&timer, &QTimer::timeout, &loop, [&]{
                update();
                if (!state.running.load()){
                    loop.quit();
                }
            });
            QObject::connect(&dialog, &QProgressDialog::canceled, &loop, [&]{
                state.stopped = true;
                state.scope->cancel();
            });
            timer.start(100);
            loop.exec();
            timer.stop();
            dialog.hide();
        }
        if (state.thread.joinable()){
            state.thread.join();
        }

        Logger& logger = global_logger_tagged();
        const std::vector<std::string> failed = state.progress.failures();
        if (!state.stopped && failed.empty()){
            //  Done; a second look (another installation may have been the one that downloaded).
            const std::string base = packages_base_folder();
            if (missing_package_files(read_packages_manifest(base), base, false).empty()){
                state.started = false;
                return true;
            }
        }

        QMessageBox box;
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(tr_ui("AIPlaysAll"));
        box.setWindowFlag(Qt::WindowStaysOnTopHint, true);
        box.setTextFormat(Qt::PlainText);
        const QString first = failed.empty() ? QString() : qpath(failed.front());
        box.setText(
            (state.stopped || failed.empty()
                ? tr_ui("The download of Pokémon Automation's files was stopped.")
                : tr_ui("%1 files of Pokémon Automation could not be downloaded.").arg(QString::number(failed.size()))
            ) + "\n\n" +
            tr_ui("Without them, Pokémon Automation's programs cannot read the games. Check the internet connection and try again.") +
            (first.isEmpty() ? QString() : "\n\n" + first)
        );
        QPushButton* again = box.addButton(tr_ui("Try again"), QMessageBox::AcceptRole);
        box.addButton(tr_ui("Go on without them"), QMessageBox::DestructiveRole);
        QPushButton* close = offer_close ? box.addButton(tr_ui("Close"), QMessageBox::RejectRole) : nullptr;
        box.setDefaultButton(again);
        box.exec();
        if (box.clickedButton() == again){
            state.started = false;
            start_packages_download(logger);
            continue;
        }
        if (offer_close && (box.clickedButton() == close || box.clickedButton() == nullptr)){
            return false;
        }
        logger.log("Pokemon Automation's files: the program goes on without the missing ones.", COLOR_ORANGE);
        state.declined = true;
        return true;
    }
}



bool package_file_listed(const std::string& path){
    const PackagesManifest manifest = read_packages_manifest(packages_base_folder());
    for (const PackageFile& file : manifest.files){
        if (file.path == path){
            return true;
        }
    }
    return false;
}

std::string fetch_package_file_now(const std::string& path){
    struct Failure{
        std::string path;
        std::string why;
        std::chrono::steady_clock::time_point time;
    };
    static std::mutex one_at_a_time;
    static Failure last_failure;
    const auto asked = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lg(one_at_a_time);
    //  Another thread asked for it too, and it did not come in.
    if (last_failure.path == path && last_failure.time > asked){
        return last_failure.why;
    }

    const std::string base = packages_base_folder();
    const PackagesManifest manifest = read_packages_manifest(base);
    if (!manifest.valid){
        return "this package has no list of Pokemon Automation's files (" + std::string(PACKAGES_MANIFEST_FILE) + ").";
    }
    for (const PackageFile& file : manifest.files){
        if (file.path != path){
            continue;
        }
        const QFileInfo info(qpath(base + file.path));
        if (info.isFile() && (uint64_t)info.size() == file.size){
            return "";
        }
        Logger& logger = global_logger_tagged();
        logger.log(
            "Downloading " + file.path + " of Pokemon Automation (" + megabytes(file.size).toStdString() +
            " MB) at its first use: " + package_file_url(manifest.commit, file.path), COLOR_BLUE
        );
        PackagesScope scope;
        Progress progress;
        progress.prepare({file});
        fetch_all(scope, logger, manifest.commit, base, {file}, progress, GIVE_UP_IN_A_PROGRAM);
        const std::vector<std::string> failed = progress.failures();
        if (!failed.empty()){
            logger.log("Download failed: " + failed.front(), COLOR_RED);
            last_failure = Failure{path, failed.front(), std::chrono::steady_clock::now()};
            return failed.front();
        }
        logger.log("Downloaded " + file.path + ".", COLOR_BLUE);
        return "";
    }
    return path + " is not in the list of Pokemon Automation's files of this package.";
}



int run_packages_test(QApplication& application, int argc, char** argv){
    (void)application;
    QString report_path;
    for (int i = 1; i + 1 < argc; i++){
        if (strcmp(argv[i], PACKAGES_TEST_OPTION) == 0){
            report_path = QString::fromLocal8Bit(argv[i + 1]);
        }
    }
    QStringList report;
    auto say = [&](const QString& line){
        std::cout << line.toStdString() << std::endl;
        report += line;
    };

    Logger& logger = global_logger_tagged();
    const std::string base = packages_base_folder();
    const PackagesManifest manifest = read_packages_manifest(base);
    int code = 0;
    if (!manifest.valid){
        say("FAILED: no readable Resources/" + QString(PACKAGES_MANIFEST_FILE) + " in " + qpath(base) + ".");
        code = 1;
    }else{
        const std::vector<PackageFile> missing = missing_package_files(manifest, base, true);
        Progress progress;
        progress.prepare(missing);
        say(QString("Packages at %1: %2 files listed, %3 to download (%4 MB).").arg(
            qpath(manifest.commit), QString::number(manifest.files.size()),
            QString::number(missing.size()), megabytes(progress.bytes_total.load())
        ));
        const auto start = std::chrono::steady_clock::now();
        PackagesScope scope;
        const size_t refusals = fetch_all(scope, logger, manifest.commit, base, missing, progress);
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count();
        say(QString("Downloaded %1 files in %2 s (refused %3 times, and tried again).").arg(
            QString::number(progress.files_done.load()), QString::number(seconds), QString::number(refusals)
        ));
        for (const std::string& line : progress.failures()){
            say("FAILED: " + qpath(line));
            code = 1;
        }
        //  Every file once more, by its hash.
        size_t wrong = 0;
        for (const PackageFile& file : manifest.files){
            const std::string target = base + file.path;
            if (!QFileInfo(qpath(target)).isFile() || lower(hash_file(target)) != file.sha256){
                if (wrong < 20){
                    say("FAILED: " + qpath(file.path) + " is missing or has another SHA-256.");
                }
                wrong++;
            }
        }
        if (wrong > 0){
            say(QString("FAILED: %1 files are missing or wrong.").arg(QString::number(wrong)));
            code = 1;
        }else{
            say(QString("OK: all %1 files are there and match their SHA-256.").arg(QString::number(manifest.files.size())));
        }
        //  A second look finds nothing to do.
        if (!missing_package_files(manifest, base, true).empty()){
            say("FAILED: after the download, files are still missing.");
            code = 1;
        }
        //  No .part file is left behind.
        size_t parts = 0;
        for (const PackageFile& file : manifest.files){
            if (QFileInfo::exists(qpath(base + file.path + ".part"))){
                parts++;
            }
        }
        if (parts > 0){
            say(QString("FAILED: %1 .part files are left.").arg(QString::number(parts)));
            code = 1;
        }
    }
    if (!report_path.isEmpty()){
        QFile file(report_path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)){
            QTextStream(&file) << report.join("\n") << "\n";
        }
    }
    return code;
}



//
//  Tests
//

namespace{


using std::chrono::milliseconds;
using std::chrono::seconds;

//  A download of 734 files from a made-up server, on a clock of its own.
class Test_PackagesDownload : public UnitTest{
public:
    Test_PackagesDownload()
        : UnitTest("AIPlaysAll::Packages - a server that refuses files")
    {}

    struct Answer{
        Fetched fetched;
        milliseconds after;
    };
    struct Result{
        size_t in = 0;
        size_t tries = 0;
        size_t most_tries = 0;      //  for one file
        milliseconds took{0};
        std::string given_up;       //  the numbers of the files
    };

    static Result download(const std::function<Answer(size_t file, milliseconds now)>& server){
        const size_t FILES = 734;
        struct Try{
            size_t file;
            FetchLine::Time end;
            Fetched fetched;
            bool pause;         //  after a refusal
        };
        const FetchLine::Time start{};
        FetchLine::Time now = start;
        FetchLine line(FILES, now, GIVE_UP);
        std::vector<Try> tries;
        std::vector<size_t> tried(FILES);
        Result ret;
        while (!line.done() && now - start < std::chrono::hours(24)){
            while (tries.size() < PARALLEL_DOWNLOADS){
                const size_t file = line.next(now);
                if (file == FetchLine::NONE){
                    break;
                }
                const Answer answer = server(file, std::chrono::duration_cast<milliseconds>(now - start));
                tries.push_back(Try{file, now + answer.after, answer.fetched, false});
                ret.tries++;
                ret.most_tries = std::max(ret.most_tries, ++tried[file]);
            }
            now += milliseconds(10);
            for (size_t c = 0; c < tries.size();){
                Try& current = tries[c];
                if (now < current.end){
                    c++;
                    continue;
                }
                if (!current.pause){
                    switch (current.fetched){
                    case Fetched::IN_PLACE:
                        line.is_in(current.file);
                        ret.in++;
                        break;
                    case Fetched::WRONG:
                        line.was_wrong(current.file, now, "wrong");
                        break;
                    case Fetched::REFUSED:
                    case Fetched::STOPPED:
                        line.was_refused(current.file, now, "refused");
                        current.pause = true;
                        current.end = now + AFTER_REFUSAL;
                        c++;
                        continue;
                    }
                }
                tries.erase(tries.begin() + c);
            }
        }
        ret.took = std::chrono::duration_cast<milliseconds>(now - start);
        for (size_t c = 0; c < FILES; c++){
            if (!line.failure(c).empty()){
                ret.given_up += (ret.given_up.empty() ? "" : " ") + std::to_string(c);
            }
        }
        return ret;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string errors;
        const auto check = [&](const Result& result, bool ok, const std::string& what){
            const std::string numbers =
                std::to_string(result.in) + " files in " + std::to_string(result.took.count()) + " ms, " +
                std::to_string(result.tries) + " tries (at most " + std::to_string(result.most_tries) + " for one file)";
            logger.log(what + ": " + numbers);
            if (!ok){
                errors += what + ": " + numbers + ".\n";
            }
        };

        const Result fine = download([](size_t, milliseconds){ return Answer{Fetched::IN_PLACE, milliseconds(160)}; });
        check(fine, fine.in == 734 && fine.tries == 734 && fine.took < seconds(25), "A server that has time");

        //  What GitHub did from 25 to 27 December 2026, and worse.
        for (uint32_t percent : {52u, 69u, 80u}){
            uint32_t random = 20261227;
            const Result busy = download([&](size_t, milliseconds){
                random = random * 1664525 + 1013904223;
                return (random >> 16) % 100 < percent ? Answer{Fetched::REFUSED, milliseconds(260)} : Answer{Fetched::IN_PLACE, milliseconds(260)};
            });
            check(busy, busy.in == 734 && busy.took < seconds(300), "A server that refuses " + std::to_string(percent) + "%");
        }

        const Result offline = download([](size_t, milliseconds){ return Answer{Fetched::REFUSED, milliseconds(5)}; });
        check(offline, offline.in == 0 && offline.took >= seconds(60) && offline.took < seconds(65) && offline.tries < 4000, "No internet");
        const Result silent = download([](size_t, milliseconds){ return Answer{Fetched::REFUSED, seconds(30)}; });
        check(silent, silent.in == 0 && silent.took < seconds(125), "A server that does not answer");

        const Result one = download([](size_t file, milliseconds){ return Answer{file == 7 ? Fetched::REFUSED : Fetched::IN_PLACE, milliseconds(160)}; });
        check(one, one.in == 733 && one.given_up == "7" && one.took < fine.took + seconds(70), "One file that is not there");
        const Result wrong = download([](size_t file, milliseconds){ return Answer{file == 7 ? Fetched::WRONG : Fetched::IN_PLACE, milliseconds(160)}; });
        check(wrong, wrong.in == 733 && wrong.given_up == "7" && wrong.most_tries == WRONG_FILES && wrong.took < seconds(25), "One file that is not right");

        //  The internet is gone for 40 seconds, and comes back.
        const Result back = download([](size_t, milliseconds now){
            const bool gone = now >= seconds(5) && now < seconds(45);
            return Answer{gone ? Fetched::REFUSED : Fetched::IN_PLACE, milliseconds(160)};
        });
        check(back, back.in == 734 && back.took < seconds(75), "No internet for a while");
        //  Files are refused when the computer goes to sleep. It sleeps for ten minutes, and has internet again ten seconds later.
        const Result slept = download([](size_t, milliseconds now){
            const bool sleeps = now >= seconds(5) && now < seconds(6);
            const bool gone = now >= seconds(4) && now < seconds(615);
            return Answer{gone ? Fetched::REFUSED : Fetched::IN_PLACE, sleeps ? milliseconds(600000) : milliseconds(160)};
        });
        check(slept, slept.in == 734 && slept.took < seconds(645), "The computer slept");

        if (!errors.empty()){
            return errors;
        }
        return true;
    }
};

//  One try for a file, at an address where nothing listens.
class Test_PackagesStop : public UnitTest{
public:
    Test_PackagesStop()
        : UnitTest("AIPlaysAll::Packages - Stop while it downloads")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const QTemporaryDir folder;
        PackageFile file;
        file.path = "Resources/Test.png";
        file.size = 1000;
        Progress progress;
        progress.prepare({file});
        PackagesScope scope;
        std::string why;
        const auto fetch = [&]{
            return fetch_one(scope, "http://127.0.0.1:9/Test.png", folder.path().toStdString() + "/", file, progress, []{}, why);
        };
        if (fetch() != Fetched::REFUSED || why.empty()){
            return "A server that is not there is not a refusal, or it does not say why.";
        }
        scope.cancel();
        if (fetch() != Fetched::STOPPED){
            return "Stop does not end it.";
        }
        if (progress.files_done.load() != 0 || progress.bytes_done.load() != 0){
            return "It counts what did not come in.";
        }
        if (!QDir(folder.path() + "/Resources").isEmpty()){
            return "It leaves a file behind.";
        }
        return true;
    }
};


}

void add_tests_Packages(UnitTestDatabase& database){
    database.add<Test_PackagesDownload>();
    database.add<Test_PackagesStop>();
}


}
}
