/*  AIPlaysAll Bug Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Report on GitHub" on the error card of the programs page: a bug report
 *  for the repository that a tester does not have to type.
 *
 *  How (and why this way): the program opens the issue form of the
 *  repository (.github/ISSUE_TEMPLATE/bug_report.yml) in the browser, with
 *  its fields filled in through the address (a field's id is a query
 *  parameter: build, program, console, hardware, what was done, what was
 *  seen, a summary of the debug report). The test log zip of the run
 *  (AIPlaysAll_TestLog.h) is put on the clipboard as a file and shown in
 *  Explorer: Ctrl+V (or a drag) in the field "Debug report" adds it, and the
 *  tester presses Submit with their own GitHub account.
 *
 *  The program holds no token of its own: GitHub's REST API cannot attach a
 *  file to an issue anyway, and a token in a program that anyone can download
 *  can be read out of it and used to write anything to the repository. With
 *  the browser nothing leaves the computer until the tester has seen it.
 *
 *  What goes in the address is cleaned of what is private: the name of the
 *  Windows account, folders (a path becomes its file name), keys, tokens,
 *  e-mail addresses and Discord ids (AIPlaysAll_Scrub.h and below).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_BugReport_H
#define PokemonAutomation_AIPlaysAll_BugReport_H

#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The issue form of the repository.
extern const char* const BUG_REPORT_FORM;

struct BugReportInput{
    //  The debug report ("Copy for Claude"): build, program, devices,
    //  hardware and runs are read from it.
    QString report;
    //  Why the program stopped.
    QString error;
    //  The line of the last save or checkpoint (TestLogResult::last_save).
    QString last_save;
    //  The file name of the test log zip (no folder).
    QString zip_name;
};

//  "[Bug] AutoStory: Unable to detect the overworld."
QString bug_report_title(const BugReportInput& input);

//  The address of the issue form, filled in. At most about 7,000 characters
//  (GitHub turns longer addresses away): the long fields are cut first.
QString bug_report_url(const BugReportInput& input);

//  The text with what is private taken out (scrub_private_text()), and also
//  every folder: a path keeps only its file name, a Discord id is "<id>".
QString bug_report_clean(const QString& text);



}
}
#endif
