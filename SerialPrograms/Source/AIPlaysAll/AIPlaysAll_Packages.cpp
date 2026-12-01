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
#include <iostream>
#include <memory>
#include <mutex>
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
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include "Common/Cpp/CancellableScope.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "CommonFramework/Tools/FileHash.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Packages.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const PACKAGES_TEST_OPTION = "--packages-test";
const char* const PACKAGES_MANIFEST_FILE = "PackagesManifest.json";


namespace{

//  How many files are fetched at the same time.
const size_t PARALLEL_DOWNLOADS = 6;
//  How often a file is tried before it counts as failed.
const int ATTEMPTS = 3;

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

//  Fetches one file into place, checked. Throws OperationFailedException.
void fetch_one(
    PackagesScope& scope, Logger& logger,
    const std::string& commit, const std::string& base, const PackageFile& file,
    Progress& progress
){
    const std::string target = base + file.path;
    const std::string part = target + ".part";
    QDir().mkpath(QFileInfo(qpath(target)).absolutePath());
    const std::string url = package_file_url(commit, file.path);

    std::string last_error;
    for (int attempt = 1; attempt <= ATTEMPTS; attempt++){
        uint64_t counted = 0;
        try{
            FileDownloader::download_file_to_disk(
                scope, logger, url, part, file.size,
                [&](uint64_t done, uint64_t){
                    if (done > counted){
                        progress.bytes_done.fetch_add(done - counted);
                        counted = done;
                    }
                }
            );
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
            return;
        }catch (OperationFailedException& e){
            last_error = e.message();
        }catch (const std::exception& e){
            last_error = e.what();
        }
        progress.bytes_done.fetch_sub(counted);
        QFile::remove(qpath(part));
        if (scope.cancelled()){
            last_error = "stopped.";
            break;
        }
        if (attempt < ATTEMPTS){
            std::this_thread::sleep_for(std::chrono::seconds(attempt == 1 ? 2 : 6));
        }
    }
    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, last_error);
}

//  Fetches the files, PARALLEL_DOWNLOADS at a time, in their order. Blocks
//  until all are done or failed (or the scope is cancelled).
void fetch_all(
    PackagesScope& scope, Logger& logger,
    const std::string& commit, const std::string& base, const std::vector<PackageFile>& files,
    Progress& progress
){
    std::atomic<size_t> next{0};
    auto work = [&]{
        while (true){
            const size_t index = next.fetch_add(1);
            if (index >= files.size() || scope.cancelled()){
                return;
            }
            try{
                fetch_one(scope, logger, commit, base, files[index], progress);
            }catch (OperationFailedException& e){
                std::lock_guard<std::mutex> lg(progress.lock);
                progress.failed.push_back(files[index].path + ": " + e.message());
            }
        }
    };
    std::vector<std::thread> threads;
    for (size_t c = 0; c < std::min(PARALLEL_DOWNLOADS, files.size()); c++){
        threads.emplace_back(work);
    }
    for (std::thread& thread : threads){
        thread.join();
    }
}



//  The download in the background, from the start of the program.
struct Background{
    std::mutex lock;
    std::thread thread;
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
    fetch_all(*state.scope, logger, manifest.commit, base, missing, state.progress);
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count();

    const std::vector<std::string> failed = state.progress.failures();
    if (state.scope->cancelled()){
        logger.log("Pokemon Automation's files: the download was stopped.", COLOR_ORANGE);
    }else if (failed.empty()){
        logger.log(
            "Pokemon Automation's files: all " + std::to_string(missing.size()) + " downloaded and checked, in " +
            std::to_string(seconds) + " s.",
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
    state.thread = std::thread([&state]{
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
    static std::mutex one_at_a_time;
    std::lock_guard<std::mutex> lg(one_at_a_time);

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
        fetch_all(scope, logger, manifest.commit, base, {file}, progress);
        const std::vector<std::string> failed = progress.failures();
        if (!failed.empty()){
            logger.log("Download failed: " + failed.front(), COLOR_RED);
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
        fetch_all(scope, logger, manifest.commit, base, missing, progress);
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count();
        say(QString("Downloaded %1 files in %2 s.").arg(QString::number(progress.files_done.load()), QString::number(seconds)));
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


}
}
