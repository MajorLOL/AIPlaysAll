/*  AIPlaysAll Testers
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QFile>
#include <QRegularExpression>
#include "AIPlaysAll_Testers.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  The lines "- **name**: what" under the heading "section".
std::vector<Tester> parse_names(const QString& markdown, const QString& section){
    static const QRegularExpression HEADING(QStringLiteral("^#{1,6}\\s*(.*?)\\s*$"));
    static const QRegularExpression LINE(QStringLiteral("^\\s*[-*]\\s+\\*\\*(.+?)\\*\\*\\s*(?::\\s*(.*?))?\\s*$"));
    std::vector<Tester> testers;
    bool inside = false;
    bool in_comment = false;
    const QStringList lines = QString(markdown).remove('\r').split('\n');
    for (const QString& line : lines){
        //  A comment of the maintainers ("<!-- ... -->") may show the form
        //  of a line: it is not a tester.
        if (in_comment){
            if (line.contains("-->")){
                in_comment = false;
            }
            continue;
        }
        if (line.trimmed().startsWith("<!--")){
            in_comment = !line.contains("-->");
            continue;
        }
        QRegularExpressionMatch heading = HEADING.match(line);
        if (heading.hasMatch()){
            inside = heading.captured(1).compare(section, Qt::CaseInsensitive) == 0;
            continue;
        }
        if (!inside){
            continue;
        }
        QRegularExpressionMatch match = LINE.match(line);
        if (!match.hasMatch()){
            continue;
        }
        Tester tester{match.captured(1).trimmed(), match.captured(2).trimmed()};
        if (tester.what.endsWith('.')){
            tester.what.chop(1);
        }
        if (!tester.name.isEmpty()){
            testers.push_back(std::move(tester));
        }
    }
    return testers;
}

QString read_resource(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

}


std::vector<Tester> parse_testers(const QString& markdown){
    return parse_names(markdown, QStringLiteral("The list"));
}
std::vector<Tester> build_testers(){
    return parse_testers(read_resource(QStringLiteral(":/aiplaysall/testers.md")));
}

std::vector<Tester> parse_credits(const QString& markdown){
    return parse_names(markdown, QStringLiteral("Code and data from other projects"));
}
std::vector<Tester> build_credits(){
    return parse_credits(read_resource(QStringLiteral(":/aiplaysall/credits.md")));
}

int testers_tests(QStringList& report){
    int failed = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failed++;
            report += "Testers: " + what;
        }
    };

    const QString sample = QStringLiteral(
        "# Testers\r\n"
        "- **Not a tester**: above the list\r\n"
        "## The list\r\n"
        "<!-- The form: \r\n"
        "- **name**: what they tested -->\r\n"
        "- **first**: a game on a console.\r\n"
        "* **second**\r\n"
        "- not a tester\r\n"
        "## How to get on it\r\n"
        "- **Not a tester either**: below the list\r\n"
    );
    std::vector<Tester> testers = parse_testers(sample);
    check(testers.size() == 2, QString("the sample has 2 testers, not %1").arg(testers.size()));
    if (testers.size() == 2){
        check(testers[0].name == "first" && testers[0].what == "a game on a console",
            "the first tester of the sample is \"" + testers[0].name + "\": \"" + testers[0].what + "\"");
        check(testers[1].name == "second" && testers[1].what.isEmpty(),
            "the second tester of the sample is \"" + testers[1].name + "\": \"" + testers[1].what + "\"");
    }
    check(parse_testers(QString()).empty(), "an empty text has testers");

    //  The list in this build: there, and without a name twice.
    const std::vector<Tester> built = build_testers();
    check(!built.empty(), "the list of this build (docs/TESTERS.md) is missing or has no tester");
    QStringList names;
    for (const Tester& tester : built){
        check(!names.contains(tester.name, Qt::CaseInsensitive), "\"" + tester.name + "\" is on the list twice");
        names += tester.name;
    }

    //  The credits in this build: there, each with what it is, none twice.
    const std::vector<Tester> credits = build_credits();
    check(!credits.empty(), "the credits of this build (CREDITS.md) are missing or name nobody");
    names.clear();
    for (const Tester& credit : credits){
        check(!credit.what.isEmpty(), "the credit of \"" + credit.name + "\" does not say what for");
        check(!names.contains(credit.name, Qt::CaseInsensitive), "\"" + credit.name + "\" is in the credits twice");
        names += credit.name;
    }
    return failed;
}



}
}
