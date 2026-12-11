/*  AIPlaysAll Testers
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The list of the testers, for the window "About". It comes from
 *  docs/TESTERS.md, which the build carries as ":/aiplaysall/testers.md"
 *  (Resources/aiplaysall.qrc), so that the list has one place: a name added
 *  there is in About in the next build, and in its release notes
 *  (.github/scripts/release_notes.py).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Testers_H
#define PokemonAutomation_AIPlaysAll_Testers_H

#include <vector>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct Tester{
    QString name;   //  The name they use in public.
    QString what;   //  What they tested, in English; may be empty.
};

//  The testers in a text of the form of docs/TESTERS.md: the lines
//  "- **name**: what" under the heading "## The list", in their order.
//  Other lines, and lines under other headings, are left out.
std::vector<Tester> parse_testers(const QString& markdown);

//  The testers of this build (from the resource), empty when it is missing.
std::vector<Tester> build_testers();

//  The checks of parse_testers() and of the list in this build, for the
//  program's own checks (AIPlaysAll_Checkup.cpp). Returns the number of
//  failed checks; "report" gets a line for each.
int testers_tests(QStringList& report);



}
}
#endif
