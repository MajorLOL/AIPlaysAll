/*  AIPlaysAll: talking through a fight, as it happens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>
#include "AIPlaysAll_FightTalk.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FightTalk{


namespace{

using FightRecap::Turn;
using FightRecap::Fight;
using FightRecap::End;
using FightRecap::percent;

using Fills = std::initializer_list<std::pair<const char*, std::string>>;

//  "{move} again!" with each {name} filled in.
std::string fill(std::string text, Fills fills){
    for (const auto& item : fills){
        const std::string name = std::string("{") + item.first + "}";
        for (size_t at = 0; (at = text.find(name, at)) != std::string::npos; at += item.second.size()){
            text.replace(at, name.size(), item.second);
        }
    }
    //  ("a wild Pidgey is down" at the start of a line.)
    if (!text.empty() && text[0] >= 'a' && text[0] <= 'z'){
        text[0] = (char)(text[0] - 'a' + 'A');
    }
    return text;
}
//  0.5 -> "half", 0.38 -> "38%": goes before "of its HP".
std::string part_of(double share){
    struct Part{ double share; const char* words; };
    for (const Part& part : {
        Part{0.25, "a quarter"}, Part{1. / 3, "a third"}, Part{0.5, "half"}, Part{2. / 3, "two thirds"}, Part{0.75, "three quarters"},
    }){
        if (std::abs(share - part.share) < 0.015){
            return part.words;
        }
    }
    return percent(share);
}
void add(std::string& line, const std::string& sentence){
    if (!sentence.empty()){
        line += (line.empty() ? "" : " ") + sentence;
    }
}

//  An HP bar has 48 pixels: less than half of one is no difference.
constexpr double NO_DIFFERENCE = 0.01;

}



Words::Words(uint32_t seed)
    : m_random(seed)
{}
size_t Words::random(size_t count){
    //  (std::uniform_int_distribution is another one with every compiler.)
    return (size_t)m_random() % count;
}
const char* Words::pick(std::initializer_list<const char*> list){
    //  Of the half that was said longest ago.
    std::vector<const char*> texts(list);
    std::stable_sort(texts.begin(), texts.end(), [&](const char* a, const char* b){ return m_used[a] < m_used[b]; });
    const char* text = texts[random((texts.size() + 1) / 2)];
    m_used[text] = ++m_count;
    return text;
}


std::string Words::line(const Moment& moment){
    const std::string foe = moment.foe.empty() ? std::string(moment.wild ? "it" : "that one") : moment.foe;
    switch (moment.kind){
    case Kind::BEGINS:
        return begins(moment);
    case Kind::TURN:
        return turn(moment.turn, moment.wild);
    case Kind::FOE_DOWN:
        return fill(pick({
            "{foe} is down!", "That's it for {foe}!", "{foe} faints!", "And {foe} goes down!", "Down goes {foe}!", "Bye bye, {foe}!",
        }), {{"foe", foe}});
    case Kind::HEAL:
        return pick({
            "We used a healing item. Much better!", "Some medicine for us. That helps!", "We patched up with a healing item.",
        });
    case Kind::X_ITEM:
        return pick({"We powered up with an X item.", "An X item, now we are stronger!", "That X item makes us stronger."});
    case Kind::CATCHING:
        if (moment.foe.empty()){
            return pick({"We want to catch this one!", "This one is coming with us. Ball time!", "Let's catch this one!"});
        }
        return fill(pick({
            "{a foe}! We want to catch this one.", "It's {a foe}. Let's catch it!", "Oh, {a foe}! That one is coming with us.",
        }), {{"a foe", FightRecap::with_article(moment.foe)}});
    case Kind::BALL:
        return pick({
            "There goes a ball!", "A ball! Come on, stay in there.", "We threw a ball. Fingers crossed!", "Go, ball, go!",
            "Another ball. Will this be the one?",
        });
    case Kind::LEFT:
        if (moment.foe.empty()){
            return pick({
                "We leave this one alone.", "Not this time, we got away.", "And we are out of there!", "No time for this one. On we go!",
            });
        }
        return fill(pick({
            "We leave {a foe} alone this time.", "Not today, {foe}. We got away.", "And we are out of there. Bye, {foe}!",
        }), {{"foe", moment.foe}, {"a foe", FightRecap::with_article(moment.foe)}});
    case Kind::OVER:
        return over(moment.fight);
    }
    return "";
}


std::string Words::begins(const Moment& moment){
    if (moment.wild){
        if (moment.foe.empty()){
            return pick({
                "Hey, looks like we are going to have a wild battle!",
                "Oh, something jumped out at us. Wild battle!",
                "Hold on, here comes a wild one!",
                "Wild battle! Let's see who it is.",
                "Whoa, a wild Pokemon! Here we go.",
                "Someone wants to play. It's a wild battle!",
                "There is a wild one. Let's do this!",
                "Hello there! A wild battle it is.",
                "Surprise! A wild Pokemon.",
                "Hey, who is that? Wild battle time!",
                "And we are in a wild battle again!",
                "Looks like we have company. A wild battle!",
            });
        }
        return fill(pick({
            "Hey, looks like we are going to have a wild battle! It's {a foe}.",
            "Oh, {a foe} jumped out at us. Wild battle!",
            "Hold on, here comes a wild one: {a foe}!",
            "Whoa, {a foe}! Here we go.",
            "{a foe} wants to play. It's a wild battle!",
            "Surprise! There is {a foe}.",
            "Looks like we have company: {a foe}!",
        }), {{"a foe", FightRecap::with_article(moment.foe)}});
    }
    const std::string who = FightRecap::big_name(moment.label);
    if (!who.empty()){
        return fill(pick({
            "This is a big one: the battle with {who}!", "Here we go, it's time for {who}!", "Hold on tight, we are up against {who}!",
        }), {{"who", who}});
    }
    return pick({
        "Hey, looks like a trainer wants to battle!",
        "This trainer has seen us. Battle time!",
        "A trainer battle! Show them what we've got.",
        "Here comes a trainer. Let's do this!",
        "Challenge accepted! A trainer battle.",
        "Another trainer who wants to stop us!",
    });
}


std::string Words::turn(const Turn& turn, bool wild){
    std::string line;
    const std::string foe = turn.foe.empty() ? std::string("The other one") : turn.foe;

    //  What our last move did.
    if (!turn.last_move.empty() && turn.foe_before >= 0 && turn.foe_now >= 0){
        const double hit = turn.foe_before - turn.foe_now;
        const Fills fills = {
            {"move", turn.last_move}, {"foe", foe}, {"hit", part_of(hit)}, {"hit%", percent(hit)}, {"left", percent(turn.foe_now)},
        };
        if (hit < -0.05){
            //  (Back at full HP in a trainer battle: that may be another one
            //  of the same kind.)
            if (wild || turn.foe_now < 0.99){
                add(line, fill(pick({"{foe} got HP back: {left} now.", "Oh no, {foe} healed itself, up to {left}."}), fills));
            }
        }else if (hit < NO_DIFFERENCE){
            add(line, fill(pick({"{move} did no damage.", "No damage that time.", "Hm, {move} did nothing to {foe}."}), fills));
        }else if (turn.foe_now <= 0.12){
            add(line, fill(pick({
                "{foe} is almost down, {left} left!", "{foe} is hanging on with {left}.", "So close! {foe} has {left} left.",
            }), fills));
        }else if (hit >= 0.45){
            add(line, fill(pick({
                "Wow, {move} took {hit} of its HP!", "Big hit! {foe} is down to {left}.", "{move} hits hard: {hit%} damage!",
            }), fills));
        }else if (hit <= 0.12){
            add(line, fill(pick({
                "{move} only did {hit%}.", "Just a scratch: {foe} still has {left}.", "Only {hit%} damage. {foe} is a tough one.",
            }), fills));
        }else{
            add(line, fill(pick({
                "{move} took {hit} of its HP.", "{foe} is down to {left}.", "{hit%} damage, {left} to go.", "{move} did {hit%}.",
            }), fills));
        }
    }
    //  What it cost us.
    if (turn.own_before >= 0 && turn.own_now >= 0){
        const double hurt = turn.own_before - turn.own_now;
        const Fills fills = {{"hurt", part_of(hurt)}, {"hurt%", percent(hurt)}, {"left", percent(turn.own_now)}};
        if (hurt >= NO_DIFFERENCE){
            if (turn.own_now <= 0.25){
                add(line, fill(pick({
                    "Careful, we only have {left} HP left!", "Ouch, we are down to {left}!", "That hurt. Only {left} of our HP left!",
                }), fills));
            }else if (hurt >= 0.35){
                add(line, fill(pick({
                    "Ouch! That cost us {hurt} of our HP.", "We took a big hit: {hurt%} damage!", "That one hurt, we are at {left}.",
                }), fills));
            }else{
                add(line, fill(pick({
                    "We took {hurt%} damage.", "It hit back: we have {left} left.", "That cost us {hurt} of our HP.", "We are at {left}.",
                }), fills));
            }
        }else if (hurt > -NO_DIFFERENCE && line.size() < 40 && random(3) == 0){
            add(line, pick({"It did not touch us.", "That did not hurt us.", "We took no damage."}));
        }
    }

    //  Who is out.
    if (turn.new_foe && !turn.foe.empty()){
        const Fills fills = {{"foe", turn.foe}, {"a foe", FightRecap::with_article(turn.foe)}};
        if (wild){
            add(line, fill(pick({"It's {a foe}!", "Look, {a foe}!", "So it's {a foe}.", "Hello, {foe}!", "There it is: {a foe}."}), fills));
        }else if (turn.foe_number <= 1){
            add(line, fill(pick({"They start with {foe}.", "It begins with {a foe}.", "{foe} is out first."}), fills));
        }else{
            add(line, fill(pick({"Next one: {foe}.", "Here comes {foe}.", "Now it's {foe}.", "{foe} is up."}), fills));
        }
    }

    //  What we do now.
    if (turn.move.empty()){
        return line.empty() ? std::string(pick({"We attack!", "Go for it!", "Attack!"})) : line;
    }
    const Fills fills = {{"move", turn.move}};
    if (turn.same_move && !turn.new_foe){
        add(line, fill(pick({"{move} again!", "Once more: {move}!", "One more {move}.", "Same again, {move}!", "Another {move}!"}), fills));
    }else if (turn.first || turn.new_foe){
        add(line, fill(pick({
            "We go with {move}.", "{move}, go!", "Let's use {move}.", "{move} it is!", "I say {move}!", "Time for {move}.",
        }), fills));
    }else{
        add(line, fill(pick({"Now {move}!", "Next up: {move}.", "Let's try {move}.", "This time {move}.", "And now {move}."}), fills));
    }
    return line;
}


std::string Words::over(const Fight& fight){
    if (fight.end == End::NONE){
        return "";
    }
    std::string line;
    if (fight.wild && fight.end == End::WON && !fight.big){
        //  The move that did it: the one that was used most.
        std::string move;
        size_t times = 0;
        for (const auto& item : fight.moves){
            if (item.second > times){
                move = item.first;
                times = item.second;
            }
        }
        const Fills fills = {
            {"foe", fight.foes.empty() ? std::string("Pokemon") : fight.foes.back().name},
            {"move", move}, {"turns", std::to_string(fight.turns)},
        };
        if (fight.turns == 0){
            line = fill(pick({"We beat the wild {foe}!", "The wild {foe} is down!"}), fills);
        }else if (fight.turns == 1 && !move.empty()){
            line = fill(pick({
                "The wild {foe} is down after one {move}!", "One {move} and the wild {foe} was done.",
                "We beat the wild {foe} with a single {move}!", "That was quick: one {move} for the wild {foe}.",
            }), fills);
        }else if (fight.turns == 1){
            line = fill(pick({"We beat the wild {foe} in one move!", "One move and the wild {foe} was done."}), fills);
        }else{
            line = fill(pick({
                "We beat the wild {foe} in {turns} moves!", "That's the wild {foe} beaten, in {turns} moves.",
                "The wild {foe} is down! It took {turns} moves.",
            }), fills);
            if (times * 2 > fight.turns && times > 1){
                add(line, fill(pick({"Mostly {move}.", "{move} did most of the work."}), fills));
            }
        }
    }else if (fight.end == End::WON && !fight.big){
        //  A trainer on the way: who and how many. The next one may stand a few
        //  steps away, so not the whole overview.
        Fight brief = fight;
        brief.own.clear();
        brief.own_unknown = true;
        brief.moves.clear();
        brief.hp = -1;
        brief.heals = 0;
        brief.x_items = 0;
        brief.own_down = 0;
        line = FightRecap::fight_recap(brief, 260);
    }else{
        //  (Its HP left is in there; a catch has none.)
        line = FightRecap::fight_recap(fight, 260);
    }

    //  The damage. (Who lost has none left.)
    if (fight.end == End::LOST){
        return line;
    }
    const bool told = fight.end == End::WON && fight.big;
    const Fills fills = {{"lost", part_of(fight.lost)}, {"lost%", percent(fight.lost)}, {"left", percent(fight.hp)}};
    if (fight.lost >= NO_DIFFERENCE){
        if (told || fight.hp <= 0){
            add(line, fill(pick({"It cost us {lost} of our HP.", "We took {lost%} damage."}), fills));
        }else{
            add(line, fill(pick({
                "It cost us {lost} of our HP, {left} left.", "We took {lost%} damage and have {left} left.",
                "We lost {lost%} HP and are at {left}.",
            }), fills));
        }
    }else if (fight.lost >= 0){
        add(line, fight.hp >= 0.99
            ? pick({"Not a scratch on us!", "We took no damage at all.", "And we are still at full HP."})
            : pick({"We took no damage at all.", "And we did not get hurt.", "And that without any damage."})
        );
    }else if (!told && fight.hp > 0){
        add(line, fill(pick({"We have {left} of our HP left.", "We are at {left} HP."}), fills));
    }
    if (!told){
        if (fight.own_down > 0){
            add(line, std::to_string(fight.own_down) + " of ours fainted.");
        }
        if (fight.heals > 0){
            add(line, fight.heals == 1 ? std::string("We used a healing item.") : "We used " + std::to_string(fight.heals) + " healing items.");
        }
    }
    return line;
}



int64_t Pace::fresh_ms(Kind kind){
    switch (kind){
    //  (Ten seconds or more until the first move.)
    case Kind::BEGINS:      return 7000;
    case Kind::TURN:        return 5000;
    case Kind::FOE_DOWN:    return 4000;
    case Kind::CATCHING:    return 6000;
    case Kind::BALL:        return 4000;
    case Kind::HEAL:        return 4000;
    case Kind::X_ITEM:      return 4000;
    case Kind::LEFT:        return 6000;
    case Kind::OVER:        return 12000;
    }
    return 0;
}
void Pace::add(const Moment& moment){
    m_moment = moment;
    m_waits = true;
}
bool Pace::take(Moment& out, int64_t now, int64_t voice_ms){
    if (!m_waits){
        return false;
    }
    if (now - m_moment.when > fresh_ms(m_moment.kind)){
        m_waits = false;
        return false;
    }
    if (voice_ms > VOICE_ENDS_MS){
        return false;
    }
    m_waits = false;
    out = std::move(m_moment);
    return true;
}



std::string fight_talk_test_failures(){
    std::string failures;
    const auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += "Fight talk: " + what + "\n";
        }
    };
    //  Every line that can come of it.
    const auto lines_of = [&](const Moment& moment){
        std::set<std::string> lines;
        for (uint32_t seed = 1; seed <= 8; seed++){
            Words words(seed);
            for (int c = 0; c < 40; c++){
                lines.insert(words.line(moment));
            }
        }
        for (const std::string& line : lines){
            const bool plain = std::all_of(line.begin(), line.end(), [](char ch){ return ch >= 0x20 && ch < 0x7f; });
            check(!line.empty() && plain && line.find_first_of("{}") == std::string::npos, "a line as it should not be: \"" + line + "\"");
            check(line.find("  ") == std::string::npos && (line.back() == '.' || line.back() == '!' || line.back() == '?'), "the sentences of \"" + line + "\"");
            check(line.size() <= (moment.kind == Kind::OVER ? 280u : 150u), "too long to say in time: \"" + line + "\"");
        }
        return lines;
    };
    const auto all_have = [&](const std::set<std::string>& lines, std::initializer_list<const char*> any, const std::string& what){
        for (const std::string& line : lines){
            check(
                std::any_of(any.begin(), any.end(), [&](const char* text){ return line.find(text) != std::string::npos; }),
                what + ": \"" + line + "\""
            );
        }
    };

    //  The start.
    {
        Moment wild;
        wild.wild = true;
        const std::set<std::string> lines = lines_of(wild);
        check(lines.size() == 12 && lines.count("Hey, looks like we are going to have a wild battle!") == 1, "how a wild battle starts");
        all_have(lines, {"wild", "Wild"}, "a wild battle");
        wild.foe = "Ekans";
        all_have(lines_of(wild), {"an Ekans", "An Ekans"}, "a wild one with its name");
        Moment trainer;
        trainer.label = "Lt. Surge";
        all_have(lines_of(trainer), {"Lt. Surge"}, "a gym leader");
        trainer.label = "Trainer 4 on Route3";
        all_have(lines_of(trainer), {"trainer"}, "a trainer");
    }

    //  A fight as a program notes it.
    FightRecap::FightNotes notes;
    Moment turn;
    turn.kind = Kind::TURN;
    turn.wild = true;
    const auto picks = [&](const char* move, double foe_hp, double own_hp){
        notes.foe("GEODUDE");
        notes.foe_hp(foe_hp);
        notes.own_hp(own_hp, true);
        notes.move(move);
        turn.turn = notes.turn();
        return lines_of(turn);
    };
    {
        notes.start();
        notes.own_hp(0.3, false);       //  Not in the menu yet: not looked at.
        all_have(picks("WATER GUN", 1, 1), {"Water Gun"}, "the first move");
        all_have(lines_of(turn), {"Geodude"}, "who it is");
        check(turn.turn.first && turn.turn.new_foe && turn.turn.own_before < 0 && turn.turn.last_move.empty(), "the first turn has no last one");

        std::set<std::string> lines = picks("WATER GUN", 0.42, 0.9);
        check(turn.turn.same_move && turn.turn.foe_before == 1 && turn.turn.foe_now == 0.42 && turn.turn.own_before == 1, "the second turn");
        all_have(lines, {"58%", "42%"}, "the damage to it");
        all_have(lines, {"10%", "90%"}, "the damage to us");
        all_have(lines, {"Water Gun"}, "the move");

        lines = picks("SURF", 0.42, 0.2);
        all_have(lines, {"no damage", "No damage", "did nothing"}, "no damage");
        all_have(lines, {"20%"}, "few HP left");
        all_have(lines, {"Surf"}, "another move");

        lines = picks("SURF", 0.09, 0.2);
        all_have(lines, {"9%"}, "almost down");
        lines = picks("SURF", 0.8, 0.2);
        all_have(lines, {"80%"}, "it healed itself");

        //  An item: the bar before it says nothing.
        notes.heal();
        lines = picks("SURF", 0.5, 0.95);
        check(turn.turn.own_before < 0 && turn.turn.own_now == 0.95, "after an item");
        all_have(lines, {"30%", "50%"}, "the hit before the item");

        //  The bar of the foe was not read, or its name.
        picks("SURF", -1, 0.95);
        check(turn.turn.foe_now < 0, "a bar that was not read");
        notes.foe_hp(0.1);
        notes.own_hp(0.95, true);
        notes.move("SURF");
        check(notes.turn().last_move.empty(), "a foe whose name was not read may be another one");

        //  Our bar was not read this time: the next line has both turns.
        notes.foe("GEODUDE");
        notes.foe_hp(0.5);
        notes.move("SURF");
        turn.turn = notes.turn();
        check(turn.turn.own_now < 0, "a bar of ours that was not read");
        for (const std::string& line : lines_of(turn)){
            check(line.find("touch us") == std::string::npos && line.find("95%") == std::string::npos, "our HP is not known: \"" + line + "\"");
        }
        picks("SURF", 0.4, 0.8);
        check(turn.turn.own_before == 0.95 && turn.turn.own_now == 0.8, "the damage of two turns");
        notes.heal();

        //  A move that did not happen: no damage of it.
        picks("SURF", 0.1, 0.95);
        notes.no_move();
        picks("TACKLE", 0.1, 0.95);
        check(turn.turn.last_move.empty() && turn.turn.own_before < 0, "after a move that did not happen");
        check(turn.turn.move == "Tackle", "the move instead of it");

        //  The list of moves was open once more, but that move did happen: the
        //  press that ended the text opened it. (FireRed, 29 December 2026:
        //  half of the wild fights on Route 24.)
        notes.no_move();
        lines = picks("SURF", 0.04, 0.95);
        check(turn.turn.last_move == "Tackle" && turn.turn.foe_before == 0.1 && turn.turn.foe_now == 0.04, "a move that did happen");
        notes.no_move();
        check(notes.finish(End::WON, true, "Route 1").moves.count("Surf") == 1, "the last one did not");
    }
    //  A trainer's second one.
    {
        notes.start();
        turn.wild = false;
        all_have(picks("SURF", 1, 1), {"Geodude"}, "the trainer's first one");
        notes.foe_down();
        notes.foe("ONIX");
        notes.foe_hp(1);
        notes.own_hp(0.75, true);
        notes.move("SURF");
        turn.turn = notes.turn();
        check(turn.turn.new_foe && turn.turn.foe_number == 2 && turn.turn.last_move.empty(), "the trainer's second one");
        const std::set<std::string> lines = lines_of(turn);
        all_have(lines, {"Onix"}, "the second one's name");
        all_have(lines, {"a quarter", "25%", "75%"}, "what the first one did to us");
        //  Without the name of the move, there is still something to say.
        notes.foe("ONIX");
        notes.foe_hp(0.6);
        notes.move("");
        turn.turn = notes.turn();
        all_have(lines_of(turn), {"40%", "60%"}, "a move whose name was not read");
        notes.move("");
        turn.turn = notes.turn();
        check(!lines_of(turn).empty(), "nothing was read");
        //  Another of the same kind, and its text was missed.
        turn.turn = Turn();
        turn.turn.foe = "Onix";
        turn.turn.last_move = turn.turn.move = "Surf";
        turn.turn.same_move = true;
        turn.turn.foe_before = 0.2;
        turn.turn.foe_now = 1;
        for (const std::string& line : lines_of(turn)){
            check(line.find("100%") == std::string::npos, "no healing that may be another one: \"" + line + "\"");
        }
    }

    //  The rest.
    for (Kind kind : {Kind::FOE_DOWN, Kind::CATCHING, Kind::BALL, Kind::HEAL, Kind::X_ITEM, Kind::LEFT}){
        Moment moment;
        moment.kind = kind;
        check(!lines_of(moment).empty() && Pace::fresh_ms(kind) > 0, "a line for each");
        moment.foe = "Ekans";
        if (kind == Kind::FOE_DOWN || kind == Kind::CATCHING || kind == Kind::LEFT){
            const std::set<std::string> lines = lines_of(moment);
            check(std::any_of(lines.begin(), lines.end(), [](const std::string& line){ return line.find("Ekans") != std::string::npos; }), "its name");
        }
    }

    //  The overview.
    {
        Moment over;
        over.kind = Kind::OVER;
        over.wild = true;
        notes.start();
        notes.foe("PIDGEY");
        notes.own_hp(0.9, true);
        notes.move("SURF");
        over.fight = notes.finish(End::WON, true, "Route 1");
        over.fight.hp = 0.9;
        check(over.fight.lost == 0, "no HP lost");
        std::set<std::string> lines = lines_of(over);
        all_have(lines, {"wild Pidgey"}, "who was beaten");
        all_have(lines, {"Surf"}, "with what");
        all_have(lines, {"without any damage", "no damage", "not get hurt"}, "no damage at the end");

        notes.foe("PIDGEY");
        notes.own_hp(0.7, true);
        notes.move("SURF");
        notes.own_hp(0.6, false);
        over.fight = notes.finish(End::WON, true, "Route 1");
        over.fight.hp = 0.6;
        lines = lines_of(over);
        all_have(lines, {"2 moves"}, "how long it took");
        all_have(lines, {"30%"}, "the HP that it cost");
        all_have(lines, {"60%"}, "the HP left");

        //  Healed on the way: how much was lost is not one number.
        notes.heal();
        notes.own_hp(1, true);
        over.fight = notes.finish(End::WON, true, "Route 1");
        over.fight.hp = 1;
        check(over.fight.lost < 0, "no loss of two bars together");
        all_have(lines_of(over), {"100%"}, "the HP left after an item");

        notes.start();
        notes.foe("ONIX");
        notes.own_hp(1, true);
        notes.move("SURF");
        notes.own_hp(0.88, false);
        over.fight = notes.finish(End::WON, false, "Trainer 1 on Route3");
        over.fight.hp = 0.88;
        lines = lines_of(over);
        all_have(lines, {"We beat a trainer on Route 3 in 1 move! Onix went down."}, "a trainer");
        all_have(lines, {"12%"}, "what the trainer cost");
        all_have(lines, {"88%"}, "the HP left after a trainer");
        for (const std::string& line : lines){
            check(line.size() <= 130, "too long for a trainer on the way: \"" + line + "\"");
        }
        over.fight.end = End::NONE;
        check(Words(1).line(over).empty(), "no fight: nothing");
    }

    //  Not twice the same one after the other.
    {
        Words words(7);
        Moment wild;
        wild.wild = true;
        std::string before;
        std::string before_that;
        for (int c = 0; c < 200; c++){
            const std::string line = words.line(wild);
            check(line != before && line != before_that, "the same line again: " + line);
            before_that = std::exchange(before, line);
        }
    }

    //  The pace: a turn waits for the voice, and newer news takes its place.
    {
        Pace pace;
        Moment out;
        Moment moment;
        moment.kind = Kind::BEGINS;
        moment.when = 10000;
        check(!pace.waiting() && !pace.take(out, 10000, 0), "nothing to say");
        pace.add(moment);
        check(pace.take(out, 10100, 0) && out.kind == Kind::BEGINS && !pace.waiting(), "said at once");
        moment.kind = Kind::TURN;
        moment.when = 12000;
        pace.add(moment);
        check(!pace.take(out, 12000, 1500) && pace.waiting(), "not while the voice talks");
        moment.kind = Kind::FOE_DOWN;
        moment.when = 13000;
        pace.add(moment);
        check(pace.take(out, 13500, 200) && out.kind == Kind::FOE_DOWN && !pace.waiting(), "the newest, as the voice ends");
        moment.kind = Kind::TURN;
        moment.when = 20000;
        pace.add(moment);
        check(!pace.take(out, 20000 + Pace::fresh_ms(Kind::TURN) + 1, 0) && !pace.waiting(), "not when it is long over");
    }
    return failures;
}


}
}
}
