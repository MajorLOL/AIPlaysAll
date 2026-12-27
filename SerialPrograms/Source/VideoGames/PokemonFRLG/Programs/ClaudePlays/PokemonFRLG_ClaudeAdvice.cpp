/*  Pokemon FRLG AI Plays: what the program itself keeps in mind
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 */

#include <algorithm>
#include <cctype>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySceneText.h"
#include "PokemonFRLG_ClaudeAdvice.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace{


//  As the AutoStory: below this, it only runs from wild battles.
const double HP_NOW = 0.35;
const double HP_SOON = 0.5;

std::string percent(double hp){
    return std::to_string((int)(hp * 100 + 0.5)) + "%";
}

//  The one that fights next: the first that can.
double next_fighter(const PartyHealth& party){
    for (double hp : party.team_hp){
        if (hp > 0){
            return hp;
        }
    }
    return party.team_hp.empty() ? party.fighter_hp : 0;
}
size_t count_fainted(const PartyHealth& party){
    return (size_t)std::count_if(party.team_hp.begin(), party.team_hp.end(), [](double hp){ return hp <= 0; });
}
bool first_fainted(const PartyHealth& party){
    return party.team_hp.empty() ? party.lead_fainted : party.team_hp.front() <= 0;
}
//  As low_on_damage_pp() of the AutoStory.
bool few_attacks(const PartyHealth& party){
    return party.pp_total > 0 && party.pp_left * 3 <= party.pp_total;
}


}


HealNeed heal_need(const PartyHealth& party){
    const double hp = next_fighter(party);
    if (first_fainted(party) || few_attacks(party) || (hp >= 0 && hp < HP_NOW)){
        return HealNeed::NOW;
    }
    if ((hp >= 0 && hp < HP_SOON) || count_fainted(party) > 0){
        return HealNeed::SOON;
    }
    return HealNeed::NONE;
}

bool heal_need_is_sure(const PartyHealth& party){
    PartyHealth without_pp = party;
    without_pp.pp_total = 0;
    return !party.team_hp.empty() && heal_need(without_pp) == heal_need(party);
}

bool says_healed(const std::string& text){
    std::string letters;
    for (char ch : text){
        if (std::isalpha((unsigned char)ch) != 0){
            letters += (char)std::tolower((unsigned char)ch);
        }
    }
    //  "We've restored your POKeMON to full health." and "You and your POKeMON
    //  are looking great!" (Not "First, you should restore your POKeMON to full
    //  health.": that is before it.)
    return letters.find("restoredyour") != std::string::npos || letters.find("lookinggreat") != std::string::npos;
}

std::string heal_advice(const PartyHealth& party){
    const HealNeed need = heal_need(party);
    if (need == HealNeed::NONE){
        return "";
    }
    std::vector<std::string> why;
    if (first_fainted(party)){
        why.push_back("the first Pokemon of the party has fainted");
    }else if (count_fainted(party) > 0){
        why.push_back(std::to_string(count_fainted(party)) + " of the party fainted");
    }
    const double hp = next_fighter(party);
    if (hp > 0 && hp < HP_SOON){
        why.push_back(
            std::string(party.team_hp.empty() ? "the one that fought last" : "the one that fights next") +
            " is at about " + percent(hp) + " HP"
        );
    }
    if (few_attacks(party)){
        why.push_back(
            "its attacks have " + std::to_string(party.pp_left) + " of " + std::to_string(party.pp_total) + " PP left"
        );
    }
    std::string text;
    for (size_t index = 0; index < why.size(); index++){
        text += (index == 0 ? "" : index + 1 == why.size() ? " and " : ", ") + why[index];
    }
    text = text.empty() ? "The party is weak: " : (char)std::toupper((unsigned char)text[0]) + text.substr(1) + ": ";
    text += need == HealNeed::NOW
        ? "heal before anything else. Go to the nearest Pokemon Center (outdoors, FLY or TELEPORT if a Pokemon "
          "knows it) and call heal_at_nurse; a POTION from the BAG helps on the way, but gives no PP back. If the "
          "whole party faints, you lose money and the way you came."
        : "heal before the next trainer or gym, in a Pokemon Center (heal_at_nurse) or with a POTION from the BAG.";
    if (!heal_need_is_sure(party)){
        text += " (The program saw that in the battles. Did you heal since, by hand? Then it is out of date.)";
    }
    return text;
}


std::string HealReminder::after_battle(const PartyHealth& party){
    const HealNeed need = heal_need(party);
    const bool say = need == HealNeed::NOW || (need == HealNeed::SOON && m_told != HealNeed::SOON);
    m_told = need;
    m_actions = 0;
    m_times = 0;
    return say ? heal_advice(party) : std::string();
}
bool HealReminder::action(){
    if (m_told != HealNeed::NOW || m_times >= MOST){
        return false;
    }
    m_actions++;
    return m_actions >= EVERY;
}
std::string HealReminder::again(const PartyHealth& party){
    m_told = heal_need(party);
    m_actions = 0;
    if (m_told != HealNeed::NOW || !heal_need_is_sure(party)){
        return "";
    }
    m_times++;
    return heal_advice(party);
}
void HealReminder::healed(){
    *this = HealReminder();
}


bool HeardTexts::add(std::deque<std::string>& texts, const std::string& text){
    //  Its beginning and its end: somebody who gives nothing the first time and
    //  something the second begins both times with the same words.
    static constexpr size_t COMPARED = 120;
    //  "SUPER POTION" and "HYPER POTION" are two letters apart.
    static constexpr size_t ONE_IN = 20;
    if (text.find_first_not_of(' ') == std::string::npos){
        return false;
    }
    const auto start_of = [](const std::string& all){
        return all.substr(0, COMPARED);
    };
    const auto end_of = [](const std::string& all){
        return all.substr(all.size() - std::min(all.size(), COMPARED));
    };
    const bool heard = std::any_of(texts.begin(), texts.end(), [&](const std::string& known){
        return story_same_text(start_of(known), start_of(text), ONE_IN) &&
            story_same_text(end_of(known), end_of(text), ONE_IN);
    });
    if (!heard){
        texts.push_back(text);
        if (texts.size() > REMEMBERED){
            texts.pop_front();
        }
    }
    return !heard;
}
bool HeardTexts::scene(const std::string& text){
    return add(m_scenes, text);
}
bool HeardTexts::page(const std::string& text){
    return add(m_pages, text);
}


std::string SessionRecord::words() const{
    std::vector<std::string> parts;
    const auto add = [&](int count, const std::string& one, const std::string& more){
        if (count > 0){
            parts.push_back(std::to_string(count) + " " + (count == 1 ? one : more));
        }
    };
    add(won, "battle won", "battles won");
    add(fainted, "battle that was not lost and in which a Pokemon of the party fainted",
        "battles that were not lost and in which a Pokemon of the party fainted");
    add(lost, "battle lost", "battles lost");
    add(ran, "wild battle run from", "wild battles run from");
    add(caught, "Pokemon caught", "Pokemon caught");
    add(healed, "heal at a nurse", "heals at a nurse");
    add(saved, "save", "saves");
    if (parts.empty()){
        return "";
    }
    std::string text = "What the program's tools did in this session: ";
    for (size_t index = 0; index < parts.size(); index++){
        text += (index == 0 ? "" : index + 1 == parts.size() ? " and " : ", ") + parts[index];
    }
    return text + ". (What you did with press is not in it.)";
}



namespace{

class Test_ClaudeAdvice : public UnitTest{
public:
    Test_ClaudeAdvice()
        : UnitTest("PokemonFRLG::ClaudeAdvice - when to heal, and what was heard before")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const std::string& what, bool good){
            if (!good){
                failures += "not " + what + ". ";
            }
        };
        auto says = [](const std::string& text, const std::string& words){
            return text.find(words) != std::string::npos;
        };
        const auto fighter = [](double hp){
            PartyHealth party;
            party.fighter_hp = hp;
            return party;
        };
        const auto team = [](std::vector<double> hp){
            PartyHealth party;
            party.team_hp = std::move(hp);
            return party;
        };

        check("nothing known, nothing said", heal_need(PartyHealth()) == HealNeed::NONE && heal_advice(PartyHealth()).empty());
        check("a healthy one", heal_need(fighter(0.8)) == HealNeed::NONE);
        check("half its HP is enough", heal_need(fighter(0.5)) == HealNeed::NONE);
        check("soon", heal_need(fighter(0.42)) == HealNeed::SOON && says(heal_advice(fighter(0.42)), "about 42% HP"));
        check("now", heal_need(fighter(0.2)) == HealNeed::NOW && says(heal_advice(fighter(0.2)), "heal before anything else"));
        {
            PartyHealth party;
            party.lead_fainted = true;
            const std::string text = heal_advice(party);
            check("the first one fainted", says(text, "The first Pokemon of the party has fainted: heal before"));
            check("it may be out of date", says(text, "Then it is out of date.)") &&
                !says(heal_advice(team({0.2})), "out of date"));
            party.pp_left = 4;
            party.pp_total = 40;
            check("two reasons", says(heal_advice(party), "has fainted and its attacks have 4 of 40 PP left: heal before"));
        }
        {
            PartyHealth party = fighter(0.9);
            party.pp_left = 14;
            party.pp_total = 40;
            check("enough attacks", heal_need(party) == HealNeed::NONE);
            party.pp_left = 13;
            check("few attacks", heal_need(party) == HealNeed::NOW);
        }
        check("the game's memory counts, not the bar", [&]{
            PartyHealth party = team({1.0, 0.9});
            party.fighter_hp = 0.1;
            party.lead_fainted = true;
            return heal_need(party) == HealNeed::NONE;
        }());
        check("the first of the team fainted", heal_need(team({0, 1, 1})) == HealNeed::NOW);
        check("another one fainted", heal_need(team({1, 0, 1})) == HealNeed::SOON &&
            says(heal_advice(team({1, 0, 1})), "1 of the party fainted: heal before the next trainer"));
        check("the first of the team is low", heal_need(team({0.3, 1})) == HealNeed::NOW);

        {
            HealReminder reminder;
            check("nothing after a good battle", reminder.after_battle(fighter(0.9)).empty() && !reminder.action());
            check("soon is said", !reminder.after_battle(fighter(0.45)).empty());
            check("soon is said once", reminder.after_battle(fighter(0.4)).empty());
            check("now is said", !reminder.after_battle(fighter(0.3)).empty());
            check("now is said after the next battle too", !reminder.after_battle(fighter(0.3)).empty());
            int said = 0;
            for (int action = 1; action <= 100; action++){
                if (reminder.action()){
                    check("said again after ten actions", action % HealReminder::EVERY == 0);
                    said += reminder.again(team({0.3})).empty() ? 0 : 1;
                }
            }
            check("said again three times", said == HealReminder::MOST);
            (void)reminder.after_battle(fighter(0.3));
            for (int action = 1; action < HealReminder::EVERY; action++){
                (void)reminder.action();
            }
            check("a POTION was used", reminder.action() && reminder.again(team({0.9})).empty() && !reminder.action());
            (void)reminder.after_battle(fighter(0.3));
            for (int action = 1; action < HealReminder::EVERY; action++){
                (void)reminder.action();
            }
            check("not again from a battle that is over", reminder.action() && reminder.again(fighter(0.3)).empty());
            (void)reminder.after_battle(fighter(0.1));
            reminder.healed();
            bool again = false;
            for (int action = 0; action < 30; action++){
                again |= reminder.action();
            }
            check("healed", !again);
        }
        {
            HeardTexts heard;
            const std::string page = "i study pokemon as a profession.";
            const std::string scene = page + " but first, tell me a little about yourself.";
            check("a new page", heard.page(page));
            check("the scene of that page is new too", heard.scene(scene));
            check("the scene again", !heard.scene("i study pokem0n as a profession. but f1rst, tell me a little about yourself."));
            check("the page again", !heard.page(page));
            check("another scene", heard.scene("hello! welcome to the world of pokemon!"));
            std::string aide = "hi! remember me? i'm one of prof. oak's aides.";
            for (int line = 0; line < 5; line++){
                aide += " if your pokedex has complete data on ten species, i'm supposed to give you a reward.";
            }
            check("the aide", heard.scene(aide + " uh-oh! you have caught only eight kinds of pokemon."));
            check("the aide with a reward", heard.scene(aide + " great! here you go! major received hm05 from the aide."));
            check("the aide again", !heard.scene(aide + " uh-oh! you have caught only eight kinds of pokemon."));
            check("one word is another", heard.scene("red found one super potion!") && heard.scene("red found one hyper potion!"));
            check("no text is no news", !heard.page("") && !heard.scene("  "));
        }
        {
            SessionRecord record;
            check("nothing happened", record.words().empty());
            record.won = 1;
            record.fainted = 1;
            record.ran = 2;
            record.healed = 1;
            const std::string words = record.words();
            check("the record: \"" + words + "\"", words ==
                "What the program's tools did in this session: 1 battle won, 1 battle that was not lost and in which a "
                "Pokemon of the party fainted, 2 wild battles run from and 1 heal at a nurse. (What you did with press "
                "is not in it.)");
        }
        {
            check("the nurse", says_healed("thank you for waiting. we've restored your pokemon to full health."));
            check("the mother", says_healed("oh, good! you and your pokemon are looking great! take care now!"));
            check("before the nurse", !says_healed("first, you should restore your pokemon to full health."));
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}

void add_tests_ClaudeAdvice(UnitTestDatabase& database){
    database.add<Test_ClaudeAdvice>();
}


}
}
}
