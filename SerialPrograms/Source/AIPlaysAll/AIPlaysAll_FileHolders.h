/*  AIPlaysAll File Holders
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which program keeps a file in use. An update that could not replace a file
 *  only said that the file "is in use or may not be changed", and left the
 *  user to find out by what.
 *
 *  Windows knows it: its Restart Manager, which installers use to ask for
 *  programs to be closed. It is only asked here; nothing is closed. What holds
 *  a file from inside Windows itself (some virus scanners do) has no process,
 *  and is not found.
 *
 *  Linux and macOS let a file that is in use be replaced, so there the answer
 *  is always "nobody".
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FileHolders_H
#define PokemonAutomation_AIPlaysAll_FileHolders_H

#include <stdint.h>
#include <vector>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct FileHolder{
    uint32_t process = 0;
    QString name;           //  As Windows shows it: "Visual Studio Code".
    QString program;        //  Its file, without the folder: "Code.exe". Can be empty.
    bool service = false;   //  Of Windows or a virus scanner: the user cannot just close it.
};

//  The programs that have one of these files (not folders) open or in use, each
//  once. Empty: nobody, or it could not be found out. "with_this_one": also
//  this process, which is otherwise left out (for the tests). Takes a fraction
//  of a second.
std::vector<FileHolder> programs_using(const QStringList& files, bool with_this_one = false);

//  "Visual Studio Code (Code.exe), Steam (steam.exe)", at most three of them.
QString holder_names(const std::vector<FileHolder>& holders);

//  The same with the number of each process, for a log.
QString holder_log_text(const std::vector<FileHolder>& holders);

//  "C:\AIPlaysAll\a.dll is in use by Visual Studio Code (Code.exe). Close that
//  first, then update again.", in the language of the interface. Empty without
//  holders.
QString in_use_text(const QString& file, const std::vector<FileHolder>& holders);


}
}
#endif
