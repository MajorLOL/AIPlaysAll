/*  Pokemon FRLG Level Trainer: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What is decided when a weak Pokemon learns along, the HP and PP that are
 *  kept of the team, the text of the list, and the HP bars of the party menu on
 *  pictures of it (whole ones, and with other HP painted on them).
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <QCoreApplication>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_LevelTrainerTeam.h"
#include "PokemonFRLG_LevelTrainer_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

int move_index(const std::string& name){
    const std::vector<AutoStoryDex::MoveInfo>& moves = AutoStoryDex::moves();
    for (size_t i = 0; i < moves.size(); i++){
        if (name == moves[i].name){
            return (int)i;
        }
    }
    return -1;
}

TrainerMove a_move(const std::string& name, int left, int full){
    TrainerMove move;
    move.move = move_index(name);
    move.left = left;
    move.full = full;
    return move;
}

//  A PIDGEY that learns along with a CHARIZARD in party slot 3.
TrainerTeam a_team(){
    TrainerTeam team;
    team.helper = 2;
    TrainerMember& weak = team.members[0];
    weak.here = true;
    weak.species = "pidgey";
    weak.level = 7;
    weak.hp = 1;
    weak.hp_time = "14:05";
    weak.moves = {a_move("TACKLE", 35, 35), a_move("SAND-ATTACK", 15, 15)};
    weak.pp_time = "14:05";
    team.members[1].here = true;
    team.members[1].hp = 0.4;
    team.members[1].hp_time = "14:05";
    TrainerMember& helper = team.members[2];
    helper.here = true;
    helper.species = "charizard";
    helper.level = 36;
    helper.hp = 1;
    helper.hp_time = "14:05";
    helper.moves = {
        a_move("SCRATCH", 35, 35), a_move("GROWL", 40, 40), a_move("EMBER", 25, 25), a_move("WING ATTACK", 35, 35),
    };
    helper.pp_time = "14:05";
    return team;
}

const char* next_name(LearnAlong next){
    switch (next){
    case LearnAlong::GO_ON:             return "go on";
    case LearnAlong::WEAK_NOT_READ:     return "the weak one's HP not read";
    case LearnAlong::WEAK_FAINTED:      return "the weak one fainted";
    case LearnAlong::WEAK_LOW:          return "the weak one low";
    case LearnAlong::HELPER_FAINTED:    return "the strong one fainted";
    case LearnAlong::HELPER_LOW:        return "the strong one low";
    case LearnAlong::HELPER_FEW_PP:     return "the strong one's PP";
    }
    return "?";
}


class Test_LevelTrainerDecisions : public UnitTest{
public:
    Test_LevelTrainerDecisions()
        : UnitTest("PokemonFRLG::LevelTrainer - Decisions")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        LearnAlongRules nurse;
        nurse.weak_hp = 0.6;
        nurse.nurse = true;
        LearnAlongRules here = nurse;
        here.nurse = false;
        here.helper_hp = 0.35;

        //  HP of the weak one, HP and PP (of three attacks) of the strong one.
        struct Case{
            double weak;
            double helper;
            int pp;
            LearnAlong at_nurse;
            LearnAlong no_nurse;
        };
        const Case cases[] = {
            { 1,    1,    95, LearnAlong::GO_ON,          LearnAlong::GO_ON},
            //  Its HP are only on the party menu: no battle without them.
            {-1,    1,    95, LearnAlong::WEAK_NOT_READ,  LearnAlong::WEAK_NOT_READ},
            { 0,    1,    95, LearnAlong::WEAK_FAINTED,   LearnAlong::WEAK_FAINTED},
            { 0,    0,     0, LearnAlong::WEAK_FAINTED,   LearnAlong::WEAK_FAINTED},
            { 0.59, 1,    95, LearnAlong::WEAK_LOW,       LearnAlong::WEAK_LOW},
            { 0.6,  1,    95, LearnAlong::GO_ON,          LearnAlong::GO_ON},
            //  Nobody to come in: the weak one would have to fight.
            { 1,    0,    95, LearnAlong::HELPER_FAINTED, LearnAlong::HELPER_FAINTED},
            { 0.3,  0,    95, LearnAlong::HELPER_FAINTED, LearnAlong::HELPER_FAINTED},
            { 1,    0.49, 95, LearnAlong::HELPER_LOW,     LearnAlong::GO_ON},
            { 1,    0.34, 95, LearnAlong::HELPER_LOW,     LearnAlong::HELPER_LOW},
            //  Not seen yet: its bar shows in its first battle.
            { 1,   -1,    95, LearnAlong::GO_ON,          LearnAlong::GO_ON},
            //  A third of the PP with a nurse, the last few without.
            { 1,    1,    32, LearnAlong::GO_ON,          LearnAlong::GO_ON},
            { 1,    1,    31, LearnAlong::HELPER_FEW_PP,  LearnAlong::GO_ON},
            { 1,    1,     6, LearnAlong::HELPER_FEW_PP,  LearnAlong::GO_ON},
            { 1,    1,     5, LearnAlong::HELPER_FEW_PP,  LearnAlong::HELPER_FEW_PP},
        };
        for (const Case& c : cases){
            TrainerTeam team = a_team();
            team.members[0].hp = c.weak;
            TrainerMember& helper = team.members[2];
            helper.hp = c.helper;
            //  GROWL does no damage: its PP do not count.
            int pp = c.pp;
            for (size_t i : {(size_t)0, (size_t)2, (size_t)3}){
                helper.moves[i].left = std::min(pp, helper.moves[i].full);
                pp -= helper.moves[i].left;
            }
            for (bool with_nurse : {true, false}){
                const LearnAlongRules& rules = with_nurse ? nurse : here;
                const LearnAlong wanted = with_nurse ? c.at_nurse : c.no_nurse;
                const LearnAlong got = learn_along_next(team, rules);
                if (got != wanted){
                    return "HP " + std::to_string(c.weak) + " and " + std::to_string(c.helper) + ", PP " +
                        std::to_string(c.pp) + (with_nurse ? " (nurse)" : " (no nurse)") + ": " + next_name(got) +
                        " in place of " + next_name(wanted);
                }
                if (learn_along_why(got, team, rules).empty() != (got == LearnAlong::GO_ON)){
                    return std::string("No reason, or one too many, for: ") + next_name(got);
                }
            }
        }

        //  Without PP that were read, the strong one goes by its HP only.
        TrainerTeam team = a_team();
        team.members[2].moves.clear();
        if (learn_along_next(team, nurse) != LearnAlong::GO_ON){
            return "Moves that are not known count as used up.";
        }
        team = a_team();
        team.members[0].hp = 0.4;
        std::string why = learn_along_why(learn_along_next(team, nurse), team, nurse);
        if (why != "the Pokemon in party slot 1 has 40% of its HP (below 60%)"){
            return "The reason is: " + why;
        }
        team = a_team();
        for (TrainerMove& move : team.members[2].moves){
            move.left = 3;
        }
        why = learn_along_why(learn_along_next(team, nurse), team, nurse);
        if (why != "the Pokemon in party slot 3 has 9 of 95 PP left for its attacks"){
            return "The reason is: " + why;
        }

        //  When to look at the party menu.
        LearnAlongRules rules;
        rules.look_every = 3;
        if (learn_along_look(rules, 2, false, false) || !learn_along_look(rules, 3, false, false)){
            return "Every 3 battles is not every 3 battles.";
        }
        if (!learn_along_look(rules, 1, true, false) || !learn_along_look(rules, 1, false, true)){
            return "No look after the weak one had to fight, or after somebody fainted.";
        }
        rules.look_every = 0;
        if (learn_along_look(rules, 100, false, false) || !learn_along_look(rules, 1, true, false)){
            return "0 is not \"only when something happened\".";
        }

        //  Healed again and again without a battle: enough after four times.
        const uint64_t battles_of_rounds[] = {1, 0, 12, 1, 1, 1};
        int rounds = 0;
        for (uint64_t battles : battles_of_rounds){
            rounds = learn_along_short_rounds(rounds, battles, false);
        }
        if (rounds != 3 || rounds >= LEARN_ALONG_MAX_SHORT_ROUNDS){
            return "Three short rounds after a long one are " + std::to_string(rounds) + ".";
        }
        if (learn_along_short_rounds(rounds, 30, true) != LEARN_ALONG_MAX_SHORT_ROUNDS){
            return "A round in which the party fainted is not a short one.";
        }

        //  Who can come in.
        team = a_team();
        if (!helper_problem(team).empty()){
            return "It cannot come in: " + helper_problem(team);
        }
        team.members[2].hp = 0;
        if (helper_problem(team).empty()){
            return "One that fainted can come in.";
        }
        team = a_team();
        team.members[2] = TrainerMember();
        if (helper_problem(team).empty()){
            return "An egg can come in.";
        }
        team = a_team();
        team.helper = 0;
        if (helper_problem(team).empty()){
            return "The first one comes in for itself.";
        }
        return true;
    }
};


class Test_LevelTrainerNames : public UnitTest{
public:
    Test_LevelTrainerNames()
        : UnitTest("PokemonFRLG::LevelTrainer - Names")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Every word is a species of the game (or a part of its slug).
        for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
            for (const std::string& word : learner_words(info.slug)){
                bool found = false;
                for (const AutoStoryDex::SpeciesInfo& other : AutoStoryDex::species()){
                    found |= std::string(other.slug).find(word) != std::string::npos;
                }
                if (!found){
                    return "There is no " + word + ", which " + info.slug + " can become.";
                }
            }
        }
        const std::vector<std::pair<std::string, std::set<std::string>>> words{
            {"pidgey",      {"pidgey", "pidgeotto", "pidgeot"}},
            {"pidgeotto",   {"pidgeotto", "pidgeot"}},
            {"wurmple",     {"wurmple", "silcoon", "beautifly", "cascoon", "dustox"}},
            {"snorlax",     {"snorlax"}},
            {"nidoran-f",   {"nidoran-f", "nidoran", "nidorina"}},
            {"mr-mime",     {"mr-mime", "mime"}},
            {"",            {}},
        };
        for (const auto& [species, wanted] : words){
            if (learner_words(species) != wanted){
                std::string got;
                for (const std::string& word : learner_words(species)){
                    got += " " + word;
                }
                return "The words of " + species + ":" + got;
            }
        }

        struct Case{
            const char* weak;
            bool nickname;
            const char* helper;
            bool clear;
        };
        const Case cases[] = {
            {"pidgey",  false,  "charizard",    true},
            {"mr-mime", false,  "charizard",    true},
            {"pidgey",  true,   "charizard",    false},
            //  "PIDGEOT is trying to learn": the weak one may be one by then.
            {"pidgey",  false,  "pidgeot",      false},
            //  KADABRA has ABRA in it.
            {"abra",    false,  "kadabra",      false},
            {"",        false,  "charizard",    false},
            {"pidgey",  false,  "",             false},
        };
        for (const Case& c : cases){
            if (learner_is_clear(c.weak, c.nickname, c.helper) != c.clear){
                return std::string(c.weak) + (c.nickname ? " (with a nickname)" : "") + " and " + c.helper +
                    (c.clear ? " are not told apart." : " are told apart.");
            }
        }

        const std::pair<const char*, const char*> moves[] = {
            {"water gun", "WATER GUN"}, {"sand-attack", "SAND-ATTACK"}, {" fury cutter 10", "FURY CUTTER"},
            {"solarbeam", "SOLARBEAM"}, {"quick-attack", "QUICK ATTACK"},
        };
        for (const auto& [text, name] : moves){
            if (trainer_move_in_text(text) < 0 || trainer_move_in_text(text) != move_index(name)){
                return std::string("Not read as ") + name + ": " + text;
            }
        }
        if (trainer_move_in_text("") >= 0 || trainer_move_in_text("cancel") >= 0){
            return "A move in a text without one.";
        }
        //  Lines of the summary: text, slug, PP, full PP; the move, PP, full PP.
        struct Line{
            const char* text;
            const char* slug;
            int left;
            int full;
            const char* move;
            int wanted_left;
            int wanted_full;
        };
        const Line lines[] = {
            {"surf",    "surf",         6,  15, "SURF",         6,  15},
            {"surf",    "",             20, 24, "SURF",         20, 24},
            {"",        "water-gun",    3,  25, "WATER GUN",    3,  25},
            {"surf",    "attract",      6,  15, "SURF",         6,  15},
            //  Numbers that were read wrong, or not at all.
            {"surf",    "surf",         46, 15, "SURF",         -1, 15},
            {"surf",    "surf",         6,  75, "SURF",         6,  15},
            {"surf",    "surf",         -1, -1, "SURF",         -1, 15},
            {"?",       "",             6,  15, "",             6,  15},
        };
        for (const Line& line : lines){
            const TrainerMove move = trainer_move_read(line.text, line.slug, line.left, line.full);
            if (move.move != move_index(line.move) || move.left != line.wanted_left || move.full != line.wanted_full){
                return std::string("The line ") + line.text + " " + std::to_string(line.left) + "/" +
                    std::to_string(line.full) + " is " + std::to_string(move.left) + "/" + std::to_string(move.full) +
                    " of move " + std::to_string(move.move);
            }
        }
        if (trainer_species_name("mr-mime") != "MR. MIME" || trainer_species_name("nidoran-f") != "NIDORAN"){
            return "The name of MR. MIME or NIDORAN is wrong.";
        }
        return true;
    }
};


class Test_LevelTrainerTeam : public UnitTest{
public:
    Test_LevelTrainerTeam()
        : UnitTest("PokemonFRLG::LevelTrainer - Team")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        TrainerTeam team = a_team();
        TrainerMember& helper = team.members[2];
        const int scratch = move_index("SCRATCH");
        const int growl = move_index("GROWL");
        const int ember = move_index("EMBER");
        const int wing = move_index("WING ATTACK");
        const int slash = move_index("SLASH");
        const int moves[4] = {scratch, growl, ember, wing};

        //  Two battles, seen on the list.
        const uint8_t first[4] = {0, 0, 2, 0};
        trainer_fought(helper, moves, first, 0, 0.854, "14:31");
        const uint8_t second[4] = {0, 0, 0, 1};
        trainer_fought(helper, moves, second, 0, -1, "14:32");
        std::string text = trainer_team_line(team, 2);
        if (text != "3 CHARIZARD Lv 36: HP 85% (14:31), PP 35/35 40/40 23/25 34/35 (14:05)"){
            return "The line of the strong one is: " + text;
        }
        text = trainer_team_line(team, 2, false);
        if (text != "3 CHARIZARD Lv 36: HP 85%, PP 35/35 40/40 23/25 34/35"){
            return "The line without the times is: " + text;
        }
        text = trainer_team_line(team, 1);
        if (text != "2: HP 40% (14:05)"){
            return "The line of one without a name is: " + text;
        }
        if (!trainer_team_line(team, 3).empty() || !trainer_team_line(team, 6).empty()){
            return "A line for a place where nobody is.";
        }
        text = trainer_team_page(team);
        const std::string wanted =
            "<b>The team as last read</b> (when, in brackets):"
            "<br>1. <b>PIDGEY</b>, level 7, learns along - HP 100% (14:05) - PP TACKLE 35/35, SAND-ATTACK 15/15 (14:05)"
            "<br>2. Name not read - HP 40% (14:05) - PP not read"
            "<br>3. <b>CHARIZARD</b>, level 36, comes in and fights - HP 85% (14:31) - "
            "PP SCRATCH 35/35, GROWL 40/40, EMBER 23/25, WING ATTACK 34/35 (14:05, its moves since then taken off)";
        if (text != wanted){
            return "The list is: " + text;
        }
        text = trainer_team_page(TrainerTeam());
        if (text != "<b>The team:</b> not read yet. With \"List of the team\" on, the list comes here once the program runs."){
            return "The list of nobody is: " + text;
        }

        //  Out of PP, more uses than PP, and a move learned in place of another.
        const uint8_t many[4] = {0, 0, 200, 0};
        trainer_fought(helper, moves, many, 1 << 3, 0.5, "14:40");
        if (helper.moves[2].left != 0 || helper.moves[3].left != 0){
            return "PP that are used up are not at 0.";
        }
        const int after[4] = {scratch, slash, ember, wing};
        const uint8_t none[4] = {0, 0, 0, 0};
        trainer_fought(helper, after, none, 0, 0.5, "14:41");
        if (helper.moves[1].move != slash || helper.moves[1].left != 20 || helper.moves[1].full != 20){
            return "SLASH, just learned, does not have 20 PP.";
        }

        //  Never read: counted from full. One of the names not read: its PP stay.
        TrainerMember unread;
        unread.here = true;
        const uint8_t used[4] = {3, 0, 0, 0};
        trainer_fought(unread, moves, used, 0, 0.004, "14:50");
        TrainerTeam other;
        other.members[0] = unread;
        text = trainer_team_line(other, 0);
        if (text != "1: HP 1% (14:50), PP 32/35 40/40 25/25 35/35"){
            return "The line of one that was never read is: " + text;
        }
        text = trainer_team_page(other);
        if (text.find("PP not read, counted down from full: SCRATCH 32/35") == std::string::npos){
            return "The list with one that was never read is: " + text;
        }
        TrainerMember half;
        half.moves = {a_move("", 9, 40), a_move("", 9, 15), a_move("EMBER", -1, 25)};
        const int three[4] = {scratch, growl, ember, -1};
        trainer_fought(half, three, used, 0, 1, "14:50");
        if (half.moves[0].move != scratch || half.moves[0].left != 6 || half.moves[0].full != 40){
            return "The PP that were read without the name are lost.";
        }
        if (half.moves[1].move != growl || half.moves[1].full != 40){
            return "GROWL has the PP of another move.";
        }
        if (half.moves[2].left != 12){
            return "PP of which only the full number was read: not the half of it.";
        }

        //  The nurse.
        team.members[0].hp = 0;
        text = trainer_team_line(team, 0);
        if (text != "1 PIDGEY Lv 7: fainted (14:05), PP 35/35 15/15 (14:05)"){
            return "The line of one that fainted is: " + text;
        }
        trainer_healed(team, "15:00");
        int left = 0;
        int full = 0;
        if (team.members[0].hp != 1 || team.members[2].hp != 1 || helper.counted || helper.pp_time != "15:00" ||
            !trainer_damage_pp(helper, left, full) || left != full || full != 35 + 20 + 25 + 35
        ){
            return "Not everything is full after the nurse: " + trainer_team_line(team, 2);
        }
        if (team.members[3].here || team.members[3].hp >= 0 || !team.members[1].pp_time.empty()){
            return "The nurse healed one that is not there, or read PP.";
        }
        return true;
    }
};


//  A picture of the party menu: the HP of each place in percent, -1 for
//  nobody; and the names, if they are in English.
class Test_LevelTrainerPartyMenu : public ImageUnitTest{
public:
    Test_LevelTrainerPartyMenu(const std::string& image, std::vector<int> hp, std::vector<std::string> names = {})
        : ImageUnitTest("PokemonFRLG::LevelTrainer - " + image, {"PokemonFRLG/Party/" + image})
        , m_hp(std::move(hp))
        , m_names(std::move(names))
    {}

    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        for (int place = 0; place < 6; place++){
            const double hp = read_party_menu_hp(images[0], place);
            const int percent = hp < 0 ? -1 : (int)std::lround(hp * 100);
            if (percent != m_hp[(size_t)place]){
                return "Party slot " + std::to_string(place + 1) + " reads as " + std::to_string(percent) + "%";
            }
            //  (The text reading runs in the program only, not in a bare test.)
            if (place < (int)m_names.size() && QCoreApplication::instance() != nullptr){
                const std::string& name = m_names[(size_t)place];
                if (!party_menu_shows_species(logger, images[0], place, name)){
                    return name + " is taken for a nickname.";
                }
                for (const char* other : {"dragonite", "mew", "raticate"}){
                    if (party_menu_shows_species(logger, images[0], place, other)){
                        return name + " is taken for " + other + ".";
                    }
                }
            }
        }
        if (read_party_menu_hp(images[0], 6) >= 0 || read_party_menu_hp(images[0], -1) >= 0){
            return "A place that there is not has HP.";
        }

        //  Other HP, painted where there is a bar.
        const ImagePixelBox game = floatbox_to_pixelbox(
            images[0].width(), images[0].height(), GameSettings::instance().GAME_BOX
        );
        for (int place = 0; place < 6; place++){
            if (m_hp[(size_t)place] < 0){
                continue;
            }
            for (const std::pair<int, uint32_t>& bar : {
                std::pair<int, uint32_t>(0,  combine_rgb(112, 248, 168)),
                std::pair<int, uint32_t>(1,  combine_rgb(248, 88, 56)),
                std::pair<int, uint32_t>(9,  combine_rgb(248, 88, 56)),
                std::pair<int, uint32_t>(24, combine_rgb(248, 224, 56)),
                std::pair<int, uint32_t>(47, combine_rgb(112, 248, 168)),
            }){
                ImageRGB32 painted = images[0].copy();
                const double left = place == 0 ? 32 : 184;
                const double top = place == 0 ? 59 : 18 + 24 * (place - 1);
                const double scale_x = (double)game.width() / 240;
                const double scale_y = (double)game.height() / 160;
                for (int y = (int)std::lround(top * scale_y); y < (int)std::lround((top + 3) * scale_y); y++){
                    for (int x = (int)std::lround(left * scale_x); x < (int)std::lround((left + 48) * scale_x); x++){
                        const bool filled = x < (int)std::lround((left + bar.first) * scale_x);
                        painted.pixel((size_t)(game.min_x + x), (size_t)(game.min_y + y)) =
                            filled ? bar.second : combine_rgb(96, 88, 88);
                    }
                }
                const double hp = read_party_menu_hp(painted, place);
                if (hp < 0 || std::abs(hp * 48 - bar.first) > 0.6 || (hp == 0) != (bar.first == 0)){
                    return std::to_string(bar.first) + " of 48 in party slot " + std::to_string(place + 1) +
                        " reads as " + std::to_string(hp);
                }
                const double changed = screen_difference(images[0], painted);
                if (screen_difference(images[0], images[0]) != 0 || changed > 0.01){
                    return "Painting a bar changed " + std::to_string(changed * 100) + "% of the screen.";
                }
            }
        }
        return true;
    }

private:
    std::vector<int> m_hp;
    std::vector<std::string> m_names;
};

}   //  namespace


void add_tests_LevelTrainer(UnitTestDatabase& database){
    database.add<Test_LevelTrainerDecisions>();
    database.add<Test_LevelTrainerNames>();
    database.add<Test_LevelTrainerTeam>();
    database.add<Test_LevelTrainerPartyMenu>("Party_1.png", std::vector<int>{100, -1, -1, -1, -1, -1});
    database.add<Test_LevelTrainerPartyMenu>("Party_4.png", std::vector<int>{100, 100, 100, 100, -1, -1});
    database.add<Test_LevelTrainerPartyMenu>(
        "Party_6.png", std::vector<int>{100, 100, 100, 100, 100, 100},
        std::vector<std::string>{"raichu", "onix", "pidgeot", "growlithe", "blastoise", "parasect"}
    );
    database.add<Test_LevelTrainerPartyMenu>(
        "Party_6_With_Held_Items.png", std::vector<int>{100, 100, 100, 100, 100, 100}
    );
    //  Other languages: the bars are in the same places. A text in front of the
    //  last ones; and 29 of 59, 17 of 80 and 17 of 76 HP.
    database.add<Test_LevelTrainerPartyMenu>("SPA_HeldItem.png", std::vector<int>{100, 100, 100, 100, 100, -1});
    database.add<Test_LevelTrainerPartyMenu>("JPN_Party.png", std::vector<int>{100, 100, 100, 100, -1, -1});
    database.add<Test_LevelTrainerPartyMenu>("JPN_HeldItem.png", std::vector<int>{48, 21, 21, 100, 100, 100});
}


}
}
}
