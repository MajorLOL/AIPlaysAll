/*  AIPlaysAll Steady File
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small file that is written again and again, for another window to look at:
 *  what an installation does (every second), its miniature, what it uses.
 *
 *  These were made with QSaveFile: a new file each time, that is written, waited
 *  for until the disk has it, and put in the place of the old one. That is right
 *  for settings. But what is old after a second need not survive a power cut, and
 *  every new file is looked at: by Windows Defender, and by Windows Search when
 *  the program is on the desktop. Two installations made three new files a
 *  second, all day, and their windows waited for the disk each time.
 *
 *  This keeps the file open and writes over it, in one go, and always the same
 *  size: filled up with spaces (or zeros). There is no new file, and the file does
 *  not change size.
 *
 *  Who reads it may do so at the very moment that it is written over, and then
 *  gets the beginning of the new text and the end of the old one. That can look
 *  like a good text: {"number":8,"same":7} of 8, 8 and 7, 7. So a JSON text is
 *  written with a check in front, a sum over all that follows:
 *
 *      {"check":"1a2b3c4d","number":8,"same":8}
 *
 *  and read_steady_json() reads again until the sum is right. (A build from
 *  before this reads the same file, and sees one more value in it.)
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SteadyFile_H
#define PokemonAutomation_AIPlaysAll_SteadyFile_H

#include <chrono>
#include <QByteArray>
#include <QFile>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  (One thread at a time.)
class SteadyFile{
public:
    //  "filler": what comes after the content, up to the size of the file: a
    //  space for a text, 0 for a picture (its reader stops at its end).
    explicit SteadyFile(char filler = ' ');

    //  From now on the file holds "content". Its folder is made when it is not
    //  there. False: it could not be written.
    bool write(const QString& path, const QByteArray& content);

    //  The same for a JSON object, with the check that read_steady_json() needs.
    bool write_json(const QString& path, const QJsonObject& object);

    //  Lets go of the file: Windows does not delete a file that is open.
    void close();

private:
    char m_filler;
    QFile m_file;
    qint64 m_size = 0;
};

//  The JSON object in such a file (or in any other), without the check; "found":
//  there is one.
//  A text that is not whole was read while it was written: it is read again, for
//  at most "wait". Writing takes less than a millisecond, but on a busy computer
//  the one who writes can be stopped in the middle of it.
QJsonObject read_steady_json(
    const QString& path, bool* found = nullptr,
    std::chrono::milliseconds wait = std::chrono::milliseconds(100)
);

int steady_file_tests(QStringList& report);


}
}
#endif
