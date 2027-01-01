/*  AIPlaysAll Pokemon GO Lineups Check (the known Pokémon of Team GO Rocket, held to line-ups and Pokémon of our own)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  run_lineup_checks() of AIPlaysAll_PokemonGoLineups.h: the file of the line-ups, who is on the screen, the file that is kept, your own Pokémon and the
 *  choice.  The line-ups and the Pokémon here are made up for the check; nothing is downloaded.
 *
 */

#include <cmath>
#include <functional>
#include <stdexcept>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoLineups.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Lineups{

namespace{

//  A line-up as the file has it.
QJsonObject line_up(const QString& name, const QString& type, const QStringList& first, const QStringList& second, const QStringList& third){
    const auto place = [](const QStringList& names){
        QJsonArray out;
        for (const QString& one : names){
            out.append(QJsonObject{{"name", one}, {"types", QJsonArray{"any"}}, {"isEncounter", false}});
        }
        return out;
    };
    return QJsonObject{{"name", name}, {"title", "Team GO Rocket"}, {"type", type}, {"firstPokemon", place(first)}, {"secondPokemon", place(second)},
        {"thirdPokemon", place(third)}};
}

//  One Pokémon of a scan: its CP goes with its level and IVs.
QJsonObject scanned(const QString& species, double level, const QStringList& charged = {}){
    Battle::MonSpec spec;
    spec.species = species;
    spec.level = level;
    spec.ivs = std::vector<int>{15, 15, 15};
    Battle::Mon mon;
    const int cp = Battle::make_mon(spec, mon) ? mon.cp : 0;
    QJsonObject out{{"species", species}, {"cp", cp}, {"level", level}, {"ivs", QJsonArray{15, 15, 15}}};
    if (!charged.isEmpty()){
        out["moves"] = QJsonObject{{"charged", QJsonArray::fromStringList(charged)}};
    }
    return out;
}

//  A screen with these lines, one under the other.
Nav::Lines screen_of(const QStringList& texts){
    Nav::Lines out;
    int y = 1300;
    for (const QString& text : texts){
        out.push_back(Nav::Line{text, 400, y, {}});
        y += 60;
    }
    return out;
}

}   //  namespace


int run_lineup_checks(QStringList& report){
    int failed = 0;
    int done = 0;
    const auto check = [&](bool good, const QString& what){
        done++;
        if (!good){
            report << "FAILED: the line-ups of Team GO Rocket: " + what;
            failed++;
        }
    };
    QString error;
    if (!Battle::data_loaded() && !Battle::load_data(Battle::BUILT_IN_DATA, error)){
        report << "FAILED: the line-ups of Team GO Rocket: the data of the battles could not be loaded (" + error + ")";
        return 1;
    }

    //  ---- the file
    const QJsonArray file{
        line_up("Giovanni", "", {"Persian"}, {"Kangaskhan", "Nidoking", "Rhyperior"}, {"Mewtwo"}),
        line_up("Cliff", "", {"Larvitar"}, {"Gallade", "Tyranitar"}, {"Salamence"}),
        line_up("Fire-type Female Grunt", "fire", {"Vulpix (Alolan)", "Growlithe"}, {"Arcanine"}, {"Charizard", "Typhlosion"}),
        line_up("Water-type Male Grunt", "Water", {"Magikarp"}, {"Magikarp"}, {"Gyarados"}),
        line_up("Water-type Female Grunt", "water", {"Psyduck", "Poliwag"}, {"Golduck"}, {"Poliwrath"}),
        line_up("Male Grunt", "", {"Bulbasaur", "Squirtle"}, {"Ivysaur"}, {"Venusaur"}),
        line_up("Female Grunt", "", {"Snorlax"}, {"Snorlax"}, {"Snorlax"}),
        line_up("Decoy Female Grunt", "", {"Rattata"}, {"Rattata"}, {"Raticate"}),
        line_up("Ice-type Male Grunt", "ice", {"Swinub"}, {}, {"Mamoswine"}),
        line_up("Rock-type Male Grunt", "rock", {"Geodude"}, {"A Pokémon of next year"}, {"Golem"}),
    };
    const QByteArray json = QJsonDocument(file).toJson(QJsonDocument::Compact);
    const std::vector<Lineup> all = parse(json, &error);
    check(all.size() == 8 && error.isEmpty(), QString("%1 of the 8 whole ones are read (%2)").arg(all.size()).arg(error));
    const auto names = [&](const QString& name){
        QStringList out;
        for (const Lineup& one : of(name, all)){
            out << one.name;
        }
        return out;
    };
    check(names("fire") == QStringList{"Fire-type Female Grunt"} && names("water").size() == 2, "a Grunt by its type, and both water ones");
    check(names("any") == QStringList{"Male Grunt", "Female Grunt"} && names("decoy") == QStringList{"Decoy Female Grunt"}, "the Grunts without a type");
    check(names("cliff") == QStringList{"Cliff"} && names("giovanni") == QStringList{"Giovanni"}, "a leader and Giovanni by their name");
    check(names("").isEmpty() && names("bug").isEmpty() && names("arlo").isEmpty(), "nothing for one that is not in the file");
    if (names("fire").size() == 1){
        const Lineup fire = of("fire", all).front();
        check(fire.places[0].size() == 2 && fire.places[1].size() == 1 && fire.places[2].size() == 2 && fire.places[0][0].contains("alola", Qt::CaseInsensitive),
            "the Pokémon of each place, an Alolan one too: " + fire.places[0].join("/"));
    }
    for (const char* bad : {"", "<html>", "{}", "[]", "[1, {}]"}){
        error.clear();
        check(parse(bad, &error).empty() && !error.isEmpty(), QString("'%1' is no list of line-ups").arg(bad));
    }

    //  ---- who is it
    const QStringList plate{"GRUNT", "TEAM GO ROCKET"};
    const auto is = [&](const QStringList& lines, const QString& expected){
        const QString got = who(screen_of(lines));
        check(got == expected, QString("'%1' is said by '%2', not by '%3'").arg(lines.join(" / "), expected, got));
    };
    is(plate + QStringList{"Coiled and ready to strike!"}, "poison");
    is(plate + QStringList{"COILED AND READY TO", "STRIKE!"}, "poison");
    is(plate + QStringList{"Coi1ed and ready t0 strike"}, "poison");
    is(plate + QStringList{"Get ready to be shocked!"}, "electric");
    is(plate + QStringList{"Get ready to be defeated!"}, "any");
    is(plate + QStringList{"Go, my super bug Pokémon!"}, "bug");
    is(plate + QStringList{"Wherever there is light, there", "is also shadow."}, "dark");
    is(plate + QStringList{"Are you scared of psychics", "that use unseen", "power?"}, "psychic");
    is(plate + QStringList{"Ke…ke…ke…ke…ke…ke!"}, "ghost");
    is(plate + QStringList{"Let's rock and roll!"}, "rock");
    is(plate + QStringList{"These waters are treacherous!"}, "water");
    is(plate + QStringList{"Winning is for winners."}, "any");
    is(plate + QStringList{"Fooled ya, twerp."}, "decoy");
    is(plate, "");
    is(plate + QStringList{"Don't interfere with Team GO Rocket!"}, "");
    is({"CLIFF", "TEAM GO ROCKET LEADER"}, "cliff");
    is({"Giovanni", "Team GO Rocket Boss"}, "giovanni");
    is({"SIERRA", "WATCHES"}, "");                      //  (a name without Team GO Rocket: a trainer or a friend)
    is({}, "");
    //  The name plate of a leader (a real phone, 28 December 2026).  On the whole screen the reader can lose the name over the clothes of a leader: LEADER FA.
    const QString team_go = "TEAM GO ROCKET LEADER";
    const QString no_quote = "A line that nobody knows";
    is({"Leader Arlo", "Team GO Rocket Leader", "I never lose."}, "arlo");
    is({"Leader Sierra", "Team GO Rocket Leader", "I envy you—you get to battle me!"}, "sierra");
    for (const char* name : {"cliff", "arlo", "sierra"}){
        const QString upper = QString(name).toUpper();
        is({"LEADER " + upper, team_go, no_quote}, name);
        is({"LEADER." + upper, team_go, no_quote}, name);
        is({"LEADER" + upper, team_go, no_quote}, name);
        is({"= LEADER " + upper + " |", team_go, no_quote}, name);
        is({upper, team_go, no_quote}, name);
        for (qsizetype i = 0; i < upper.size(); i++){   //  one letter is read wrong, or not at all
            QString wrong = upper;
            wrong[i] = QChar('Q');
            is({"LEADER " + wrong, team_go, no_quote}, name);
            is({"LEADER." + wrong, team_go, no_quote}, name);
            is({wrong, team_go, no_quote}, name);
            is({"LEADER " + QString(upper).remove(i, 1), team_go, no_quote}, name);
        }
    }
    is({"LEADER CL1FF", team_go, no_quote}, "cliff");
    is({"IEADER ARIO", team_go, no_quote}, "arlo");
    is({"LEADER SI ERRA", team_go, no_quote}, "sierra");
    is({"Giovanni", "TEAM GO ROCKET BOSS", no_quote}, "giovanni");
    is({"GIOVANN1", "TEAM GO ROCKET BOSS", no_quote}, "giovanni");
    is({"LEADER FA", team_go, no_quote}, "");
    is({team_go, no_quote}, "");
    is({"LEADER", team_go, no_quote}, "");
    is({"LEADER OF THE PACK", team_go}, "");
    //  Their lines, when the name is not read.
    is({"LEADER FA", team_go, "| ENVY YOU—YOU GET TO BATTLE", "ME!"}, "sierra");
    is({"LEADER", team_go, "MY STRENGTH COMES FROM MY LOYALTY TO", "TEAM GO ROCKET."}, "cliff");
    is({team_go, "I never lose."}, "arlo");
    is({"TEAM GO ROCKET BOSS", "I will not tolerate your interference."}, "giovanni");
    //  A Grunt at a PokéStop that is called like a leader, and names that only look like one.
    is(QStringList{"Arlo"} + plate + QStringList{"Coiled and ready to strike!"}, "poison");
    is(QStringList{"Sierra"} + plate + QStringList{no_quote}, "");
    is(QStringList{"CLIFFS"} + plate, "");
    is(QStringList{"Cliff Walk", "The Sierra Club"} + QStringList{"TEAM GO ROCKET", no_quote}, "");
    check(title("poison") == "the poison Grunt" && title("cliff") == "Cliff" && title("any") == "a Grunt without a type", "the names for the log");

    //  ---- the file that is kept
    {
        QTemporaryDir folder;
        int asked = 0;
        bool works = true;
        QByteArray gives = json;
        QStringList told;
        const auto fetch = [&](const QString& url){
            asked++;
            check(url == SOURCE_URL, "the address of the file");
            if (!works){
                throw std::runtime_error("no network");
            }
            return gives;
        };
        const auto log = [&](const QString& line){ told << line; };
        const double t0 = 1.8e9;
        Book book(fetch, folder.path(), log);
        check(book.lineups(t0).size() == 8 && book.lineups(t0 + 60).size() == 8 && asked == 1, "downloaded once");
        check(told.size() == 1 && told[0].endsWith("are read: 8"), "one line in the log: " + told.join(" | "));
        Book again(fetch, folder.path(), log);
        check(again.lineups(t0 + 3600).size() == 8 && asked == 1, "the next start reads the file that was kept");
        works = false;
        check(again.lineups(t0 + REFRESH_EVERY + 1).size() == 8 && asked == 2 && told.last().contains("those of the last time are used"), "no network: the old ones");
        check(again.lineups(t0 + REFRESH_EVERY + 60).size() == 8 && asked == 2, "... and not asked again at once");
        works = true;
        gives = "<html>";
        check(again.lineups(t0 + REFRESH_EVERY + RETRY_AFTER + 2).size() == 8 && asked == 3, "a page that is no list of line-ups: the old ones");
        gives = json;
        check(again.lineups(t0 + REFRESH_EVERY + 2 * RETRY_AFTER + 3).size() == 8 && asked == 4 && told.last().endsWith("are read: 8"), "... until it is there again");
        works = false;
        Book empty(fetch, QString(), log);
        check(empty.lineups(t0).empty() && told.last().contains("the recommended party is used"), "never read: none");
        Book none({}, QString(), {});
        check(none.lineups(t0).empty(), "without a network: none");
    }

    //  ---- your own Pokémon
    QJsonArray mons{
        scanned("metagross", 40), scanned("zamazenta_hero", 40), scanned("rillaboom", 40), scanned("dragonite", 40), scanned("kyogre", 30),
        scanned("swampert", 30), scanned("rhyperior", 30), scanned("machamp", 30), scanned("magikarp", 40), scanned("pidgey", 40),
    };
    QJsonObject wrong = scanned("groudon", 40);
    wrong["cp"] = 9000;                                 //  (misread)
    mons.append(wrong);
    mons.append(QJsonObject{{"species", "kyogre"}, {"cp", 3000}});      //  (no level)
    mons.append(QJsonObject{{"species", "nobody knows"}, {"cp", 3000}, {"level", 30}, {"ivs", QJsonArray{1, 2, 3}}});
    const std::vector<Own> own = own_from(QJsonObject{{"mons", mons}});
    check(own.size() == 10, QString("%1 of the 10 Pokémon that were read well are used").arg(own.size()));
    {   //  28 December 2026: the CP is one that it can have, and does not go with its HP.  One that the list has not got any more, and one without HP.
        QJsonObject misread = scanned("groudon", 40);
        misread["how"] = "name, HP does not fit";
        QJsonObject gone = scanned("groudon", 40);
        gone["gone"] = "2026-12-28 05:00";
        QJsonObject away = scanned("groudon", 40);
        away["away"] = "2026-12-29 07:40";
        QJsonObject fine = scanned("groudon", 40);
        fine["how"] = "name";
        check(own_from(QJsonObject{{"mons", QJsonArray{misread, gone, away, fine}}}).size() == 1, "one that was misread, is gone or cannot fight is chosen for the party");
    }
    const auto cp_of = [&](const QString& name){
        for (const Own& one : own){
            if (one.name == name){
                return one.cp;
            }
        }
        return 0;
    };
    const auto party_of = [&](const QStringList& three){
        Party out;
        for (size_t i = 0; i < 3; i++){
            out[i] = Member{cp_of(three[(qsizetype)i]), three[(qsizetype)i].toUpper(), 1.0};
        }
        return out;
    };
    {
        const std::vector<Own> moves = own_from(QJsonObject{{"mons", QJsonArray{scanned("swampert", 30, {"HYDRO_CANNON"}), scanned("swampert", 30)}}});
        check(moves.size() == 2 && moves[0].charged == QStringList{"HYDRO_CANNON"} && moves[1].charged.size() > 1 && moves[0].fast == moves[1].fast,
            "the moves that were read, else all that it can have");
    }

    //  ---- the choice
    const QStringList strongest{"Metagross", "Zamazenta", "Rillaboom"};
    check(cp_of("Metagross") > 0 && cp_of("Zamazenta") > 0 && cp_of("Rillaboom") > 0, "the three of the party are in the scan");
    const Party now = party_of(strongest);
    const auto taken = [](const std::optional<Choice>& choice){
        QStringList out;
        if (choice.has_value()){
            for (const auto& one : choice->party){
                out << one.first;
            }
        }
        return out;
    };
    const std::optional<Choice> fire = choose(of("fire", all), own, now);
    check(fire.has_value() && fire->score > fire->now, "against fire there is a better party than the one with grass and steel");
    if (fire.has_value()){
        const QStringList got = taken(fire);
        check(!got.contains("Rillaboom") && (got.contains("Kyogre") || got.contains("Swampert") || got.contains("Rhyperior")), "against fire: " + got.join(", "));
        std::set<QString> kinds(got.begin(), got.end());
        check(kinds.size() == 3, "no two of a kind: " + got.join(", "));
        for (size_t i = 0; i < 3; i++){
            check(cp_of(got[(qsizetype)i]) == fire->party[i].second, "the CP of " + got[(qsizetype)i]);
            for (size_t k = 0; k < 3; k++){
                check(i == k || got[(qsizetype)i] != strongest[(qsizetype)k], "one that stays keeps its place: " + got.join(", "));
            }
        }
        //  The same question with that party on the screen: nothing to change any more.
        check(!choose(of("fire", all), own, party_of(got)).has_value(), "the best party is left as it is");
        //  One of them is not there any more: another one in its place.
        const auto new_one = std::find_if(fire->party.begin(), fire->party.end(), [&](const auto& one){ return !strongest.contains(one.first); });
        if (new_one != fire->party.end()){
            const QStringList without = taken(choose(of("fire", all), own, now, {*new_one}));
            check(!without.isEmpty() && !without.contains(new_one->first), new_one->first + " is left out: " + without.join(", "));
        }
    }
    //  A leader.  With him at his full strength only, no party won from him on paper, so none was better than the one on the screen (28 December 2026).
    const std::optional<Choice> cliff = choose(of("cliff", all), own, now);
    check(cliff.has_value() && cliff->wins > cliff->wins_now, "against a leader there is a better party than the one with grass and steel");
    if (cliff.has_value()){
        const QStringList got = taken(cliff);
        check(got.size() == 3 && !got.contains("Rillaboom") && got.contains("Kyogre") && got.contains("Dragonite"), "against a leader with dragons: " + got.join(", "));
    }
    //  The party on the screen when its names are not read, and when it is not in the scan at all.
    Party unread = now;
    for (Member& one : unread){
        one.name.clear();
    }
    check(taken(choose(of("fire", all), own, unread)) == taken(fire), "the same choice when only the CP of the party is read");
    Party unknown;
    for (size_t i = 0; i < 3; i++){
        unknown[i] = Member{777 + (int)i, "", 1.0};
    }
    check(choose(of("fire", all), own, unknown).has_value(), "a party that is not in the scan is changed when there is a better one");
    //  A Pokémon of the party without HP is worth nothing.
    {
        Party hurt = party_of(QStringList{"Kyogre", "Rhyperior", "Swampert"});
        const std::optional<Choice> healthy = choose(of("fire", all), own, hurt);
        hurt[0].health = hurt[1].health = hurt[2].health = 0.0;
        const std::optional<Choice> better = choose(of("fire", all), own, hurt);
        check(!healthy.has_value() && better.has_value() && better->now < 0.01, "a party without HP is changed");
    }
    //  Nothing to choose from.
    check(!choose({}, own, now).has_value(), "no line-up: no choice");
    check(!choose(of("fire", all), {}, now).has_value(), "no scan: no choice");
    check(!choose(of("fire", all), std::vector<Own>(own.begin(), own.begin() + 2), now).has_value(), "two Pokémon: no choice");
    report << QString("the line-ups of Team GO Rocket: %1 checks, %2 went wrong").arg(done).arg(failed);
    return failed;
}


}
}
}
}
