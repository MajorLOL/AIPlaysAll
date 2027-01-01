/*  AIPlaysAll: the last fight, in a few words
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <utility>
#include "AIPlaysAll_FightRecap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FightRecap{


namespace{

bool is_upper(char c){ return c >= 'A' && c <= 'Z'; }
bool is_lower(char c){ return c >= 'a' && c <= 'z'; }
bool is_digit(char c){ return c >= '0' && c <= '9'; }

std::string lower(std::string text){
    for (char& c : text){
        c = (char)std::tolower((unsigned char)c);
    }
    return text;
}
bool starts_with(const std::string& text, const std::string& start){
    return text.rfind(start, 0) == 0;
}

//  Who is a big fight wherever he stands: as a label of the stories begins,
//  and how the viewers read it.
struct Big{
    const char* label;
    const char* who;
};
const Big BIG[] = {
    //  FireRed and LeafGreen.
    {"brock", "Brock"}, {"misty", "Misty"}, {"lt. surge", "Lt. Surge"}, {"erika", "Erika"},
    {"koga", "Koga"}, {"sabrina", "Sabrina"}, {"blaine", "Blaine"}, {"giovanni", "Giovanni"},
    {"lorelei", "Lorelei"}, {"bruno", "Bruno"}, {"agatha", "Agatha"}, {"lance", "Lance"},
    {"champion", "the Champion"}, {"rival", "the rival"}, {"gideon", "Gideon"},
    //  Ruby, Sapphire and Emerald.
    {"roxanne", "Roxanne"}, {"brawly", "Brawly"}, {"wattson", "Wattson"}, {"flannery", "Flannery"},
    {"norman", "Norman"}, {"winona", "Winona"}, {"tate", "Tate and Liza"}, {"juan", "Juan"},
    {"wallace", "Wallace"}, {"sidney", "Sidney"}, {"phoebe", "Phoebe"}, {"glacia", "Glacia"},
    {"drake", "Drake"}, {"steven", "Steven"}, {"may", "May"}, {"brendan", "Brendan"},
    {"wally", "Wally"}, {"maxie", "Maxie"}, {"archie", "Archie"},
};
const char* const LEGENDARY[] = {
    "Articuno", "Zapdos", "Moltres", "Mewtwo", "Mew", "Raikou", "Entei", "Suicune", "Lugia", "Ho-Oh",
    "Celebi", "Regirock", "Regice", "Registeel", "Latias", "Latios", "Kyogre", "Groudon", "Rayquaza",
    "Jirachi", "Deoxys", "Snorlax",
};
bool legendary(const std::string& name){
    return std::any_of(std::begin(LEGENDARY), std::end(LEGENDARY), [&](const char* one){ return name == one; });
}

//  "name": without what is in brackets behind it. nullptr: none of them.
const Big* find_big(const std::string& name){
    const std::string low = lower(name);
    for (const Big& big : BIG){
        if (low == big.label || starts_with(low, std::string(big.label) + " ") || starts_with(low, std::string(big.label) + "&")){
            return &big;
        }
    }
    return nullptr;
}

//  "Lt. Surge", "Rival (Cerulean)": the name, and what is in the brackets.
void split_label(const std::string& label, std::string& name, std::string& note){
    const size_t open = label.find(" (");
    name = label.substr(0, open);
    note.clear();
    if (open != std::string::npos){
        const size_t close = label.find(')', open);
        if (close != std::string::npos){
            note = label.substr(open + 2, close - open - 2);
        }
    }
}

//  The place in the brackets of a big fight's label.
std::string place_of_note(const std::string& note){
    const std::string low = lower(note);
    if (low.empty() || low == "rival"){
        return "";
    }
    if (low == "gym"){
        return "in the gym";
    }
    if (low == "hideout"){
        return "in the Rocket Hideout";
    }
    if (low == "lab"){
        return "in the lab";
    }
    if (starts_with(low, "s.s.")){
        return "on the " + note;
    }
    if (starts_with(low, "route")){
        return "on " + note;
    }
    if (starts_with(low, "silph") || starts_with(low, "mt.")){
        return "at " + note;
    }
    return "in " + note;
}

std::string count_of(size_t count, const char* one, const char* more){
    return std::to_string(count) + " " + (count == 1 ? one : more);
}
//  "Voltorb, Pikachu and Raichu", "2 Koffing and Weezing"; more than "most"
//  kinds: "Pidgey, Rattata and 3 more".
std::string names_of(const std::vector<std::string>& names, size_t most){
    std::vector<std::pair<std::string, size_t>> kinds;
    for (const std::string& name : names){
        const auto iter = std::find_if(kinds.begin(), kinds.end(), [&](const auto& kind){ return kind.first == name; });
        if (iter == kinds.end()){
            kinds.emplace_back(name, 1);
        }else{
            iter->second++;
        }
    }
    const size_t shown = std::min(kinds.size(), most);
    size_t rest = 0;
    for (size_t c = shown; c < kinds.size(); c++){
        rest += kinds[c].second;
    }
    std::string out;
    for (size_t c = 0; c < shown; c++){
        if (c > 0){
            out += c + 1 == shown && rest == 0 ? " and " : ", ";
        }
        out += (kinds[c].second > 1 ? std::to_string(kinds[c].second) + " " : std::string()) + kinds[c].first;
    }
    if (rest > 0){
        out += " and " + std::to_string(rest) + " more";
    }
    return out;
}

//  The one that comes most.
std::string most_of(const std::map<std::string, size_t>& counts){
    std::string best;
    size_t count = 0;
    for (const auto& item : counts){
        if (item.second > count){
            best = item.first;
            count = item.second;
        }
    }
    return best;
}

std::string capital(std::string text){
    if (!text.empty()){
        text[0] = (char)std::toupper((unsigned char)text[0]);
    }
    return text;
}

}



bool Fight::worth_telling() const{
    return end != End::NONE && (big || end == End::LOST || (end == End::CAUGHT && shiny));
}


void FightNotes::start(){
    m_fight = Fight();
    m_beaten.clear();
    m_last_move.clear();
    m_moved = false;
    m_doubt = false;
    m_turn = Turn();
    m_foe_new = false;
    m_foe_read = false;
    m_foe_now = -1;
    m_foe_picked = -1;
    m_own_now = -1;
    m_own_picked = -1;
    m_own_read = false;
    m_own_start = -1;
    m_own_count = 0;
}
void FightNotes::foe(const std::string& name){
    const std::string shown = plain_name(name);
    if (shown.empty()){
        return;
    }
    m_foe_read = true;
    //  The one that is out, or one that comes back (the trainer switched).
    for (size_t c = m_fight.foes.size(); c-- > 0;){
        Foe& known = m_fight.foes[c];
        if (!known.down && known.name == shown){
            //  (The last one is the one that is out.)
            m_foe_new |= c + 1 != m_fight.foes.size();
            std::rotate(m_fight.foes.begin() + (std::ptrdiff_t)c, m_fight.foes.begin() + (std::ptrdiff_t)c + 1, m_fight.foes.end());
            return;
        }
    }
    m_fight.foes.push_back(Foe{shown, false});
    m_fight.foe_hp = -1;
    m_foe_new = true;
}
bool FightNotes::foe_down(){
    if (m_fight.foes.empty() || m_fight.foes.back().down){
        return false;
    }
    m_fight.foes.back().down = true;
    return true;
}
void FightNotes::own(const std::string& name){
    const std::string shown = plain_name(name);
    if (shown.empty()){
        m_fight.own_unknown = true;
    }else{
        m_fight.own[shown]++;
    }
}
void FightNotes::move(const std::string& name){
    if (m_doubt){
        m_doubt = false;
        const auto went_down = [](double before, double now){ return before >= 0 && now >= 0 && now < before - 0.01; };
        if (!m_foe_new && !went_down(m_foe_picked, m_foe_now) && !went_down(m_own_picked, m_own_now)){
            take_back(m_fight);
            m_moved = false;
        }
    }

    Turn turn;
    turn.move = plain_name(name);
    turn.first = !m_moved && m_fight.turns == 0;
    turn.new_foe = m_foe_new;
    turn.foe_number = m_fight.foes.size();
    turn.same_move = !turn.move.empty() && turn.move == m_last_move;
    if (!m_fight.foes.empty() && !m_fight.foes.back().down){
        turn.foe = m_fight.foes.back().name;
    }
    if (m_moved){
        //  (Without its name it may be another one by now.)
        if (!m_foe_new && m_foe_read && !turn.foe.empty()){
            turn.last_move = m_last_move;
            turn.foe_before = m_foe_picked;
            turn.foe_now = m_foe_now;
        }
        turn.own_before = m_own_picked;
    }
    //  (Not read: what the last turn cost comes with the next one.)
    turn.own_now = m_own_read ? m_own_now : -1;
    m_turn = std::move(turn);

    m_foe_new = false;
    m_foe_read = false;
    m_foe_picked = m_foe_now;
    m_foe_now = -1;
    if (m_own_read){
        m_own_picked = m_own_now;
        m_own_read = false;
    }

    m_fight.turns++;
    m_last_move = m_turn.move;
    m_moved = true;
    if (!m_last_move.empty()){
        m_fight.moves[m_last_move]++;
    }
}
void FightNotes::no_move(){
    m_doubt = m_moved;
}
void FightNotes::take_back(Fight& fight) const{
    fight.turns--;
    const auto iter = fight.moves.find(m_last_move);
    if (iter != fight.moves.end() && --iter->second == 0){
        fight.moves.erase(iter);
    }
}
void FightNotes::foe_hp(double share){
    m_foe_now = share;
    if (share >= 0){
        m_fight.foe_hp = share;
    }
}
void FightNotes::own_hp(double share, bool menu){
    if (share < 0){
        return;
    }
    if (m_own_start < 0){
        if (!menu){
            return;
        }
        m_own_start = share;
        m_own_count++;
    }
    m_own_now = share;
    m_own_read |= menu;
}
double FightNotes::lost() const{
    //  (An item at the end leaves one bar too: then there is none now.)
    return m_own_count == 1 && m_own_start >= 0 ? std::max(0., m_own_start - m_own_now) : -1;
}
void FightNotes::own_changed(){
    m_own_start = -1;
    m_own_now = -1;
    m_own_picked = -1;
    m_own_read = false;
}
void FightNotes::beaten(const std::string& text, const std::string& after){
    const std::string low = lower(text);
    size_t at = low.find(after);
    if (after.empty() || at == std::string::npos){
        return;
    }
    at += after.size();
    //  (The text prints letter by letter: without its "!" the name may be cut.)
    const size_t end = low.find('!', at);
    if (end == std::string::npos){
        return;
    }
    std::string name;
    for (char c : low.substr(at, end - at)){
        if (std::isspace((unsigned char)c)){
            if (!name.empty() && name.back() != ' '){
                name += ' ';
            }
        }else if (is_lower(c) || c == '.' || c == '\'' || c == '-' || c == '&'){
            name += c;
        }else{
            return;
        }
    }
    while (!name.empty() && name.back() == ' '){
        name.pop_back();
    }
    //  A trainer has a class and a name.
    if (name.size() < 5 || name.size() > 30 || name.find(' ') == std::string::npos){
        return;
    }
    m_beaten = plain_name(name);
}

Fight FightNotes::finish(End end, bool wild, const std::string& label) const{
    Fight fight = m_fight;
    if (m_doubt){
        take_back(fight);
    }
    fight.end = end;
    fight.wild = wild;
    fight.lost = lost();
    fight.ended = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    std::string name;
    std::string note;
    split_label(label, name, note);
    if (wild){
        fight.big = std::any_of(fight.foes.begin(), fight.foes.end(), [](const Foe& foe){ return legendary(foe.name); });
        return fight;
    }
    if (const Big* big = find_big(name)){
        fight.big = true;
        fight.who = big->who;
        fight.place = place_of_note(note);
        return fight;
    }
    const size_t on = name.find(" on ");
    if (starts_with(name, "Trainer ") && on != std::string::npos){
        fight.place = place_of_map(name.substr(on + 4));
    }
    //  (The rival has the name that the player gave him, and a leader's label
    //  is above: neither comes from the text.)
    const std::string beaten_low = lower(m_beaten);
    if (starts_with(beaten_low, "rival ") || starts_with(beaten_low, "champion ")){
        fight.big = true;
        fight.who = starts_with(beaten_low, "rival ") ? "the rival" : "the Champion";
    }else{
        fight.who = m_beaten;
    }
    return fight;
}


std::string plain_name(const std::string& name){
    std::string out;
    bool begin = true;
    for (char c : name){
        const unsigned char u = (unsigned char)c;
        if (u >= 0x80 || u < 0x20){
            continue;
        }
        out += (char)(begin ? std::toupper(u) : std::tolower(u));
        begin = c == ' ' || c == '-' || c == '.';
    }
    return out;
}

std::string with_article(const std::string& name){
    if (name.empty() || legendary(name)){
        return name;
    }
    const bool vowel = std::string("AEIOU").find(name[0]) != std::string::npos;
    return (vowel ? "an " : "a ") + name;
}
std::string big_name(const std::string& label){
    std::string name;
    std::string note;
    split_label(label, name, note);
    const Big* big = find_big(name);
    return big == nullptr ? std::string() : std::string(big->who);
}
std::string percent(double share){
    return std::to_string((int)(std::clamp(share, 0., 1.) * 100 + 0.5)) + "%";
}

std::string place_of_map(const std::string& map){
    std::string text;
    for (size_t c = 0; c < map.size(); c++){
        const char now = map[c];
        if (now == '_'){
            text += ' ';
            continue;
        }
        const char before = c > 0 ? map[c - 1] : ' ';
        const char next = c + 1 < map.size() ? map[c + 1] : ' ';
        if ((is_upper(now) && is_lower(before)) || (is_digit(now) && is_lower(before)) ||
            (is_upper(now) && is_upper(before) && is_lower(next))
        ){
            text += ' ';
        }
        text += now;
    }
    //  The floor ("B2F") and the outside say nothing to a viewer.
    const size_t last = text.rfind(' ');
    if (last != std::string::npos){
        const std::string word = text.substr(last + 1);
        const bool floor = word.size() >= 2 && word.back() == 'F' &&
            std::all_of(word.begin() + (word[0] == 'B' ? 1 : 0), word.end() - 1, is_digit);
        if (floor || word == "Exterior"){
            text.erase(last);
        }
    }
    if (text.empty()){
        return "";
    }
    if (starts_with(text, "Route ")){
        return "on " + text;
    }
    if (starts_with(text, "Mt ")){
        return "at Mt. " + text.substr(3);
    }
    if (starts_with(text, "SS Anne")){
        return "on the S.S. Anne";
    }
    if (starts_with(text, "Silph Co")){
        return "at Silph Co.";
    }
    return "in " + text;
}


std::string fight_recap(const Fight& fight, size_t most){
    if (fight.end == End::NONE){
        return "";
    }

    std::vector<std::string> met;
    std::vector<std::string> down;
    for (const Foe& foe : fight.foes){
        met.push_back(foe.name);
        //  Who wins has beaten them all, also those whose text was missed.
        if (foe.down || fight.end == End::WON){
            down.push_back(foe.name);
        }
    }
    const std::string standing = !fight.foes.empty() && !fight.foes.back().down ? fight.foes.back().name : std::string();
    const std::string place = fight.place.empty() ? std::string() : " " + fight.place;
    const std::string who = !fight.who.empty() ? fight.who : fight.wild
        ? (met.empty() ? std::string("a wild Pokemon") : (fight.big ? std::string() : std::string("a wild ")) + met.back())
        : std::string("a trainer");

    //  The sentences, in their order, with what they are worth: the least
    //  goes first when the text is too long. The first one always stays.
    struct Part{
        std::string text;
        int worth;
    };
    std::vector<Part> parts;
    const auto add = [&](std::string text, int worth){
        parts.push_back(Part{std::move(text), worth});
    };
    const std::string in_moves = fight.turns > 0 ? count_of(fight.turns, "move", "moves") : std::string();

    //  Ours, who did most first. One with a nickname among them: nobody.
    std::vector<std::string> ours;
    if (!fight.own_unknown){
        for (const auto& item : fight.own){
            ours.push_back(item.first);
        }
        std::stable_sort(ours.begin(), ours.end(), [&](const std::string& a, const std::string& b){
            return fight.own.at(a) > fight.own.at(b);
        });
    }

    if (fight.end == End::CAUGHT){
        add(
            "We caught " + (fight.shiny ? std::string("a shiny ") : std::string()) +
            (fight.caught.empty() ? (met.empty() ? std::string("a wild Pokemon") : met.back()) : fight.caught) +
            (fight.balls > 0 ? " with " + count_of(fight.balls, "ball", "balls") : std::string()) + "!",
            100
        );
    }else if (fight.end == End::WON){
        add("We beat " + who + place + (in_moves.empty() ? std::string() : " in " + in_moves) + "!", 100);
        if (!fight.wild && !down.empty()){
            add(names_of(down, down.size() > 4 ? 3 : 4) + " went down.", 80);
        }
    }else{
        add(capital(who) + " beat us" + place + (in_moves.empty() ? std::string() : " after " + in_moves) + ".", 100);
        if (!down.empty()){
            add((ours.empty() ? std::string("We") : names_of(ours, 3)) + " took down " + names_of(down, 3) + ".", 80);
        }
        //  (A wild one is named above already.)
        if (!standing.empty() && !(fight.wild && fight.who.empty())){
            add(
                standing + " was still standing" +
                (fight.foe_hp >= 0 && fight.foe_hp <= 0.5 ? ", down to " + percent(fight.foe_hp) + " HP" : std::string()) + ".",
                70
            );
        }
    }

    //  Who did it, and with what. (On a loss they are named above.)
    if (fight.end == End::WON){
        const std::string move = most_of(fight.moves);
        const std::string hp = fight.hp > 0 ? percent(fight.hp) + " HP left" : std::string();
        const std::string and_hp = hp.empty() ? std::string() : ", " + hp;
        if (!ours.empty()){
            //  (Of more than one it is not known whose move it was.)
            const bool with = ours.size() == 1 && !move.empty();
            add(names_of(ours, 3) + " did the work" + (with ? " with " + move : std::string()) + and_hp + ".", 60);
        }else if (!move.empty()){
            add("Most used move: " + move + and_hp + ".", 50);
        }else if (!hp.empty()){
            add(hp + ".", 50);
        }
    }

    //  What it cost. (On a loss the whole party is down: no news.)
    {
        std::vector<std::string> cost;
        if (fight.own_down > 0 && fight.end != End::LOST){
            cost.push_back(std::to_string(fight.own_down) + " of ours fainted");
        }
        if (fight.heals > 0){
            cost.push_back(count_of(fight.heals, "healing item", "healing items") + " used");
        }
        if (fight.x_items > 0){
            cost.push_back(count_of(fight.x_items, "X item", "X items") + " used");
        }
        if (!cost.empty()){
            std::string text = cost[0];
            for (size_t c = 1; c < cost.size(); c++){
                text += (c + 1 == cost.size() ? " and " : ", ") + cost[c];
            }
            add(capital(text) + ".", 40);
        }
    }

    const auto joined = [&]{
        std::string out;
        for (const Part& part : parts){
            out += (out.empty() ? "" : " ") + part.text;
        }
        return out;
    };
    std::string out = joined();
    while (out.size() > most && parts.size() > 1){
        parts.erase(std::min_element(parts.begin(), parts.end(), [](const Part& a, const Part& b){ return a.worth < b.worth; }));
        out = joined();
    }
    return out;
}



std::string fight_recap_test_failures(){
    std::string failures;
    const auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += "Fight recap: " + what + "\n";
        }
    };
    const auto same = [&](const std::string& got, const std::string& wanted){
        check(got == wanted, "\"" + got + "\" instead of \"" + wanted + "\"");
    };

    same(plain_name("RAZOR LEAF"), "Razor Leaf");
    same(plain_name("MR. MIME"), "Mr. Mime");
    same(plain_name("HO-OH"), "Ho-Oh");
    same(plain_name("FARFETCH'D"), "Farfetch'd");
    same(place_of_map("Route3"), "on Route 3");
    same(place_of_map("Route102"), "on Route 102");
    same(place_of_map("CeladonCity_Gym"), "in Celadon City Gym");
    same(place_of_map("MtMoon_B2F"), "at Mt. Moon");
    same(place_of_map("RockTunnel_1F"), "in Rock Tunnel");
    same(place_of_map("SilphCo_11F"), "at Silph Co.");
    same(place_of_map("MtEmber_Exterior"), "at Mt. Ember");
    same(place_of_map("ViridianForest"), "in Viridian Forest");
    same(place_of_map("SSAnne_2F_Room4"), "on the S.S. Anne");

    //  Lt. Surge, as a log of 28 December 2026 has him: the same line of the
    //  experience was read twice.
    {
        FightNotes notes;
        notes.start();
        notes.foe("VOLTORB");
        notes.move("RAZOR LEAF");
        notes.foe_down();
        notes.own("VENUSAUR");
        notes.foe_down();
        notes.foe("PIKACHU");
        notes.move("RAZOR LEAF");
        notes.foe("PIKACHU");
        notes.move("VINE WHIP");
        notes.foe("PIKACHU");
        notes.move("RAZOR LEAF");
        notes.foe_down();
        notes.own("VENUSAUR");
        notes.foe("RAICHU");
        notes.move("RAZOR LEAF");
        notes.foe("RAICHU");
        notes.no_move();
        notes.no_move();
        notes.move("RAZOR LEAF");
        notes.foe_down();
        notes.own("VENUSAUR");
        notes.beaten("player defeated leader lt. surge!", "defeated ");
        Fight fight = notes.finish(End::WON, false, "Lt. Surge");
        fight.hp = 0.62;
        check(fight.big && fight.worth_telling() && fight.turns == 5 && fight.foes.size() == 3, "Lt. Surge is a big fight");
        same(
            fight_recap(fight),
            "We beat Lt. Surge in 5 moves! Voltorb, Pikachu and Raichu went down. Venusaur did the work with Razor Leaf, 62% HP left."
        );
        fight.heals = 1;
        fight.own_down = 2;
        same(
            fight_recap(fight),
            "We beat Lt. Surge in 5 moves! Voltorb, Pikachu and Raichu went down. Venusaur did the work with Razor Leaf, 62% HP left. "
            "2 of ours fainted and 1 healing item used."
        );
        same(fight_recap(fight, 110), "We beat Lt. Surge in 5 moves! Voltorb, Pikachu and Raichu went down.");
        check(fight_recap(fight, 10) == "We beat Lt. Surge in 5 moves!", "the outcome always stays");
    }
    //  A lost one: only what was seen to faint counts as beaten.
    {
        FightNotes notes;
        notes.start();
        notes.foe("VICTREEBEL");
        notes.move("CUT");
        notes.foe_down();
        notes.own("VENUSAUR");
        notes.foe("TANGELA");
        notes.move("CUT");
        notes.foe("VILEPLUME");
        notes.move("CUT");
        notes.foe_hp(0.2);
        notes.heal();
        notes.heal();
        const Fight fight = notes.finish(End::LOST, false, "Erika");
        check(fight.worth_telling(), "a lost one is worth telling");
        same(
            fight_recap(fight),
            "Erika beat us after 3 moves. Venusaur took down Victreebel. Vileplume was still standing, down to 20% HP. "
            "2 healing items used."
        );
    }
    //  One with a nickname took part: nobody is named.
    {
        FightNotes notes;
        notes.start();
        notes.foe("ONIX");
        notes.move("VINE WHIP");
        notes.foe_down();
        notes.own("IVYSAUR");
        notes.own("");
        same(fight_recap(notes.finish(End::WON, false, "Brock")), "We beat Brock in 1 move! Onix went down. Most used move: Vine Whip.");
    }
    //  A trainer on the way: his name from the game's text, or none.
    {
        FightNotes notes;
        notes.start();
        notes.foe("KOFFING");
        notes.foe_down();
        notes.foe("KOFFING");
        notes.foe_down();
        notes.foe("WEEZING");
        notes.foe_down();
        same(fight_recap(notes.finish(End::WON, false, "Trainer 4 on Route3")), "We beat a trainer on Route 3! 2 Koffing and Weezing went down.");
        notes.beaten("player defeated lass jan", "defeated ");
        check(notes.finish(End::WON, false, "").who.empty(), "a name that is still printing");
        notes.beaten("player defeated lass jan1ce!", "defeated ");
        check(notes.finish(End::WON, false, "").who.empty(), "a name that was read wrong");
        notes.beaten("player defeated\nlass janice!", "defeated");
        const Fight fight = notes.finish(End::WON, false, "To the cave (going up)");
        check(fight.who == "Lass Janice" && !fight.big && !fight.worth_telling(), "a trainer's name: " + fight.who);
        notes.beaten("player defeated rival gary!", "defeated ");
        check(notes.finish(End::WON, false, "x").who == "the rival", "the rival, not the name he was given");
    }
    //  The labels of the stories.
    {
        FightNotes notes;
        notes.start();
        same(fight_recap(notes.finish(End::WON, false, "Rival (S.S. Anne)")), "We beat the rival on the S.S. Anne!");
        same(fight_recap(notes.finish(End::LOST, false, "Champion (rival)")), "The Champion beat us.");
        same(fight_recap(notes.finish(End::WON, false, "Giovanni (Silph Co.)")), "We beat Giovanni at Silph Co.!");
        same(fight_recap(notes.finish(End::WON, false, "MAY (Route 103)")), "We beat May on Route 103!");
        check(!notes.finish(End::WON, false, "Maylene").big, "a name that only begins like a big one");
        check(fight_recap(notes.finish(End::NONE, false, "Brock")).empty(), "no fight: nothing");
    }
    //  Wild ones.
    {
        FightNotes notes;
        notes.start();
        notes.foe("ZAPDOS");
        Fight fight = notes.finish(End::CAUGHT, true, "Zapdos");
        fight.caught = "Zapdos";
        fight.balls = 14;
        check(fight.worth_telling(), "a legendary Pokemon is worth telling");
        same(fight_recap(fight), "We caught Zapdos with 14 balls!");
        notes.start();
        notes.foe("PIDGEY");
        notes.move("TACKLE");
        fight = notes.finish(End::WON, true, "Route 1");
        check(!fight.worth_telling(), "a wild Pidgey is not");
        same(fight_recap(fight), "We beat a wild Pidgey in 1 move! Most used move: Tackle.");
    }
    //  A long one.
    {
        FightNotes notes;
        notes.start();
        for (const char* name : {"DEWGONG", "CLOYSTER", "SLOWBRO", "JYNX", "LAPRAS", "PIDGEOTTO"}){
            notes.foe(name);
            notes.move("THUNDERBOLT");
            notes.foe_down();
            notes.own("ZAPDOS");
        }
        notes.own("VENUSAUR");
        Fight fight = notes.finish(End::WON, false, "Lorelei");
        fight.own_down = 3;
        fight.heals = 4;
        fight.x_items = 2;
        fight.hp = 0.08;
        const std::string text = fight_recap(fight);
        check(text.size() <= 200, "never too long: " + text);
        check(text.find("Dewgong, Cloyster, Slowbro and 3 more went down.") != std::string::npos, "many foes: " + text);
        check(text.find("Zapdos and Venusaur did the work, 8% HP left.") != std::string::npos, "who did most comes first: " + text);
    }
    return failures;
}


}
}
}
