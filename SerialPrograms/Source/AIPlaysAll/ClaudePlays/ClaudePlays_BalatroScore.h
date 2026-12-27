/*  AIPlaysAll AI Plays: what a hand of Balatro scores
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The rules of the scoring, in the order in which the game does it:
 *
 *  1.  The kind of hand gives chips and mult, by its level.
 *  2.  What jokers do before the scoring (a Runner that grows).
 *  3.  The cards that count, from left to right, each as often as it is
 *      triggered: its chips, its mult, its edition, and then what each joker
 *      does with that card, from left to right.
 *  4.  The cards that stay in the hand, from left to right: Steel, and the
 *      jokers for held cards.
 *  5.  The jokers, from left to right: Foil or Holographic, the joker itself,
 *      Baseball Card, Polychrome.
 *  6.  Chips times mult, rounded down.
 *
 *  Where chance has a part (Lucky cards, Misprint, Bloodstone) there are three
 *  numbers: the least, the average and the most.
 *
 *  These are facts of the game as players know them (public wikis), in our own
 *  words and tables; the game's own code is not used.
 *
 *  No Qt here, and nothing of a console: only the sum.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_BalatroScore_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_BalatroScore_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Balatro{


enum class Suit : uint8_t{
    SPADES,
    HEARTS,
    CLUBS,
    DIAMONDS,
    NONE,
};
enum class Enhancement : uint8_t{
    NONE,
    BONUS,          //  +30 chips.
    MULT,           //  +4 mult.
    WILD,           //  Every suit.
    GLASS,          //  x2 mult; can break.
    STEEL,          //  x1.5 mult while it stays in the hand.
    STONE,          //  +50 chips, no rank and no suit; always counts.
    GOLD,           //  $3 if it is held at the end of the round.
    LUCKY,          //  1 in 5: +20 mult; 1 in 15: $20.
};
enum class Edition : uint8_t{
    NONE,
    FOIL,           //  +50 chips.
    HOLOGRAPHIC,    //  +10 mult.
    POLYCHROME,     //  x1.5 mult.
    NEGATIVE,       //  A joker that takes no place.
};
enum class Seal : uint8_t{
    NONE,
    GOLD,           //  $3 when it is played and counts.
    RED,            //  Triggers once more.
    BLUE,           //  A planet card if it is held at the end of the round.
    PURPLE,         //  A tarot card when it is thrown away.
};

struct Card{
    //  2 to 14 (jack 11, queen 12, king 13, ace 14). 0: not known.
    uint8_t rank = 0;
    Suit suit = Suit::NONE;
    Enhancement enhancement = Enhancement::NONE;
    Edition edition = Edition::NONE;
    Seal seal = Seal::NONE;
    //  A boss turned it off: it still makes the hand, and scores nothing.
    bool debuffed = false;
    //  Cerulean Bell: it is always picked.
    bool forced = false;
    //  What a Hiker gave it for good.
    int extra_chips = 0;

    bool known() const{ return rank != 0 || enhancement == Enhancement::STONE; }
    bool operator==(const Card& other) const = default;
};
//  "KH", "10S", "AS steel red_seal", "7C debuffed", "stone", "? (face down)".
std::string card_name(const Card& card);
//  Reads such a text, and also "king of hearts" or "Q of spades +5"; false: "why" says
//  what is not understood.
bool read_card(const std::string& text, Card& card, std::string& why);


enum class HandType : uint8_t{
    HIGH_CARD,
    PAIR,
    TWO_PAIR,
    THREE_OF_A_KIND,
    STRAIGHT,
    FLUSH,
    FULL_HOUSE,
    FOUR_OF_A_KIND,
    STRAIGHT_FLUSH,
    //  The three that the game shows only once they were played.
    FIVE_OF_A_KIND,
    FLUSH_HOUSE,
    FLUSH_FIVE,
};
const size_t HAND_TYPES = 12;
struct HandFacts{
    HandType type;
    const char* name;
    //  At level 1, and what each level more brings.
    int chips;
    int mult;
    int chips_per_level;
    int mult_per_level;
    //  The planet card of this hand.
    const char* planet;
};
const HandFacts& hand_facts(HandType type);
//  By its name ("full house", "Royal Flush" is a straight flush); false: none.
bool read_hand_type(const std::string& text, HandType& type);


//  A joker of the game.
struct JokerFacts{
    //  "Greedy Joker".
    const char* name;
    //  1 common, 2 uncommon, 3 rare, 4 legendary.
    int rarity;
    //  Whether it can change what a hand scores (the program counts it then);
    //  otherwise it brings money, cards or hands.
    bool scores;
    //  Its card shows a number that grows or changes, which has to be told.
    bool has_number;
    //  What it does, in a few words.
    const char* words;
};
//  All of them.
const std::vector<JokerFacts>& all_jokers();

struct Joker{
    //  In all_jokers(); -1: not known.
    int number = -1;
    Edition edition = Edition::NONE;
    //  Turned off by a boss (Crimson Heart), or for good (Perishable).
    bool debuffed = false;
    //  The number its card shows now ("Currently +12 Mult": 12; "X1.75": 1.75).
    bool has_value = false;
    double value = 0;
    //  Loyalty Card: this hand is the one. Driver's License: enough cards.
    bool active = false;
    //  What it is sold for; 0: not told.
    int sell_value = 0;
    //  The Idol and Ancient Joker: the card or the suit of this round.
    uint8_t rank = 0;
    Suit suit = Suit::NONE;
    //  As it was given.
    std::string given;
    //  It was given with a letter wrong.
    bool guessed = false;

    const JokerFacts* facts() const;
};
//  "Greedy Joker", "Ride the Bus +6", "Hologram X1.75 polychrome", "The Idol KH",
//  "Swashbuckler +14", "Egg $8", "Loyalty Card active". A joker that is not in the
//  list has the number -1. A name with a letter or two wrong is still found.
Joker read_joker(const std::string& text);


//  The bosses that change what a hand scores.
enum class Boss : uint8_t{
    NONE,
    //  One that does not matter here (or not to the score).
    OTHER,
    CLUB,           //  The clubs are off.
    GOAD,           //  The spades.
    HEAD,           //  The hearts.
    WINDOW,         //  The diamonds.
    PLANT,          //  The face cards.
    VERDANT_LEAF,   //  All cards, until a joker is sold.
    PSYCHIC,        //  Only five cards at once count.
    EYE,            //  Each kind of hand once.
    MOUTH,          //  One kind of hand only.
    FLINT,          //  Half of the hand's own chips and mult.
    ARM,            //  The hand loses a level first.
    TOOTH,          //  $1 for each card played.
    HOOK,           //  Two cards of the hand go at each play.
    OX,             //  The hand played most takes all money.
};
//  By its name ("The Goad"); "words": what it does. Boss::NONE for an empty
//  text; Boss::OTHER with empty words for one that is not known.
Boss read_boss(const std::string& text, std::string& words);


//  All that a score hangs on, besides the cards.
struct Table{
    std::vector<Joker> jokers;
    int joker_slots = 5;
    //  Of each kind of hand.
    int level[HAND_TYPES] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    //  How often it was played in this run; -1: not told.
    int times_played[HAND_TYPES] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    //  Played in this round.
    bool played_now[HAND_TYPES] = {};
    //  With the one that is played now.
    int hands_left = 4;
    int discards_left = 3;
    int money = 0;
    //  The cards still to be drawn.
    int deck_left = 44;
    Boss boss = Boss::NONE;
    //  The Plasma deck: chips and mult are made equal before they are multiplied.
    bool plasma = false;
};


struct Score{
    HandType type = HandType::HIGH_CARD;
    int level = 1;
    //  A boss does not let it count: it scores 0, and "why" says so.
    bool allowed = true;
    std::string why;
    //  Which of the played cards count.
    bool counts[5] = {};
    double chips = 0;
    double least_mult = 0;
    double mult = 0;            //  On average.
    double most_mult = 0;
    double least = 0;
    double average = 0;
    double most = 0;

    bool has_chance() const{ return least != most; }
};

//  What the jokers change of the rules themselves.
struct Rules{
    bool four_fingers = false;
    bool shortcut = false;
    bool smeared = false;
    bool pareidolia = false;
    bool splash = false;
    //  "Oops! All 6s": each doubles every chance.
    int oops = 0;
};
Rules table_rules(const Table& table);

//  The kind of a hand of 1 to 5 cards, and which of them count.
HandType hand_type(const Table& table, const Card* cards, size_t count, bool counts[5]);

class Scorer{
public:
    //  Keeps "table", which has to outlive it.
    explicit Scorer(const Table& table);

    //  "played": 1 to 5 cards as they lie, from left to right. "held": the
    //  others of the hand. "steps": what each thing did, in words, for the AI.
    Score score(
        const Card* played, size_t played_count,
        const Card* held, size_t held_count,
        std::vector<std::string>* steps = nullptr
    ) const;

    //  Cards that do not count change nothing (without Splash, Half Joker and the
    //  like), and cards that stay in the hand do nothing but for Steel: then only
    //  the hands of five cards have to be looked at.
    bool only_fives_matter() const{ return m_only_fives; }

private:
    //  More jokers than this are left out (nobody has them).
    static constexpr size_t MOST_JOKERS = 24;

    struct Plays{
        //  The place of the joker whose effect this one has (Blueprint and
        //  Brainstorm have another's); -1: none.
        int as = -1;
        //  What that one is in all_jokers(), or -1.
        int number = -1;
        //  The number its card shows now, or what it begins with.
        double value = 0;
        int rarity = 0;
        bool off = false;
    };

    bool is_off(const Card& card) const;

    const Table& m_table;
    Rules m_rules;
    size_t m_count = 0;
    Plays m_jokers[MOST_JOKERS];
    bool m_only_fives = false;
};


//  A hand to play, or cards to throw away: the places in the hand.
struct Play{
    std::vector<size_t> cards;
    Score score;
};
//  The best play of each kind of hand that can be made, the best first (by the
//  average). Cards that are not known are not played.
std::vector<Play> best_plays(const Table& table, const std::vector<Card>& hand);

//  How that score comes about: "KH: 20 x 2", chips and mult after each card and
//  each joker that changed them.
std::vector<std::string> score_steps(const Table& table, const std::vector<Card>& hand, const Play& play);
//  "12,345", "2.5", "1.234e15".
std::string score_text(double number);

//  The order of the played cards that scores most, as places in the hand.
Play best_order(const Table& table, const std::vector<Card>& hand, const Play& play);
//  The order of the jokers that scores most with that play, as places in
//  table.jokers. Empty: none is better by a hundredth.
std::vector<size_t> best_joker_order(const Table& table, const std::vector<Card>& hand, const Play& play, double& average);

//  The cards in the hand that may be played along with "play" without changing
//  what it scores: they are replaced by new ones.
std::vector<size_t> free_riders(const Table& table, const std::vector<Card>& hand, const Play& play);


struct Discard{
    std::vector<size_t> cards;
    //  The chance that the best hand after it scores "all", and "share".
    double chance_all = 0;
    double chance_share = 0;
    //  What the best hand after it scores on average.
    double average = 0;
    //  Every draw was looked at, not a sample of them.
    bool exact = false;
};
//  The best cards to throw away, the best first: by the chance to score "share"
//  with the next hand, then by the average. "deck": the cards that can come.
//  "limit": how many are given. Always the same answer to the same question.
std::vector<Discard> best_discards(
    const Table& table, const std::vector<Card>& hand, const std::vector<Card>& deck,
    double all, double share, size_t limit
);


//  The 52 cards.
std::vector<Card> standard_deck();

//  Whether the sum has the jokers in the order of all_jokers(): the number that
//  are not in their place.
int joker_order_tests(std::string& report);



}
}
}
}
#endif
