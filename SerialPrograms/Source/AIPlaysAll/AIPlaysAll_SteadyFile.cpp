/*  AIPlaysAll Steady File
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include "AIPlaysAll_SteadyFile.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{
//  The file grows by this much, so that a few more characters do not change its size.
constexpr qint64 STEP = 512;
}

SteadyFile::SteadyFile(char filler)
    : m_filler(filler)
{}

void SteadyFile::close(){
    if (m_file.isOpen()){
        m_file.close();
    }
    m_size = 0;
}

bool SteadyFile::write(const QString& path, const QByteArray& content){
    //  Another file, or somebody deleted this one (possible on Linux and macOS):
    //  what is written to it would be nowhere.
    if (m_file.isOpen() && (m_file.fileName() != path || !QFile::exists(path))){
        close();
    }
    if (!m_file.isOpen()){
        QDir().mkpath(QFileInfo(path).absolutePath());
        m_file.setFileName(path);
        //  (Unbuffered: a write is one write of the system.)
        if (!m_file.open(QIODevice::ReadWrite | QIODevice::Unbuffered)){
            return false;
        }
        //  What an earlier run left in it may be longer.
        m_size = 0;
        if (m_file.size() > 0 && !m_file.resize(0)){
            close();
            return false;
        }
    }
    const qint64 size = std::max(m_size, (content.size() + STEP - 1) / STEP * STEP);
    QByteArray block = content;
    block.append((qsizetype)(size - content.size()), m_filler);
    if (!m_file.seek(0) || m_file.write(block) != block.size()){
        close();
        return false;
    }
    m_size = size;
    return true;
}


QJsonObject read_steady_json(const QString& path, bool* found){
    if (found != nullptr){
        *found = false;
    }
    for (int attempt = 0; attempt < 3; attempt++){
        if (attempt > 0){
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        //  Opened, read in one go and closed: on Windows a file that is open
        //  cannot be replaced or deleted.
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered)){
            return QJsonObject();
        }
        const QByteArray bytes = file.readAll();
        file.close();
        if (bytes.isEmpty()){
            return QJsonObject();
        }
        const QJsonDocument document = QJsonDocument::fromJson(bytes);
        if (document.isObject()){
            if (found != nullptr){
                *found = true;
            }
            return document.object();
        }
    }
    return QJsonObject();
}


int steady_file_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: steady file: " + what;
        }
    };
    QTemporaryDir folder;
    if (!folder.isValid()){
        report += "FAILED: steady file: no temporary folder to test in";
        return 1;
    }
    auto read = [](const QString& path){
        QFile file(path);
        return file.open(QIODevice::ReadOnly | QIODevice::Unbuffered) ? file.readAll() : QByteArray();
    };
    auto text = [](int number, int length){
        QJsonObject object;
        object["number"] = number;
        object["same"] = number;
        object["title"] = QString(length, QChar('a' + number % 26));
        return QJsonDocument(object).toJson(QJsonDocument::Compact);
    };
    auto number_in = [](const QString& path){
        return read_steady_json(path).value("number").toInt(-1);
    };

    const QString path = folder.path() + "/deeper/status.json";
    SteadyFile file;
    check(file.write(path, text(1, 40)), "it is written, and its folder is made");
    check(number_in(path) == 1, "what was written is read");
    const qint64 size = QFileInfo(path).size();
    check(file.write(path, text(2, 4)), "a shorter text is written over it");
    QByteArray bytes = read(path);
    check(number_in(path) == 2 && bytes.trimmed() == text(2, 4), "nothing of the longer one is left");
    check(bytes.size() == size, "the file keeps its size");
    check(file.write(path, text(3, 5000)) && number_in(path) == 3, "a longer one fits too");
    check(QDir(folder.path() + "/deeper").entryList(QDir::Files).size() == 1, "there is one file, and no other");

    //  An earlier run left something longer.
    file.close();
    {
        QFile left(path);
        check(left.open(QIODevice::WriteOnly | QIODevice::Truncate) && left.write(QByteArray(9000, 'x')) == 9000, "a file of an earlier run");
    }
    check(file.write(path, text(4, 10)) && number_in(path) == 4, "what an earlier run left is gone");

    //  Another file, and back.
    const QString other = folder.path() + "/other.json";
    check(file.write(other, text(5, 10)) && file.write(path, text(6, 10)), "another file, and back");
    check(number_in(other) == 5 && number_in(path) == 6, "each has its own");

    //  Let go, it can be deleted; and written again after that.
    file.close();
    check(QFile::remove(path) && !QFile::exists(path), "after close() it can be deleted");
    check(file.write(path, text(7, 10)) && number_in(path) == 7, "and made again");
#ifndef _WIN32
    check(QFile::remove(path) && file.write(path, text(8, 10)) && QFile::exists(path), "deleted by another, it comes back");
#endif

    {
        bool found = true;
        check(read_steady_json(folder.path() + "/nothing.json", &found).isEmpty() && !found, "a file that is not there has nothing in it");
        QFile text_file(folder.path() + "/text.json");
        check(text_file.open(QIODevice::WriteOnly) && text_file.write("this is not json") > 0, "a text is written");
        text_file.close();
        found = true;
        check(read_steady_json(folder.path() + "/text.json", &found).isEmpty() && !found, "a text that is no JSON is none");
        check(read_steady_json(path, &found).value("number").toInt() > 0 && found, "and one that is, is");
    }

    //  A picture: zeros after it.
    {
        SteadyFile picture((char)0);
        const QString where = folder.path() + "/picture";
        check(picture.write(where, "a longer picture") && picture.write(where, "short") && read(where).startsWith(QByteArray("short\0\0", 7)), "a picture is followed by zeros");
    }

    //  Somebody reads it all the time while it is written: always one of the
    //  texts, whole.
    {
        std::atomic<bool> stop(false);
        std::atomic<int> reads(0);
        std::atomic<int> broken(0);
        std::thread reader([&]{
            while (!stop.load()){
                const QJsonObject object = read_steady_json(path);
                reads++;
                broken += object.isEmpty() || object.value("number") != object.value("same") ? 1 : 0;
            }
        });
        bool written = true;
        for (int c = 0; c < 3000; c++){
            written = file.write(path, text(c, c * 7 % 300)) && written;
            if (c % 100 == 0){
                std::this_thread::yield();
            }
        }
        while (reads.load() < 20){
            std::this_thread::yield();
        }
        stop = true;
        reader.join();
        check(written, "it can be written while another reads it");
        check(broken.load() == 0, QString::number(broken.load()) + " of " + QString::number(reads.load()) + " reads of a file that is being written were not whole");
    }
    return failures;
}


}
}
