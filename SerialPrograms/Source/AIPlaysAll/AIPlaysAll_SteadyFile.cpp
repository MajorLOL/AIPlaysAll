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
#include <utility>
#include <vector>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include "Common/CRC32/pabb_CRC32.h"
#include "AIPlaysAll_PoolThread.h"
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
        //  What an earlier run left in it may be longer: that is written over
        //  too. (Made empty first, a reader could find nothing in it.)
        m_size = m_file.size();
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


namespace{

//  What a text with a check begins with. Then: 8 digits, a quote, and what the
//  check is over: the rest of the object, up to the filler.
const QByteArray CHECK = "{\"check\":\"";
constexpr qsizetype CHECK_DIGITS = 8;

QByteArray check_of(const QByteArray& rest){
    uint32_t crc = 0xffffffff;
    pabb_crc32c_buffer(&crc, rest.constData(), (size_t)rest.size());
    return QByteArray::number(crc, 16).rightJustified(CHECK_DIGITS, '0');
}

QByteArray with_check(const QJsonObject& object){
    //  "{}", or "{" and the values: after the check comes "}" or "," and the values.
    QByteArray rest = QJsonDocument(object).toJson(QJsonDocument::Compact).sliced(1);
    if (!object.isEmpty()){
        rest.prepend(',');
    }
    return CHECK + check_of(rest) + '"' + rest;
}

//  The object in what was read from a file; "whole" is false when it is none, or
//  a mix of two texts.
QJsonObject object_in(const QByteArray& bytes, bool& whole){
    QByteArray json = bytes;
    if (bytes.startsWith(CHECK)){
        whole = false;
        qsizetype end = bytes.size();
        while (end > 0 && bytes[end - 1] == ' '){
            end--;
        }
        const qsizetype begin = CHECK.size() + CHECK_DIGITS + 1;
        if (end <= begin){
            return QJsonObject();
        }
        QByteArray rest = bytes.sliced(begin, end - begin);
        if (bytes.sliced(CHECK.size(), CHECK_DIGITS) != check_of(rest)){
            return QJsonObject();
        }
        if (rest.startsWith(',')){
            rest.remove(0, 1);
        }
        json = '{' + rest;
    }
    const QJsonDocument document = QJsonDocument::fromJson(json);
    whole = document.isObject();
    return document.object();
}

}

bool SteadyFile::write_json(const QString& path, const QJsonObject& object){
    return write(path, with_check(object));
}

QJsonObject read_steady_json(const QString& path, bool* found, std::chrono::milliseconds wait){
    if (found != nullptr){
        *found = false;
    }
    const auto start = std::chrono::steady_clock::now();
    for (int attempt = 1;; attempt++){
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
        bool whole = false;
        const QJsonObject object = object_in(bytes, whole);
        if (whole){
            if (found != nullptr){
                *found = true;
            }
            return object;
        }
        //  A text without a check is not written over, or by an older build: one
        //  that is no JSON will not become it.
        const bool again = bytes.startsWith(CHECK)
            ? std::chrono::steady_clock::now() - start < wait
            : attempt < 3;
        if (!again){
            return QJsonObject();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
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
    auto sample = [](int number, int length){
        QJsonObject object;
        object["number"] = number;
        object["same"] = number;
        object["title"] = QString(length, QChar('a' + number % 26));
        return object;
    };
    auto text = [&](int number, int length){
        return QJsonDocument(sample(number, length)).toJson(QJsonDocument::Compact);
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

    //  With a check: the same object comes out, and nothing else.
    {
        bool found = false;
        check(file.write_json(path, sample(9, 30)) && read_steady_json(path, &found) == sample(9, 30) && found, "an object is read as it was written");
        check(file.write_json(path, QJsonObject()) && read_steady_json(path, &found).isEmpty() && found, "one without values too");
        check(read(path).startsWith("{\"check\":\"") && QJsonDocument::fromJson(read(path)).isObject(), "an older build can read a text with a check");
    }

    //  What a reader gets at the very moment that it is written over: the new text
    //  up to some place, and the old one after it. Every place, for texts that
    //  become longer, shorter and stay as long: one of the two, or none.
    {
        int mixed = 0;
        int lost = 0;
        QByteArray example;
        auto filled = [](const QJsonObject& content){
            return with_check(content).leftJustified(STEP, ' ');
        };
        const std::vector<std::pair<QJsonObject, QJsonObject>> pairs{
            {sample(7, 30), sample(8, 30)},
            {sample(1234, 30), sample(1235, 200)},
            {sample(1235, 200), sample(1234, 30)},
            {QJsonObject(), sample(1, 1)},
            {sample(1, 1), QJsonObject()},
        };
        for (const auto& [old_object, new_object] : pairs){
            const QByteArray old_text = filled(old_object);
            const QByteArray new_text = filled(new_object);
            for (qsizetype c = 0; c <= STEP; c++){
                const QByteArray mix = new_text.first(c) + old_text.sliced(c);
                bool whole = false;
                const QJsonObject got = object_in(mix, whole);
                if (whole && got != old_object && got != new_object){
                    mixed++;
                    example = mix.trimmed();
                }
                lost += !whole && (mix == old_text || mix == new_text) ? 1 : 0;
                //  Or only the beginning of it: the file was still shorter.
                const QJsonObject part = object_in(new_text.first(c), whole);
                mixed += whole && part != new_object ? 1 : 0;
            }
        }
        check(mixed == 0, QString::number(mixed) + " mixes of two texts were taken for a whole one, such as " + QString::fromUtf8(example));
        check(lost == 0, "a whole text is not refused");
    }

    //  The one who writes is stopped in the middle of it, and goes on later.
    {
        const QByteArray old_text = with_check(sample(10, 30)).leftJustified(STEP, ' ');
        const QByteArray new_text = with_check(sample(11, 30)).leftJustified(STEP, ' ');
        const QString where = folder.path() + "/stopped.json";
        SteadyFile stopped;
        check(stopped.write(where, new_text.first(40) + old_text.sliced(40)), "half of a text is written");
        bool found = true;
        check(read_steady_json(where, &found, std::chrono::milliseconds(5)).isEmpty() && !found, "half of a text is none");
        PoolThread writer([&]{
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            stopped.write(where, new_text);
        });
        const QJsonObject got = read_steady_json(where, &found, std::chrono::seconds(20));
        writer.join();
        check(found && got == sample(11, 30), "it is read when the rest is there");
    }

    //  Somebody reads it all the time while it is written: always one of the
    //  texts, whole. (A long wait: the computer itself may stand still for a
    //  moment, and then there is nothing to read yet.)
    {
        auto numbered = [&](int number){
            return sample(number, number * 7 % 300);
        };
        check(file.write_json(path, numbered(0)), "the first text");
        std::atomic<bool> stop(false);
        std::atomic<int> reads(0);
        int nothing = 0;
        int mixed = 0;
        QJsonObject example;
        PoolThread reader([&]{
            while (!stop.load()){
                bool found = false;
                const QJsonObject got = read_steady_json(path, &found, std::chrono::seconds(20));
                reads++;
                if (!found){
                    nothing++;
                }else if (got != numbered(got.value("number").toInt())){
                    mixed++;
                    example = got;
                }
            }
        });
        bool written = true;
        for (int c = 0; c < 3000; c++){
            if (c % 50 == 0){
                //  As an installation that is started again: its file is there.
                file.close();
            }
            written = file.write_json(path, numbered(c)) && written;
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
        const QString of = " of " + QString::number(reads.load()) + " reads of a file that is being written ";
        check(nothing == 0, QString::number(nothing) + of + "found nothing");
        check(mixed == 0, QString::number(mixed) + of + "gave a mix of two texts, such as " + QString::fromUtf8(QJsonDocument(example).toJson(QJsonDocument::Compact)));
    }
    return failures;
}


}
}
