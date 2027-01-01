/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the story, step by step
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdlib>
#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonOrreStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//
//  To write the story with
//

namespace OrreStorySpec{

namespace{

OrreStoryStep step_of(OrreDo what, std::string label, Room room, Text hint, OrreMore more){
    OrreStoryStep step;
    step.what = what;
    step.label = std::move(label);
    step.room = room;
    step.hint = hint;
    step.words = std::move(more.words);
    step.answers = std::move(more.answers);
    step.comes = more.comes;
    step.snag = std::move(more.snag);
    step.ball = std::move(more.ball);
    step.may_lose = more.may_lose;
    step.optional = more.optional;
    step.unsure = more.unsure;
    return step;
}

}   //  namespace

OrreStoryStep new_game(Text label, Text hint, OrreMore more){
    return step_of(OrreDo::NEW_GAME, label, "", hint, std::move(more));
}
OrreStoryStep go(Room room, Room to, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::GO, "To " + orre_room_name(to), room, hint, std::move(more));
    step.to = to;
    return step;
}
OrreStoryStep travel(Room room, Text to, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::TRAVEL, std::string("Over the map to ") + to, room, hint, std::move(more));
    step.to = to;
    return step;
}
OrreStoryStep talk(Room room, Text who, Text label, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::TALK, label, room, hint, std::move(more));
    step.who = who;
    return step;
}
OrreStoryStep use(Room room, Text who, Text label, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::USE, label, room, hint, std::move(more));
    step.who = who;
    return step;
}
OrreStoryStep step_on(Room room, Text label, Text hint, OrreMore more){
    return step_of(OrreDo::STEP_ON, label, room, hint, std::move(more));
}
OrreStoryStep watch(Room room, Text label, Text hint, OrreMore more){
    return step_of(OrreDo::WATCH, label, room, hint, std::move(more));
}
OrreStoryStep ends_in(Room room, Room to, Text label, Text hint, OrreMore more){
    OrreStoryStep step = watch(room, label, hint, std::move(more));
    step.to = to;
    return step;
}
OrreStoryStep battle(Room room, Text who, Text label, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::BATTLE, label, room, hint, std::move(more));
    step.who = who;
    return step;
}
OrreStoryStep heal(Room room, Text hint, OrreMore more){
    return step_of(OrreDo::HEAL, "Heal the party", room, hint, std::move(more));
}
OrreStoryStep save(Room room, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::SAVE, "Save", room, hint, std::move(more));
    step.who = "PC";
    return step;
}
OrreStoryStep buy(
    Room room, Text who, Text label, Text hint,
    std::vector<std::pair<std::string, int>> items, OrreMore more
){
    OrreStoryStep step = step_of(OrreDo::BUY, label, room, hint, std::move(more));
    step.who = who;
    step.items = std::move(items);
    return step;
}
OrreStoryStep puzzle(Room room, Text label, Text hint, Text moves, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::PUZZLE, label, room, hint, std::move(more));
    step.moves = moves;
    return step;
}
OrreStoryStep train(Room room, int level, Text hint, OrreMore more){
    OrreStoryStep step = step_of(OrreDo::TRAIN, "Train to level " + std::to_string(level), room, hint, std::move(more));
    step.level = level;
    return step;
}
OrreStoryStep by_hand(Room room, Text label, Text hint, OrreMore more){
    return step_of(OrreDo::BY_HAND, label, room, hint, std::move(more));
}

}


//
//  The story
//

std::vector<const OrreStorySegment*> OrreStory::segments() const{
    std::vector<const OrreStorySegment*> ret;
    for (const OrreStoryChapter& chapter : chapters){
        for (const OrreStorySegment& segment : chapter.segments){
            ret.emplace_back(&segment);
        }
    }
    return ret;
}

const OrreStory& orre_story(OrreGame game){
    static const OrreStory COLOSSEUM = make_colosseum_story();
    static const OrreStory XD = make_xd_story();
    return game == OrreGame::XD ? XD : COLOSSEUM;
}

std::string orre_room_name(const std::string& room){
    static const std::map<std::string, std::string> AREAS{
        {"M1", "Phenac City"}, {"M2", "Pyrite Town"}, {"M3", "Agate Village"}, {"M4", "The Under"},
        {"M5", "Pok\xC3\xA9mon HQ Lab"}, {"M6", "Gateon Port"},
        {"S1", "Outskirt Stand"}, {"S2", "Snagem Hideout"}, {"S3", "Dr. Kaminko's house"},
        {"D1", "Cipher Lab"}, {"D2", "Mt. Battle"}, {"D3", "S.S. Libra"}, {"D4", "Realgam Tower"},
        {"D5", "Cipher Key Lair"}, {"D6", "Citadark Isle"},
        {"esaba", "Pok\xC3\xA9 Spot"},
    };
    static const std::map<std::string, std::string> PLACES{
        {"apart", "living quarters"}, {"bridge", "bridge"}, {"building", "big building"}, {"cabine", "cabin"},
        {"casino", "arena"}, {"cave", "cave"}, {"deck", "deck"}, {"dome", "dome"}, {"earth", "arena"},
        {"enter", "colosseum"}, {"factory", "factory"}, {"foot", "foot of the mountain"}, {"fort", "fortress"},
        {"garage", "garage"}, {"guild", "hideout in the town"}, {"gym", "Pre Gym"}, {"hat", "roof"},
        {"hotel", "hotel"}, {"houseA", "house A"}, {"houseB", "house B"}, {"houseC", "house C"},
        {"junk", "parts shop"}, {"labo", "lab"}, {"pc", "Pok\xC3\xA9mon Center"}, {"police", "police station"},
        {"ship", "ship"}, {"shop", "shop"}, {"shrine", "shrine"}, {"stadium", "stadium"}, {"subway", "tunnel"},
        {"top", "top"}, {"tower", "tower"}, {"train", "train"}, {"valley", "bridges and platforms"},
        {"water", "arena"}, {"windmill", "windmill"},
        {"A", "the rock"}, {"B", "the oasis"}, {"C", "the cave"},
    };

    std::vector<std::string> parts;
    std::istringstream stream(room);
    for (std::string part; std::getline(stream, part, '_');){
        parts.emplace_back(std::move(part));
    }
    const auto area = parts.empty() ? AREAS.end() : AREAS.find(parts[0]);
    if (area == AREAS.end()){
        return room;
    }

    std::string place;
    std::string floor;
    std::string number;
    for (size_t c = 1; c < parts.size(); c++){
        const std::string& part = parts[c];
        const auto known = PLACES.find(part);
        if (known != PLACES.end()){
            //  "ship_bridge": the second one says more.
            place = known->second;
        }else if (part.size() == 2 && part[1] == 'F' && std::isdigit((unsigned char)part[0])){
            floor = std::string("floor ") + part[0];
        }else if (part.size() >= 2 && part[0] == 'B' && std::isdigit((unsigned char)part[1])){
            floor = std::string("basement ") + part[1];
        }else if (std::all_of(part.begin(), part.end(), [](unsigned char ch){ return std::isdigit(ch); })){
            number = part;
        }
    }
    std::string ret = area->second;
    for (const std::string& more : {place, floor, number.empty() ? "" : "part " + number}){
        if (!more.empty()){
            ret += ", " + more;
        }
    }
    return ret;
}

const std::vector<std::string>& orre_map_places(OrreGame game){
    static const std::vector<std::string> COLOSSEUM{
        "OUTSKIRT STAND", "PHENAC CITY", "PYRITE TOWN", "AGATE VILLAGE", "MT. BATTLE", "MYSTERY LAB", "SHADOW PKMN LAB",
        "THE UNDER", "SNAGEM HIDEOUT", "REALGAM TOWER", "CONSTRUCTION LOT",
    };
    static const std::vector<std::string> XD{
        "HQ LAB", "KAMINKO", "GATEON", "AGATE", "MT. BATTLE", "PHENAC", "PYRITE", "OUTSKIRT", "SNAGEM", "REALGAM",
        "CIPHER LAB", "KEY LAIR", "LIBRA", "ROCK", "OASIS", "CAVE", "CITADARK",
    };
    return game == OrreGame::XD ? XD : COLOSSEUM;
}


namespace{

//  The room after this step. Empty: another one that the step does not name.
std::string room_after(const OrreStoryStep& step){
    if (step.what == OrreDo::TRAVEL){
        return "";
    }
    if (step.what == OrreDo::NEW_GAME){
        return "";
    }
    return step.to.empty() ? step.room : step.to;
}

void check_step(
    std::vector<std::string>& problems, const std::string& at, const OrreStoryStep& step, const std::string& room
){
    auto check = [&](bool ok, const std::string& problem){
        if (!ok){
            problems.emplace_back(at + problem);
        }
    };
    check(!step.label.empty() && !step.hint.empty(), "nobody can read what to do");
    check(step.room.empty() == (step.what == OrreDo::NEW_GAME), "it has no room");
    check(
        room.empty() || step.room == room,
        "it is in " + step.room + ", and the step before it ended in " + room
    );
    switch (step.what){
    case OrreDo::GO:
    case OrreDo::TRAVEL:
        check(!step.to.empty() && step.to != step.room, "it does not say where to");
        break;
    case OrreDo::BATTLE:
        check(!step.who.empty(), "it does not say with whom");
        check(step.ball.empty() || !step.snag.empty(), "it has a ball for nobody");
        break;
    case OrreDo::WATCH:
        check(step.to.empty() || step.to != step.room, "it ends where it began");
        break;
    case OrreDo::TALK:
        check(!step.who.empty() || !step.words.empty(), "it does not say to whom, or what he says");
        break;
    case OrreDo::BUY:
        check(!step.items.empty(), "it buys nothing");
        for (const auto& [item, count] : step.items){
            check(!item.empty() && count > 0 && count <= 99, "\"" + item + "\" cannot be bought " + std::to_string(count) + " times");
        }
        break;
    case OrreDo::PUZZLE:{
        static const std::regex MOVES("(up|down|left|right) [1-9][0-9]*(, (up|down|left|right) [1-9][0-9]*)*");
        check(std::regex_match(step.moves, MOVES), "its moves are \"" + step.moves + "\"");
        break;
    }
    case OrreDo::TRAIN:
        check(step.level > 1 && step.level <= 100, "its level is " + std::to_string(step.level));
        break;
    default:
        break;
    }
}

}   //  namespace

std::vector<std::string> orre_story_problems(const OrreStory& story){
    static const std::regex ID("C([0-9]+)_[0-9]{2}(_[A-Z0-9]+)+");

    std::vector<std::string> problems;
    std::set<std::string> ids;
    //  Once with the optional steps and once without.
    std::string room;
    std::string room_without;
    const std::vector<const OrreStorySegment*> segments = story.segments();
    for (const OrreStoryChapter& chapter : story.chapters){
        if (chapter.title.empty() || chapter.segments.empty()){
            problems.emplace_back("Chapter " + std::to_string(chapter.number) + " is empty.");
        }
        for (const OrreStorySegment& segment : chapter.segments){
            std::smatch match;
            if (!std::regex_match(segment.id, match, ID) || std::stoi(match[1].str()) != chapter.number){
                problems.emplace_back(segment.id + ": not a name for a segment of chapter " + std::to_string(chapter.number));
            }
            if (!ids.insert(segment.id).second){
                problems.emplace_back(segment.id + ": two segments have this name");
            }
            if (segment.title.empty() || segment.steps.empty()){
                problems.emplace_back(segment.id + ": it is empty");
                continue;
            }
            //  (The end of the story saves by itself.)
            if (&segment != segments.back() && segment.steps.back().what != OrreDo::SAVE){
                problems.emplace_back(segment.id + ": it does not end with a save");
            }
            for (size_t c = 0; c < segment.steps.size(); c++){
                const OrreStoryStep& step = segment.steps[c];
                const std::string at = segment.id + ", step " + std::to_string(c + 1) + " (" + step.label + "): ";
                check_step(problems, at, step, room);
                room = room_after(step);
                if (!step.optional){
                    if (!room_without.empty() && !step.room.empty() && step.room != room_without){
                        problems.emplace_back(
                            at + "it is in " + step.room + ", and without the optional steps the one before it ended in "
                                + room_without
                        );
                    }
                    room_without = room_after(step);
                }
            }
        }
    }
    return problems;
}


//
//  The guide
//

namespace{

std::string marks_of(const OrreStoryStep& step){
    std::string ret;
    auto add = [&](const std::string& mark){
        ret += (ret.empty() ? "" : "; ") + mark;
    };
    if (step.optional){
        add("optional");
    }
    if (!step.snag.empty()){
        std::string names;
        for (const std::string& name : step.snag){
            names += (names.empty() ? "" : ", ") + name;
        }
        add("snag " + names + (step.ball.empty() ? "" : ", first with a " + step.ball));
    }
    for (const auto& [item, count] : step.items){
        add(std::to_string(count) + " x " + item);
    }
    if (!step.moves.empty()){
        add(step.moves);
    }
    if (step.may_lose){
        add("the story also goes on after a loss");
    }
    if (step.unsure){
        add("not sure");
    }
    return ret.empty() ? "" : " *(" + ret + ")*";
}

}   //  namespace

std::string orre_story_guide(OrreGame game){
    const bool xd = game == OrreGame::XD;
    const std::string name = xd ? "Pok\xC3\xA9mon XD" : "Pok\xC3\xA9mon Colosseum";
    const OrreStory& story = orre_story(game);

    std::string ret = "# " + name + " Auto Story: the chapters\n\n"
        "*Written from the steps of the program itself (`orre_story_guide()`): change the story, not this page.*\n\n"
        "How to use it, and what it needs from you: [ORRE-AUTOSTORY.md](ORRE-AUTOSTORY.md).\n\n"
        "Each part ends with a save, and that is where the next one starts. \"Not sure\" means that no source said it "
        "for certain. Names such as `M1_out` are the game's own names of its rooms.\n\n";
    for (const OrreStoryChapter& chapter : story.chapters){
        ret += "- Chapter " + std::to_string(chapter.number) + ": " + chapter.title + "\n";
    }
    for (const OrreStoryChapter& chapter : story.chapters){
        ret += "\n## Chapter " + std::to_string(chapter.number) + ": " + chapter.title + "\n";
        for (const OrreStorySegment& segment : chapter.segments){
            ret += "\n### " + segment.title + "\n\n`" + segment.id + "`\n\n";
            std::string room;
            size_t number = 0;
            for (const OrreStoryStep& step : segment.steps){
                ret += std::to_string(++number) + ". ";
                if (!step.room.empty() && step.room != room){
                    ret += "[" + orre_room_name(step.room) + ", `" + step.room + "`] ";
                    room = step.room;
                }
                ret += "**" + step.label + (step.label.ends_with('?') ? "" : ".") + "** " + step.hint + marks_of(step) + "\n";
            }
        }
    }
    return ret;
}



//
//  Tests
//

namespace{

class Test_PokemonOrre_Story : public UnitTest{
public:
    Test_PokemonOrre_Story()
        : UnitTest("AIPlaysAll::PokemonOrre - the stories of Colosseum and XD have no gaps")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        for (OrreGame game : {OrreGame::COLOSSEUM, OrreGame::XD}){
            const OrreStory& story = orre_story(game);
            size_t steps = 0;
            for (const OrreStorySegment* segment : story.segments()){
                steps += segment->steps.size();
            }
            logger.log(std::to_string(story.segments().size()) + " segments, " + std::to_string(steps) + " steps");
            for (const std::string& problem : orre_story_problems(story)){
                failures += (game == OrreGame::XD ? "XD: " : "Colosseum: ") + problem + "\n";
            }
            for (const OrreStorySegment* segment : story.segments()){
                for (const OrreStoryStep& step : segment->steps){
                    const std::vector<std::string>& places = orre_map_places(game);
                    if (step.what == OrreDo::TRAVEL && std::find(places.begin(), places.end(), step.to) == places.end()){
                        failures += segment->id + ": " + step.to + " is not a place of the map\n";
                    }
                    for (const std::string* room : {&step.room, step.what == OrreDo::TRAVEL ? &step.room : &step.to}){
                        if (!room->empty() && orre_room_name(*room) == *room){
                            failures += segment->id + ": no name for the room " + *room + "\n";
                        }
                    }
                }
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  What the check has to find in a story with mistakes.
class Test_PokemonOrre_StoryProblems : public UnitTest{
public:
    Test_PokemonOrre_StoryProblems()
        : UnitTest("AIPlaysAll::PokemonOrre - mistakes in a story are found")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace OrreStorySpec;
        const std::vector<OrreStoryStep> good{
            go("M1_out", "M1_pc_1F", "Through the door."),
            heal("M1_pc_1F", "The nurse."),
            save("M1_pc_1F", "The PC."),
        };
        auto problems_of = [&](std::vector<OrreStoryStep> steps, const std::string& id = "C1_01_TEST"){
            OrreStory story;
            story.chapters.push_back({1, "One", {{id, "Test", std::move(steps)}, {"C1_02_NEXT", "Next", {
                go("M1_pc_1F", "M1_out", "Out."),
            }}}});
            return orre_story_problems(story).size();
        };
        std::string failures;
        auto check = [&](const char* what, size_t found, bool wanted){
            if ((found > 0) != wanted){
                failures += std::string(what) + ": " + std::to_string(found) + " problems\n";
            }
        };
        check("a good story", problems_of(good), false);
        check("a name of another chapter", problems_of(good, "C2_01_TEST"), true);
        check("the same name twice", problems_of(good, "C1_02_NEXT"), true);
        check("no save at the end", problems_of({good[0], good[1]}), true);
        check("a step in another room", problems_of({good[0], heal("M2_pc_1F", "The nurse."), good[2]}), true);
        OrreStoryStep optional = good[0];
        optional.optional = true;
        check("a way that is optional", problems_of({watch("M1_out", "A", "B"), optional, good[1], good[2]}), true);
        check("a puzzle without moves", problems_of({good[0], puzzle("M1_pc_1F", "A", "B", "up"), good[2]}), true);
        check("nothing to buy", problems_of({good[0], buy("M1_pc_1F", "CLERK", "A", "B", {}), good[2]}), true);
        check("a step without words", problems_of({good[0], watch("M1_pc_1F", "A", ""), good[2]}), true);
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  The pages in docs/. They are only next to the source: where that is not
//  there, there is nothing to compare. With AIPLAYSALL_WRITE_GUIDES it writes
//  them.
class Test_PokemonOrre_StoryGuide : public UnitTest{
public:
    Test_PokemonOrre_StoryGuide()
        : UnitTest("AIPlaysAll::PokemonOrre - the guides to the stories are up to date")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const std::string docs = Filesystem::Path(__FILE__).parent_path().parent_path().parent_path().parent_path().string() + "/docs/";
        if (!Filesystem::is_directory(docs)){
            logger.log("There is no docs folder here: not compared.");
            return UnitTestResult::SKIPPED;
        }
        std::string failures;
        for (const auto& [game, name] : {
            std::pair{OrreGame::COLOSSEUM, "COLOSSEUM-AUTOSTORY.md"}, std::pair{OrreGame::XD, "XD-AUTOSTORY.md"},
        }){
            const std::string guide = orre_story_guide(game);
            if (std::getenv("AIPLAYSALL_WRITE_GUIDES")){
                std::string page;
                for (char ch : guide){
                    page += ch == '\n' ? "\r\n" : std::string(1, ch);
                }
                //  (string_to_file() puts a mark in front of it.)
                FileIO file;
                if (!file.open(docs + name, FileMode::WRITE | FileMode::BINARY)){
                    return std::string("docs/") + name + " could not be written";
                }
                file.write(page.data(), page.size());
                continue;
            }
            std::string there = Filesystem::exists(docs + name) ? file_to_string(docs + name) : "";
            there.erase(std::remove(there.begin(), there.end(), '\r'), there.end());
            if (there != guide){
                failures += std::string("docs/") + name
                    + " is not what the story says. Run this test with AIPLAYSALL_WRITE_GUIDES=1 to write it again.\n";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreStory(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Story>();
    database.add<Test_PokemonOrre_StoryProblems>();
    database.add<Test_PokemonOrre_StoryGuide>();
}



}
}
