/*  AIPlaysAll AI Plays: the experts for games that are only seen, their tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Balatro: hands that were worked out by hand from the rules. Suika Game: a
 *  made-up game that is drawn here. NEITHER WAS EVER TRIED WITH THE GAME ITSELF.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_BalatroScore.h"
#include "ClaudePlays_ScreenExperts.h"
#include "ClaudePlays_Suika.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using std::chrono::milliseconds;


//
//  Balatro.
//

//  "KH, 10S glass": the cards, by commas.
std::vector<Balatro::Card> cards_of(const std::string& text){
    std::vector<Balatro::Card> cards;
    size_t at = 0;
    while (at < text.size()){
        const size_t comma = std::min(text.find(',', at), text.size());
        Balatro::Card card;
        std::string why;
        if (Balatro::read_card(text.substr(at, comma - at), card, why)){
            cards.push_back(card);
        }
        at = comma + 1;
    }
    return cards;
}
std::vector<Balatro::Joker> jokers_of(const std::string& text){
    std::vector<Balatro::Joker> jokers;
    size_t at = 0;
    while (at < text.size()){
        const size_t comma = std::min(text.find(',', at), text.size());
        jokers.push_back(Balatro::read_joker(text.substr(at, comma - at)));
        at = comma + 1;
    }
    return jokers;
}

class Test_BalatroHands : public UnitTest{
public:
    Test_BalatroHands()
        : UnitTest("AIPlaysAll::ClaudePlays Balatro - the kind of a hand and which cards count")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Balatro::HandType;
        struct Case{
            const char* cards;
            const char* jokers;
            HandType type;
            const char* counts;
        };
        const Case cases[] = {
            {"KH", "", HandType::HIGH_CARD, "1"},
            {"2H, 9S, KD, 4C, 7S", "", HandType::HIGH_CARD, "00100"},
            {"KH, 2S, KD", "", HandType::PAIR, "101"},
            {"KH, 2S, KD, 2C, 5C", "", HandType::TWO_PAIR, "11110"},
            {"KH, 2S, KD, KC, 5C", "", HandType::THREE_OF_A_KIND, "10110"},
            {"KH, KS, KD, KC, 5C", "", HandType::FOUR_OF_A_KIND, "11110"},
            {"KH, 2S, KD, 2C, KC", "", HandType::FULL_HOUSE, "11111"},
            {"5H, 6S, 7D, 8C, 9C", "", HandType::STRAIGHT, "11111"},
            {"AH, 2S, 3D, 4C, 5C", "", HandType::STRAIGHT, "11111"},
            {"AH, KS, QD, JC, 10C", "", HandType::STRAIGHT, "11111"},
            {"QH, KS, AD, 2C, 3C", "", HandType::HIGH_CARD, "00100"},
            {"2H, 9H, KH, 4H, 7H", "", HandType::FLUSH, "11111"},
            {"2H, 9H, KH, 4S wild, 7H", "", HandType::FLUSH, "11111"},
            {"2H, 9H, KH, 4S wild debuffed, 7H", "", HandType::HIGH_CARD, "00100"},
            {"2H, 9H, KH, 4D, 7D", "Smeared Joker", HandType::FLUSH, "11111"},
            {"5H, 6H, 7H, 8H, 9H", "", HandType::STRAIGHT_FLUSH, "11111"},
            {"KH, KS, KD, KC, KC", "", HandType::FIVE_OF_A_KIND, "11111"},
            {"KH, KH, 2H, KH, 2H", "", HandType::FLUSH_HOUSE, "11111"},
            {"KH, KH, KH, KH, KH", "", HandType::FLUSH_FIVE, "11111"},
            {"2H, 9H, KH, 4H, 7S", "", HandType::HIGH_CARD, "00100"},
            {"2H, 9H, KH, 4H, 7S", "Four Fingers", HandType::FLUSH, "11110"},
            {"5H, 6S, 7D, 8C, KC", "Four Fingers", HandType::STRAIGHT, "11110"},
            {"5H, 6S, 7D, 8C", "Four Fingers", HandType::STRAIGHT, "1111"},
            {"2H, 4S, 6D, 8C, 10C", "Shortcut", HandType::STRAIGHT, "11111"},
            {"2H, 5S, 6D, 8C, 10C", "Shortcut", HandType::HIGH_CARD, "00001"},
            {"AH, 3S, 4D, 5C, 7C", "Shortcut", HandType::STRAIGHT, "11111"},
            {"KH, stone, KD", "", HandType::PAIR, "111"},
            {"stone, stone", "", HandType::HIGH_CARD, "11"},
            {"2H, 2S, 9D", "Splash", HandType::PAIR, "111"},
        };
        for (const Case& item : cases){
            Balatro::Table table;
            table.jokers = jokers_of(item.jokers);
            const std::vector<Balatro::Card> cards = cards_of(item.cards);
            bool counts[5] = {};
            const HandType type = Balatro::hand_type(table, cards.data(), cards.size(), counts);
            std::string which;
            for (size_t index = 0; index < cards.size(); index++){
                which += counts[index] ? '1' : '0';
            }
            if (type != item.type || which != item.counts){
                return std::string(item.cards) + " (" + item.jokers + "): " + Balatro::hand_facts(type).name + " " + which;
            }
        }
        return true;
    }
};

class Test_BalatroScores : public UnitTest{
public:
    Test_BalatroScores()
        : UnitTest("AIPlaysAll::ClaudePlays Balatro - scores that were worked out by hand")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Balatro::Boss;
        using Balatro::HandType;
        struct Case{
            const char* played;
            const char* held;
            const char* jokers;
            double score;
        };
        const Case cases[] = {
            //  (10 + 11 + 11) x 2.
            {"AS, AH", "", "", 64},
            //  (100 + 51) x 8.
            {"AS, KS, QS, JS, 10S", "", "", 1208},
            //  (160 + 50) x 16, (140 + 50) x 14, (120 + 50) x 12.
            {"KH, KH, KH, KH, KH", "", "", 3360},
            {"KH, KH, KH, QH, QH", "", "", 2660},
            {"KH, KH, KS, KC, KD", "", "", 2040},
            //  A full house has a pair, two pairs and three of a kind in it:
            //  90 x (4 + 8 + 12 + 10).
            {"KH, KD, KS, QC, QD", "", "Jolly Joker, Zany Joker, Mad Joker", 3060},
            //  (35 + 38) x (4 + 5 x 3).
            {"AH, KH, 9H, 5H, 3H", "", "Lusty Joker", 1387},
            //  (5 + 10 + 50) x 1.
            {"KH, stone", "", "", 65},
            //  (10 + 4 + 30) x 2.
            {"2H, 2S, KD, QC, JC", "", "Splash", 88},
            //  Glass first: (2 x 2 + 4), mult first: (2 + 4) x 2; 30 chips.
            {"KH glass, KS mult", "", "", 240},
            {"KS mult, KH glass", "", "", 360},
            //  (10 + 60 + 60 + 10) x 2: Foil and Bonus.
            {"KH foil, KS bonus", "", "", (10 + 60 + 40) * 2},
            //  The first card four times: Red Seal and Hanging Chad.
            {"KH red_seal, KS", "", "Hanging Chad", 120},
            //  14 x (2 x 1.5 x 1.5), and once more with Mime.
            {"2H, 2S", "KD steel", "Baron", 63},
            {"2H, 2S", "KD steel", "Baron, Mime", 141},
            //  32 x (2 + 2 x 3); a stone is not the lowest.
            {"AS, AH", "9D, 3D, stone", "Raised Fist", 256},
            //  32 x 2 x 3 with only black cards held.
            {"AS, AH", "9S, 3C", "Blackboard", 192},
            {"AS, AH", "9S, 3H", "Blackboard", 64},
            {"AS, AH", "", "Blackboard", 192},
            {"AS, AH", "QS, QH", "Shoot the Moon", 32 * 28},
            //  20 x ((2 + 4) x 2 x 2): a Blueprint does what is right of it.
            {"5H, 5S", "", "Joker, Blueprint, The Duo", 480},
            //  Multiplied before it is added: 20 x (2 x 2 x 2 + 4).
            {"5H, 5S", "", "Blueprint, The Duo, Joker", 240},
            {"5H, 5S", "", "The Duo, Joker, Brainstorm", 320},
            //  Nothing is right of the last one, and a circle has no end.
            {"5H, 5S", "", "Joker, Blueprint", 120},
            {"5H, 5S", "", "Brainstorm, Blueprint", 40},
            {"5H, 5S", "", "Joker debuffed, Blueprint", 40},
            //  16 x (2 + 8 + 8) x 1.5 for the one uncommon joker.
            {"3H, 3S", "", "Baseball Card, Fibonacci", 432},
            //  30 x ((2 + 5) x 2 + 5).
            {"KH, KS", "", "Smiley Face, Photograph", 570},
            //  The first face card is the second card that counts.
            {"2S, 2H, KH, KS", "", "Photograph", (20 + 24) * 4},
            //  The glass goes: 30 x 2 x 1.2.
            {"KH glass, KS glass", "", "Vampire", 72},
            {"KH glass, KS glass", "", "Vampire X1.5", 102},
            //  (30 + 35 + 45) x 4: a Runner grows before it counts.
            {"5H, 6S, 7D, 8C, 9C", "", "Runner +30", 440},
            {"5H, 5S", "", "Runner +30", 100},
            //  14 x (2 + 7), and back to nothing with a king.
            {"2H, 2S", "", "Ride the Bus +6", 126},
            {"KH, KS", "", "Ride the Bus +6", 60},
            {"2H, 2S, 9H, 8H", "", "Square Joker +8", 52},
            {"2H, 2S, 9H, 9S", "", "Spare Trousers +4", (20 + 22) * 8},
            //  (10 + 4 + 16 of the Wee Joker) x 2.
            {"2H, 2S", "", "Wee Joker", 60},
            //  40 x ((2 + 20) of the Half Joker), 5 cards: not.
            {"KH, KS", "", "Half Joker", 660},
            {"KH, KS, 2H, 3H", "", "Half Joker", 60},
            //  Three discards left: 3 x 30 chips; 5 jokers' places.
            {"KH, KS", "", "Banner", 240},
            {"KH, KS", "", "Joker Stencil", 30 * 2 * 5},
            {"KH, KS", "", "Joker Stencil, Joker", 30 * (2 * 4 + 4)},
            {"KH, KS", "", "Abstract Joker, Juggler", 30 * 8},
            {"KH, KS", "", "Swashbuckler, Egg $8, Juggler $2", 30 * 12},
            {"KH, KS", "", "Blue Joker", (30 + 88) * 2},
            //  Foil, Holographic and Polychrome jokers: (30 + 50) x (2 + 4), 30 x (12 + 4), 30 x 6 x 1.5.
            {"KH, KS", "", "Joker foil", 480},
            {"KH, KS", "", "Joker holographic", 480},
            {"KH, KS", "", "Joker polychrome", 270},
            {"KH, KS", "", "The Idol KH", 120},
            {"KH, KS", "", "Ancient Joker spades", 90},
            {"KH, KS", "", "Triboulet", 240},
            {"AH, 10S, 8D, 4C, 2H", "", "Flower Pot, Splash", (5 + 35) * 3},
            {"AH, AC", "", "Seeing Double", 128},
            {"AH, AS", "", "Seeing Double", 64},
            {"AH, AS, AD, AC", "", "The Family, The Trio, The Duo", (60 + 44) * 7 * 24},
            {"10H, 4H", "", "Walkie Talkie, Splash", (5 + 34) * 9},
            {"AH, AS", "", "Odd Todd, Scholar", (32 + 102) * 10},
            {"2C, 2S", "", "Onyx Agate, Arrowhead, Gluttonous Joker, Wrathful Joker", 64 * 15},
            {"KH, KS", "", "Loyalty Card active", 240},
            {"KH, KS", "", "Loyalty Card", 60},
            {"KH, KS", "", "Pareidolia, Scary Face", 180},
            {"2H, 2S", "", "Pareidolia, Scary Face", 148},
            //  Hiker: the second time the card is triggered it has 5 more.
            {"KH red_seal", "", "Hiker", 30},
            {"KH +10", "", "", 25},
            {"KH debuffed, KS", "", "", 40},
            //  Nobody knows it: it counts for nothing, but its edition does.
            {"KH, KS", "", "A Made Up One foil", 160},
        };
        int number = 0;
        for (const Case& item : cases){
            number++;
            Balatro::Table table;
            table.jokers = jokers_of(item.jokers);
            const std::vector<Balatro::Card> played = cards_of(item.played);
            const std::vector<Balatro::Card> held = cards_of(item.held);
            const Balatro::Score score = Balatro::Scorer(table).score(played.data(), played.size(), held.data(), held.size());
            if (std::abs(score.average - item.score) > 0.01 || score.has_chance() || !score.allowed){
                return "number " + std::to_string(number) + ", " + item.played + " | " + item.held + " | " + item.jokers + ": " + std::to_string(score.average) +
                    " and not " + std::to_string(item.score);
            }
        }

        //  What is not in the cards and jokers.
        struct State{
            const char* what;
            const char* played;
            const char* jokers;
            double score;
            void (*set)(Balatro::Table& table);
        };
        const State states[] = {
            {"level 3 of a flush", "AH, KH, 9H, 5H, 3H", "", (65 + 38) * 8, [](Balatro::Table& table){ table.level[(size_t)HandType::FLUSH] = 3; }},
            {"The Arm", "AS, AH", "", 64, [](Balatro::Table& table){ table.level[(size_t)HandType::PAIR] = 2; table.boss = Boss::ARM; }},
            {"The Flint", "AS, AH", "", 27, [](Balatro::Table& table){ table.boss = Boss::FLINT; }},
            {"The Goad", "AS, KS, 9S, 5S, 3S", "Wrathful Joker", 140, [](Balatro::Table& table){ table.boss = Boss::GOAD; }},
            {"The Head and a Wild card", "AS wild, AC", "", 42, [](Balatro::Table& table){ table.boss = Boss::HEAD; }},
            {"The Plant", "KS, KC", "", 20, [](Balatro::Table& table){ table.boss = Boss::PLANT; }},
            {"the Plasma deck", "AS, AH", "", 289, [](Balatro::Table& table){ table.plasma = true; }},
            {"the last hand", "AS, AH", "Dusk, Acrobat", 54 * 6, [](Balatro::Table& table){ table.hands_left = 1; }},
            {"no discards", "AS, AH", "Mystic Summit, Banner", 32 * 17, [](Balatro::Table& table){ table.discards_left = 0; }},
            {"money", "AS, AH", "Bull, Bootstraps", (32 + 24) * 6, [](Balatro::Table& table){ table.money = 12; }},
            {"played before", "AS, AH", "Card Sharp, Supernova", 32 * (6 + 5), [](Balatro::Table& table){
                table.played_now[(size_t)HandType::PAIR] = true;
                table.times_played[(size_t)HandType::PAIR] = 4;
            }},
            {"Obelisk with another hand played most", "AS, AH", "Obelisk X1.4", 102, [](Balatro::Table& table){
                std::fill(std::begin(table.times_played), std::end(table.times_played), 0);
                table.times_played[(size_t)HandType::FLUSH] = 4;
            }},
            {"Obelisk with this one played most", "AS, AH", "Obelisk X1.4", 64, [](Balatro::Table& table){
                std::fill(std::begin(table.times_played), std::end(table.times_played), 0);
                table.times_played[(size_t)HandType::PAIR] = 4;
            }},
        };
        for (const State& item : states){
            Balatro::Table table;
            table.jokers = jokers_of(item.jokers);
            item.set(table);
            const std::vector<Balatro::Card> played = cards_of(item.played);
            const Balatro::Score score = Balatro::Scorer(table).score(played.data(), played.size(), nullptr, 0);
            if (std::abs(score.average - item.score) > 0.01){
                return std::string(item.what) + ": " + std::to_string(score.average) + " and not " + std::to_string(item.score);
            }
        }

        //  A hand that a boss does not let count.
        const std::vector<Balatro::Card> pair = cards_of("AS, AH");
        for (const Boss boss : {Boss::PSYCHIC, Boss::EYE, Boss::MOUTH}){
            Balatro::Table table;
            table.boss = boss;
            table.played_now[(size_t)(boss == Boss::EYE ? HandType::PAIR : HandType::FLUSH)] = true;
            const Balatro::Score score = Balatro::Scorer(table).score(pair.data(), pair.size(), nullptr, 0);
            if (score.allowed || score.average != 0 || score.why.empty()){
                return "a boss that wants another hand";
            }
        }

        //  Chance: 16 x (1, 1 + 20 / 5, 1 + 20), and with every chance doubled.
        for (const bool doubled : {false, true}){
            Balatro::Table table;
            table.jokers = jokers_of(doubled ? "Oops! All 6s" : "");
            const std::vector<Balatro::Card> lucky = cards_of("AS lucky");
            const Balatro::Score score = Balatro::Scorer(table).score(lucky.data(), 1, nullptr, 0);
            if (score.least != 16 || std::abs(score.average - (doubled ? 144 : 80)) > 0.01 || score.most != 336){
                return "a Lucky card: " + std::to_string(score.average);
            }
        }
        {
            Balatro::Table table;
            table.jokers = jokers_of("Misprint, Bloodstone");
            const std::vector<Balatro::Card> hearts = cards_of("AH");
            const Balatro::Score score = Balatro::Scorer(table).score(hearts.data(), 1, nullptr, 0);
            //  16 x (1), 16 x (1.25 + 11.5), 16 x (1.5 + 23).
            if (score.least != 16 || score.average != 204 || score.most != 392){
                return "Misprint and Bloodstone: " + std::to_string(score.average);
            }
        }
        return true;
    }
};

class Test_BalatroTable : public UnitTest{
public:
    Test_BalatroTable()
        : UnitTest("AIPlaysAll::ClaudePlays Balatro - the names of the cards, jokers and bosses")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string report;
        if (Balatro::joker_order_tests(report) != 0){
            return report;
        }
        size_t scoring = 0;
        for (const Balatro::JokerFacts& facts : Balatro::all_jokers()){
            scoring += facts.scores ? 1 : 0;
            const Balatro::Joker joker = Balatro::read_joker(facts.name);
            if (joker.facts() != &facts || joker.guessed || std::string(facts.words).empty()){
                return std::string("the joker ") + facts.name;
            }
        }
        if (Balatro::all_jokers().size() != 150 || scoring < 80){
            return "how many jokers there are: " + std::to_string(scoring);
        }
        const std::pair<const char*, const char*> JOKERS[] = {
            {"greedy joker", "Greedy Joker"}, {"Wiley Joker", "Wily Joker"}, {"Ride the bus (+6 Mult)", "Ride the Bus"},
            {"BLUEPRINT polychrome", "Blueprint"}, {"Driver\xe2\x80\x99s License active", "Driver's License"}, {"Duo", "The Duo"},
            {"Riff-Raff", "Riff-Raff"}, {"8 Ball", "8 Ball"}, {"Cloud 9 $6", "Cloud 9"}, {"Joker", "Joker"}, {"Joker Stencil X3", "Joker Stencil"},
            {"S\xc3\xa9" "ance", "Seance"}, {"Weird Joker", ""}, {"Something Else", ""}, {"", ""},
        };
        for (const auto& item : JOKERS){
            const Balatro::Joker joker = Balatro::read_joker(item.first);
            const std::string name = joker.facts() == nullptr ? "" : joker.facts()->name;
            if (name != item.second){
                return std::string("\"") + item.first + "\" is read as \"" + name + "\"";
            }
        }
        const Balatro::Joker hologram = Balatro::read_joker("Hologram X1.75 negative $5");
        if (!hologram.has_value || hologram.value != 1.75 || hologram.edition != Balatro::Edition::NEGATIVE || hologram.sell_value != 5){
            return "what is told of a joker";
        }
        const std::pair<const char*, const char*> CARDS[] = {
            {"KH", "KH"}, {"10s", "10S"}, {"TS", "10S"}, {"king of hearts", "KH"}, {"Q\xe2\x99\xa0", "QS"}, {"as steel red seal", "AS steel red_seal"},
            {"7C +5 debuffed", "7C +5 debuffed"}, {"stone card", "stone"}, {"?", "? (face down)"}, {"9D gold gold_seal foil", "9D gold foil gold_seal"},
        };
        for (const auto& item : CARDS){
            Balatro::Card card;
            std::string why;
            if (!Balatro::read_card(item.first, card, why) || Balatro::card_name(card) != item.second){
                return std::string("the card \"") + item.first + "\" is read as " + Balatro::card_name(card) + ": " + why;
            }
        }
        for (const char* text : {"", "K", "hearts", "ZH", "1H", "KHH"}){
            Balatro::Card card;
            std::string why;
            if (Balatro::read_card(text, card, why) || why.empty()){
                return std::string("no card: \"") + text + "\"";
            }
        }
        std::string words;
        if (Balatro::read_boss("The Goad", words) != Balatro::Boss::GOAD || words.empty() ||
            Balatro::read_boss("", words) != Balatro::Boss::NONE || Balatro::read_boss("wall", words) != Balatro::Boss::OTHER || words.empty() ||
            Balatro::read_boss("The Nobody", words) != Balatro::Boss::OTHER || !words.empty()
        ){
            return "the names of the bosses";
        }
        if (Balatro::score_text(1234567) != "1,234,567" || Balatro::score_text(4.5) != "4.5" || Balatro::score_text(1.23456e15) != "1.235e15" ||
            Balatro::score_text(999) != "999"
        ){
            return "how a number is written: " + Balatro::score_text(1.23456e15);
        }
        return true;
    }
};

class Test_BalatroAdvice : public UnitTest{
public:
    Test_BalatroAdvice()
        : UnitTest("AIPlaysAll::ClaudePlays Balatro - the best play, the best discard and the tool")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        {
            //  Two pairs: (20 + 30) x 2 = 100 against the pair of kings, 60; the
            //  2 goes along for nothing.
            Balatro::Table table;
            const std::vector<Balatro::Card> hand = cards_of("KH, KD, 5S, 5C, 2D, 7H, 9C, JS");
            const std::vector<Balatro::Play> plays = Balatro::best_plays(table, hand);
            if (plays.size() != 3 || plays[0].score.type != Balatro::HandType::TWO_PAIR || plays[0].score.average != 100 ||
                plays[0].cards != std::vector<size_t>{0, 1, 2, 3} || plays[1].score.average != 60 || plays[2].score.average != 15
            ){
                return "the best plays";
            }
            if (Balatro::free_riders(table, hand, plays[0]) != std::vector<size_t>{4}){
                return "what can be played along";
            }
        }
        {
            //  The order of the cards and of the jokers.
            Balatro::Table table;
            const std::vector<Balatro::Card> hand = cards_of("KH glass, KS mult");
            const Balatro::Play play = Balatro::best_order(table, hand, Balatro::Play{{0, 1}, {}});
            if (play.cards != std::vector<size_t>{1, 0} || play.score.average != 360){
                return "the order of the cards";
            }
            table.jokers = jokers_of("The Duo, Joker");
            const std::vector<Balatro::Card> plain = cards_of("5H, 5S");
            double average = 0;
            if (Balatro::best_joker_order(table, plain, Balatro::Play{{0, 1}, {}}, average) != std::vector<size_t>{1, 0} || average != 240){
                return "the order of the jokers";
            }
            table.jokers = jokers_of("Joker, The Duo");
            if (!Balatro::best_joker_order(table, plain, Balatro::Play{{0, 1}, {}}, average).empty()){
                return "jokers that are in their order already";
            }
        }
        {
            //  One card for a flush: 9 of the 47 cards that are left.
            Balatro::Table table;
            const std::vector<Balatro::Card> hand = cards_of("AS, KS, 9S, 4S, 2D");
            std::vector<Balatro::Card> deck = Balatro::standard_deck();
            deck.erase(std::remove_if(deck.begin(), deck.end(), [&](const Balatro::Card& card){
                return std::find(hand.begin(), hand.end(), card) != hand.end();
            }), deck.end());
            const std::vector<Balatro::Discard> discards = Balatro::best_discards(table, hand, deck, 1000, 250, 3);
            if (discards.empty() || discards[0].cards != std::vector<size_t>{4} || !discards[0].exact ||
                std::abs(discards[0].chance_share - 9.0 / 47) > 1e-9 || discards[0].chance_all != 0
            ){
                return "one card for a flush";
            }
        }
        {
            //  Four cards for a flush: 1 - (35 x 34 x 33 x 32) / (44 x 43 x 42 x 41) = 0.614, and
            //  a full house now and then.
            Balatro::Table table;
            const std::vector<Balatro::Card> hand = cards_of("AS, KS, 9S, 4S, 2D, 7H, JC, 5C");
            std::vector<Balatro::Card> deck = Balatro::standard_deck();
            deck.erase(std::remove_if(deck.begin(), deck.end(), [&](const Balatro::Card& card){
                return std::find(hand.begin(), hand.end(), card) != hand.end();
            }), deck.end());
            const std::vector<Balatro::Discard> discards = Balatro::best_discards(table, hand, deck, 1000, 250, 3);
            if (discards.size() != 3 || discards[0].cards != std::vector<size_t>{4, 5, 6, 7} ||
                discards[0].chance_share < 0.57 || discards[0].chance_share > 0.68
            ){
                return "four cards for a flush: " + (discards.empty() ? std::string("none") : std::to_string(discards[0].chance_share));
            }
        }

        //  The tool.
        const PlayResult result = balatro_score_hand(
            "{\"cards\": [\"KH\", \"KD\", \"5S\", \"5C\", \"2D\", \"7H\", \"9C\", \"JS\"], \"jokers\": [\"Joker\", \"Nobody Knows Me\", \"Golden Joker\"],"
            "\"levels\": {\"two pair\": 2}, \"target\": 250, \"hands_left\": 1, \"discards_left\": 2}"
        );
        //  (20 + 20 + 30) x (2 + 1 + 4).
        for (const char* words : {"1. Two Pair (level 2): KH, KD, 5S, 5C = 490.", "Two Pair at level 2: 40 x 3; ", "Nobody Knows Me", "NOT COUNTED", "Golden Joker", "enough even with bad luck"}){
            if (result.is_error || result.text.find(words) == std::string::npos){
                return std::string("the tool does not say \"") + words + "\": " + result.text;
            }
        }
        const PlayResult weak = balatro_score_hand(
            "{\"cards\": [\"AS\", \"KS\", \"9S\", \"4S\", \"2D\", \"7H\", \"JC\", \"5C\"], \"target\": \"1,000\", \"hands_left\": 4, \"discards_left\": 3, \"boss\": \"The Hook\"}"
        );
        for (const char* words : {"Best to throw away", "- 2D, 7H, JC, 5C: ", "Still to score: 1,000 in 4 hands, 250 a hand", "Advice: throw", "The boss: two held cards"}){
            if (weak.is_error || weak.text.find(words) == std::string::npos){
                return std::string("the tool does not say \"") + words + "\": " + weak.text;
            }
        }
        for (const char* input : {"", "{}", "{\"cards\": []}", "{\"cards\": [\"XX\"]}", "{\"cards\": [\"?\"]}", "{\"cards\": [\"KH\"], \"levels\": {\"triple\": 2}}"}){
            if (!balatro_score_hand(input).is_error){
                return std::string("the tool takes ") + input;
            }
        }
        return true;
    }
};



//
//  Suika Game.
//

//  A made-up one, drawn. It knows nothing of how it is looked at: the box, the
//  cloud and how fast that goes are given.
struct SuikaLooks{
    Suika::Box box;
    //  In pixels of a picture of 1280 x 720 for each frame.
    double speed = 5;
    //  How far the cloud is to the right of the fruit.
    double cloud_offset = 14;
    int noise = 4;
    bool only_stick = false;
    //  Another screen: a menu.
    bool menu = false;
    double fruit_scale = 1;
    //  Without the line from the cloud down.
    bool line = true;
};
class SmallSuika : public PlayConsole{
public:
    static constexpr double WIDTH = 1280;
    static constexpr double HEIGHT = 720;

    struct Lying{
        int kind;
        double x;
        double y;
        double radius;
    };
    std::vector<Lying> fruits;
    //  Where each one was let go, in percent of the box.
    std::vector<double> drops;
    std::vector<int> hands{3, 1, 2, 4, 5, 3, 2, 1};
    int presses = 0;

    explicit SmallSuika(SuikaLooks looks)
        : m_looks(looks)
        , m_x((left() + right()) / 2)
    {}

    double left() const{ return m_looks.box.left * WIDTH; }
    double right() const{ return m_looks.box.right * WIDTH; }
    double top() const{ return m_looks.box.top * HEIGHT; }
    double bottom() const{ return m_looks.box.bottom * HEIGHT; }
    double radius_of(int kind) const{ return Suika::kind_size(kind) * (right() - left()) / 2 * m_looks.fruit_scale; }
    int hanging() const{ return hands[drops.size() % hands.size()]; }
    double percent(double x) const{ return (x - left()) / (right() - left()) * 100; }
    void lay(int kind, double x, double y){
        fruits.push_back(Lying{kind, left() + (right() - left()) * x / 100, bottom() - (bottom() - top()) * y / 100, radius_of(kind)});
    }

    virtual const PadLayout& layout() const override{ return pro_controller_layout(); }
    virtual void hold(const PadInput& input, milliseconds duration) override{
        const auto held = [&](const char* button){
            return std::find(input.buttons.begin(), input.buttons.end(), button) != input.buttons.end();
        };
        double way = m_looks.only_stick ? input.stick_x : (held("RIGHT") ? 1 : 0) - (held("LEFT") ? 1 : 0);
        if (m_looks.menu){
            way = 0;
        }
        if (held("A")){
            presses++;
            if (!m_looks.menu && m_time >= m_ready_at){
                let_go();
            }
        }
        pass(duration, way);
    }
    virtual void mash(const std::string&, milliseconds duration) override{ pass(duration, 0); }
    virtual void wait(milliseconds duration) override{ pass(duration, 0); }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        const ImageRGB32 picture = draw();
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }

    ImageRGB32 draw(){
        ImageRGB32 picture((size_t)WIDTH, (size_t)HEIGHT);
        for (size_t y = 0; y < picture.height(); y++){
            for (size_t x = 0; x < picture.width(); x++){
                //  A ground with a pattern.
                const int shade = (int)((x / 40 + y / 40) % 2) * 10;
                picture.pixel(x, y) = color(190 + shade, 150 + shade, 100 + shade);
            }
        }
        if (m_looks.menu){
            block(picture, 400, 200, 880, 500, 0xfff0d8);
            block(picture, 450, m_time % 1000 < 500 ? 260 : 262, 830, 300, 0x5a3a20);
            add_noise(picture);
            return picture;
        }
        //  The box, open at the top, and the panels beside it.
        block(picture, left() - 8, top() - 10, right() + 8, bottom() + 8, 0xe0a040);
        block(picture, left(), top() - 12, right(), bottom(), 0xf8ebbe);
        block(picture, 60, 80, 300, 640, 0xffffff);
        disc(picture, 1080, 160, 90, 0xffffff);
        disc(picture, 1080, 160, 24, Suika::kind_color(hands[(drops.size() + 1) % hands.size()]));
        for (const Lying& fruit : fruits){
            draw_fruit(picture, fruit.kind, fruit.x, fruit.y, fruit.radius);
        }
        if (m_time < m_lands_at){
            const double part = 1 - (double)(m_lands_at - m_time) / FALLS;
            draw_fruit(picture, m_falls.kind, m_falls.x, m_from + (m_falls.y - m_from) * part * part, m_falls.radius);
        }
        const double cloud_y = top() - 62 + 2 * std::sin((double)m_time / 400);
        const bool ready = m_time >= m_ready_at;
        if (ready && m_looks.line){
            block(picture, m_x - 1.5, cloud_y, m_x + 1.5, bottom(), 0xffffff);
        }
        for (const double step : {-34.0, 0.0, 34.0}){
            disc(picture, m_x + m_looks.cloud_offset + step, cloud_y - (step == 0 ? 12 : 0), step == 0 ? 28 : 20, 0xf6f8ff);
        }
        if (ready){
            draw_fruit(picture, hanging(), m_x, cloud_y + 18, radius_of(hanging()));
        }
        add_noise(picture);
        return picture;
    }

private:
    static constexpr int FALLS = 600;

    static uint32_t color(int red, int green, int blue){
        return 0xff000000u | ((uint32_t)red << 16) | ((uint32_t)green << 8) | (uint32_t)blue;
    }
    static void block(ImageRGB32& picture, double x1, double y1, double x2, double y2, uint32_t rgb){
        for (int y = std::max((int)std::ceil(y1), 0); y < std::min((int)std::ceil(y2), (int)picture.height()); y++){
            for (int x = std::max((int)std::ceil(x1), 0); x < std::min((int)std::ceil(x2), (int)picture.width()); x++){
                picture.pixel((size_t)x, (size_t)y) = 0xff000000u | rgb;
            }
        }
    }
    static void disc(ImageRGB32& picture, double x0, double y0, double radius, uint32_t rgb){
        for (int y = std::max((int)(y0 - radius), 0); y <= std::min((int)(y0 + radius), (int)picture.height() - 1); y++){
            for (int x = std::max((int)(x0 - radius), 0); x <= std::min((int)(x0 + radius), (int)picture.width() - 1); x++){
                if ((x - x0) * (x - x0) + (y - y0) * (y - y0) <= radius * radius){
                    picture.pixel((size_t)x, (size_t)y) = 0xff000000u | rgb;
                }
            }
        }
    }
    //  With a face, and a light on it.
    static void draw_fruit(ImageRGB32& picture, int kind, double x, double y, double radius){
        disc(picture, x, y, radius, Suika::kind_color(kind));
        disc(picture, x - radius * 0.3, y, std::max(radius * 0.09, 1.0), 0x302018);
        disc(picture, x + radius * 0.3, y, std::max(radius * 0.09, 1.0), 0x302018);
        disc(picture, x - radius * 0.45, y - radius * 0.5, radius * 0.12, 0xffffff);
    }
    void add_noise(ImageRGB32& picture){
        if (m_looks.noise <= 0){
            return;
        }
        for (size_t y = 0; y < picture.height(); y++){
            for (size_t x = 0; x < picture.width(); x++){
                m_dice = m_dice * 1664525u + 1013904223u;
                const int change = (int)((m_dice >> 16) % (uint32_t)(2 * m_looks.noise + 1)) - m_looks.noise;
                const uint32_t pixel = picture.pixel(x, y);
                const auto moved = [&](int shift){ return std::clamp((int)((pixel >> shift) & 0xff) + change, 0, 255); };
                picture.pixel(x, y) = color(moved(16), moved(8), moved(0));
            }
        }
    }

    void pass(milliseconds duration, double way){
        //  In frames, as a console does.
        m_rest += (double)duration.count();
        const double FRAME = 1000.0 / 60;
        while (m_rest >= FRAME){
            m_rest -= FRAME;
            m_clock += FRAME;
            const double radius = radius_of(hanging());
            m_x = std::clamp(m_x + way * m_looks.speed, left() + radius, right() - radius);
        }
        m_time = (long long)m_clock;
        if (m_falls.kind != 0 && m_time >= m_lands_at){
            fruits.push_back(m_falls);
            m_falls.kind = 0;
        }
    }
    void let_go(){
        const int kind = hanging();
        const double radius = radius_of(kind);
        //  Straight down onto the floor or the first fruit in the way.
        double y = bottom() - radius;
        for (const Lying& fruit : fruits){
            const double reach = fruit.radius + radius;
            const double beside = std::abs(fruit.x - m_x);
            if (beside < reach){
                y = std::min(y, fruit.y - std::sqrt(reach * reach - beside * beside));
            }
        }
        m_falls = Lying{kind, m_x, y, radius};
        m_from = top() - 40;
        m_lands_at = m_time + FALLS;
        m_ready_at = m_time + 900;
        drops.push_back(percent(m_x));
    }

    const SuikaLooks m_looks;
    double m_x;
    double m_rest = 0;
    double m_clock = 0;
    long long m_time = 0;
    long long m_ready_at = 0;
    long long m_lands_at = 0;
    Lying m_falls{0, 0, 0, 0};
    double m_from = 0;
    uint32_t m_dice = 12345;
};

PlayCall drop_at(const std::string& input){
    return PlayCall{"", "drop_at", input};
}

class Test_SuikaDrops : public UnitTest{
public:
    Test_SuikaDrops()
        : UnitTest("AIPlaysAll::ClaudePlays Suika - drops at a place in a drawn game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* name;
            SuikaLooks looks;
        };
        std::vector<Case> cases{{"as it is thought to be", SuikaLooks()}};
        {
            SuikaLooks looks;
            looks.box = Suika::Box{0.32, 0.64, 0.24, 0.95};
            looks.speed = 9;
            looks.cloud_offset = 0;
            cases.push_back({"another place, a quick cloud", looks});
        }
        {
            SuikaLooks looks;
            looks.box = Suika::Box{0.36, 0.665, 0.18, 0.90};
            looks.speed = 3;
            looks.cloud_offset = 22;
            looks.noise = 9;
            cases.push_back({"a slow cloud and much noise", looks});
        }
        {
            SuikaLooks looks;
            looks.only_stick = true;
            looks.line = false;
            looks.cloud_offset = 0;
            cases.push_back({"only the stick, and no line", looks});
        }
        for (const Case& item : cases){
            SmallSuika game(item.looks);
            const std::unique_ptr<GameExpert> expert = make_suika_expert();
            size_t number = 0;
            for (const double x : {50.0, 25.0, 80.0, 0.0, 100.0, 62.5}){
                const int fruit = game.hanging();
                const double edge = game.radius_of(fruit) / (game.right() - game.left()) * 100;
                const PlayResult result = expert->run(
                    drop_at("{\"x\": " + std::to_string(x) + ", \"picture\": " + (number == 0 ? "true" : "false") + "}"), game
                );
                number++;
                const std::string where = std::string(item.name) + ", x " + std::to_string(x) + ": ";
                if (result.is_error || game.drops.size() != number){
                    return where + "nothing fell: " + result.text;
                }
                const double wanted = std::clamp(x, edge, 100 - edge);
                if (std::abs(game.drops.back() - wanted) > 2.5){
                    return where + "fell at " + std::to_string(game.drops.back());
                }
                if (result.image.empty() != (number != 1)){
                    return where + "the picture";
                }
                if (result.text.find(std::string("looked like a ") + Suika::kind_name(fruit)) == std::string::npos ||
                    result.text.find(std::string("Now hangs: ") + Suika::kind_name(game.hanging())) == std::string::npos
                ){
                    return where + "the fruits of the cloud, " + Suika::kind_name(fruit) + " and " + Suika::kind_name(game.hanging()) + ": " + result.text;
                }
            }
        }
        return true;
    }
};

class Test_SuikaBox : public UnitTest{
public:
    Test_SuikaBox()
        : UnitTest("AIPlaysAll::ClaudePlays Suika - what lies in a drawn box, and when nothing is dropped")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        {
            //  One of each kind, a few at a time.
            const std::vector<std::vector<int>> boxes{{11, 7, 3}, {10, 5, 1}, {9, 8, 2}, {6, 4, 3, 1}};
            for (const std::vector<int>& kinds : boxes){
                SmallSuika game{SuikaLooks()};
                double x = 0;
                for (const int kind : kinds){
                    const double size = Suika::kind_size(kind) * 100;
                    game.lay(kind, x + size / 2, size / 2 * (game.right() - game.left()) / (game.bottom() - game.top()));
                    x += size;
                }
                const Suika::BoxView view = Suika::read_box(game.draw(), Suika::Box());
                if (view.fruits.size() != kinds.size()){
                    return "a box with " + std::to_string(kinds.size()) + " fruits: " + std::to_string(view.fruits.size()) + " seen";
                }
                x = 0;
                for (size_t index = 0; index < kinds.size(); index++){
                    const double size = Suika::kind_size(kinds[index]) * 100;
                    const Suika::Fruit& seen = view.fruits[index];
                    if (seen.kind != kinds[index] || std::abs(seen.x - (x + size / 2)) > 3){
                        return std::string("a ") + Suika::kind_name(kinds[index]) + " is seen as " + Suika::kind_name(seen.kind) + " at " + std::to_string(seen.x);
                    }
                    x += size;
                }
                const double high = Suika::kind_size(kinds[0]) * 100 * (game.right() - game.left()) / (game.bottom() - game.top());
                if (std::abs(view.highest - high) > 4){
                    return "the height of the pile: " + std::to_string(view.highest) + " and not " + std::to_string(high);
                }
            }
        }
        {
            //  A menu: no A is pressed on it.
            SuikaLooks looks;
            looks.menu = true;
            SmallSuika game(looks);
            const std::unique_ptr<GameExpert> expert = make_suika_expert();
            const PlayResult result = expert->run(drop_at("{\"x\": 50}"), game);
            if (!result.is_error || game.presses != 0 || result.text.find("Nothing was dropped") == std::string::npos){
                return "a menu: " + result.text;
            }
            for (const char* input : {"{}", "{\"x\": 120}", "{\"x\": \"left\"}", "{\"x\": 50, \"box\": {\"left\": 60, \"right\": 40}}"}){
                if (!expert->run(drop_at(input), game).is_error || game.presses != 0){
                    return std::string("it takes ") + input;
                }
            }
        }
        {
            //  By time only: 5 pixels a frame over the box less the cherry.
            SmallSuika game{SuikaLooks()};
            game.hands = {1};
            const double way = game.right() - game.left() - 2 * game.radius_of(1);
            const std::unique_ptr<GameExpert> expert = make_suika_expert();
            const PlayResult result = expert->run(
                drop_at("{\"x\": 70, \"blind\": true, \"travel_ms\": " + std::to_string((int)(way / 5 * 1000 / 60)) + "}"), game
            );
            if (result.is_error || game.drops.size() != 1 || std::abs(game.drops[0] - 70) > 5 || result.text.find("not seen") == std::string::npos){
                return "by time: " + result.text;
            }
        }
        {
            //  A pile up to the line.
            SmallSuika game{SuikaLooks()};
            game.lay(11, 25, 22);
            game.lay(10, 22, 58);
            game.lay(6, 25, 86);
            const std::unique_ptr<GameExpert> expert = make_suika_expert();
            const PlayResult result = expert->run(drop_at("{\"x\": 80}"), game);
            if (result.is_error || (result.text.find("THAT IS AT THE LINE") == std::string::npos && result.text.find("close to the line") == std::string::npos)){
                return "a high pile: " + result.text;
            }
        }
        return true;
    }
};

}   //  namespace


void add_tests_ScreenExperts(UnitTestDatabase& database){
    database.add<Test_BalatroTable>();
    database.add<Test_BalatroHands>();
    database.add<Test_BalatroScores>();
    database.add<Test_BalatroAdvice>();
    database.add<Test_SuikaDrops>();
    database.add<Test_SuikaBox>();
}



}
}
}
