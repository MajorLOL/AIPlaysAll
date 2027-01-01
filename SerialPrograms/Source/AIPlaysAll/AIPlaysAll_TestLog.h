/*  AIPlaysAll Test Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  One zip for a tester to send after a program stopped, or while it goes
 *  on: the debug report ("Copy for AI"), the error pictures of that run (ErrorDumps/,
 *  Screenshots/AutoStory/failures/, ErrorReportsLocal/, a crash report in
 *  Debug/Crash-<time>/), the video of the last seconds before the error, the
 *  end of the program's log file and the last save or checkpoint the log
 *  names. Before this a tester had to look for the pictures in three folders
 *  and copy the report on its own.
 *
 *  Made by the programs page when a program stops with an error, and by its
 *  button "Copy for AI" at any moment, also while the program runs (1 January
 *  2027: a program that loads its save and tries again can be stuck for an
 *  hour without an error that stops it, and there was no zip then); by the
 *  screen of a program that runs in the classic panel when that stops with an
 *  error. The zip goes to the folder Debug and Explorer shows it there.
 *
 *  The videos come last: pictures, reports and the log go in first, and a
 *  video only when the zip stays small enough to send (the limits are in
 *  AIPlaysAll_TestLog.cpp). report.md says what went in and what did not. One
 *  made with the button stays small enough for a chat and has the picture of
 *  that moment.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TestLog_H
#define PokemonAutomation_AIPlaysAll_TestLog_H

#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
    class Logger;
namespace AIPlaysAll{


struct TestLogRequest{
    //  The debug report as the programs page makes it (it is cleaned of what
    //  is private once more here).
    QString report;
    //  The lines of the log this screen has, oldest first: where the last
    //  save or checkpoint is looked for first (then in the log file).
    QStringList log_lines;
    //  Why the program stopped; empty: no error (the button). Then the zip
    //  stays small enough for a chat.
    QString error;
    //  No error: the program that runs on. Empty: none runs.
    QString running;
    //  No error: what the console shows now (Screenshot.png in the zip).
    QImage screenshot;
    //  And why it is not there, for report.md.
    QString no_screenshot;
    //  Pictures from this time on (ms since the epoch): the start of the run.
    //  0: those of the last two hours.
    qint64 since_msec = 0;
    //  Where ErrorDumps/, Screenshots/ and ErrorReportsLocal/ are. Empty: the
    //  program's own folder (RUNTIME_BASE_PATH()).
    QString base_folder;
    //  The program's log file. Empty: the one of this program (next to it);
    //  "-": none.
    QString log_file;
    //  Where the program's user files are (PokemonGo/ with the pictures and
    //  the day of the phone's bot). Empty: base_folder when that is given,
    //  otherwise the program's own (USER_FILE_PATH()).
    QString user_folder;
    //  Where the zip goes (made when missing).
    QString out_folder;
    //  Folders that go in whole, whatever their time (a crash report:
    //  Debug/Crash-<time>/), each under its own name in the zip.
    QStringList extra_folders;
};

struct TestLogResult{
    QString path;           //  of the zip; empty: it could not be made
    int pictures = 0;       //  how many error pictures are in it
    int videos = 0;         //  how many error videos are in it
    QString last_save;      //  the line of the last save or checkpoint; empty: none
    QString problem;        //  why it could not be made
};

TestLogResult make_test_log(const TestLogRequest& request);

//  The newest line that says where the program last saved, or its last
//  checkpoint: "The last save of this run: ..." first, then "Saved. To go on
//  from this save later: ...", then a line with "checkpoint", then one with
//  "saved". Empty: none.
QString last_save_line(const QStringList& lines);

//  Is this a video (.mp4) that was written to its end? Its index ("moov") is
//  written last, when the video is closed; without it no player opens it. So
//  a video that is still being written, or whose program was ended halfway,
//  has none.
bool is_finished_mp4(const QByteArray& data);

//  For the tests: the names of the files in a zip, and the text of one of
//  them. False when the zip cannot be read.
bool read_zip(const QString& path, QStringList& names, const QString& text_name, QString& text);

//  The test of the videos in the zip (--ui-screenshots): in a folder of its
//  own under `out`.
int check_test_log(const QString& out, Logger& logger);



}
}
#endif
