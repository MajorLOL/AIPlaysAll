/*  AIPlaysAll AI Plays: the cards, hands, jokers and bosses of Balatro
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tables (facts from public wikis, in our own words), and how a text of
 *  the AI is read.
 *
 */

#include <algorithm>
#include <cstdlib>
#include <utility>
#include "ClaudePlays_BalatroScore.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Balatro{


namespace{

//  Small letters, and the signs that games and AIs write turned into plain ones:
//  the suits into words, the times sign into an x. Other letters with accents go.
std::string plain(const std::string& text){
    static const struct{ const char* sign; const char* word; } SIGNS[] = {
        {"\xe2\x99\xa0", " spades "},   {"\xe2\x99\xa4", " spades "},
        {"\xe2\x99\xa5", " hearts "},   {"\xe2\x99\xa1", " hearts "},
        {"\xe2\x99\xa3", " clubs "},    {"\xe2\x99\xa7", " clubs "},
        {"\xe2\x99\xa6", " diamonds "}, {"\xe2\x99\xa2", " diamonds "},
        {"\xc3\x97", "x"},              {"\xc3\xa9", "e"},
        {"\xe2\x80\x99", "'"},
    };
    std::string words;
    size_t at = 0;
    while (at < text.size()){
        const char ch = text[at];
        if ((unsigned char)ch < 0x80){
            words += ch >= 'A' && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch;
            at++;
            continue;
        }
        bool found = false;
        for (const auto& sign : SIGNS){
            const std::string bytes = sign.sign;
            if (text.compare(at, bytes.size(), bytes) == 0){
                words += sign.word;
                at += bytes.size();
                found = true;
                break;
            }
        }
        if (!found){
            at++;
        }
    }
    return words;
}

std::vector<std::string> split(const std::string& text, const std::string& separators){
    std::vector<std::string> parts;
    std::string part;
    for (const char ch : text){
        if (separators.find(ch) == std::string::npos){
            part += ch;
        }else if (!part.empty()){
            parts.push_back(std::move(part));
            part.clear();
        }
    }
    if (!part.empty()){
        parts.push_back(std::move(part));
    }
    return parts;
}

bool is_digit(char ch){
    return ch >= '0' && ch <= '9';
}
bool is_letter(char ch){
    return ch >= 'a' && ch <= 'z';
}

//  Only the letters and digits.
std::string bare(const std::string& text){
    std::string letters;
    for (const char ch : plain(text)){
        if (is_digit(ch) || is_letter(ch)){
            letters += ch;
        }
    }
    return letters;
}

bool read_suit(const std::string& word, Suit& suit){
    static const struct{ const char* word; Suit suit; } SUITS[] = {
        {"s", Suit::SPADES},    {"spade", Suit::SPADES},        {"spades", Suit::SPADES},
        {"h", Suit::HEARTS},    {"heart", Suit::HEARTS},        {"hearts", Suit::HEARTS},
        {"c", Suit::CLUBS},     {"club", Suit::CLUBS},          {"clubs", Suit::CLUBS},
        {"d", Suit::DIAMONDS},  {"diamond", Suit::DIAMONDS},    {"diamonds", Suit::DIAMONDS},
    };
    for (const auto& entry : SUITS){
        if (word == entry.word){
            suit = entry.suit;
            return true;
        }
    }
    return false;
}

bool read_rank(const std::string& word, uint8_t& rank){
    static const struct{ const char* word; uint8_t rank; } RANKS[] = {
        {"2", 2}, {"3", 3}, {"4", 4}, {"5", 5}, {"6", 6}, {"7", 7}, {"8", 8}, {"9", 9}, {"10", 10}, {"t", 10},
        {"j", 11}, {"q", 12}, {"k", 13}, {"a", 14},
        {"two", 2}, {"three", 3}, {"four", 4}, {"five", 5}, {"six", 6}, {"seven", 7}, {"eight", 8}, {"nine", 9},
        {"ten", 10}, {"jack", 11}, {"queen", 12}, {"king", 13}, {"ace", 14},
        {"jacks", 11}, {"queens", 12}, {"kings", 13}, {"aces", 14},
    };
    for (const auto& entry : RANKS){
        if (word == entry.word){
            rank = entry.rank;
            return true;
        }
    }
    return false;
}

//  "KH", "10s", "sa": a rank and a suit in one word.
bool read_rank_and_suit(const std::string& word, uint8_t& rank, Suit& suit){
    if (word.size() < 2 || word.size() > 3){
        return false;
    }
    return
        (read_suit(word.substr(word.size() - 1), suit) && read_rank(word.substr(0, word.size() - 1), rank)) ||
        (read_suit(word.substr(0, 1), suit) && read_rank(word.substr(1), rank));
}

bool read_edition(const std::string& word, Edition& edition){
    if (word == "foil"){
        edition = Edition::FOIL;
    }else if (word == "holo" || word == "holographic"){
        edition = Edition::HOLOGRAPHIC;
    }else if (word == "poly" || word == "polychrome"){
        edition = Edition::POLYCHROME;
    }else if (word == "negative"){
        edition = Edition::NEGATIVE;
    }else{
        return false;
    }
    return true;
}

//  "+12", "x1.75", "12", "-3": a number and nothing else.
bool read_number(const std::string& word, double& number){
    size_t at = 0;
    double sign = 1;
    if (at < word.size() && (word[at] == '+' || word[at] == 'x' || word[at] == '-')){
        sign = word[at] == '-' ? -1 : 1;
        at++;
    }
    std::string digits;
    int points = 0;
    for (; at < word.size(); at++){
        if (word[at] == '.'){
            points++;
        }else if (!is_digit(word[at])){
            return false;
        }
        digits += word[at];
    }
    if (points > 1 || digits.empty() || digits.size() > 12 || digits == "."){
        return false;
    }
    //  (Not std::stod(): it goes by the language of the computer.)
    double value = 0;
    double divisor = 1;
    bool after_point = false;
    for (const char ch : digits){
        if (ch == '.'){
            after_point = true;
            continue;
        }
        value = value * 10 + (ch - '0');
        divisor *= after_point ? 10 : 1;
    }
    number = sign * value / divisor;
    return true;
}

//  How many letters have to be changed, put in or left out to make one the other.
size_t letters_apart(const std::string& first, const std::string& second){
    std::vector<size_t> row(second.size() + 1);
    for (size_t index = 0; index <= second.size(); index++){
        row[index] = index;
    }
    for (size_t a = 1; a <= first.size(); a++){
        size_t corner = row[0];
        row[0] = a;
        for (size_t b = 1; b <= second.size(); b++){
            const size_t above = row[b];
            row[b] = std::min({above + 1, row[b - 1] + 1, corner + (first[a - 1] == second[b - 1] ? 0 : 1)});
            corner = above;
        }
    }
    return row[second.size()];
}

const char* const RANK_NAMES[15] = {
    "?", "?", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A",
};
const char* const SUIT_LETTERS[5] = {"S", "H", "C", "D", ""};

}   //  namespace



//  The cards.

std::string card_name(const Card& card){
    std::string name;
    if (card.rank >= 2 && card.rank <= 14){
        name = std::string(RANK_NAMES[card.rank]) + SUIT_LETTERS[(size_t)card.suit];
    }else if (card.enhancement != Enhancement::STONE){
        name = "? (face down)";
    }
    static const char* const ENHANCEMENTS[] = {"", "bonus", "mult", "wild", "glass", "steel", "stone", "gold", "lucky"};
    static const char* const EDITIONS[] = {"", "foil", "holographic", "polychrome", "negative"};
    static const char* const SEALS[] = {"", "gold_seal", "red_seal", "blue_seal", "purple_seal"};
    for (const std::string& word : {
        std::string(ENHANCEMENTS[(size_t)card.enhancement]), std::string(EDITIONS[(size_t)card.edition]),
        std::string(SEALS[(size_t)card.seal]), std::string(card.extra_chips != 0 ? "+" + std::to_string(card.extra_chips) : ""),
        std::string(card.debuffed ? "debuffed" : ""),
    }){
        if (!word.empty()){
            name += (name.empty() ? "" : " ") + word;
        }
    }
    return name;
}

bool read_card(const std::string& text, Card& card, std::string& why){
    card = Card();
    const std::string words = plain(text);
    if (words.find('?') != std::string::npos || words.find("face down") != std::string::npos ||
        words.find("facedown") != std::string::npos || words.find("face-down") != std::string::npos ||
        words.find("unknown") != std::string::npos
    ){
        return true;
    }
    const std::vector<std::string> parts = split(words, " ,;:/_-()[]\t\n");
    static const struct{ const char* word; Enhancement enhancement; } ENHANCEMENTS[] = {
        {"bonus", Enhancement::BONUS}, {"mult", Enhancement::MULT}, {"wild", Enhancement::WILD},
        {"glass", Enhancement::GLASS}, {"steel", Enhancement::STEEL}, {"stone", Enhancement::STONE},
        {"gold", Enhancement::GOLD}, {"lucky", Enhancement::LUCKY},
    };
    static const struct{ const char* word; Seal seal; } SEALS[] = {
        {"gold", Seal::GOLD}, {"red", Seal::RED}, {"blue", Seal::BLUE}, {"purple", Seal::PURPLE},
    };
    for (size_t index = 0; index < parts.size(); index++){
        const std::string& word = parts[index];
        const bool before_seal = index + 1 < parts.size() && parts[index + 1] == "seal";
        bool found = false;
        for (const auto& entry : SEALS){
            if ((before_seal && word == entry.word) || word == std::string(entry.word) + "seal"){
                card.seal = entry.seal;
                index += before_seal ? 1 : 0;
                found = true;
                break;
            }
        }
        for (const auto& entry : ENHANCEMENTS){
            if (!found && word == entry.word){
                card.enhancement = entry.enhancement;
                found = true;
            }
        }
        if (found || word == "of" || word == "card" || word == "seal" || word == "the" || word == "chips"){
            continue;
        }
        double number = 0;
        if (read_edition(word, card.edition)){
        }else if (word == "debuffed" || word == "debuff" || word == "disabled"){
            card.debuffed = true;
        }else if (word == "forced"){
            card.forced = true;
        }else if (word[0] == '+' && read_number(word, number) && number < 100000){
            card.extra_chips = (int)number;
        }else if (card.rank == 0 && read_rank_and_suit(word, card.rank, card.suit)){
        }else if (card.rank == 0 && read_rank(word, card.rank)){
        }else if (card.suit == Suit::NONE && read_suit(word, card.suit)){
        }else{
            why = "\"" + word + "\" in \"" + text + "\" is not understood";
            return false;
        }
    }
    if (card.enhancement == Enhancement::STONE){
        card.rank = 0;
        card.suit = Suit::NONE;
        return true;
    }
    if (card.rank == 0 || card.suit == Suit::NONE){
        why = "\"" + text + "\" has no rank and suit (write it as KH or 10S, a face-down card as ?)";
        return false;
    }
    return true;
}

std::vector<Card> standard_deck(){
    std::vector<Card> deck;
    for (uint8_t suit = 0; suit < 4; suit++){
        for (uint8_t rank = 2; rank <= 14; rank++){
            Card card;
            card.rank = rank;
            card.suit = (Suit)suit;
            deck.push_back(card);
        }
    }
    return deck;
}



//  The hands.

const HandFacts& hand_facts(HandType type){
    static const HandFacts FACTS[HAND_TYPES] = {
        {HandType::HIGH_CARD,       "High Card",          5,  1, 10, 1, "Pluto"},
        {HandType::PAIR,            "Pair",              10,  2, 15, 1, "Mercury"},
        {HandType::TWO_PAIR,        "Two Pair",          20,  2, 20, 1, "Uranus"},
        {HandType::THREE_OF_A_KIND, "Three of a Kind",   30,  3, 20, 2, "Venus"},
        {HandType::STRAIGHT,        "Straight",          30,  4, 30, 3, "Saturn"},
        {HandType::FLUSH,           "Flush",             35,  4, 15, 2, "Jupiter"},
        {HandType::FULL_HOUSE,      "Full House",        40,  4, 25, 2, "Earth"},
        {HandType::FOUR_OF_A_KIND,  "Four of a Kind",    60,  7, 30, 3, "Mars"},
        {HandType::STRAIGHT_FLUSH,  "Straight Flush",   100,  8, 40, 4, "Neptune"},
        {HandType::FIVE_OF_A_KIND,  "Five of a Kind",   120, 12, 35, 3, "Planet X"},
        {HandType::FLUSH_HOUSE,     "Flush House",      140, 14, 40, 4, "Ceres"},
        {HandType::FLUSH_FIVE,      "Flush Five",       160, 16, 50, 3, "Eris"},
    };
    return FACTS[(size_t)type];
}

bool read_hand_type(const std::string& text, HandType& type){
    const std::string name = bare(text);
    for (size_t index = 0; index < HAND_TYPES; index++){
        const HandFacts& facts = hand_facts((HandType)index);
        if (name == bare(facts.name) || name == bare(facts.name) + "s" || name == bare(facts.planet)){
            type = facts.type;
            return true;
        }
    }
    static const struct{ const char* word; HandType type; } OTHERS[] = {
        {"royalflush", HandType::STRAIGHT_FLUSH}, {"threeofkind", HandType::THREE_OF_A_KIND},
        {"3ofakind", HandType::THREE_OF_A_KIND}, {"trips", HandType::THREE_OF_A_KIND},
        {"4ofakind", HandType::FOUR_OF_A_KIND}, {"quads", HandType::FOUR_OF_A_KIND},
        {"5ofakind", HandType::FIVE_OF_A_KIND}, {"2pair", HandType::TWO_PAIR}, {"twopairs", HandType::TWO_PAIR},
        {"highcards", HandType::HIGH_CARD},
    };
    for (const auto& entry : OTHERS){
        if (name == entry.word){
            type = entry.type;
            return true;
        }
    }
    return false;
}



//  The jokers.

const std::vector<JokerFacts>& all_jokers(){
    //  (The order is the one of the enum in ClaudePlays_BalatroScore.cpp: a test
    //  holds them together.)
    static const std::vector<JokerFacts> JOKERS{
        //  Common.
        {"Joker",                1, true,  false, "+4 mult"},
        {"Greedy Joker",         1, true,  false, "+3 mult for each diamond that counts"},
        {"Lusty Joker",          1, true,  false, "+3 mult for each heart that counts"},
        {"Wrathful Joker",       1, true,  false, "+3 mult for each spade that counts"},
        {"Gluttonous Joker",     1, true,  false, "+3 mult for each club that counts"},
        {"Jolly Joker",          1, true,  false, "+8 mult with a pair in the hand played"},
        {"Zany Joker",           1, true,  false, "+12 mult with three of a kind in it"},
        {"Mad Joker",            1, true,  false, "+10 mult with two pairs in it"},
        {"Crazy Joker",          1, true,  false, "+12 mult with a straight"},
        {"Droll Joker",          1, true,  false, "+10 mult with a flush"},
        {"Sly Joker",            1, true,  false, "+50 chips with a pair in it"},
        {"Wily Joker",           1, true,  false, "+100 chips with three of a kind in it"},
        {"Clever Joker",         1, true,  false, "+80 chips with two pairs in it"},
        {"Devious Joker",        1, true,  false, "+100 chips with a straight"},
        {"Crafty Joker",         1, true,  false, "+80 chips with a flush"},
        {"Half Joker",           1, true,  false, "+20 mult if 3 cards or fewer are played"},
        {"Credit Card",          1, false, false, "you can go $20 into debt"},
        {"Banner",               1, true,  false, "+30 chips for each discard left"},
        {"Mystic Summit",        1, true,  false, "+15 mult with no discards left"},
        {"8 Ball",               1, false, false, "1 in 4 for a tarot card for each 8 that counts"},
        {"Misprint",             1, true,  false, "+0 to +23 mult, by chance"},
        {"Raised Fist",          1, true,  false, "adds twice the lowest card held in the hand to the mult"},
        {"Chaos the Clown",      1, false, false, "one free reroll in each shop"},
        {"Scary Face",           1, true,  false, "+30 chips for each face card that counts"},
        {"Abstract Joker",       1, true,  true,  "+3 mult for each joker you have"},
        {"Delayed Gratification", 1, false, false, "$2 for each discard, if none was used in the round"},
        {"Gros Michel",          1, true,  false, "+15 mult; 1 in 6 that it is gone after a round"},
        {"Even Steven",          1, true,  false, "+4 mult for each 2, 4, 6, 8 or 10 that counts"},
        {"Odd Todd",             1, true,  false, "+31 chips for each ace, 3, 5, 7 or 9 that counts"},
        {"Scholar",              1, true,  false, "+20 chips and +4 mult for each ace that counts"},
        {"Business Card",        1, false, false, "1 in 2 for $2 for each face card that counts"},
        {"Supernova",            1, true,  false, "as much mult as this hand was played in the run"},
        {"Ride the Bus",         1, true,  true,  "+1 mult for each hand in a row without a face card that counts"},
        {"Egg",                  1, false, false, "sells for $3 more after each round"},
        {"Runner",               1, true,  true,  "+15 chips for good with each straight"},
        {"Ice Cream",            1, true,  true,  "+100 chips, 5 fewer after each hand"},
        {"Splash",               1, true,  false, "every card played counts"},
        {"Blue Joker",           1, true,  true,  "+2 chips for each card left in the deck"},
        {"Faceless Joker",       1, false, false, "$5 for throwing away 3 face cards at once"},
        {"Green Joker",          1, true,  true,  "+1 mult for each hand played, -1 for each discard"},
        {"Superposition",        1, false, false, "a tarot card for a straight with an ace"},
        {"To Do List",           1, false, false, "$4 for the kind of hand it names"},
        {"Cavendish",            1, true,  false, "x3 mult; 1 in 1000 that it is gone after a round"},
        {"Red Card",             1, true,  true,  "+3 mult for good for each booster pack skipped"},
        {"Square Joker",         1, true,  true,  "+4 chips for good for each hand of exactly 4 cards"},
        {"Riff-Raff",            1, false, false, "two common jokers when a blind is picked"},
        {"Photograph",           1, true,  false, "x2 mult for the first face card that counts"},
        {"Reserved Parking",     1, false, false, "1 in 2 for $1 for each face card held"},
        {"Mail-In Rebate",       1, false, false, "$5 for each thrown card of the rank it names"},
        {"Hallucination",        1, false, false, "1 in 2 for a tarot card for each booster pack opened"},
        {"Fortune Teller",       1, true,  true,  "+1 mult for each tarot card used in the run"},
        {"Juggler",              1, false, false, "one card more in the hand"},
        {"Drunkard",             1, false, false, "one discard more each round"},
        {"Golden Joker",         1, false, false, "$4 at the end of each round"},
        {"Popcorn",              1, true,  true,  "+20 mult, 4 less after each round"},
        {"Walkie Talkie",        1, true,  false, "+10 chips and +4 mult for each 10 or 4 that counts"},
        {"Smiley Face",          1, true,  false, "+5 mult for each face card that counts"},
        {"Golden Ticket",        1, false, false, "$4 for each Gold card that counts"},
        {"Swashbuckler",         1, true,  true,  "as much mult as the other jokers sell for"},
        {"Hanging Chad",         1, true,  false, "the first card that counts does so two times more"},
        {"Shoot the Moon",       1, true,  false, "+13 mult for each queen held in the hand"},
        //  Uncommon.
        {"Joker Stencil",        2, true,  true,  "x1 mult for each empty joker place, its own too"},
        {"Four Fingers",         2, true,  false, "straights and flushes need only 4 cards"},
        {"Mime",                 2, true,  false, "what held cards do happens once more"},
        {"Ceremonial Dagger",    2, true,  true,  "destroys the joker to its right at each blind, for mult of twice its price"},
        {"Marble Joker",         2, false, false, "a Stone card into the deck at each blind"},
        {"Loyalty Card",         2, true,  true,  "x4 mult every sixth hand"},
        {"Dusk",                 2, true,  false, "in the last hand of a round each card counts once more"},
        {"Fibonacci",            2, true,  false, "+8 mult for each ace, 2, 3, 5 or 8 that counts"},
        {"Steel Joker",          2, true,  true,  "x0.2 mult more for each Steel card in the full deck"},
        {"Hack",                 2, true,  false, "each 2, 3, 4 or 5 counts once more"},
        {"Pareidolia",           2, true,  false, "every card is a face card"},
        {"Space Joker",          2, false, false, "1 in 4 that the hand played goes up a level"},
        {"Burglar",              2, false, false, "3 hands more and no discards"},
        {"Blackboard",           2, true,  false, "x3 mult if all cards held are spades or clubs"},
        {"Sixth Sense",          2, false, false, "a spectral card for a single 6 as the first hand"},
        {"Constellation",        2, true,  true,  "x0.1 mult more for each planet card used"},
        {"Hiker",                2, true,  false, "each card that counts gets +5 chips for good"},
        {"Card Sharp",           2, true,  false, "x3 mult if this hand was played before in the round"},
        {"Madness",              2, true,  true,  "x0.5 mult more at each small and big blind, and a joker is destroyed"},
        {"Seance",               2, false, false, "a spectral card for a straight flush"},
        {"Vampire",              2, true,  true,  "x0.1 mult more for each enhanced card that counts, which loses that"},
        {"Shortcut",             2, true,  false, "straights may leave one rank out between two cards"},
        {"Hologram",             2, true,  true,  "x0.25 mult more for each card added to the deck"},
        {"Cloud 9",              2, false, false, "$1 for each 9 in the deck after a round"},
        {"Rocket",               2, false, false, "$1 after a round, $2 more after each boss"},
        {"Midas Mask",           2, true,  false, "face cards that count become Gold cards"},
        {"Luchador",             2, false, false, "sell it to turn the boss off"},
        {"Gift Card",            2, false, false, "all jokers and cards sell for $1 more after a round"},
        {"Turtle Bean",          2, false, false, "5 cards more in the hand, one less after each round"},
        {"Erosion",              2, true,  true,  "+4 mult for each card that the deck is below its size"},
        {"To the Moon",          2, false, false, "$1 more interest for each $5"},
        {"Stone Joker",          2, true,  true,  "+25 chips for each Stone card in the full deck"},
        {"Lucky Cat",            2, true,  true,  "x0.25 mult more each time a Lucky card has luck"},
        {"Bull",                 2, true,  false, "+2 chips for each $1 you have"},
        {"Diet Cola",            2, false, false, "sell it for a Double Tag"},
        {"Trading Card",         2, false, false, "the first discard, if it is one card, destroys it for $3"},
        {"Flash Card",           2, true,  true,  "+2 mult for good for each reroll"},
        {"Spare Trousers",       2, true,  true,  "+2 mult for good for each hand with two pairs"},
        {"Ramen",                2, true,  true,  "x2 mult, 0.01 less for each card thrown away"},
        {"Seltzer",              2, true,  false, "every card counts once more for 10 hands"},
        {"Castle",               2, true,  true,  "+3 chips for good for each thrown card of the suit it names"},
        {"Mr. Bones",            2, false, false, "saves you once, with a quarter of the chips"},
        {"Acrobat",              2, true,  false, "x3 mult in the last hand of a round"},
        {"Sock and Buskin",      2, true,  false, "each face card counts once more"},
        {"Troubadour",           2, false, false, "2 cards more in the hand, one hand less"},
        {"Certificate",          2, false, false, "a card with a seal at the start of each round"},
        {"Smeared Joker",        2, true,  false, "hearts and diamonds are one suit, spades and clubs too"},
        {"Throwback",            2, true,  true,  "x0.25 mult more for each blind skipped"},
        {"Rough Gem",            2, false, false, "$1 for each diamond that counts"},
        {"Bloodstone",           2, true,  false, "1 in 2 for x1.5 mult for each heart that counts"},
        {"Arrowhead",            2, true,  false, "+50 chips for each spade that counts"},
        {"Onyx Agate",           2, true,  false, "+7 mult for each club that counts"},
        {"Glass Joker",          2, true,  true,  "x0.75 mult more for each Glass card that broke"},
        {"Showman",              2, false, false, "the same joker or card can come again"},
        {"Flower Pot",           2, true,  false, "x3 mult if all four suits are among the cards that count"},
        {"Merry Andy",           2, false, false, "3 discards more, one card less in the hand"},
        {"Oops! All 6s",         2, true,  false, "doubles every chance"},
        {"The Idol",             2, true,  false, "x2 mult for each card that counts of the one it names"},
        {"Seeing Double",        2, true,  false, "x2 mult if a club and another suit count"},
        {"Matador",              2, false, false, "$8 when a hand sets off what the boss does"},
        {"Satellite",            2, false, false, "$1 after a round for each kind of planet used"},
        {"Cartomancer",          2, false, false, "a tarot card at each blind"},
        {"Astronomer",           2, false, false, "planet cards and packs are free"},
        {"Bootstraps",           2, true,  false, "+2 mult for each $5 you have"},
        //  Rare.
        {"DNA",                  3, false, false, "a single card as the first hand is copied into the deck"},
        {"Vagabond",             3, false, false, "a tarot card for a hand played with $4 or less"},
        {"Baron",                3, true,  false, "x1.5 mult for each king held in the hand"},
        {"Obelisk",              3, true,  true,  "x0.2 mult more for each hand in a row that is not the one played most"},
        {"Baseball Card",        3, true,  false, "x1.5 mult for each uncommon joker"},
        {"Ancient Joker",        3, true,  false, "x1.5 mult for each card that counts of the suit it names"},
        {"Campfire",             3, true,  true,  "x0.25 mult more for each card sold, until the boss is beaten"},
        {"Blueprint",            3, true,  false, "does what the joker to its right does"},
        {"Wee Joker",            3, true,  true,  "+8 chips for good for each 2 that counts"},
        {"Hit the Road",         3, true,  true,  "x0.5 mult more for each jack thrown away in the round"},
        {"The Duo",              3, true,  false, "x2 mult with a pair in the hand played"},
        {"The Trio",             3, true,  false, "x3 mult with three of a kind in it"},
        {"The Family",           3, true,  false, "x4 mult with four of a kind in it"},
        {"The Order",            3, true,  false, "x3 mult with a straight"},
        {"The Tribe",            3, true,  false, "x2 mult with a flush"},
        {"Stuntman",             3, true,  false, "+250 chips, 2 cards fewer in the hand"},
        {"Invisible Joker",      3, false, false, "after 2 rounds, sell it to double another joker"},
        {"Brainstorm",           3, true,  false, "does what the leftmost joker does"},
        {"Driver's License",     3, true,  true,  "x3 mult with 16 enhanced cards or more in the deck"},
        {"Burnt Joker",          3, false, false, "the first hand thrown away in a round goes up a level"},
        //  Legendary.
        {"Canio",                4, true,  true,  "x1 mult more for each face card destroyed"},
        {"Triboulet",            4, true,  false, "x2 mult for each king and queen that counts"},
        {"Yorick",               4, true,  true,  "x1 mult more for every 23 cards thrown away"},
        {"Chicot",               4, false, false, "turns every boss off"},
        {"Perkeo",               4, false, false, "copies one of your cards after each shop"},
    };
    return JOKERS;
}

const JokerFacts* Joker::facts() const{
    const std::vector<JokerFacts>& jokers = all_jokers();
    return number >= 0 && (size_t)number < jokers.size() ? &jokers[(size_t)number] : nullptr;
}

Joker read_joker(const std::string& text){
    Joker joker;
    joker.given = text;
    const std::string words = plain(text);
    const std::vector<std::string> parts = split(words, " ,;:()[]\t\n");

    //  The longest name that the text begins with ("Joker" is one too), first
    //  letter by letter and else with a letter or two wrong.
    static const std::vector<std::string> NAMES = []{
        std::vector<std::string> names;
        for (const JokerFacts& facts : all_jokers()){
            names.push_back(bare(facts.name));
        }
        return names;
    }();
    static const struct{ const char* word; const char* name; } OTHERS[] = {
        {"caino", "canio"}, {"idol", "theidol"}, {"duo", "theduo"}, {"trio", "thetrio"}, {"family", "thefamily"},
        {"order", "theorder"}, {"tribe", "thetribe"}, {"smeared", "smearedjoker"}, {"eightball", "8ball"},
        {"wee", "weejoker"}, {"stencil", "jokerstencil"}, {"todo", "todolist"}, {"driverslicence", "driverslicense"},
        {"mrbones", "mrbones"}, {"oopsall6", "oopsall6s"},
    };
    size_t name_parts = 0;
    size_t best_apart = 3;
    std::string attempt;
    const size_t most = std::min<size_t>(parts.size(), 5);
    std::vector<std::string> begins;
    for (size_t index = 0; index < most; index++){
        attempt += bare(parts[index]);
        begins.push_back(attempt);
    }
    for (size_t count = begins.size(); count >= 1 && joker.number < 0; count--){
        for (size_t number = 0; number < NAMES.size(); number++){
            if (begins[count - 1] == NAMES[number]){
                joker.number = (int)number;
                name_parts = count;
            }
        }
        for (const auto& other : OTHERS){
            if (joker.number < 0 && begins[count - 1] == other.word){
                joker.number = (int)(std::find(NAMES.begin(), NAMES.end(), other.name) - NAMES.begin());
                name_parts = count;
            }
        }
    }
    if (joker.number < 0){
        for (size_t count = begins.size(); count >= 1; count--){
            for (size_t number = 0; number < NAMES.size(); number++){
                //  (Not further, or a joker that is none of these becomes one
                //  of them.)
                const size_t allowed = NAMES[number].size() < 6 ? 0 : NAMES[number].size() < 14 ? 1 : 2;
                const size_t apart = letters_apart(begins[count - 1], NAMES[number]);
                if (apart <= allowed && apart < best_apart){
                    best_apart = apart;
                    joker.guessed = true;
                    joker.number = (int)number;
                    name_parts = count;
                }
            }
        }
    }

    //  (One that is not known still has its edition.)
    for (size_t index = joker.number < 0 ? 1 : name_parts; index < parts.size(); index++){
        const std::string& word = parts[index];
        double number = 0;
        uint8_t rank = 0;
        Suit suit = Suit::NONE;
        if (read_edition(word, joker.edition)){
        }else if (word == "debuffed" || word == "disabled" || word == "off"){
            joker.debuffed = true;
        }else if (word == "active" || word == "active!"){
            joker.active = true;
        }else if (word[0] == '$' && read_number(word.substr(1), number)){
            joker.sell_value = (int)std::min(number, 100000.0);
        }else if (read_number(word, number)){
            joker.has_value = true;
            joker.value = number;
        }else if (read_rank_and_suit(word, rank, suit)){
            joker.rank = rank;
            joker.suit = suit;
        }else if (read_suit(word, suit)){
            joker.suit = suit;
        }else if (read_rank(word, rank)){
            joker.rank = rank;
        }
    }
    //  ("The Idol 7 of hearts": the 7 is its card, not a number of it.)
    const JokerFacts* facts = joker.facts();
    if (facts != nullptr && std::string(facts->name) == "The Idol" && joker.rank == 0 && joker.has_value){
        joker.rank = (uint8_t)std::clamp((int)joker.value, 0, 14);
        joker.has_value = false;
    }
    return joker;
}



//  The bosses.

Boss read_boss(const std::string& text, std::string& words){
    struct Entry{
        const char* name;
        Boss boss;
        const char* words;
    };
    static const Entry BOSSES[] = {
        {"club",          Boss::CLUB,         "all clubs are turned off"},
        {"goad",          Boss::GOAD,         "all spades are turned off"},
        {"head",          Boss::HEAD,         "all hearts are turned off"},
        {"window",        Boss::WINDOW,       "all diamonds are turned off"},
        {"plant",         Boss::PLANT,        "all face cards are turned off"},
        {"verdantleaf",   Boss::VERDANT_LEAF, "all cards are turned off until a joker is sold"},
        {"psychic",       Boss::PSYCHIC,      "a hand has to have 5 cards"},
        {"eye",           Boss::EYE,          "no kind of hand twice in this round"},
        {"mouth",         Boss::MOUTH,        "only one kind of hand in this round"},
        {"flint",         Boss::FLINT,        "the hand's own chips and mult are halved"},
        {"arm",           Boss::ARM,          "the kind of hand that is played loses a level first"},
        {"tooth",         Boss::TOOTH,        "each card played costs $1"},
        {"hook",          Boss::HOOK,         "two held cards by chance are thrown away with each hand played"},
        {"ox",            Boss::OX,           "the kind of hand played most in the run takes all money"},
        {"wall",          Boss::OTHER,        "it needs 4 times the base, twice what other bosses do"},
        {"violetvessel",  Boss::OTHER,        "it needs 6 times the base"},
        {"needle",        Boss::OTHER,        "there is only one hand"},
        {"water",         Boss::OTHER,        "there are no discards"},
        {"manacle",       Boss::OTHER,        "one card fewer in the hand"},
        {"serpent",       Boss::OTHER,        "always 3 cards are drawn after a play or a discard"},
        {"pillar",        Boss::OTHER,        "cards played before in this ante are turned off (mark them debuffed)"},
        {"house",         Boss::OTHER,        "the first hand is face down"},
        {"wheel",         Boss::OTHER,        "1 card in 7 is face down"},
        {"fish",          Boss::OTHER,        "cards drawn after a play are face down"},
        {"mark",          Boss::OTHER,        "face cards are face down"},
        {"amberacorn",    Boss::OTHER,        "the jokers are face down and in another order"},
        {"crimsonheart",  Boss::OTHER,        "one joker is off in each hand (mark it debuffed)"},
        {"ceruleanbell",  Boss::OTHER,        "one card is always picked (mark it forced)"},
    };
    words.clear();
    std::string name = bare(text);
    if (name.empty() || name == "none" || name == "no" || name == "smallblind" || name == "bigblind" || name == "small" || name == "big"){
        return Boss::NONE;
    }
    if (name.compare(0, 3, "the") == 0){
        name = name.substr(3);
    }
    for (const Entry& entry : BOSSES){
        if (name == entry.name){
            words = entry.words;
            return entry.boss;
        }
    }
    return Boss::OTHER;
}



}
}
}
}
