/*  AIPlaysAll Fate/Grand Order: what to do in a battle, as text
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <optional>
#include <utility>
#include "FateGrandOrder_Command.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{

namespace{


std::vector<std::string> split(const std::string& text, const std::string& at){
    std::vector<std::string> parts;
    size_t from = 0;
    for (;;){
        const size_t end = text.find(at, from);
        parts.emplace_back(text.substr(from, end == std::string::npos ? std::string::npos : end - from));
        if (end == std::string::npos){
            return parts;
        }
        from = end + at.size();
    }
}

std::optional<Target> plain_target(char code){
    switch (code){
    case '1':   return Target::FIRST;
    case '2':   return Target::SECOND;
    case '3':   return Target::THIRD;
    case '7':   return Target::LEFT;
    case '8':   return Target::RIGHT;
    case 'K':   return Target::OPTION_1;
    case 'U':   return Target::OPTION_2;
    case 'M':   return Target::TRANSFORM;
    }
    return std::nullopt;
}
std::optional<Target> choice_target(const std::string& code){
    static const std::pair<const char*, Target> CHOICES[] = {
        {"Ch2A", Target::TWO_A}, {"Ch2B", Target::TWO_B},
        {"Ch3A", Target::THREE_A}, {"Ch3B", Target::THREE_B}, {"Ch3C", Target::THREE_C},
    };
    for (const auto& [name, target] : CHOICES){
        if (code == name){
            return target;
        }
    }
    return std::nullopt;
}


//  Reads one turn. Throws the reason, in plain words, as a std::string.
class TurnReader{
public:
    explicit TurnReader(const std::string& text) : m_text(text) {}

    std::vector<Action> read(){
        std::vector<Action> actions;
        while (!done()){
            Action action = one();
            //  "4n1" and "45" are one attack.
            if (action.kind == Action::Kind::ATTACK && !actions.empty() && actions.back().kind == Action::Kind::ATTACK){
                Action& last = actions.back();
                for (int phantasm : action.phantasms){
                    if (std::find(last.phantasms.begin(), last.phantasms.end(), phantasm) == last.phantasms.end()){
                        last.phantasms.push_back(phantasm);
                    }
                }
                last.cards_first += action.cards_first;
                if (last.cards_first > 2){
                    throw std::string("at most 2 cards can go before a Noble Phantasm");
                }
                continue;
            }
            actions.push_back(std::move(action));
        }
        return actions;
    }

private:
    bool done() const{ return m_at >= m_text.size(); }
    char next(const char* what){
        if (done()){
            throw std::string("something is missing at the end: ") + what;
        }
        return m_text[m_at++];
    }
    int number(char first, char last, const char* what){
        const char code = next(what);
        if (code < first || code > last){
            throw std::string("\"") + code + "\" is not " + what;
        }
        return code - first;
    }

    //  "[Ch2A]", with the "[" already read.
    Target choice(){
        const size_t end = m_text.find(']', m_at);
        if (end == std::string::npos){
            throw std::string("a \"[\" has no \"]\"");
        }
        const std::string code = m_text.substr(m_at, end - m_at);
        const std::optional<Target> target = choice_target(code);
        if (!target){
            throw "\"[" + code + "]\" is not a choice (Ch2A, Ch2B, Ch3A, Ch3B or Ch3C)";
        }
        m_at = end + 1;
        return *target;
    }
    //  One target, if there is one here.
    std::optional<Target> target(){
        if (done()){
            return std::nullopt;
        }
        if (m_text[m_at] == '['){
            m_at++;
            return choice();
        }
        const std::optional<Target> ret = plain_target(m_text[m_at]);
        if (ret){
            m_at++;
        }
        return ret;
    }
    std::vector<Target> targets(){
        std::vector<Target> ret;
        if (!done() && m_text[m_at] == '('){
            m_at++;
            while (!done() && m_text[m_at] != ')'){
                const std::optional<Target> found = target();
                if (!found){
                    throw std::string("\"") + m_text[m_at] + "\" is not a target";
                }
                ret.push_back(*found);
            }
            if (done()){
                throw std::string("a \"(\" has no \")\"");
            }
            m_at++;
            return ret;
        }
        if (const std::optional<Target> found = target()){
            ret.push_back(*found);
        }
        return ret;
    }

    Action one(){
        const char code = next("a skill");
        Action action;
        if (code >= 'a' && code <= 'i'){
            action.kind = Action::Kind::SKILL;
            action.which = code - 'a';
            action.targets = targets();
        }else if (code >= 'j' && code <= 'l'){
            action.kind = Action::Kind::MASTER_SKILL;
            action.which = code - 'j';
            if (const std::optional<Target> found = target()){
                action.targets.push_back(*found);
            }
        }else if (code == 'o'){
            action.kind = Action::Kind::COMMAND_SPELL;
            if (const std::optional<Target> found = target()){
                action.targets.push_back(*found);
            }
        }else if (code == 't'){
            action.kind = Action::Kind::ENEMY;
            action.which = number('1', '3', "an enemy (t1, t2 or t3)");
        }else if (code == 'x'){
            action.kind = Action::Kind::ORDER_CHANGE;
            action.which = number('1', '3', "a Servant for the Order Change (x11 to x33)");
            action.other = number('1', '3', "a Servant for the Order Change (x11 to x33)");
        }else if (code >= '4' && code <= '6'){
            action.phantasms.push_back(code - '4');
        }else if (code == 'n'){
            action.cards_first = number('0', '2', "how many cards go first (n1 or n2)");
        }else if (code != '0'){
            throw std::string("\"") + code + "\" means nothing here";
        }
        return action;
    }

    const std::string& m_text;
    size_t m_at = 0;
};


}


bool SkillCommand::parse(const std::string& text, SkillCommand& command, std::string& error){
    //  Spaces and new lines are for the reader.
    std::string plain;
    for (char c : text){
        if (!std::isspace((unsigned char)c)){
            plain += c;
        }
    }
    SkillCommand ret;
    const std::vector<std::string> waves = split(plain, ",#,");
    for (size_t wave = 0; wave < waves.size(); wave++){
        std::vector<std::vector<Action>> turns;
        const std::vector<std::string> texts = split(waves[wave], ",");
        for (size_t turn = 0; turn < texts.size(); turn++){
            try{
                turns.push_back(TurnReader(texts[turn]).read());
            }catch (const std::string& why){
                error = "wave " + std::to_string(wave + 1) + ", turn " + std::to_string(turn + 1) + " (\"" + texts[turn] + "\"): " + why;
                return false;
            }
        }
        ret.m_waves.push_back(std::move(turns));
    }
    command = std::move(ret);
    error.clear();
    return true;
}

const std::vector<Action>& SkillCommand::at(size_t wave, size_t turn) const{
    static const std::vector<Action> nothing;
    if (wave >= m_waves.size() || turn >= m_waves[wave].size()){
        return nothing;
    }
    return m_waves[wave][turn];
}
bool SkillCommand::waits_for_wave(size_t wave, size_t turn) const{
    return wave + 1 < m_waves.size() && turn >= m_waves[wave].size();
}
bool SkillCommand::empty() const{
    for (const auto& wave : m_waves){
        for (const auto& turn : wave){
            if (!turn.empty()){
                return false;
            }
        }
    }
    return true;
}


bool parse_numbers(const std::string& text, int most, std::vector<int>& numbers, std::string& error){
    std::vector<int> ret;
    for (char c : text){
        if (std::isspace((unsigned char)c) || c == ','){
            continue;
        }
        const int number = c - '1';
        if (number < 0 || number >= most){
            error = std::string("\"") + c + "\" is not a number from 1 to " + std::to_string(most) + ".";
            return false;
        }
        if (std::find(ret.begin(), ret.end(), number) == ret.end()){
            ret.push_back(number);
        }
    }
    numbers = std::move(ret);
    error.clear();
    return true;
}

std::optional<int> phantasm_level(const std::string& text){
    //  From the end: the name before it can be anything.
    std::string plain;
    for (char c : text){
        if (!std::isspace((unsigned char)c)){
            plain += c;
        }
    }
    for (size_t at = plain.size(); at-- > 1;){
        if (plain[at] != 'v' && plain[at] != 'V'){
            continue;
        }
        const char before = plain[at - 1];
        if (before != 'L' && before != 'l' && before != 'I' && before != '1'){
            continue;
        }
        size_t digit = at + 1;
        while (digit < plain.size() && (plain[digit] == '.' || plain[digit] == ',' || plain[digit] == ':')){
            digit++;
        }
        if (digit >= plain.size()){
            return std::nullopt;
        }
        //  "Lv.90" is the level of the Servant.
        if (digit + 1 < plain.size() && std::isdigit((unsigned char)plain[digit + 1])){
            return std::nullopt;
        }
        switch (plain[digit]){
        case '1': case 'l': case 'I': case '|': return 1;
        case '2':           return 2;
        case '3':           return 3;
        case '4':           return 4;
        case '5': case 'S': return 5;
        }
        return std::nullopt;
    }
    return std::nullopt;
}


namespace{

bool only_spaces(const std::string& text){
    return std::all_of(text.begin(), text.end(), [](char c){ return std::isspace((unsigned char)c) != 0; });
}

//  "WB, WA, WQ, B, A, Q, RB, RA, RQ" in any order. Throws the reason as a std::string.
std::vector<Card> read_cards(const std::string& text){
    if (only_spaces(text)){
        throw std::string("no cards stand there. Leave out a \";\" at the end: the last part goes on by itself.");
    }
    std::vector<Card> cards;
    for (const std::string& part : split(text, ",")){
        std::string code;
        for (char c : part){
            if (!std::isspace((unsigned char)c)){
                code += (char)std::toupper((unsigned char)c);
            }
        }
        const std::string wrong = "\"" + code + "\" is not a card. The cards are WB, WA, WQ, B, A, Q, RB, RA and RQ.";
        Card card;
        if (code.size() == 2 && code[0] == 'W'){
            card.affinity = Affinity::WEAK;
        }else if (code.size() == 2 && code[0] == 'R'){
            card.affinity = Affinity::RESIST;
        }else if (code.size() != 1){
            throw wrong;
        }
        switch (code.back()){
        case 'B':   card.type = CardType::BUSTER; break;
        case 'A':   card.type = CardType::ARTS; break;
        case 'Q':   card.type = CardType::QUICK; break;
        default:    throw wrong;
        }
        const bool twice = std::any_of(cards.begin(), cards.end(), [&](const Card& other){
            return other.type == card.type && other.affinity == card.affinity;
        });
        if (twice){
            throw "\"" + code + "\" is there twice.";
        }
        cards.push_back(card);
    }
    if (cards.size() != 9){
        throw "all nine cards have to be there (WB, WA, WQ, B, A, Q, RB, RA, RQ), and there are " + std::to_string(cards.size()) + ".";
    }
    return cards;
}

}

CardPriority::CardPriority(){
    std::vector<Card> cards;
    for (Affinity affinity : {Affinity::WEAK, Affinity::NORMAL, Affinity::RESIST}){
        for (CardType type : {CardType::BUSTER, CardType::ARTS, CardType::QUICK}){
            cards.push_back(Card{type, affinity, false});
        }
    }
    m_waves.push_back({std::move(cards)});
}

bool CardPriority::parse(const std::string& text, CardPriority& priority, std::string& error){
    CardPriority ret;
    std::vector<std::vector<std::vector<Card>>> waves;
    for (const std::string& line : split(text, "\n")){
        if (only_spaces(line)){
            continue;
        }
        std::vector<std::vector<Card>> turns;
        const std::vector<std::string> texts = split(line, ";");
        for (size_t turn = 0; turn < texts.size(); turn++){
            try{
                turns.push_back(read_cards(texts[turn]));
            }catch (const std::string& why){
                error = "wave " + std::to_string(waves.size() + 1) + (texts.size() == 1 ? "" : ", turn " + std::to_string(turn + 1)) + ": " + why;
                return false;
            }
        }
        waves.push_back(std::move(turns));
    }
    if (!waves.empty()){
        ret.m_waves = std::move(waves);
    }
    priority = std::move(ret);
    error.clear();
    return true;
}

std::vector<int> CardPriority::order(const std::array<Card, 5>& cards, size_t wave, size_t turn) const{
    const std::vector<std::vector<Card>>& turns = m_waves[std::min(wave, m_waves.size() - 1)];
    const std::vector<Card>& wanted = turns[std::min(turn, turns.size() - 1)];
    const auto rank = [&](const Card& card) -> size_t{
        if (card.stunned){
            return wanted.size() + 1;
        }
        for (size_t c = 0; c < wanted.size(); c++){
            if (wanted[c].type == card.type && wanted[c].affinity == card.affinity){
                return c;
            }
        }
        return wanted.size();
    };
    std::vector<int> ret{0, 1, 2, 3, 4};
    std::stable_sort(ret.begin(), ret.end(), [&](int a, int b){
        return rank(cards[(size_t)a]) < rank(cards[(size_t)b]);
    });
    return ret;
}


}
}
}
