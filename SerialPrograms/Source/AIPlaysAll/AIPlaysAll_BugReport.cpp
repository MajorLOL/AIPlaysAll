/*  AIPlaysAll Bug Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_BugReport.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const BUG_REPORT_FORM = "https://github.com/MajorLOL/AIPlaysAll/issues/new";


namespace{

//  The longest address sent: GitHub answers "414 URI too long" well before
//  a browser would give up.
constexpr int MAX_URL = 7000;

//  "Build: 0.3.9.8" -> "0.3.9.8" (the first line that starts so).
QString value_of(const QStringList& lines, const QString& key){
    for (const QString& line : lines){
        if (line.startsWith(key)){
            return line.mid(key.size()).trimmed();
        }
    }
    return QString();
}
//  The lines under "## <name>" up to the next blank line or heading.
QStringList block_of(const QStringList& lines, const QString& name){
    QStringList out;
    bool in = false;
    for (const QString& line : lines){
        if (!in){
            in = line.trimmed() == "## " + name;
            continue;
        }
        if (line.trimmed().isEmpty() || line.startsWith("#")){
            break;
        }
        out << line;
    }
    return out;
}
//  The options as kept, under "Options (as kept now):".
QStringList options_of(const QStringList& lines){
    QStringList out;
    bool in = false;
    for (const QString& line : lines){
        if (!in){
            in = line.startsWith("Options (as kept now):");
            continue;
        }
        if (!line.startsWith("  ")){
            break;
        }
        out << line.trimmed();
    }
    return out;
}
//  The choice of the form's "Console" for the console of the installation.
QString console_option(const QString& code){
    if (code == "switch" || code == "sysbot" || code == "switchpi"){
        return "Nintendo Switch";
    }
    if (code == "switch2"){
        return "Nintendo Switch 2";
    }
    if (code == "mobile"){
        return QString::fromUtf8("Android phone (Pok\xC3\xA9mon GO, over USB)");
    }
    return QString();
}
QString cut(const QString& text, int size){
    if (text.size() <= size){
        return text;
    }
    return text.left(std::max(0, size - 1)) + QChar(0x2026);
}

}


QString bug_report_clean(const QString& text){
    static const QRegularExpression windows_path(
        QStringLiteral("(?:(?<![A-Za-z])[A-Za-z]:|\\\\\\\\[^\\\\\\s]+)[\\\\/](?:[^\\\\/\\r\\n\"'<>|*?:]*[\\\\/])*([^\\\\/\\s\"'<>|*?:]*)")
    );
    static const QRegularExpression unix_path(
        QStringLiteral("(?<![\\w.:/])/(?:Users|home|tmp|var|opt|mnt|media)/(?:[^/\\s\"'<>|*?]+/)*([^/\\s\"'<>|*?:]*)")
    );
    static const QRegularExpression discord_id(QStringLiteral("\\b\\d{17,20}\\b"));
    //  The folders first (the account's name goes with them), then the rest.
    QString out = text;
    for (const QRegularExpression* pattern : {&windows_path, &unix_path}){
        QString done;
        qsizetype from = 0;
        QRegularExpressionMatchIterator it = pattern->globalMatch(out);
        while (it.hasNext()){
            const QRegularExpressionMatch match = it.next();
            done += out.mid(from, match.capturedStart() - from);
            const QString name = match.captured(1);
            //  A file keeps its name; a folder (perhaps C:\Users\<name>) does not.
            done += name.contains('.') ? name : QString("<folder>");
            from = match.capturedEnd();
        }
        done += out.mid(from);
        out = done;
    }
    out = scrub_private_text(out);
    out.replace(discord_id, "<id>");
    return out;
}

QString bug_report_title(const BugReportInput& input){
    const QStringList lines = input.report.split('\n');
    QString program = value_of(lines, "Program: ");
    program.remove(QRegularExpression(QStringLiteral("\\s*\\[[^\\]]*\\]$")));
    if (program == "none"){
        program.clear();
    }
    QString error = input.error.simplified();
    if (error.isEmpty()){
        error = "stopped with an error";
    }
    return cut(bug_report_clean("[Bug] " + (program.isEmpty() ? QString() : program + ": ") + error), 120);
}

QString bug_report_url(const BugReportInput& input){
    const QStringList lines = input.report.split('\n');
    const QString build = value_of(lines, "Build: ");
    const QString game = value_of(lines, "Game: ");
    QString program = value_of(lines, "Program: ");
    program.remove(QRegularExpression(QStringLiteral("\\s*\\[[^\\]]*\\]$")));
    if (program == "none"){
        program.clear();
    }
    const QString installation = value_of(lines, "Installation: ");
    const qsizetype at = installation.indexOf("console ");
    const QString console = at < 0 ? QString() : console_option(installation.mid(at + 8).trimmed());

    //  The board and the card.
    QStringList hardware;
    const QString board = value_of(lines, "Board: ");
    if (!board.isEmpty()){
        hardware << board;
    }
    const QString card = value_of(lines, "Capture card: ");
    const QString video = value_of(lines, "Video: ");
    if (!card.isEmpty()){
        hardware << card;
    }else if (!video.isEmpty()){
        hardware << video;
    }

    //  What was done: the program, its options, the runs.
    QStringList did;
    did << "1. Picked " + (game.isEmpty() ? QString("the game") : game) + ", " + (program.isEmpty() ? QString("a program") : program);
    const QStringList options = options_of(lines);
    if (!options.isEmpty()){
        did << "2. With these options:";
        for (const QString& option : options){
            did << "   - " + option;
        }
        did << "3. Pressed Start";
    }else{
        did << "2. Pressed Start";
    }
    const QStringList runs = block_of(lines, "Runs");
    if (!runs.isEmpty()){
        did << "" << "Runs:";
        for (const QString& run : runs){
            did << "- " + run.trimmed();
        }
    }
    if (!input.last_save.isEmpty()){
        did << "" << "Last save: " + input.last_save.trimmed();
    }
    did << "" << "(Filled in by AIPlaysAll. Add what you did by hand, if anything.)";

    //  What was seen.
    QStringList saw;
    saw << "The program stopped with an error:";
    saw << "> " + (input.error.isEmpty() ? QString("(no text)") : input.error.simplified());
    saw << "";
    saw << "Expected: it goes on without stopping.";

    //  The debug report: the zip, and what is short enough for the address.
    QStringList debug;
    debug << (input.zip_name.isEmpty()
        ? QString("The test log zip is in the folder Debug of AIPlaysAll: drag it in here.")
        : "The test log `" + input.zip_name + "` (debug report, error pictures and video, end of the log) is on the clipboard: "
          "press Ctrl+V here, or drag it in from the folder that opened.");
    debug << "";
    for (const QString& key : {QString("Build: "), QString("System: "), QString("Language: "), QString("Installation: ")}){
        const QString value = value_of(lines, key);
        if (!value.isEmpty()){
            debug << key + value;
        }
    }
    const QStringList hw = block_of(lines, "Hardware");
    if (!hw.isEmpty()){
        debug << "" << "Hardware:";
        debug << hw;
    }

    //  Put together, the long fields cut until it fits.
    const auto make = [&](int did_size, int debug_size){
        //  Every value percent-encoded whole: a "+" or "&" in an error must
        //  not turn into a space or a new field.
        QStringList query;
        const auto add = [&](const char* key, const QString& value){
            query << QString::fromLatin1(key) + "=" + QString::fromLatin1(QUrl::toPercentEncoding(value));
        };
        add("template", "bug_report.yml");
        add("title", bug_report_title(input));
        if (!build.isEmpty()){
            add("build", bug_report_clean(build));
        }
        QString chosen = game;
        if (!program.isEmpty()){
            chosen += (chosen.isEmpty() ? QString() : ", ") + program;
        }
        if (!chosen.isEmpty()){
            add("program", cut(bug_report_clean(chosen), 200));
        }
        if (!console.isEmpty()){
            add("console", console);
        }
        if (!hardware.isEmpty()){
            add("hardware", cut(bug_report_clean(hardware.join(", ")), 200));
        }
        add("did", cut(bug_report_clean(did.join("\n")), did_size));
        add("saw", cut(bug_report_clean(saw.join("\n")), 600));
        add("debug_report", cut(bug_report_clean(debug.join("\n")), debug_size));
        return QString::fromLatin1(BUG_REPORT_FORM) + "?" + query.join("&");
    };
    int did_size = 2500;
    int debug_size = 2000;
    QString url = make(did_size, debug_size);
    while (url.size() > MAX_URL && (did_size > 200 || debug_size > 300)){
        did_size = std::max(200, did_size * 3 / 4);
        debug_size = std::max(300, debug_size * 3 / 4);
        url = make(did_size, debug_size);
    }
    return url;
}



}
}
