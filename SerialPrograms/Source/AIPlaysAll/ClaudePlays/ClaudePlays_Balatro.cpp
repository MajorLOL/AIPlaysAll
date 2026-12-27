/*  AIPlaysAll AI Plays: what the program does for the AI in Balatro
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tool "score_hand": the AI tells the cards and jokers that it sees, and
 *  the program does the sum (ClaudePlays_BalatroScore.h). It presses nothing
 *  and reads nothing from the screen.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "ClaudePlays_BalatroScore.h"
#include "ClaudePlays_ScreenExperts.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace Balatro;

const size_t MOST_CARDS = 16;

std::string text_of(const QJsonValue& value){
    if (value.isDouble()){
        const double number = value.toDouble();
        return number == std::floor(number) && std::abs(number) < 1e15 ? std::to_string((long long)number) : std::to_string(number);
    }
    return value.toString().toStdString();
}
//  A whole number that was given as one, or as a text ("$12").
bool whole_of(const QJsonObject& input, const char* name, int& number){
    const QJsonValue value = input.value(QLatin1String(name));
    if (value.isDouble()){
        number = (int)std::clamp(value.toDouble(), -1e9, 1e9);
        return true;
    }
    QString text = value.toString();
    text.remove(',').remove('$').remove(' ');
    bool ok = false;
    const double given = text.toDouble(&ok);
    if (ok){
        number = (int)std::clamp(given, -1e9, 1e9);
    }
    return ok;
}
double number_of(const QJsonObject& input, const char* name){
    const QJsonValue value = input.value(QLatin1String(name));
    if (value.isDouble()){
        return value.toDouble();
    }
    QString text = value.toString();
    text.remove(',').remove(' ');
    return text.toDouble();
}
//  A list of texts; one text with commas is taken for a list too.
std::vector<std::string> texts_of(const QJsonObject& input, const char* name){
    std::vector<std::string> texts;
    const QJsonValue value = input.value(QLatin1String(name));
    if (value.isArray()){
        for (const QJsonValue& item : value.toArray()){
            texts.push_back(text_of(item));
        }
    }else if (value.isString()){
        for (const QString& item : value.toString().split(',', Qt::SkipEmptyParts)){
            texts.push_back(item.trimmed().toStdString());
        }
    }
    return texts;
}

std::string joined(const std::vector<std::string>& texts, const char* between){
    std::string all;
    for (const std::string& text : texts){
        all += (all.empty() ? "" : between) + text;
    }
    return all;
}
std::string cards_text(const std::vector<Card>& hand, const std::vector<size_t>& cards){
    std::vector<std::string> names;
    for (const size_t index : cards){
        names.push_back(card_name(hand[index]));
    }
    return joined(names, ", ");
}
std::string percent_text(double chance){
    if (chance > 0 && chance < 0.01){
        return "under 1%";
    }
    if (chance < 1 && chance > 0.99){
        return "over 99%";
    }
    return std::to_string((int)(chance * 100 + 0.5)) + "%";
}

PlayResult refused(std::string why){
    PlayResult result;
    result.is_error = true;
    result.text = std::move(why);
    return result;
}


//  What the AI told, as the sum takes it.
struct Told{
    Table table;
    std::vector<Card> hand;
    std::vector<Card> deck;
    double target = 0;
    std::string boss_words;
    //  What the AI has to know of how it was taken.
    std::vector<std::string> remarks;
};

//  False: "why" says what is wrong with it.
bool read_told(const QJsonObject& input, Told& told, std::string& why){
    for (const std::string& text : texts_of(input, "cards")){
        Card card;
        if (!read_card(text, card, why)){
            return false;
        }
        told.hand.push_back(card);
    }
    if (told.hand.empty()){
        why = "\"cards\" is empty: name the cards in the hand from left to right, as [\"AS\", \"10H glass\", ...]";
        return false;
    }
    if (told.hand.size() > MOST_CARDS){
        why = "more than " + std::to_string(MOST_CARDS) + " cards in the hand";
        return false;
    }
    if (std::none_of(told.hand.begin(), told.hand.end(), [](const Card& card){ return card.known(); })){
        why = "not one of the cards is known";
        return false;
    }

    std::vector<std::string> not_known;
    std::vector<std::string> not_counted;
    std::vector<std::string> no_number;
    std::vector<std::string> taken_as;
    for (const std::string& text : texts_of(input, "jokers")){
        Joker joker = read_joker(text);
        const JokerFacts* facts = joker.facts();
        if (facts == nullptr){
            not_known.push_back("\"" + text + "\"");
        }else{
            const std::string name = facts->name;
            if (joker.guessed){
                taken_as.push_back("\"" + text + "\" as " + name);
            }
            if (!facts->scores){
                not_counted.push_back(name + " (" + facts->words + ")");
            }
            //  Where the program cannot work it out from the rest.
            const bool worked_out =
                name == "Abstract Joker" || name == "Blue Joker" || name == "Joker Stencil" || name == "Swashbuckler" ||
                name == "Loyalty Card" || name == "Driver's License";
            if (facts->has_number && !joker.has_value && !worked_out && !joker.debuffed){
                no_number.push_back(name);
            }
            if ((name == "The Idol" && (joker.rank == 0 || joker.suit == Suit::NONE)) || (name == "Ancient Joker" && joker.suit == Suit::NONE)){
                told.remarks.push_back(name + " counts for nothing here, as its " + (name == "The Idol" ? "card" : "suit") +
                    " of this round was not told (\"" + name + (name == "The Idol" ? " KH" : " hearts") + "\").");
            }
            if (name == "Loyalty Card" && !joker.active){
                told.remarks.push_back("Loyalty Card counts for nothing here: write \"Loyalty Card active\" when its card says so.");
            }
            if (name == "Driver's License" && !joker.active){
                told.remarks.push_back("Driver's License counts for nothing here: write \"Driver's License active\" with 16 enhanced cards or more in the deck.");
            }
        }
        told.table.jokers.push_back(std::move(joker));
    }
    if (!not_known.empty()){
        told.remarks.push_back("NOT COUNTED, as the program does not know these jokers: " + joined(not_known, ", ") + ". Reckon with them yourself.");
    }
    if (!taken_as.empty()){
        told.remarks.push_back("Taken: " + joined(taken_as, ", ") + ".");
    }
    if (!not_counted.empty()){
        told.remarks.push_back("Change no score: " + joined(not_counted, "; ") + ".");
    }
    if (!no_number.empty()){
        told.remarks.push_back("Taken as new, since the number on the card was not told: " + joined(no_number, ", ") + " (write it as \"" +
            no_number[0] + " +12\" or \"" + no_number[0] + " X1.5\").");
    }

    const QJsonObject levels = input.value("levels").toObject();
    for (auto iter = levels.begin(); iter != levels.end(); ++iter){
        HandType type = HandType::HIGH_CARD;
        if (!read_hand_type(iter.key().toStdString(), type)){
            why = "\"" + iter.key().toStdString() + "\" in \"levels\" is no hand";
            return false;
        }
        int level = 1;
        whole_of(levels, iter.key().toUtf8().constData(), level);
        told.table.level[(size_t)type] = std::clamp(level, 1, 100000);
    }
    const QJsonObject times = input.value("times_played").toObject();
    if (!times.isEmpty()){
        std::fill(std::begin(told.table.times_played), std::end(told.table.times_played), 0);
    }
    for (auto iter = times.begin(); iter != times.end(); ++iter){
        HandType type = HandType::HIGH_CARD;
        int number = 0;
        if (read_hand_type(iter.key().toStdString(), type) && whole_of(times, iter.key().toUtf8().constData(), number)){
            told.table.times_played[(size_t)type] = std::max(number, 0);
        }
    }
    if (times.isEmpty()){
        for (const Joker& joker : told.table.jokers){
            const JokerFacts* facts = joker.facts();
            const std::string name = facts == nullptr ? "" : facts->name;
            if ((name == "Supernova" && !joker.has_value) || name == "Obelisk"){
                told.remarks.push_back(name + " hangs on how often each hand was played in the run: tell it in \"times_played\".");
            }
        }
    }
    for (const std::string& text : texts_of(input, "played_this_round")){
        HandType type = HandType::HIGH_CARD;
        if (!read_hand_type(text, type)){
            why = "\"" + text + "\" in \"played_this_round\" is no hand";
            return false;
        }
        told.table.played_now[(size_t)type] = true;
    }

    whole_of(input, "hands_left", told.table.hands_left);
    whole_of(input, "discards_left", told.table.discards_left);
    whole_of(input, "money", told.table.money);
    whole_of(input, "joker_slots", told.table.joker_slots);
    told.table.hands_left = std::clamp(told.table.hands_left, 1, 100);
    told.table.discards_left = std::clamp(told.table.discards_left, 0, 100);
    told.target = std::max(number_of(input, "target"), 0.0);
    told.table.plasma = input.value("plasma").toBool();
    const QString boss = input.value("boss").toString();
    told.table.boss = read_boss(boss.toStdString(), told.boss_words);
    if (told.table.boss == Boss::OTHER && told.boss_words.empty()){
        told.remarks.push_back("The boss \"" + boss.toStdString() + "\" is not known and not counted.");
    }

    //  The cards that can still come.
    std::vector<Card> gone;
    std::string odd;
    for (const std::string& text : texts_of(input, "deck")){
        Card card;
        if (read_card(text, card, odd) && card.known()){
            told.deck.push_back(card);
        }
    }
    const bool own_deck = !told.deck.empty();
    if (!own_deck){
        told.deck = standard_deck();
        gone = told.hand;
        for (const std::string& text : texts_of(input, "gone")){
            Card card;
            if (read_card(text, card, odd)){
                gone.push_back(card);
            }
        }
        for (const Card& card : gone){
            const auto found = std::find_if(told.deck.begin(), told.deck.end(), [&](const Card& other){
                return other.rank == card.rank && other.suit == card.suit;
            });
            if (found != told.deck.end()){
                told.deck.erase(found);
            }
        }
    }
    told.table.deck_left = (int)told.deck.size();
    int deck_left = 0;
    if (whole_of(input, "deck_left", deck_left) && deck_left >= 0){
        told.table.deck_left = deck_left;
    }
    return true;
}

std::string play_text(const std::vector<Card>& hand, const Play& play){
    const Score& score = play.score;
    std::string text = std::string(hand_facts(score.type).name) + " (level " + std::to_string(score.level) + "): " +
        cards_text(hand, play.cards) + " = " + score_text(score.average);
    if (score.has_chance()){
        text += " on average (" + score_text(score.least) + " to " + score_text(score.most) + " by chance)";
    }
    return text;
}

PlayResult score_hand(const PlayCall& call){
    QJsonParseError error;
    const QJsonObject input =
        QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size()), &error).object();
    Told told;
    std::string why;
    if (!read_told(input, told, why)){
        return refused("Not worked out: " + why + ". Nothing was pressed.");
    }
    Table& table = told.table;
    const std::vector<Card>& hand = told.hand;

    std::vector<Play> plays = best_plays(table, hand);
    PlayResult result;
    if (plays.empty()){
        result.text = "No hand of these cards would count" +
            (told.boss_words.empty() ? std::string() : " (" + told.boss_words + ")") +
            ". Throw cards away, or play what loses least. Nothing was pressed.";
        return result;
    }
    for (size_t index = 0; index < plays.size() && index < 3; index++){
        plays[index] = best_order(table, hand, plays[index]);
    }
    std::stable_sort(plays.begin(), plays.end(), [](const Play& first, const Play& second){
        return first.score.average > second.score.average;
    });
    const Play& best = plays[0];

    std::string& text = result.text;
    text = "What the hand can score (nothing was pressed):";
    for (size_t index = 0; index < plays.size() && index < 4; index++){
        text += "\n" + std::to_string(index + 1) + ". " + play_text(hand, plays[index]) + ".";
    }
    text += "\nThe first one, chips x mult: " + joined(score_steps(table, hand, best), "; ") + ".";
    if (!std::is_sorted(best.cards.begin(), best.cards.end())){
        text += "\nThat is with its cards in the order named, from left to right: move them in the hand before you play.";
    }
    double with_jokers_moved = 0;
    const std::vector<size_t> order = best_joker_order(table, hand, best, with_jokers_moved);
    if (!order.empty()){
        std::vector<std::string> names;
        for (const size_t index : order){
            const JokerFacts* facts = table.jokers[index].facts();
            names.push_back(facts != nullptr ? facts->name : table.jokers[index].given);
        }
        text += "\nWith the jokers in the order " + joined(names, ", ") + " it scores " + score_text(with_jokers_moved) + ".";
    }
    const std::vector<size_t> riders = free_riders(table, hand, best);
    if (!riders.empty() && table.hands_left > 1){
        text += "\nThese can be played along without a change of the score, to be rid of them: " + cards_text(hand, riders) + ".";
    }

    //  Play or throw away.
    const double least_sure = best.score.least;
    if (told.target > 0){
        const double share = std::ceil(told.target / table.hands_left);
        text += "\nStill to score: " + score_text(told.target) + " in " + std::to_string(table.hands_left) + (table.hands_left == 1 ? " hand" : " hands") +
            (table.hands_left > 1 ? ", " + score_text(share) + " a hand" : "") + ".";
    }
    const double share = told.target > 0 ? std::ceil(told.target / table.hands_left) : best.score.average * 1.25;
    const double all = told.target > 0 ? told.target : share;
    if (told.target > 0 && least_sure >= told.target){
        text += " Advice: play number 1, it is enough even with bad luck.";
    }else if (table.discards_left <= 0){
        text += "\nAdvice: play number 1, there are no discards left.";
    }else{
        //  (The Verdant Leaf and the like leave nothing to win by it.)
        const std::vector<Discard> discards = best_discards(table, hand, told.deck, all, share, 3);
        if (!discards.empty()){
            text += "\nBest to throw away (what the best hand is after it):";
            for (size_t index = 0; index < discards.size(); index++){
                const Discard& discard = discards[index];
                text += "\n- " + cards_text(hand, discard.cards) + ": " + score_text(std::floor(discard.average)) + " on average, " +
                    percent_text(discard.chance_share) + " for " + score_text(share) + " or more" +
                    (all > share ? ", " + percent_text(discard.chance_all) + " for all " + score_text(all) : "") +
                    (discard.exact ? "" : " (out of a sample of draws)") + ".";
            }
            const Discard& first = discards[0];
            if (told.target > 0){
                if (best.score.average >= told.target){
                    text += "\nAdvice: play number 1, it is enough on average.";
                }else if (best.score.average >= share && table.hands_left > 1 && first.chance_all < 0.5){
                    text += "\nAdvice: number 1 keeps up with what is needed a hand. With discards to spare the first of these comes out higher.";
                    if (first.average <= best.score.average * 1.05){
                        text.resize(text.rfind(" With discards"));
                    }
                }else if (first.average > best.score.average * 1.05 || first.chance_share > 0.3){
                    text += "\nAdvice: throw the first of these away, number 1 is not enough.";
                }else{
                    text += "\nAdvice: a discard brings little here: play number 1.";
                }
            }
        }
    }
    if (!told.boss_words.empty()){
        text += "\nThe boss: " + told.boss_words + ".";
    }
    for (const std::string& remark : told.remarks){
        text += "\n" + remark;
    }
    return result;
}


const char* const INSTRUCTIONS =
    "The program does the sum of a hand for you: call score_hand before every hand and every discard, with the cards and "
    "the jokers as you see them. It presses nothing and sees nothing: a card that you misread makes a wrong sum. Look at "
    "the hand closely (look with area \"bottom\") and check rank and suit of each card; spades and clubs, and 6, 8 and 9 "
    "are easy to mix up. Sorting the hand by rank with the button on the screen helps. When the cards are picked, the "
    "game shows the kind of hand and its chips and mult: compare that before you press play.\n"
    "How a run goes: eight antes of a small blind, a big blind and a boss with a rule of its own, which the screen shows "
    "beforehand. Each has points to reach in about 4 hands and 3 discards: with the plain stake 300, 800, 2,000, 5,000, "
    "11,000, 20,000, 35,000 and 50,000 for the small blind of antes 1 to 8, 1.5 times that for the big one and mostly "
    "twice for the boss. A hand is up to 5 cards; the played ones and the thrown ones are replaced from the deck. A round "
    "ends as soon as the points are reached, so finish with as many hands left as you can: each gives $1.\n"
    "The shop after each blind: jokers (5 places), planet cards (a level for one kind of hand), tarot cards (better "
    "playing cards), packs and a voucher. Every $5 you keep gives $1 at the end of a round, up to $5: from ante 2 or 3 "
    "on keep $25 when you can. In antes 1 and 2 any joker that adds mult or chips is worth its price. After that pick "
    "one kind of hand that comes easily (two pair, a flush, a full house) and buy what helps it: its planet, jokers that "
    "name it. Added mult stops being enough around ante 4 to 5: from there look for jokers that multiply it (X mult), "
    "and put them to the right of the ones that add, as jokers work from left to right. Sell the weakest joker for a "
    "better one. A reroll costs $5 and more each time: only when there is money beyond the $25. Skipping a blind costs "
    "its shop: rarely worth it. Use tarot and planet cards at once unless you save one for a reason, there are 2 places.\n"
    "Before a boss read its rule and tell it to score_hand (\"boss\"): for The Eye, The Mouth and Card Sharp also the "
    "hands played in this round.";

const char* const SCORE_HAND_WORDS =
    "Works out what a hand of Balatro scores: the best plays with their scores and the order of the cards, how the first "
    "score comes about, and what is best to throw away with the chance of a better hand. It presses nothing: play or throw "
    "away yourself. Only what you tell it counts.";

const char* const SCORE_HAND_SCHEMA = R"json({
"type": "object",
"properties": {
"cards": {"type": "array", "items": {"type": "string"}, "description": "The hand from left to right: rank (2 to 10, J, Q, K, A) and suit (S, H, C, D), with what is on the card: \"KH\", \"10S glass\", \"AS steel red_seal\", \"7C +5\" (extra chips), \"9D debuffed\", \"stone\". Enhancements: bonus, mult, wild, glass, steel, stone, gold, lucky; editions: foil, holographic, polychrome; seals: gold_seal, red_seal, blue_seal, purple_seal. A face-down card: \"?\"."},
"jokers": {"type": "array", "items": {"type": "string"}, "description": "Your jokers from left to right by their names, with the number that the card shows now and its edition: \"Joker\", \"Ride the Bus +6\", \"Hologram X1.75 polychrome\", \"The Idol KH\", \"Ancient Joker hearts\", \"Loyalty Card active\", \"Egg $8\" (what it sells for). One that is turned off: \"... debuffed\"."},
"levels": {"type": "object", "additionalProperties": {"type": "integer"}, "description": "The levels of the hands that are not 1: {\"pair\": 3, \"flush\": 2}."},
"target": {"type": "number", "description": "The points still to score in this blind."},
"hands_left": {"type": "integer", "description": "Hands left, the one you play now included."},
"discards_left": {"type": "integer"},
"money": {"type": "integer"},
"boss": {"type": "string", "description": "The name of the boss blind, when it is one: \"The Goad\"."},
"played_this_round": {"type": "array", "items": {"type": "string"}, "description": "The kinds of hands played in this round (for The Eye, The Mouth, Card Sharp)."},
"times_played": {"type": "object", "additionalProperties": {"type": "integer"}, "description": "How often each kind of hand was played in the run (for Supernova and Obelisk): {\"pair\": 4}."},
"gone": {"type": "array", "items": {"type": "string"}, "description": "The cards played and thrown away in this round: they cannot come any more."},
"deck": {"type": "array", "items": {"type": "string"}, "description": "The cards still in the deck, when it is no longer the plain one of 52. Left out: the 52 without the hand and \"gone\"."},
"deck_left": {"type": "integer", "description": "How many cards the deck still has, by the number on the screen."},
"joker_slots": {"type": "integer", "description": "5 when left out."},
"plasma": {"type": "boolean", "description": "The Plasma deck, which makes chips and mult equal."}
},
"required": ["cards"],
"additionalProperties": false
})json";


class BalatroExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Balatro (what a hand scores)";
    }
    virtual std::string instructions() const override{
        return INSTRUCTIONS;
    }
    virtual std::vector<PlayTool> tools() const override{
        return {PlayTool{"score_hand", SCORE_HAND_WORDS, SCORE_HAND_SCHEMA, true}};
    }
    virtual std::string sees() override{
        return "";
    }
    virtual PlayResult run(const PlayCall& call, PlayConsole&) override{
        if (call.name != "score_hand"){
            return refused("There is no tool \"" + call.name + "\" for Balatro.");
        }
        return score_hand(call);
    }
};

}   //  namespace


std::unique_ptr<GameExpert> make_balatro_expert(){
    return std::make_unique<BalatroExpert>();
}

PlayResult balatro_score_hand(const std::string& input){
    return score_hand(PlayCall{"", "score_hand", input});
}



}
}
}
