/*  Game Boy Story Generator: Gold, Silver, Crystal: Pokemon, items, learning, evolving
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/pokemon/ and engine/items/items.asm.
 *
 */

#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const int EGG = 0xfd;
const int BASE_HAPPINESS = 70;

}


//
//  Numbers of a Pokemon
//

int Game::able_members() const{
    int ret = 0;
    for (int c = 0; c < team_size(); c++){
        ret += able(c) ? 1 : 0;
    }
    return ret;
}

int Game::experience_for(int species_number, int level) const{
    //  data/growth_rates.asm: a / b * n^3 + c * n^2 + d * n - e
    static const int RATES[6][5] = {{1, 1, 0, 0, 0}, {3, 4, 10, 0, 30}, {3, 4, 20, 0, 70}, {6, 5, -15, 100, 140}, {4, 5, 0, 0, 0}, {5, 4, 0, 0, 0}};
    const int* const rate = RATES[std::clamp(species(species_number).growth, 0, 5)];
    if (level <= 1){
        return 0;
    }
    return std::max(0, rate[0] * level * level * level / rate[1] + rate[2] * level * level + rate[3] * level - rate[4]);
}
int Game::level_for(int species_number, int experience) const{
    int level = 1;
    while (level < 100 && experience_for(species_number, level + 1) <= experience){
        level++;
    }
    return level;
}

int Game::stat(int species_number, int which, int dvs, int stat_exp, int level) const{
    //  Attack, defense, speed, special from the highest bits down; the HP take
    //  the lowest bit of each.
    const int attack = dvs >> 12 & 15, defense = dvs >> 8 & 15, speed_dv = dvs >> 4 & 15, special = dvs & 15;
    const int own[6] = {(attack & 1) << 3 | (defense & 1) << 2 | (speed_dv & 1) << 1 | (special & 1), attack, defense, speed_dv, special, special};
    int root = 0;
    while (root < 255 && root * root < stat_exp){
        root++;
    }
    const int base = (species(species_number).base[which] + own[which]) * 2 + root / 4;
    return std::min(999, base * level / 100 + (which == 0 ? level + 10 : 5));
}
void Game::write_stats(int place, bool keep_damage){
    const int species_number = get(place);
    const int dvs = big(place + Mon::DVS, 2);
    const int level = get(place + Mon::LEVEL);
    const int before = big(place + Mon::MAX_HP, 2);
    for (int which = 0; which < 6; which++){
        //  (Both special stats grow with the same experience.)
        const int stat_exp = big(place + Mon::STAT_EXP + 2 * std::min(which, 4), 2);
        set_big(place + Mon::MAX_HP + 2 * which, 2, stat(species_number, which, dvs, stat_exp, level));
    }
    const int now = big(place + Mon::MAX_HP, 2);
    if (keep_damage){
        set_big(place + Mon::HP, 2, std::clamp(big(place + Mon::HP, 2) + now - before, 0, now));
    }else{
        set_big(place + Mon::HP, 2, now);
    }
}

void Game::level_moves(int place, int species_number, int level){
    for (const auto& [at, number_of] : species(species_number).learns){
        if (at > level){
            break;
        }
        bool known = false;
        for (int c = 0; c < 4; c++){
            known = known || get(place + Mon::MOVES + c) == number_of;
        }
        if (known){
            continue;
        }
        int slot = 0;
        while (slot < 4 && get(place + Mon::MOVES + slot) != 0){
            slot++;
        }
        if (slot == 4){
            for (int c = 0; c < 3; c++){
                set(place + Mon::MOVES + c, get(place + Mon::MOVES + c + 1));
                set(place + Mon::PP + c, get(place + Mon::PP + c + 1));
            }
            slot = 3;
        }
        set(place + Mon::MOVES + slot, number_of);
        set(place + Mon::PP + slot, move(number_of).pp);
    }
}
void Game::make_mon(int place, int species_number, int level, int dvs, int item){
    for (int c = 0; c < Mon::LENGTH; c++){
        set(place + c, 0);
    }
    set(place + Mon::SPECIES, species_number);
    set(place + Mon::ITEM, item);
    set16(place + Mon::ID, get16(m_at.wPlayerID));
    set_big(place + Mon::EXP, 3, experience_for(species_number, level));
    set_big(place + Mon::DVS, 2, dvs);
    set(place + Mon::HAPPINESS, BASE_HAPPINESS);
    set(place + Mon::LEVEL, level);
    level_moves(place, species_number, level);
    write_stats(place, false);
}

int Game::add_to_team(int species_number, int level, int item, const std::string& name, int dvs){
    const int member = team_size();
    if (member >= 6 || species_number <= 0 || species_number > 251){
        return -1;
    }
    make_mon(mon(member), species_number, level, dvs >= 0 ? dvs : random(0x10000), item);
    set(m_at.wPartyCount, member + 1);
    set(m_at.wPartySpecies + member, species_number);
    set(m_at.wPartySpecies + member + 1, 0xff);
    set_word(m_at.wPartyMonOTs + 11 * member, player_name(), 11);
    set_word(nickname_place(member), name.empty() ? species(species_number).name : name, 11);
    if (name != "EGG"){
        see(species_number, true);
    }
    tell("gets " + species(species_number).name + " L" + std::to_string(level));
    return member;
}

//  Into the box that is open: the new one lies in front.
bool Game::send_to_box(int place, const std::string& name){
    const int count = sram(m_at.sBoxCount);
    const int most = 20;
    if (count >= most){
        return false;
    }
    const int names = text().address("sBoxMonNicknames");
    const int owners = text().address("sBoxMonOTs");
    const auto shift = [&](int from, int length){
        for (int c = (count + 1) * length - 1; c >= length; c--){
            set_sram(from + c, sram(from + c - length));
        }
    };
    shift(m_at.sBoxSpecies, 1);
    shift(m_at.sBoxMons, Mon::BOX_LENGTH);
    shift(owners, 11);
    shift(names, 11);
    set_sram(m_at.sBoxCount, count + 1);
    set_sram(m_at.sBoxSpecies, get(place));
    set_sram(m_at.sBoxSpecies + count + 1, 0xff);
    for (int c = 0; c < Mon::BOX_LENGTH; c++){
        set_sram(m_at.sBoxMons + c, get(place + c));
    }
    const std::vector<uint8_t> written = m_data->encode(name);
    for (int c = 0; c < 11; c++){
        set_sram(owners + c, get(m_at.wPlayerName + c));
        set_sram(names + c, c < (int)written.size() ? written[(size_t)c] : 0x50);
    }
    tell(name + " goes to the box");
    return true;
}
void Game::remove_member(int member){
    const int count = team_size();
    for (int c = member; c + 1 < count; c++){
        set(m_at.wPartySpecies + c, get(m_at.wPartySpecies + c + 1));
        for (int k = 0; k < Mon::LENGTH; k++){
            set(mon(c) + k, get(mon(c + 1) + k));
        }
        for (int k = 0; k < 11; k++){
            set(m_at.wPartyMonOTs + 11 * c + k, get(m_at.wPartyMonOTs + 11 * (c + 1) + k));
            set(nickname_place(c) + k, get(nickname_place(c + 1) + k));
        }
    }
    set(m_at.wPartyCount, count - 1);
    set(m_at.wPartySpecies + count - 1, 0xff);
}

int Game::full_pp(int place, int slot) const{
    const int known = get(place + Mon::MOVES + slot);
    if (known == 0){
        return 0;
    }
    const int ups = get(place + Mon::PP + slot) >> 6;
    return move(known).pp + ups * std::min(7, move(known).pp / 5);
}
void Game::restore(int member){
    if (is_egg(member)){
        return;
    }
    const int place = mon(member);
    set(place + Mon::STATUS, 0);
    set(place + Mon::STATUS + 1, 0);
    set_big(place + Mon::HP, 2, big(place + Mon::MAX_HP, 2));
    for (int c = 0; c < 4; c++){
        set(place + Mon::PP + c, (get(place + Mon::PP + c) & 0xc0) | full_pp(place, c));
    }
}
void Game::restore_all(){
    for (int c = 0; c < team_size(); c++){
        restore(c);
    }
}
void Game::see(int species_number, bool has){
    const int byte = (species_number - 1) / 8;
    const int bit = 1 << (species_number - 1) % 8;
    set(m_at.wPokedexSeen + byte, get(m_at.wPokedexSeen + byte) | bit);
    if (has){
        set(m_at.wPokedexCaught + byte, get(m_at.wPokedexCaught + byte) | bit);
    }
}
bool Game::caught(int species_number) const{
    return (get(m_at.wPokedexCaught + (species_number - 1) / 8) >> (species_number - 1) % 8 & 1) != 0;
}

void Game::add_happiness(int member, int change){
    if (member < 0 || member >= team_size() || is_egg(member) || change <= 0){
        return;
    }
    static const std::string TABLE = "HappinessChanges";
    int row = 0;
    for (int c = text().find(TABLE); c >= 0 && c < text().size(); c++){
        if (text().line(c).word == "db" && ++row == change){
            const std::vector<std::string> arguments = text().arguments(c);
            const int place = mon(member) + Mon::HAPPINESS;
            const int now = get(place);
            const int by = (int)value(arguments[now < 100 ? 0 : now < 200 ? 1 : 2]);
            set(place, std::clamp(now + by, 0, 255));
            return;
        }
    }
}
int Game::gender_of(int species_number, int dvs) const{
    const int ratio = species(species_number).gender;
    const int own = (dvs >> 12 & 15) << 4 | (dvs >> 4 & 15);
    return ratio == 255 ? 2 : ratio == 0 ? 0 : ratio == 254 ? 1 : ratio < own ? 0 : 1;
}


//
//  Items
//

int Game::pocket_of(int item) const{
    const int pocket = m_data->items[(size_t)item].pocket;
    return pocket == number("KEY_ITEM") ? m_at.wNumKeyItems : pocket == number("BALL") ? m_at.wNumBalls : pocket == number("TM_HM") ? m_at.wTMsHMs : m_at.wNumItems;
}
int Game::item_count(int item) const{
    if (item <= 0 || item > 255){
        return 0;
    }
    const int list = pocket_of(item);
    if (list == m_at.wTMsHMs){
        const auto& machines = m_data->machine_items;
        const auto found = std::find(machines.begin(), machines.end(), item);
        return found == machines.end() ? 0 : get(list + (int)(found - machines.begin()));
    }
    const int width = list == m_at.wNumKeyItems ? 1 : 2;
    int count = 0;
    for (int c = 0; c < get(list) && c < 50; c++){
        if (get(list + 1 + c * width) == item){
            count += width == 1 ? 1 : get(list + 2 + c * width);
        }
    }
    return count;
}
bool Game::add_item(int item, int count){
    if (item <= 0 || item > 255 || count <= 0){
        return count == 0;
    }
    const int list = pocket_of(item);
    if (list == m_at.wTMsHMs){
        const auto& machines = m_data->machine_items;
        const auto found = std::find(machines.begin(), machines.end(), item);
        if (found == machines.end()){
            return false;
        }
        const int place = list + (int)(found - machines.begin());
        if (get(place) + count > 99){
            return false;
        }
        set(place, get(place) + count);
        return true;
    }
    const int entries = get(list);
    if (list == m_at.wNumKeyItems){
        if (entries >= number("MAX_KEY_ITEMS")){
            return false;
        }
        set(list + 1 + entries, item);
        set(list + 2 + entries, 0xff);
        set(list, entries + 1);
        return true;
    }
    const int most = list == m_at.wNumBalls ? number("MAX_BALLS") : number("MAX_ITEMS");
    int room = (most - entries) * 99;
    for (int c = 0; c < entries; c++){
        room += get(list + 1 + 2 * c) == item ? 99 - get(list + 2 + 2 * c) : 0;
    }
    if (room < count){
        return false;
    }
    for (int c = 0; c < most && count > 0; c++){
        if (c >= get(list)){
            set(list + 1 + 2 * c, item);
            set(list + 2 + 2 * c, 0);
            set(list + 3 + 2 * c, 0xff);
            set(list, c + 1);
        }
        if (get(list + 1 + 2 * c) == item){
            const int more = std::min(count, 99 - get(list + 2 + 2 * c));
            set(list + 2 + 2 * c, get(list + 2 + 2 * c) + more);
            count -= more;
        }
    }
    return true;
}
bool Game::take_item(int item, int count){
    if (item_count(item) < count || count <= 0){
        return count == 0;
    }
    const int list = pocket_of(item);
    if (list == m_at.wTMsHMs){
        const auto& machines = m_data->machine_items;
        const int place = list + (int)(std::find(machines.begin(), machines.end(), item) - machines.begin());
        set(place, get(place) - count);
        return true;
    }
    const int width = list == m_at.wNumKeyItems ? 1 : 2;
    for (int c = 0; c < get(list) && count > 0;){
        const int place = list + 1 + c * width;
        if (get(place) != item){
            c++;
            continue;
        }
        const int less = width == 1 ? 1 : std::min(count, get(place + 1));
        count -= less;
        if (width == 2 && get(place + 1) > less){
            set(place + 1, get(place + 1) - less);
            break;
        }
        for (int k = place; k < list + 1 + get(list) * width; k++){
            set(k, get(k + width));
        }
        set(list, get(list) - 1);
        set(list + 1 + get(list) * width, 0xff);
    }
    return true;
}
int Game::machine_move(int item) const{
    const auto& machines = m_data->machine_items;
    const auto found = std::find(machines.begin(), machines.end(), item);
    return found == machines.end() ? 0 : m_data->machine_moves[(size_t)(found - machines.begin())];
}
bool Game::can_learn(int species_number, int number_of) const{
    const std::vector<int>& machines = species(species_number).machines;
    return std::find(machines.begin(), machines.end(), number_of) != machines.end();
}


//
//  Learning
//

Task<bool> Game::learn_move(int member, int new_move){
    const int place = mon(member);
    const int name_at = text().address("wMonOrItemNameBuffer");
    set_word(name_at, nickname(member), 11);
    set_word(m_at.wStringBuffer2, move(new_move).name, 13);
    int slot = 0;
    while (slot < 4 && get(place + Mon::MOVES + slot) != 0){
        slot++;
    }
    while (slot == 4){
        co_await print_label("AskForgetMoveText");
        bool stops = !co_await yes_no();
        while (!stops){
            co_await print_label("MoveAskForgetText");
            const Cells below = m_cells;
            box(5, 2, 18, 11);
            Cursor cursor;
            cursor.x = 6;
            cursor.y = 4;
            cursor.rows = 4;
            cursor.flags = MENU_WRAP;
            for (int c = 0; c < 4; c++){
                write(7, 4 + 2 * c, move(get(place + Mon::MOVES + c)).name);
            }
            const int button = co_await choose(cursor);
            m_cells = below;
            m_dirty = true;
            if (button != A){
                stops = true;
                break;
            }
            const int old = get(place + Mon::MOVES + cursor.row - 1);
            if (is_hm_move(old)){
                co_await print_label("MoveCantForgetHMText");
                continue;
            }
            set_word(m_at.wStringBuffer1, move(old).name, 13);
            co_await print(words_of("Text_MoveForgetCount") + words_of("_MoveForgotText"));
            slot = cursor.row - 1;
            break;
        }
        if (stops){
            co_await print_label("StopLearningMoveText");
            if (co_await yes_no()){
                co_await print_label("DidNotLearnMoveText");
                tell(nickname(member) + " does not learn " + move(new_move).name);
                co_return false;
            }
        }
    }
    set(place + Mon::MOVES + slot, new_move);
    set(place + Mon::PP + slot, move(new_move).pp);
    tell(nickname(member) + " learns " + move(new_move).name);
    if (get(m_at.wBattleMode) != 0 && get(m_at.wCurBattleMon) == member){
        for (int c = 0; c < 4; c++){
            set(m_at.wBattleMon + 2 + c, get(place + Mon::MOVES + c));
            set(m_at.wBattleMon + 8 + c, get(place + Mon::PP + c));
        }
    }
    co_await print_label("LearnedMoveText");
    co_return true;
}
bool Game::is_hm_move(int number_of) const{
    const int count = (int)m_data->machine_moves.size();
    for (int c = 50; c < 57 && c < count; c++){
        if (m_data->machine_moves[(size_t)c] == number_of){
            return true;
        }
    }
    return false;
}
Task<void> Game::learn_by_level(int member, int species_number, int level){
    const std::vector<std::pair<int, int>> learns = species(species_number).learns;
    for (const auto& [at, number_of] : learns){
        if (at != level){
            continue;
        }
        bool known = false;
        for (int c = 0; c < 4; c++){
            known = known || get(mon(member) + Mon::MOVES + c) == number_of;
        }
        if (!known){
            (void)co_await learn_move(member, number_of);
        }
    }
}


//
//  Evolving, hatching
//

int Game::evolution_of(int member, int item, bool trade) const{
    const int place = mon(member);
    if (is_egg(member)){
        return 0;
    }
    const bool everstone = get(place + Mon::ITEM) == number("EVERSTONE");
    for (const Species::Evolution& way : species(get(place)).evolutions){
        if (way.method == number("EVOLVE_ITEM")){
            if (item != 0 && way.value == item){
                return way.species;
            }
            continue;
        }
        if (item != 0 || everstone){
            continue;
        }
        const int level = get(place + Mon::LEVEL);
        if (way.method == number("EVOLVE_LEVEL") && level >= way.value){
            return way.species;
        }
        if (way.method == number("EVOLVE_HAPPINESS") && get(place + Mon::HAPPINESS) >= 220){
            if (way.value == number("TR_ANYTIME") || (way.value == number("TR_NITE")) == (time_of_day() == 2)){
                return way.species;
            }
        }
        if (way.method == number("EVOLVE_STAT") && level >= way.value){
            const int attack = big(place + Mon::STATS, 2);
            const int defense = big(place + Mon::STATS + 2, 2);
            if (way.more == number(attack == defense ? "ATK_EQ_DEF" : attack < defense ? "ATK_LT_DEF" : "ATK_GT_DEF")){
                return way.species;
            }
        }
        if (way.method == number("EVOLVE_TRADE") && trade){
            return way.species;
        }
    }
    return 0;
}
Task<bool> Game::evolve(int member, int item){
    const int into = evolution_of(member, item, false);
    if (into == 0){
        co_return false;
    }
    const int place = mon(member);
    const int old = get(place);
    set_word(m_at.wStringBuffer2, nickname(member), 11);
    window_on();
    clear_screen();
    co_await print_label("EvolvingText");
    co_await Frames{50};
    clear_area(0, 0, 20, 12);
    co_await Frames{85};
    //  Pictures that change, faster each time. A held B stops it, unless a stone
    //  was used.
    for (int flash = 1, between = 14; between > 0; flash++, between -= 2){
        for (int c = 0; c < between; c++){
            co_await one_frame();
            poll();
            if ((m_kept.down & B) != 0 && item == 0){
                co_await Frames{60};
                co_await print_label("StoppedEvolvingText");
                clear_screen();
                tell(nickname(member) + " does not evolve: B");
                co_return true;
            }
        }
        co_await Frames{8 * flash};
    }
    co_await Frames{100};
    set_word(m_at.wStringBuffer1, species(into).name, 11);
    co_await print(words_of("CongratulationsYourPokemonText") + words_of("EvolvedIntoText"));
    co_await Frames{100};
    tell(nickname(member) + " evolves into " + species(into).name);
    set(place, into);
    set(m_at.wPartySpecies + member, into);
    if (nickname(member) == species(old).name){
        set_word(nickname_place(member), species(into).name, 11);
    }
    write_stats(place, true);
    see(into, true);
    co_await learn_by_level(member, into, get(place + Mon::LEVEL));
    clear_screen();
    co_return true;
}

Task<bool> Game::wants_a_name(std::string name){
    clear_area(0, 0, 20, 12);
    set_word(text().address("wMonOrItemNameBuffer"), name, 11);
    set_word(m_at.wStringBuffer1, name, 11);
    co_await print_label("_AskGiveNicknameText");
    co_return co_await yes_no();
}
Task<void> Game::name_new(int place, std::string name){
    const std::string given = co_await naming_screen(name, 10);
    set_word(place, given.empty() ? name : given, 11);
}
Task<void> Game::hatch(){
    for (int member = 0; member < team_size(); member++){
        if (!is_egg(member) || get(mon(member) + Mon::HAPPINESS) != 0){
            continue;
        }
        const int place = mon(member);
        const int kind = get(place);
        set(place + Mon::HAPPINESS, 0x78);
        set(m_at.wPartySpecies + member, kind);
        see(kind, true);
        if (kind == number("TOGEPI")){
            set_event(number("EVENT_TOGEPI_HATCHED"), true);
        }
        set(place + Mon::STATUS, 0);
        write_stats(place, false);
        set_word(m_at.wStringBuffer1, species(kind).name, 11);
        set_word(nickname_place(member), species(kind).name, 11);
        open_text();
        co_await print("Huh?\f");
        clear_screen();
        co_await Frames{400};
        text_box();
        co_await print(words_of("_BreedEggHatchText"));
        co_await print(words_of("_BreedAskNicknameText"));
        if (co_await yes_no()){
            co_await name_new(nickname_place(member), species(kind).name);
        }
        tell(species(kind).name + " hatches");
    }
    close_text();
}

//  "givepoke": 0 in the team, 1 in the box, 2 nowhere.
Task<void> Game::give_pokemon_script(int species_number, int level, int item, std::string name){
    const int member = add_to_team(species_number, level, item, name);
    const int temporary = m_at.wOTPartyMons;
    int where = 0;
    std::string given = name.empty() ? species(species_number).name : name;
    if (member < 0){
        make_mon(temporary, species_number, level, random(0x10000), item);
        if (sram(m_at.sBoxCount) >= 20){
            set(m_at.wScriptVar, 2);
            co_return;
        }
        see(species_number, true);
        where = 1;
    }
    const bool named = m_text_open;
    if (name.empty()){
        set_word(m_at.wStringBuffer1, given, 11);
        co_await print_label("_CaughtAskNicknameText");
        if (co_await yes_no()){
            const std::string typed = co_await naming_screen(given, 10);
            given = typed.empty() ? given : typed;
        }
        if (member >= 0){
            set_word(nickname_place(member), given, 11);
        }
    }
    if (member < 0){
        set_word(text().address("wMonOrItemNameBuffer"), given, 11);
        (void)send_to_box(temporary, given);
        co_await print_label("WasSentToBillsPCText");
    }
    if (!named && m_text_open){
        close_text();
    }
    set(m_at.wScriptVar, where);
}


}
}
