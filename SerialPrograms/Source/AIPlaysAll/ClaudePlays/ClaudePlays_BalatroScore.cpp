/*  AIPlaysAll AI Plays: what a hand of Balatro scores
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The sum itself, and the search over what can be played and thrown away.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <utility>
#include "ClaudePlays_BalatroScore.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Balatro{


namespace{

//  The jokers in the order of all_jokers() (a test holds the two together).
enum JokerNumber : int{
    J_JOKER, J_GREEDY_JOKER, J_LUSTY_JOKER, J_WRATHFUL_JOKER, J_GLUTTONOUS_JOKER, J_JOLLY_JOKER, J_ZANY_JOKER,
    J_MAD_JOKER, J_CRAZY_JOKER, J_DROLL_JOKER, J_SLY_JOKER, J_WILY_JOKER, J_CLEVER_JOKER, J_DEVIOUS_JOKER,
    J_CRAFTY_JOKER, J_HALF_JOKER, J_CREDIT_CARD, J_BANNER, J_MYSTIC_SUMMIT, J_8_BALL, J_MISPRINT,
    J_RAISED_FIST, J_CHAOS_THE_CLOWN, J_SCARY_FACE, J_ABSTRACT_JOKER, J_DELAYED_GRATIFICATION, J_GROS_MICHEL,
    J_EVEN_STEVEN, J_ODD_TODD, J_SCHOLAR, J_BUSINESS_CARD, J_SUPERNOVA, J_RIDE_THE_BUS, J_EGG, J_RUNNER,
    J_ICE_CREAM, J_SPLASH, J_BLUE_JOKER, J_FACELESS_JOKER, J_GREEN_JOKER, J_SUPERPOSITION, J_TO_DO_LIST,
    J_CAVENDISH, J_RED_CARD, J_SQUARE_JOKER, J_RIFF_RAFF, J_PHOTOGRAPH, J_RESERVED_PARKING, J_MAIL_IN_REBATE,
    J_HALLUCINATION, J_FORTUNE_TELLER, J_JUGGLER, J_DRUNKARD, J_GOLDEN_JOKER, J_POPCORN, J_WALKIE_TALKIE,
    J_SMILEY_FACE, J_GOLDEN_TICKET, J_SWASHBUCKLER, J_HANGING_CHAD, J_SHOOT_THE_MOON, J_JOKER_STENCIL,
    J_FOUR_FINGERS, J_MIME, J_CEREMONIAL_DAGGER, J_MARBLE_JOKER, J_LOYALTY_CARD, J_DUSK, J_FIBONACCI,
    J_STEEL_JOKER, J_HACK, J_PAREIDOLIA, J_SPACE_JOKER, J_BURGLAR, J_BLACKBOARD, J_SIXTH_SENSE,
    J_CONSTELLATION, J_HIKER, J_CARD_SHARP, J_MADNESS, J_SEANCE, J_VAMPIRE, J_SHORTCUT, J_HOLOGRAM, J_CLOUD_9,
    J_ROCKET, J_MIDAS_MASK, J_LUCHADOR, J_GIFT_CARD, J_TURTLE_BEAN, J_EROSION, J_TO_THE_MOON, J_STONE_JOKER,
    J_LUCKY_CAT, J_BULL, J_DIET_COLA, J_TRADING_CARD, J_FLASH_CARD, J_SPARE_TROUSERS, J_RAMEN, J_SELTZER,
    J_CASTLE, J_MR_BONES, J_ACROBAT, J_SOCK_AND_BUSKIN, J_TROUBADOUR, J_CERTIFICATE, J_SMEARED_JOKER,
    J_THROWBACK, J_ROUGH_GEM, J_BLOODSTONE, J_ARROWHEAD, J_ONYX_AGATE, J_GLASS_JOKER, J_SHOWMAN, J_FLOWER_POT,
    J_MERRY_ANDY, J_OOPS_ALL_6S, J_THE_IDOL, J_SEEING_DOUBLE, J_MATADOR, J_SATELLITE, J_CARTOMANCER,
    J_ASTRONOMER, J_BOOTSTRAPS, J_DNA, J_VAGABOND, J_BARON, J_OBELISK, J_BASEBALL_CARD, J_ANCIENT_JOKER,
    J_CAMPFIRE, J_BLUEPRINT, J_WEE_JOKER, J_HIT_THE_ROAD, J_THE_DUO, J_THE_TRIO, J_THE_FAMILY, J_THE_ORDER,
    J_THE_TRIBE, J_STUNTMAN, J_INVISIBLE_JOKER, J_BRAINSTORM, J_DRIVERS_LICENSE, J_BURNT_JOKER, J_CANIO,
    J_TRIBOULET, J_YORICK, J_CHICOT, J_PERKEO,
    JOKER_NUMBERS
};

const size_t MOST_PLAYED = 5;

int rank_chips(uint8_t rank){
    return rank >= 2 && rank <= 10 ? rank : rank >= 11 && rank <= 13 ? 10 : rank == 14 ? 11 : 0;
}
bool is_red(Suit suit){
    return suit == Suit::HEARTS || suit == Suit::DIAMONDS;
}
bool same_suit(Suit first, Suit second, const Rules& rules){
    if (first == Suit::NONE || second == Suit::NONE){
        return false;
    }
    return first == second || (rules.smeared && is_red(first) == is_red(second));
}
//  For a joker or a boss: a Wild card is every suit.
bool is_suit(const Card& card, Suit suit, const Rules& rules){
    if (card.enhancement == Enhancement::STONE){
        return false;
    }
    return card.enhancement == Enhancement::WILD || same_suit(card.suit, suit, rules);
}
bool is_face(const Card& card, const Rules& rules){
    return rules.pareidolia || (card.enhancement != Enhancement::STONE && card.rank >= 11 && card.rank <= 13);
}

//  What is in the cards that are played, whichever kind of hand it counts as: a
//  joker for "a pair" takes the pair in a full house too.
struct Pattern{
    HandType type = HandType::HIGH_CARD;
    bool pair = false;
    bool two_pair = false;
    bool three = false;
    bool four = false;
    bool straight = false;
    bool flush = false;
    bool counts[MOST_PLAYED] = {};
};

//  "off": which cards a boss turned off (a Wild card that is off has only its
//  own suit).
Pattern find_pattern(const Rules& rules, const Card* cards, size_t count, const bool* off){
    Pattern pattern;
    int of_rank[15] = {};
    const auto has_rank = [&](size_t index){
        return cards[index].enhancement != Enhancement::STONE && cards[index].rank >= 2 && cards[index].rank <= 14;
    };
    for (size_t index = 0; index < count; index++){
        if (has_rank(index)){
            of_rank[cards[index].rank]++;
        }
    }
    int most = 0;
    int pairs = 0;
    int threes = 0;
    uint8_t highest = 0;
    for (uint8_t rank = 2; rank <= 14; rank++){
        most = std::max(most, of_rank[rank]);
        pairs += of_rank[rank] == 2 ? 1 : 0;
        threes += of_rank[rank] == 3 ? 1 : 0;
        highest = of_rank[rank] > 0 ? rank : highest;
    }
    pattern.pair = most >= 2;
    pattern.three = most >= 3;
    pattern.four = most >= 4;
    pattern.two_pair = pairs == 2 || (threes == 1 && pairs == 1);
    const bool full_house = threes == 1 && pairs == 1;

    const size_t need = rules.four_fingers ? 4 : 5;
    bool in_flush[MOST_PLAYED] = {};
    bool in_straight[MOST_PLAYED] = {};
    if (count >= need){
        for (size_t suit = 0; suit < 4 && !pattern.flush; suit++){
            size_t found = 0;
            for (size_t index = 0; index < count; index++){
                const Card& card = cards[index];
                in_flush[index] =
                    card.enhancement != Enhancement::STONE &&
                    ((card.enhancement == Enhancement::WILD && !off[index]) || same_suit(card.suit, (Suit)suit, rules));
                found += in_flush[index] ? 1 : 0;
            }
            pattern.flush = found >= need;
        }
        //  The ace is below the 2 as well as above the king.
        size_t length = 0;
        uint8_t first = 1;
        uint8_t last = 0;
        bool left_out = false;
        for (uint8_t place = 1; place <= 14; place++){
            const bool here = of_rank[place == 1 ? 14 : place] > 0;
            if (here){
                if (length == 0){
                    first = place;
                }
                length++;
                last = place;
                left_out = false;
            }else if (rules.shortcut && !left_out && length > 0){
                left_out = true;
            }else{
                if (length >= need){
                    break;
                }
                length = 0;
                left_out = false;
            }
        }
        if (length >= need){
            pattern.straight = true;
            for (size_t index = 0; index < count; index++){
                const uint8_t rank = cards[index].rank;
                in_straight[index] =
                    has_rank(index) && ((rank >= first && rank <= last) || (rank == 14 && first == 1));
            }
        }
    }

    const auto take_ranks = [&](int at_least){
        for (size_t index = 0; index < count; index++){
            pattern.counts[index] = has_rank(index) && of_rank[cards[index].rank] >= at_least;
        }
    };
    if (most >= 5 || full_house){
        take_ranks(2);
        pattern.type = most >= 5
            ? (pattern.flush ? HandType::FLUSH_FIVE : HandType::FIVE_OF_A_KIND)
            : (pattern.flush ? HandType::FLUSH_HOUSE : HandType::FULL_HOUSE);
    }
    if (pattern.type < HandType::FIVE_OF_A_KIND){
        if (pattern.flush && pattern.straight){
            pattern.type = HandType::STRAIGHT_FLUSH;
            for (size_t index = 0; index < count; index++){
                pattern.counts[index] = in_flush[index] || in_straight[index];
            }
        }else if (pattern.four){
            pattern.type = HandType::FOUR_OF_A_KIND;
            take_ranks(4);
        }else if (full_house){
            //  (Above.)
        }else if (pattern.flush){
            pattern.type = HandType::FLUSH;
            std::copy(in_flush, in_flush + count, pattern.counts);
        }else if (pattern.straight){
            pattern.type = HandType::STRAIGHT;
            std::copy(in_straight, in_straight + count, pattern.counts);
        }else if (pattern.three){
            pattern.type = HandType::THREE_OF_A_KIND;
            take_ranks(3);
        }else if (pattern.pair){
            pattern.type = pattern.two_pair ? HandType::TWO_PAIR : HandType::PAIR;
            take_ranks(2);
        }else{
            pattern.type = HandType::HIGH_CARD;
            for (size_t index = 0; index < count; index++){
                pattern.counts[index] = has_rank(index) && cards[index].rank == highest;
            }
        }
    }
    for (size_t index = 0; index < count; index++){
        if (cards[index].enhancement == Enhancement::STONE || (rules.splash && cards[index].known())){
            pattern.counts[index] = true;
        }
    }
    return pattern;
}


//  Chips and mult while they are added up: with the worst luck, on average, and
//  with the best.
struct Sum{
    double chips = 0;
    double least = 0;
    double mult = 0;
    double most = 0;

    void add_mult(double value){
        least += value;
        mult += value;
        most += value;
    }
    void times(double value){
        least *= value;
        mult *= value;
        most *= value;
    }
    //  With a chance of "chance".
    void maybe_add(double value, double chance){
        least += chance >= 1 ? value : 0;
        mult += value * std::min(chance, 1.0);
        most += value;
    }
    void maybe_times(double value, double chance){
        least *= chance >= 1 ? value : 1;
        mult *= 1 + (value - 1) * std::min(chance, 1.0);
        most *= value;
    }
};

std::string number_text(double number){
    if (number >= 1e12){
        const int power = (int)std::floor(std::log10(number));
        const int tenths = (int)(number / std::pow(10.0, power) * 1000 + 0.5);
        std::string digits = std::to_string(tenths);
        return digits.substr(0, digits.size() - 3) + "." + digits.substr(digits.size() - 3) + "e" + std::to_string(power);
    }
    const double hundredths = std::floor(std::abs(number) * 100 + 0.5);
    const long long whole = (long long)(hundredths / 100);
    const int part = (int)(hundredths - (double)whole * 100);
    std::string digits = std::to_string(whole);
    for (size_t at = digits.size(); at > 3;){
        at -= 3;
        digits.insert(at, ",");
    }
    if (part != 0){
        digits += "." + std::to_string(part / 10) + (part % 10 != 0 ? std::to_string(part % 10) : "");
    }
    return (number < 0 ? "-" : "") + digits;
}

//  What the card of a joker shows when it is new.
double begins_with(int number){
    switch (number){
    case J_STEEL_JOKER:     case J_CONSTELLATION:   case J_MADNESS:         case J_VAMPIRE:
    case J_HOLOGRAM:        case J_LUCKY_CAT:       case J_THROWBACK:       case J_GLASS_JOKER:
    case J_OBELISK:         case J_CAMPFIRE:        case J_HIT_THE_ROAD:    case J_CANIO:
    case J_YORICK:          case J_JOKER_STENCIL:
        return 1;
    case J_ICE_CREAM:
        return 100;
    case J_POPCORN:
        return 20;
    case J_RAMEN:
        return 2;
    default:
        return 0;
    }
}

}   //  namespace


std::string score_text(double number){
    return number_text(number);
}


Rules table_rules(const Table& table){
    Rules rules;
    for (const Joker& joker : table.jokers){
        if (joker.debuffed){
            continue;
        }
        switch (joker.number){
        case J_FOUR_FINGERS:    rules.four_fingers = true;  break;
        case J_SHORTCUT:        rules.shortcut = true;      break;
        case J_SMEARED_JOKER:   rules.smeared = true;       break;
        case J_PAREIDOLIA:      rules.pareidolia = true;    break;
        case J_SPLASH:          rules.splash = true;        break;
        case J_OOPS_ALL_6S:     rules.oops++;               break;
        default:                                            break;
        }
    }
    return rules;
}

HandType hand_type(const Table& table, const Card* cards, size_t count, bool counts[5]){
    bool off[MOST_PLAYED] = {};
    count = std::min(count, MOST_PLAYED);
    for (size_t index = 0; index < count; index++){
        off[index] = cards[index].debuffed;
    }
    const Pattern pattern = find_pattern(table_rules(table), cards, count, off);
    std::copy(pattern.counts, pattern.counts + MOST_PLAYED, counts);
    return pattern.type;
}



Scorer::Scorer(const Table& table)
    : m_table(table)
    , m_rules(table_rules(table))
    , m_count(std::min(table.jokers.size(), (size_t)MOST_JOKERS))
    , m_only_fives(true)
{
    for (size_t index = 0; index < m_count; index++){
        const Joker& joker = table.jokers[index];
        const JokerFacts* facts = joker.facts();
        Plays& plays = m_jokers[index];
        plays.off = joker.debuffed;
        plays.rarity = facts != nullptr ? facts->rarity : 0;
        plays.value = joker.has_value ? joker.value : begins_with(joker.number);
        if (joker.has_value){
            continue;
        }
        if (joker.number == J_ABSTRACT_JOKER){
            plays.value = 3 * (double)table.jokers.size();
        }else if (joker.number == J_BLUE_JOKER){
            plays.value = 2 * (double)std::max(table.deck_left, 0);
        }else if (joker.number == J_SWASHBUCKLER){
            for (size_t other = 0; other < table.jokers.size(); other++){
                plays.value += other != index ? std::max(table.jokers[other].sell_value, 0) : 0;
            }
        }else if (joker.number == J_JOKER_STENCIL){
            //  (A Negative one brings its own place along.)
            int free = table.joker_slots;
            for (const Joker& other : table.jokers){
                free -= other.edition == Edition::NEGATIVE ? 0 : 1;
                free += other.number == J_JOKER_STENCIL ? 1 : 0;
            }
            plays.value = std::max(free, 1);
        }
    }
    for (size_t index = 0; index < m_count; index++){
        //  A Blueprint can copy a Brainstorm and so on; round in a circle there
        //  is nothing to copy.
        size_t at = index;
        bool found = !m_jokers[index].off;
        for (size_t steps = 0; found; steps++){
            const int number = table.jokers[at].number;
            if (number == J_BLUEPRINT){
                at++;
            }else if (number == J_BRAINSTORM){
                at = 0;
            }else{
                break;
            }
            found = steps <= m_count && at < m_count && !m_jokers[at].off;
        }
        if (found && table.jokers[at].number >= 0){
            m_jokers[index].as = (int)at;
            m_jokers[index].number = table.jokers[at].number;
        }
        switch (m_jokers[index].number){
        case J_HALF_JOKER:      case J_SQUARE_JOKER:    case J_RAISED_FIST:     case J_BARON:
        case J_SHOOT_THE_MOON:  case J_BLACKBOARD:      case J_SPLASH:          case J_MIME:
            m_only_fives = false;
            break;
        default:
            break;
        }
    }
}

bool Scorer::is_off(const Card& card) const{
    if (card.debuffed){
        return true;
    }
    switch (m_table.boss){
    case Boss::CLUB:            return is_suit(card, Suit::CLUBS, m_rules);
    case Boss::GOAD:            return is_suit(card, Suit::SPADES, m_rules);
    case Boss::HEAD:            return is_suit(card, Suit::HEARTS, m_rules);
    case Boss::WINDOW:          return is_suit(card, Suit::DIAMONDS, m_rules);
    case Boss::PLANT:           return is_face(card, m_rules);
    case Boss::VERDANT_LEAF:    return true;
    default:                    return false;
    }
}

Score Scorer::score(
    const Card* played_cards, size_t played_count,
    const Card* held, size_t held_count,
    std::vector<std::string>* steps
) const{
    Score score;
    if (played_count == 0 || played_count > MOST_PLAYED){
        score.allowed = false;
        score.why = "a hand is 1 to 5 cards";
        return score;
    }
    Card played[MOST_PLAYED];
    bool off[MOST_PLAYED] = {};
    for (size_t index = 0; index < played_count; index++){
        played[index] = played_cards[index];
        off[index] = is_off(played[index]);
    }
    const Pattern pattern = find_pattern(m_rules, played, played_count, off);
    const size_t type = (size_t)pattern.type;
    score.type = pattern.type;
    std::copy(pattern.counts, pattern.counts + MOST_PLAYED, score.counts);
    score.level = std::max(m_table.level[type], 1);
    if (m_table.boss == Boss::ARM){
        score.level = std::max(score.level - 1, 1);
    }

    if (m_table.boss == Boss::PSYCHIC && played_count != 5){
        score.allowed = false;
        score.why = "The Psychic wants 5 cards";
        return score;
    }
    if (m_table.boss == Boss::EYE && m_table.played_now[type]){
        score.allowed = false;
        score.why = "The Eye does not want the same kind of hand twice";
        return score;
    }
    if (m_table.boss == Boss::MOUTH){
        for (size_t other = 0; other < HAND_TYPES; other++){
            if (other != type && m_table.played_now[other]){
                score.allowed = false;
                score.why = "The Mouth wants the same kind of hand each time";
                return score;
            }
        }
    }

    const HandFacts& facts = hand_facts(pattern.type);
    Sum sum;
    sum.chips = facts.chips + (score.level - 1) * facts.chips_per_level;
    sum.add_mult(facts.mult + (score.level - 1) * facts.mult_per_level);
    if (m_table.boss == Boss::FLINT){
        sum.chips = std::floor(sum.chips / 2 + 0.5);
        const double half = std::max(std::floor(sum.mult / 2 + 0.5), 1.0);
        sum.least = sum.mult = sum.most = half;
    }

    std::string last;
    const auto step = [&](const std::string& name){
        if (steps == nullptr){
            return;
        }
        const std::string now = number_text(sum.chips) + " x " + number_text(sum.mult);
        if (now != last){
            steps->push_back(name + ": " + now);
            last = now;
        }
    };
    if (steps != nullptr){
        step(std::string(facts.name) + " at level " + std::to_string(score.level));
    }

    //  What the jokers show in this hand: some grow before it is scored. (A
    //  Blueprint does not make its neighbour grow twice.)
    double values[MOST_JOKERS];
    for (size_t index = 0; index < m_count; index++){
        values[index] = m_jokers[index].value;
        if (m_jokers[index].as != (int)index){
            continue;
        }
        double& value = values[index];
        switch (m_jokers[index].number){
        case J_RUNNER:          value += pattern.straight ? 15 : 0;                 break;
        case J_GREEN_JOKER:     value += 1;                                         break;
        case J_SQUARE_JOKER:    value += played_count == 4 ? 4 : 0;                 break;
        case J_SPARE_TROUSERS:  value += pattern.two_pair ? 2 : 0;                  break;
        case J_RIDE_THE_BUS:{
            bool face = false;
            for (size_t card = 0; card < played_count; card++){
                face |= pattern.counts[card] && !off[card] && is_face(played[card], m_rules);
            }
            value = face ? 0 : value + 1;
            break;
        }
        case J_OBELISK:{
            //  It grows unless this is the hand that was played most.
            const int times = m_table.times_played[type];
            bool most = times >= 0;
            for (size_t other = 0; other < HAND_TYPES; other++){
                if (other != type && times >= 0 && m_table.times_played[other] > times){
                    most = false;
                }
            }
            if (times >= 0){
                value = most ? 1 : value + 0.2;
            }
            break;
        }
        case J_MIDAS_MASK:
            for (size_t card = 0; card < played_count; card++){
                if (pattern.counts[card] && !off[card] && is_face(played[card], m_rules)){
                    played[card].enhancement = Enhancement::GOLD;
                }
            }
            break;
        case J_VAMPIRE:
            for (size_t card = 0; card < played_count; card++){
                if (pattern.counts[card] && !off[card] && played[card].enhancement != Enhancement::NONE){
                    played[card].enhancement = Enhancement::NONE;
                    value += 0.1;
                }
            }
            break;
        default:
            break;
        }
    }

    const double luck = std::pow(2.0, m_rules.oops);

    //  The cards that count.
    size_t first_counting = MOST_PLAYED;
    size_t first_face = MOST_PLAYED;
    for (size_t card = played_count; card-- > 0;){
        if (pattern.counts[card]){
            first_counting = card;
            first_face = !off[card] && is_face(played[card], m_rules) ? card : first_face;
        }
    }
    for (size_t at = 0; at < played_count; at++){
        if (!pattern.counts[at] || off[at]){
            continue;
        }
        const Card& card = played[at];
        const bool stone = card.enhancement == Enhancement::STONE;
        const uint8_t rank = stone ? (uint8_t)0 : card.rank;
        const bool face = is_face(card, m_rules);
        int times = card.seal == Seal::RED ? 2 : 1;
        for (size_t index = 0; index < m_count; index++){
            switch (m_jokers[index].number){
            case J_HANGING_CHAD:        times += at == first_counting ? 2 : 0;              break;
            case J_DUSK:                times += m_table.hands_left == 1 ? 1 : 0;           break;
            case J_HACK:                times += rank >= 2 && rank <= 5 ? 1 : 0;            break;
            case J_SELTZER:             times += 1;                                         break;
            case J_SOCK_AND_BUSKIN:     times += face ? 1 : 0;                              break;
            default:                                                                        break;
            }
        }
        int extra = card.extra_chips;
        for (int time = 0; time < times; time++){
            sum.chips += (stone ? 50 : rank_chips(rank)) + extra;
            switch (card.enhancement){
            case Enhancement::BONUS:    sum.chips += 30;                                    break;
            case Enhancement::MULT:     sum.add_mult(4);                                    break;
            case Enhancement::GLASS:    sum.times(2);                                       break;
            case Enhancement::LUCKY:    sum.maybe_add(20, luck / 5);                        break;
            default:                                                                        break;
            }
            switch (card.edition){
            case Edition::FOIL:         sum.chips += 50;                                    break;
            case Edition::HOLOGRAPHIC:  sum.add_mult(10);                                   break;
            case Edition::POLYCHROME:   sum.times(1.5);                                     break;
            default:                                                                        break;
            }
            if (steps != nullptr){
                step(card_name(card) + (time > 0 ? " again" : ""));
            }
            for (size_t index = 0; index < m_count; index++){
                const int number = m_jokers[index].number;
                const bool odd = rank == 14 || rank == 3 || rank == 5 || rank == 7 || rank == 9;
                switch (number){
                case J_GREEDY_JOKER:        if (is_suit(card, Suit::DIAMONDS, m_rules)) sum.add_mult(3);    break;
                case J_LUSTY_JOKER:         if (is_suit(card, Suit::HEARTS, m_rules)) sum.add_mult(3);      break;
                case J_WRATHFUL_JOKER:      if (is_suit(card, Suit::SPADES, m_rules)) sum.add_mult(3);      break;
                case J_GLUTTONOUS_JOKER:    if (is_suit(card, Suit::CLUBS, m_rules)) sum.add_mult(3);       break;
                case J_ONYX_AGATE:          if (is_suit(card, Suit::CLUBS, m_rules)) sum.add_mult(7);       break;
                case J_ARROWHEAD:           if (is_suit(card, Suit::SPADES, m_rules)) sum.chips += 50;      break;
                case J_BLOODSTONE:
                    if (is_suit(card, Suit::HEARTS, m_rules)){
                        sum.maybe_times(1.5, luck / 2);
                    }
                    break;
                case J_ANCIENT_JOKER:
                    if (is_suit(card, m_table.jokers[(size_t)m_jokers[index].as].suit, m_rules) &&
                        m_table.jokers[(size_t)m_jokers[index].as].suit != Suit::NONE
                    ){
                        sum.times(1.5);
                    }
                    break;
                case J_THE_IDOL:{
                    const Joker& idol = m_table.jokers[(size_t)m_jokers[index].as];
                    if (idol.rank != 0 && idol.suit != Suit::NONE && rank == idol.rank && is_suit(card, idol.suit, m_rules)){
                        sum.times(2);
                    }
                    break;
                }
                case J_SCARY_FACE:          if (face) sum.chips += 30;                                      break;
                case J_SMILEY_FACE:         if (face) sum.add_mult(5);                                      break;
                case J_PHOTOGRAPH:          if (at == first_face) sum.times(2);                             break;
                case J_TRIBOULET:           if (rank == 12 || rank == 13) sum.times(2);                     break;
                case J_EVEN_STEVEN:         if (rank >= 2 && rank <= 10 && rank % 2 == 0) sum.add_mult(4);  break;
                case J_ODD_TODD:            if (odd) sum.chips += 31;                                       break;
                case J_FIBONACCI:
                    if (rank == 14 || rank == 2 || rank == 3 || rank == 5 || rank == 8){
                        sum.add_mult(8);
                    }
                    break;
                case J_SCHOLAR:
                    if (rank == 14){
                        sum.chips += 20;
                        sum.add_mult(4);
                    }
                    break;
                case J_WALKIE_TALKIE:
                    if (rank == 10 || rank == 4){
                        sum.chips += 10;
                        sum.add_mult(4);
                    }
                    break;
                case J_HIKER:               extra += 5;                                                     break;
                case J_WEE_JOKER:
                    if (rank == 2 && m_jokers[index].as == (int)index){
                        values[index] += 8;
                    }
                    break;
                default:                                                                                    break;
                }
                if (steps != nullptr && number >= 0){
                    step(card_name(card) + ", " + all_jokers()[(size_t)number].name);
                }
            }
        }
    }

    //  The cards that stay in the hand.
    int mimes = 0;
    bool held_jokers = false;
    for (size_t index = 0; index < m_count; index++){
        const int number = m_jokers[index].number;
        mimes += number == J_MIME ? 1 : 0;
        held_jokers |= number == J_BARON || number == J_SHOOT_THE_MOON || number == J_RAISED_FIST;
    }
    size_t lowest = held_count;
    if (held_jokers){
        for (size_t at = 0; at < held_count; at++){
            const Card& card = held[at];
            if (card.rank != 0 && card.enhancement != Enhancement::STONE && (lowest == held_count || card.rank <= held[lowest].rank)){
                lowest = at;
            }
        }
    }
    for (size_t at = 0; at < held_count; at++){
        const Card& card = held[at];
        if ((card.enhancement != Enhancement::STEEL && !held_jokers) || is_off(card)){
            continue;
        }
        const uint8_t rank = card.enhancement == Enhancement::STONE ? (uint8_t)0 : card.rank;
        const int times = (card.seal == Seal::RED ? 2 : 1) + mimes;
        for (int time = 0; time < times; time++){
            if (card.enhancement == Enhancement::STEEL){
                sum.times(1.5);
            }
            for (size_t index = 0; index < m_count && held_jokers; index++){
                switch (m_jokers[index].number){
                case J_BARON:           if (rank == 13) sum.times(1.5);                                     break;
                case J_SHOOT_THE_MOON:  if (rank == 12) sum.add_mult(13);                                   break;
                case J_RAISED_FIST:     if (at == lowest) sum.add_mult(2.0 * rank_chips(rank));             break;
                default:                                                                                    break;
                }
            }
            if (steps != nullptr){
                step(card_name(card) + " held");
            }
        }
    }

    //  The jokers.
    for (size_t index = 0; index < m_count; index++){
        const Plays& joker = m_jokers[index];
        if (joker.off){
            continue;
        }
        const Edition edition = m_table.jokers[index].edition;
        if (edition == Edition::FOIL){
            sum.chips += 50;
        }else if (edition == Edition::HOLOGRAPHIC){
            sum.add_mult(10);
        }
        const double value = joker.as >= 0 ? values[joker.as] : 0;
        switch (joker.number){
        case J_JOKER:               sum.add_mult(4);                                        break;
        case J_JOLLY_JOKER:         if (pattern.pair) sum.add_mult(8);                      break;
        case J_ZANY_JOKER:          if (pattern.three) sum.add_mult(12);                    break;
        case J_MAD_JOKER:           if (pattern.two_pair) sum.add_mult(10);                 break;
        case J_CRAZY_JOKER:         if (pattern.straight) sum.add_mult(12);                 break;
        case J_DROLL_JOKER:         if (pattern.flush) sum.add_mult(10);                    break;
        case J_SLY_JOKER:           if (pattern.pair) sum.chips += 50;                      break;
        case J_WILY_JOKER:          if (pattern.three) sum.chips += 100;                    break;
        case J_CLEVER_JOKER:        if (pattern.two_pair) sum.chips += 80;                  break;
        case J_DEVIOUS_JOKER:       if (pattern.straight) sum.chips += 100;                 break;
        case J_CRAFTY_JOKER:        if (pattern.flush) sum.chips += 80;                     break;
        case J_HALF_JOKER:          if (played_count <= 3) sum.add_mult(20);                break;
        case J_BANNER:              sum.chips += 30.0 * std::max(m_table.discards_left, 0); break;
        case J_MYSTIC_SUMMIT:       if (m_table.discards_left <= 0) sum.add_mult(15);       break;
        case J_MISPRINT:
            sum.mult += 11.5;
            sum.most += 23;
            break;
        case J_GROS_MICHEL:         sum.add_mult(15);                                       break;
        case J_CAVENDISH:           sum.times(3);                                           break;
        case J_SUPERNOVA:
            sum.add_mult(m_table.times_played[type] >= 0 ? m_table.times_played[type] + 1 : std::max(value, 1.0));
            break;
        //  So much mult as its card shows.
        case J_ABSTRACT_JOKER:      case J_RIDE_THE_BUS:    case J_GREEN_JOKER:     case J_RED_CARD:
        case J_FORTUNE_TELLER:      case J_POPCORN:         case J_SWASHBUCKLER:    case J_CEREMONIAL_DAGGER:
        case J_EROSION:             case J_FLASH_CARD:      case J_SPARE_TROUSERS:
            sum.add_mult(value);
            break;
        //  Chips.
        case J_RUNNER:              case J_ICE_CREAM:       case J_BLUE_JOKER:      case J_SQUARE_JOKER:
        case J_STONE_JOKER:         case J_CASTLE:          case J_WEE_JOKER:
            sum.chips += value;
            break;
        //  Times mult.
        case J_JOKER_STENCIL:       case J_STEEL_JOKER:     case J_CONSTELLATION:   case J_MADNESS:
        case J_VAMPIRE:             case J_HOLOGRAM:        case J_LUCKY_CAT:       case J_RAMEN:
        case J_THROWBACK:           case J_GLASS_JOKER:     case J_OBELISK:         case J_CAMPFIRE:
        case J_HIT_THE_ROAD:        case J_CANIO:           case J_YORICK:
            sum.times(std::max(value, 1.0));
            break;
        case J_LOYALTY_CARD:        if (m_table.jokers[(size_t)joker.as].active) sum.times(4);      break;
        case J_DRIVERS_LICENSE:     if (m_table.jokers[(size_t)joker.as].active) sum.times(3);      break;
        case J_BLACKBOARD:{
            bool black = true;
            for (size_t at = 0; at < held_count; at++){
                black &= is_suit(held[at], Suit::SPADES, m_rules) || is_suit(held[at], Suit::CLUBS, m_rules);
            }
            if (black){
                sum.times(3);
            }
            break;
        }
        case J_CARD_SHARP:          if (m_table.played_now[type]) sum.times(3);             break;
        case J_ACROBAT:             if (m_table.hands_left == 1) sum.times(3);              break;
        case J_BULL:                sum.chips += 2.0 * std::max(m_table.money, 0);          break;
        case J_BOOTSTRAPS:          sum.add_mult(2 * (std::max(m_table.money, 0) / 5));     break;
        case J_FLOWER_POT:{
            //  A Wild card stands for a suit that is missing.
            bool suits[4] = {};
            int wild = 0;
            for (size_t at = 0; at < played_count; at++){
                if (!pattern.counts[at] || played[at].enhancement == Enhancement::STONE){
                    continue;
                }
                if (played[at].enhancement == Enhancement::WILD){
                    wild += off[at] ? 0 : 1;
                    continue;
                }
                for (size_t suit = 0; suit < 4; suit++){
                    if (!suits[suit] && is_suit(played[at], (Suit)suit, m_rules)){
                        suits[suit] = true;
                        break;
                    }
                }
            }
            if ((int)std::count(std::begin(suits), std::end(suits), true) + wild >= 4){
                sum.times(3);
            }
            break;
        }
        case J_SEEING_DOUBLE:{
            int clubs = 0;
            int others = 0;
            int wild = 0;
            for (size_t at = 0; at < played_count; at++){
                if (!pattern.counts[at] || off[at] || played[at].enhancement == Enhancement::STONE){
                    continue;
                }
                if (played[at].enhancement == Enhancement::WILD){
                    wild++;
                }else if (is_suit(played[at], Suit::CLUBS, m_rules)){
                    clubs++;
                }else if (played[at].suit != Suit::NONE){
                    others++;
                }
            }
            if ((clubs > 0 && others > 0) || (wild > 0 && clubs + others + wild >= 2)){
                sum.times(2);
            }
            break;
        }
        case J_THE_DUO:             if (pattern.pair) sum.times(2);                         break;
        case J_THE_TRIO:            if (pattern.three) sum.times(3);                        break;
        case J_THE_FAMILY:          if (pattern.four) sum.times(4);                         break;
        case J_THE_ORDER:           if (pattern.straight) sum.times(3);                     break;
        case J_THE_TRIBE:           if (pattern.flush) sum.times(2);                        break;
        case J_STUNTMAN:            sum.chips += 250;                                       break;
        default:                                                                            break;
        }
        if (joker.rarity == 2){
            for (size_t other = 0; other < m_count; other++){
                if (m_jokers[other].number == J_BASEBALL_CARD){
                    sum.times(1.5);
                }
            }
        }
        if (edition == Edition::POLYCHROME){
            sum.times(1.5);
        }
        if (steps != nullptr){
            const JokerFacts* own = m_table.jokers[index].facts();
            step(own != nullptr ? own->name : m_table.jokers[index].given);
        }
    }

    score.chips = sum.chips;
    score.least_mult = sum.least;
    score.mult = sum.mult;
    score.most_mult = sum.most;
    const auto product = [&](double mult){
        if (m_table.plasma){
            const double half = std::floor((sum.chips + mult) / 2);
            return half * half;
        }
        return std::floor(sum.chips * mult + 1e-6);
    };
    score.least = product(sum.least);
    score.average = product(sum.mult);
    score.most = product(sum.most);
    return score;
}



//  The search.

namespace{

//  All ways to pick 1 to 5 of "count" cards (or 5 only), as bits, the smallest
//  first.
std::vector<uint32_t> picks(size_t count, bool only_fives){
    std::vector<uint32_t> masks;
    count = std::min<size_t>(count, 16);
    for (uint32_t mask = 1; mask < (1u << count); mask++){
        size_t cards = 0;
        for (uint32_t rest = mask; rest != 0; rest &= rest - 1){
            cards++;
        }
        if (cards <= MOST_PLAYED && (!only_fives || cards == MOST_PLAYED || count < MOST_PLAYED)){
            masks.push_back(mask);
        }
    }
    std::stable_sort(masks.begin(), masks.end(), [](uint32_t first, uint32_t second){
        size_t a = 0;
        size_t b = 0;
        for (uint32_t rest = first; rest != 0; rest &= rest - 1) a++;
        for (uint32_t rest = second; rest != 0; rest &= rest - 1) b++;
        return a < b;
    });
    return masks;
}

struct Split{
    Card played[MOST_PLAYED];
    size_t played_count = 0;
    Card held[20];
    size_t held_count = 0;
};
void split_hand(const Card* hand, size_t count, uint32_t mask, Split& split){
    split.played_count = 0;
    split.held_count = 0;
    for (size_t index = 0; index < count; index++){
        if ((mask >> index) & 1u){
            split.played[split.played_count++] = hand[index];
        }else if (split.held_count < 20){
            split.held[split.held_count++] = hand[index];
        }
    }
}

double best_average(const Scorer& scorer, const Card* hand, size_t count, const std::vector<uint32_t>& masks){
    double best = 0;
    Split split;
    for (const uint32_t mask : masks){
        split_hand(hand, count, mask, split);
        best = std::max(best, scorer.score(split.played, split.played_count, split.held, split.held_count).average);
    }
    return best;
}

std::vector<Card> held_with(const std::vector<Card>& hand, const std::vector<size_t>& played){
    std::vector<Card> held;
    for (size_t index = 0; index < hand.size(); index++){
        if (std::find(played.begin(), played.end(), index) == played.end()){
            held.push_back(hand[index]);
        }
    }
    return held;
}
Score score_of(const Scorer& scorer, const std::vector<Card>& hand, const std::vector<size_t>& cards, std::vector<std::string>* steps = nullptr){
    std::vector<Card> played;
    for (const size_t index : cards){
        played.push_back(hand[index]);
    }
    const std::vector<Card> held = held_with(hand, cards);
    return scorer.score(played.data(), played.size(), held.data(), held.size(), steps);
}

//  Numbers that look like chance and are the same every time (xorshift).
class Dice{
public:
    size_t below(size_t limit){
        m_state ^= m_state << 13;
        m_state ^= m_state >> 7;
        m_state ^= m_state << 17;
        return (size_t)((m_state >> 11) % (uint64_t)limit);
    }

private:
    uint64_t m_state = 0x9e3779b97f4a7c15ull;
};

}   //  namespace

std::vector<std::string> score_steps(const Table& table, const std::vector<Card>& hand, const Play& play){
    std::vector<std::string> steps;
    score_of(Scorer(table), hand, play.cards, &steps);
    return steps;
}

std::vector<Play> best_plays(const Table& table, const std::vector<Card>& hand){
    const Scorer scorer(table);
    std::vector<Play> best(HAND_TYPES);
    Split split;
    uint32_t not_known = 0;
    uint32_t forced = 0;
    const size_t count = std::min<size_t>(hand.size(), 16);
    for (size_t index = 0; index < count; index++){
        not_known |= hand[index].known() ? 0u : 1u << index;
        forced |= hand[index].forced ? 1u << index : 0u;
    }
    for (const uint32_t mask : picks(count, false)){
        if ((mask & not_known) != 0 || (mask & forced) != forced){
            continue;
        }
        split_hand(hand.data(), count, mask, split);
        const Score score = scorer.score(split.played, split.played_count, split.held, split.held_count);
        Play& play = best[(size_t)score.type];
        //  (The smaller hand first: with the same score it leaves room for cards
        //  that are played along to be rid of them.)
        if (!score.allowed || (!play.cards.empty() && score.average <= play.score.average)){
            continue;
        }
        play.score = score;
        play.cards.clear();
        for (size_t index = 0; index < count; index++){
            if ((mask >> index) & 1u){
                play.cards.push_back(index);
            }
        }
    }
    best.erase(std::remove_if(best.begin(), best.end(), [](const Play& play){ return play.cards.empty(); }), best.end());
    std::stable_sort(best.begin(), best.end(), [](const Play& first, const Play& second){
        return first.score.average > second.score.average;
    });
    return best;
}

Play best_order(const Table& table, const std::vector<Card>& hand, const Play& play){
    const Scorer scorer(table);
    Play best = play;
    best.score = score_of(scorer, hand, play.cards);
    std::vector<size_t> order(play.cards.size());
    std::iota(order.begin(), order.end(), (size_t)0);
    while (std::next_permutation(order.begin(), order.end())){
        std::vector<size_t> cards;
        for (const size_t place : order){
            cards.push_back(play.cards[place]);
        }
        const Score score = score_of(scorer, hand, cards);
        if (score.average > best.score.average * 1.0001 + 0.5){
            best.cards = std::move(cards);
            best.score = score;
        }
    }
    return best;
}

std::vector<size_t> best_joker_order(const Table& table, const std::vector<Card>& hand, const Play& play, double& average){
    Table other = table;
    std::vector<size_t> order(table.jokers.size());
    std::iota(order.begin(), order.end(), (size_t)0);
    average = score_of(Scorer(table), hand, play.cards).average;
    std::vector<size_t> best;
    const double enough = average * 1.01;
    const auto attempt = [&](const std::vector<size_t>& places){
        for (size_t index = 0; index < places.size(); index++){
            other.jokers[index] = table.jokers[places[index]];
        }
        const double now = score_of(Scorer(other), hand, play.cards).average;
        if (now > average * 1.0001 + 0.5 && now > enough){
            average = now;
            best = places;
            return true;
        }
        return false;
    };
    if (order.size() < 2){
        return best;
    }
    if (order.size() <= 6){
        while (std::next_permutation(order.begin(), order.end())){
            attempt(order);
        }
        return best;
    }
    //  Too many to try them all: move one at a time to where it is best.
    bool better = true;
    for (int round = 0; round < 6 && better; round++){
        better = false;
        for (size_t from = 0; from < order.size(); from++){
            for (size_t to = 0; to < order.size(); to++){
                std::vector<size_t> places = best.empty() ? order : best;
                const size_t moved = places[from];
                places.erase(places.begin() + (std::ptrdiff_t)from);
                places.insert(places.begin() + (std::ptrdiff_t)to, moved);
                better |= attempt(places);
            }
        }
    }
    return best;
}

std::vector<size_t> free_riders(const Table& table, const std::vector<Card>& hand, const Play& play){
    const Scorer scorer(table);
    std::vector<size_t> others;
    for (size_t index = 0; index < hand.size(); index++){
        const Card& card = hand[index];
        //  (What is on a card is a reason to keep it.)
        if (std::find(play.cards.begin(), play.cards.end(), index) == play.cards.end() && card.known() &&
            card.enhancement == Enhancement::NONE && card.edition == Edition::NONE && card.seal == Seal::NONE
        ){
            others.push_back(index);
        }
    }
    std::stable_sort(others.begin(), others.end(), [&](size_t first, size_t second){
        return hand[first].rank < hand[second].rank;
    });
    std::vector<size_t> riders;
    std::vector<size_t> cards = play.cards;
    const double before = score_of(scorer, hand, cards).average;
    for (const size_t index : others){
        if (cards.size() >= MOST_PLAYED){
            break;
        }
        std::vector<size_t> more = cards;
        more.push_back(index);
        const Score score = score_of(scorer, hand, more);
        if (score.allowed && score.type == play.score.type && score.average >= before){
            cards = std::move(more);
            riders.push_back(index);
        }
    }
    return riders;
}

std::vector<Discard> best_discards(
    const Table& table, const std::vector<Card>& hand, const std::vector<Card>& deck,
    double all, double share, size_t limit
){
    std::vector<Discard> discards;
    const size_t count = std::min<size_t>(hand.size(), 16);
    if (count == 0 || deck.empty()){
        return discards;
    }

    //  How the table is after it: one discard fewer, and what the jokers make of
    //  that.
    const size_t most = std::min(MOST_PLAYED, deck.size());
    std::vector<Table> tables(most + 1, table);
    std::vector<Scorer> scorers;
    scorers.reserve(most + 1);
    for (size_t thrown = 0; thrown <= most; thrown++){
        Table& after = tables[thrown];
        after.discards_left = std::max(table.discards_left - 1, 0);
        after.deck_left = std::max(table.deck_left - (int)thrown, 0);
        for (Joker& joker : after.jokers){
            if (joker.number == J_GREEN_JOKER && joker.has_value){
                joker.value = std::max(joker.value - 1, 0.0);
            }else if (joker.number == J_RAMEN){
                joker.value = std::max((joker.has_value ? joker.value : 2) - 0.01 * (double)thrown, 1.0);
                joker.has_value = true;
            }else if (joker.number == J_BLUE_JOKER && joker.has_value){
                joker.value = std::max(joker.value - 2 * (double)thrown, 0.0);
            }
        }
        scorers.emplace_back(after);
    }
    bool steel = false;
    for (const std::vector<Card>* cards : {&hand, &deck}){
        for (const Card& card : *cards){
            steel |= card.enhancement == Enhancement::STEEL;
        }
    }
    const bool only_fives = scorers[0].only_fives_matter() && !steel && count >= MOST_PLAYED;
    const std::vector<uint32_t> plays = picks(count, only_fives);

    //  Of a large hand only the nine cards that are worth least are looked at:
    //  by the best hand that each of them is in.
    uint32_t keep = 0;
    for (size_t index = 0; index < count; index++){
        keep |= hand[index].forced ? 1u << index : 0u;
    }
    if (count > 9){
        std::vector<std::pair<double, size_t>> worth;
        Split split;
        for (size_t index = 0; index < count; index++){
            worth.emplace_back(0.0, index);
        }
        for (const uint32_t mask : plays){
            split_hand(hand.data(), count, mask, split);
            const double average = scorers[0].score(split.played, split.played_count, split.held, split.held_count).average;
            for (size_t index = 0; index < count; index++){
                if ((mask >> index) & 1u){
                    worth[index].first = std::max(worth[index].first, average);
                }
            }
        }
        std::stable_sort(worth.begin(), worth.end());
        for (size_t place = 9; place < count; place++){
            keep |= 1u << worth[place].second;
        }
    }

    struct Candidate{
        uint32_t mask;
        size_t thrown;
        double average = 0;
        double chance_all = 0;
        double chance_share = 0;
        bool exact = false;
    };
    std::vector<Candidate> candidates;
    for (const uint32_t mask : picks(count, false)){
        size_t thrown = 0;
        for (uint32_t rest = mask; rest != 0; rest &= rest - 1){
            thrown++;
        }
        if ((mask & keep) == 0 && thrown <= most){
            candidates.push_back(Candidate{mask, thrown});
        }
    }

    //  How many sums there is time for (about a third of a millionth of a second
    //  each), in two rounds.
    const size_t FIRST_SUMS = 1500000;
    const size_t SECOND_SUMS = 2500000;
    const size_t FINALISTS = 16;
    const size_t first_draws = std::clamp<size_t>(FIRST_SUMS / std::max<size_t>(candidates.size() * plays.size(), 1), 6, 60);
    const size_t second_draws = std::clamp<size_t>(SECOND_SUMS / std::max<size_t>(FINALISTS * plays.size(), 1), 20, 1500);

    //  The same draws for every candidate, so that luck helps none of them.
    std::vector<std::vector<size_t>> draws(second_draws);
    {
        Dice dice;
        std::vector<size_t> places(deck.size());
        std::iota(places.begin(), places.end(), (size_t)0);
        for (std::vector<size_t>& draw : draws){
            for (size_t index = 0; index < most; index++){
                std::swap(places[index], places[index + dice.below(deck.size() - index)]);
                draw.push_back(places[index]);
            }
        }
    }
    const auto look = [&](Candidate& candidate, size_t draws_now, bool may_be_exact){
        Card cards[16];
        size_t places[MOST_PLAYED] = {};
        size_t open = 0;
        for (size_t index = 0; index < count; index++){
            cards[index] = hand[index];
            if ((candidate.mask >> index) & 1u){
                places[open++] = index;
            }
        }
        size_t looked = 0;
        double sum = 0;
        size_t reach_all = 0;
        size_t reach_share = 0;
        const auto try_hand = [&]{
            const double average = best_average(scorers[candidate.thrown], cards, count, plays);
            looked++;
            sum += average;
            reach_all += average >= all ? 1 : 0;
            reach_share += average >= share ? 1 : 0;
        };
        const size_t pairs = deck.size() * (deck.size() - 1) / 2;
        candidate.exact = may_be_exact && (candidate.thrown == 1 || (candidate.thrown == 2 && pairs <= draws_now));
        if (candidate.exact){
            for (size_t first = 0; first < deck.size(); first++){
                cards[places[0]] = deck[first];
                if (candidate.thrown == 1){
                    try_hand();
                    continue;
                }
                for (size_t second = first + 1; second < deck.size(); second++){
                    cards[places[1]] = deck[second];
                    try_hand();
                }
            }
        }else{
            for (size_t draw = 0; draw < draws_now; draw++){
                for (size_t index = 0; index < candidate.thrown; index++){
                    cards[places[index]] = deck[draws[draw][index]];
                }
                try_hand();
            }
        }
        candidate.average = sum / (double)std::max<size_t>(looked, 1);
        candidate.chance_all = (double)reach_all / (double)std::max<size_t>(looked, 1);
        candidate.chance_share = (double)reach_share / (double)std::max<size_t>(looked, 1);
    };
    const auto by_chance = [](const Candidate& first, const Candidate& second){
        if (std::abs(first.chance_share - second.chance_share) > 0.005){
            return first.chance_share > second.chance_share;
        }
        return first.average > second.average;
    };
    const auto by_average = [](const Candidate& first, const Candidate& second){
        return first.average > second.average;
    };

    for (Candidate& candidate : candidates){
        look(candidate, std::min(first_draws, second_draws), false);
    }
    //  The best of both ways to look at it go on.
    if (candidates.size() > FINALISTS){
        std::stable_sort(candidates.begin(), candidates.end(), by_average);
        std::stable_sort(candidates.begin() + FINALISTS / 2, candidates.end(), [](const Candidate& first, const Candidate& second){
            return first.chance_share != second.chance_share ? first.chance_share > second.chance_share : first.average > second.average;
        });
        candidates.resize(FINALISTS, Candidate{0, 0});
    }
    for (Candidate& candidate : candidates){
        look(candidate, second_draws, true);
    }
    //  (Not "within half a percent" in one sort: that is no order.)
    std::stable_sort(candidates.begin(), candidates.end(), by_average);
    for (size_t place = 1; place < candidates.size(); place++){
        for (size_t at = place; at > 0 && by_chance(candidates[at], candidates[at - 1]); at--){
            std::swap(candidates[at], candidates[at - 1]);
        }
    }

    for (const Candidate& candidate : candidates){
        if (discards.size() >= limit){
            break;
        }
        Discard discard;
        for (size_t index = 0; index < count; index++){
            if ((candidate.mask >> index) & 1u){
                discard.cards.push_back(index);
            }
        }
        discard.chance_all = candidate.chance_all;
        discard.chance_share = candidate.chance_share;
        discard.average = candidate.average;
        discard.exact = candidate.exact;
        discards.push_back(std::move(discard));
    }
    return discards;
}


int joker_order_tests(std::string& report){
    static const struct{ int number; const char* name; } SOME[] = {
        {J_JOKER, "Joker"}, {J_GREEDY_JOKER, "Greedy Joker"}, {J_LUSTY_JOKER, "Lusty Joker"},
        {J_WRATHFUL_JOKER, "Wrathful Joker"}, {J_GLUTTONOUS_JOKER, "Gluttonous Joker"},
        {J_JOLLY_JOKER, "Jolly Joker"}, {J_ZANY_JOKER, "Zany Joker"}, {J_MAD_JOKER, "Mad Joker"},
        {J_CRAZY_JOKER, "Crazy Joker"}, {J_DROLL_JOKER, "Droll Joker"}, {J_SLY_JOKER, "Sly Joker"},
        {J_WILY_JOKER, "Wily Joker"}, {J_CLEVER_JOKER, "Clever Joker"}, {J_DEVIOUS_JOKER, "Devious Joker"},
        {J_CRAFTY_JOKER, "Crafty Joker"}, {J_HALF_JOKER, "Half Joker"}, {J_CREDIT_CARD, "Credit Card"},
        {J_BANNER, "Banner"}, {J_MYSTIC_SUMMIT, "Mystic Summit"}, {J_8_BALL, "8 Ball"}, {J_MISPRINT, "Misprint"},
        {J_RAISED_FIST, "Raised Fist"}, {J_CHAOS_THE_CLOWN, "Chaos the Clown"}, {J_SCARY_FACE, "Scary Face"},
        {J_ABSTRACT_JOKER, "Abstract Joker"}, {J_DELAYED_GRATIFICATION, "Delayed Gratification"},
        {J_GROS_MICHEL, "Gros Michel"}, {J_EVEN_STEVEN, "Even Steven"}, {J_ODD_TODD, "Odd Todd"},
        {J_SCHOLAR, "Scholar"}, {J_BUSINESS_CARD, "Business Card"}, {J_SUPERNOVA, "Supernova"},
        {J_RIDE_THE_BUS, "Ride the Bus"}, {J_EGG, "Egg"}, {J_RUNNER, "Runner"}, {J_ICE_CREAM, "Ice Cream"},
        {J_SPLASH, "Splash"}, {J_BLUE_JOKER, "Blue Joker"}, {J_FACELESS_JOKER, "Faceless Joker"},
        {J_GREEN_JOKER, "Green Joker"}, {J_SUPERPOSITION, "Superposition"}, {J_TO_DO_LIST, "To Do List"},
        {J_CAVENDISH, "Cavendish"}, {J_RED_CARD, "Red Card"}, {J_SQUARE_JOKER, "Square Joker"},
        {J_RIFF_RAFF, "Riff-Raff"}, {J_PHOTOGRAPH, "Photograph"}, {J_RESERVED_PARKING, "Reserved Parking"},
        {J_MAIL_IN_REBATE, "Mail-In Rebate"}, {J_HALLUCINATION, "Hallucination"},
        {J_FORTUNE_TELLER, "Fortune Teller"}, {J_JUGGLER, "Juggler"}, {J_DRUNKARD, "Drunkard"},
        {J_GOLDEN_JOKER, "Golden Joker"}, {J_POPCORN, "Popcorn"}, {J_WALKIE_TALKIE, "Walkie Talkie"},
        {J_SMILEY_FACE, "Smiley Face"}, {J_GOLDEN_TICKET, "Golden Ticket"}, {J_SWASHBUCKLER, "Swashbuckler"},
        {J_HANGING_CHAD, "Hanging Chad"}, {J_SHOOT_THE_MOON, "Shoot the Moon"}, {J_JOKER_STENCIL, "Joker Stencil"},
        {J_FOUR_FINGERS, "Four Fingers"}, {J_MIME, "Mime"}, {J_CEREMONIAL_DAGGER, "Ceremonial Dagger"},
        {J_MARBLE_JOKER, "Marble Joker"}, {J_LOYALTY_CARD, "Loyalty Card"}, {J_DUSK, "Dusk"},
        {J_FIBONACCI, "Fibonacci"}, {J_STEEL_JOKER, "Steel Joker"}, {J_HACK, "Hack"}, {J_PAREIDOLIA, "Pareidolia"},
        {J_SPACE_JOKER, "Space Joker"}, {J_BURGLAR, "Burglar"}, {J_BLACKBOARD, "Blackboard"},
        {J_SIXTH_SENSE, "Sixth Sense"}, {J_CONSTELLATION, "Constellation"}, {J_HIKER, "Hiker"},
        {J_CARD_SHARP, "Card Sharp"}, {J_MADNESS, "Madness"}, {J_SEANCE, "Seance"}, {J_VAMPIRE, "Vampire"},
        {J_SHORTCUT, "Shortcut"}, {J_HOLOGRAM, "Hologram"}, {J_CLOUD_9, "Cloud 9"}, {J_ROCKET, "Rocket"},
        {J_MIDAS_MASK, "Midas Mask"}, {J_LUCHADOR, "Luchador"}, {J_GIFT_CARD, "Gift Card"},
        {J_TURTLE_BEAN, "Turtle Bean"}, {J_EROSION, "Erosion"}, {J_TO_THE_MOON, "To the Moon"},
        {J_STONE_JOKER, "Stone Joker"}, {J_LUCKY_CAT, "Lucky Cat"}, {J_BULL, "Bull"}, {J_DIET_COLA, "Diet Cola"},
        {J_TRADING_CARD, "Trading Card"}, {J_FLASH_CARD, "Flash Card"}, {J_SPARE_TROUSERS, "Spare Trousers"},
        {J_RAMEN, "Ramen"}, {J_SELTZER, "Seltzer"}, {J_CASTLE, "Castle"}, {J_MR_BONES, "Mr. Bones"},
        {J_ACROBAT, "Acrobat"}, {J_SOCK_AND_BUSKIN, "Sock and Buskin"}, {J_TROUBADOUR, "Troubadour"},
        {J_CERTIFICATE, "Certificate"}, {J_SMEARED_JOKER, "Smeared Joker"}, {J_THROWBACK, "Throwback"},
        {J_ROUGH_GEM, "Rough Gem"}, {J_BLOODSTONE, "Bloodstone"}, {J_ARROWHEAD, "Arrowhead"},
        {J_ONYX_AGATE, "Onyx Agate"}, {J_GLASS_JOKER, "Glass Joker"}, {J_SHOWMAN, "Showman"},
        {J_FLOWER_POT, "Flower Pot"}, {J_MERRY_ANDY, "Merry Andy"}, {J_OOPS_ALL_6S, "Oops! All 6s"},
        {J_THE_IDOL, "The Idol"}, {J_SEEING_DOUBLE, "Seeing Double"}, {J_MATADOR, "Matador"},
        {J_SATELLITE, "Satellite"}, {J_CARTOMANCER, "Cartomancer"}, {J_ASTRONOMER, "Astronomer"},
        {J_BOOTSTRAPS, "Bootstraps"}, {J_DNA, "DNA"}, {J_VAGABOND, "Vagabond"}, {J_BARON, "Baron"},
        {J_OBELISK, "Obelisk"}, {J_BASEBALL_CARD, "Baseball Card"}, {J_ANCIENT_JOKER, "Ancient Joker"},
        {J_CAMPFIRE, "Campfire"}, {J_BLUEPRINT, "Blueprint"}, {J_WEE_JOKER, "Wee Joker"},
        {J_HIT_THE_ROAD, "Hit the Road"}, {J_THE_DUO, "The Duo"}, {J_THE_TRIO, "The Trio"},
        {J_THE_FAMILY, "The Family"}, {J_THE_ORDER, "The Order"}, {J_THE_TRIBE, "The Tribe"},
        {J_STUNTMAN, "Stuntman"}, {J_INVISIBLE_JOKER, "Invisible Joker"}, {J_BRAINSTORM, "Brainstorm"},
        {J_DRIVERS_LICENSE, "Driver's License"}, {J_BURNT_JOKER, "Burnt Joker"}, {J_CANIO, "Canio"},
        {J_TRIBOULET, "Triboulet"}, {J_YORICK, "Yorick"}, {J_CHICOT, "Chicot"}, {J_PERKEO, "Perkeo"},
    };
    int wrong = 0;
    const std::vector<JokerFacts>& jokers = all_jokers();
    if (jokers.size() != (size_t)JOKER_NUMBERS || std::size(SOME) != (size_t)JOKER_NUMBERS){
        report = "the number of the jokers";
        return 1;
    }
    for (const auto& entry : SOME){
        if (std::string(jokers[(size_t)entry.number].name) != entry.name){
            wrong++;
            report += std::string(entry.name) + " is not in its place; ";
        }
    }
    return wrong;
}



}
}
}
}
