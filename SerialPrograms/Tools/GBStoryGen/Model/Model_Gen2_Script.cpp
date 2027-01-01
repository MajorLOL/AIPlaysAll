/*  Game Boy Story Generator: Gold, Silver, Crystal: the scripts of the maps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Runs the script commands of the disassembly line by line. What each does:
 *  macros/scripts/events.asm and engine/overworld/scripting.asm.
 *
 */

#include <algorithm>
#include <map>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


//
//  Small helpers
//

int Game::object_number(const std::string& name) const{
    if (name == "PLAYER"){
        return 0;
    }
    if (name == "LAST_TALKED"){
        return get(m_at.hLastTalked);
    }
    //  The people of a map are counted from 2 in its constants.
    const auto own = map().own_names.find(name);
    return (own != map().own_names.end() ? own->second : (int)value(name)) - 1;
}
int Game::way_to(int from, int to) const{
    const int x = body(to, Body::X) - body(from, Body::X);
    const int y = body(to, Body::Y) - body(from, Body::Y);
    if (x == 0 && y == 0){
        return -1;
    }
    if (std::abs(y) < std::abs(x)){
        return x < 0 ? LEFT : RIGHT;
    }
    return y < 0 ? UP : DOWN;
}
void Game::turn(int object, int way){
    const int number_here = body_of(object);
    if (number_here >= 0 && way >= 0){
        face(number_here, way);
    }
}
void Game::appear(int object, bool there){
    if (object < 1 || object > 15){
        return;
    }
    if (there){
        set(m_at.wObjectMasks + object, 0);
        add_body(object);
    }else{
        const int number_here = body_of(object);
        if (number_here > 0){
            delete_body(number_here);
        }
        set(m_at.wObjectMasks + object, 0xff);
    }
    const int flag = get16(m_at.wMapObjects + object * Listed::LENGTH + Listed::FLAG);
    if (flag != 0xffff){
        set_event(flag, !there);
    }
}

void Game::set_buffer(int number_of, const std::string& words){
    const int places[3] = {m_at.wStringBuffer3, m_at.wStringBuffer4, m_at.wStringBuffer5};
    set_word(places[std::clamp(number_of, 0, 2)], words, 19);
}
int Game::item_of(const std::string& name) const{
    return text().knows(name) ? (int)value(name) : 0;
}
int Game::compare(int64_t have, int64_t want) const{
    return have > want ? 0 : have == want ? 1 : 2;      //  HAVE_MORE, HAVE_AMOUNT, HAVE_LESS
}
int Game::phone_entry(int contact) const{
    for (int c = 0; c < number("CONTACT_LIST_SIZE"); c++){
        if (get(m_at.wPhoneList + c) == contact){
            return m_at.wPhoneList + c;
        }
    }
    return 0;
}
void Game::name_item(int item){
    set(m_at.wCurItem, item);
    set_word(m_at.wStringBuffer1, item > 0 && item < 256 ? item_name(item) : "", 13);
}
bool Game::receive_item(int item, int count){
    set(m_at.wCurItem, item);
    const bool got = add_item(item, count);
    tell(std::string(got ? "gets " : "has no room for ") + item_name(item) + (count > 1 ? " *" + std::to_string(count) : ""));
    return got;
}

int Game::variable(const std::string& name, int* place){
    const auto bits = [&](int from, int bytes){
        int ret = 0;
        for (int c = 0; c < bytes; c++){
            for (int bit = 0; bit < 8; bit++){
                ret += get(from + c) >> bit & 1;
            }
        }
        return ret;
    };
    static const std::map<std::string, std::string> ADDRESSES = {
        {"VAR_STRINGBUFFER2", "wStringBuffer2"}, {"VAR_PARTYCOUNT", "wPartyCount"}, {"VAR_BATTLETYPE", "wBattleType"}, {"VAR_TIMEOFDAY", "wTimeOfDay"},
        {"VAR_MOVEMENT", "wPlayerState"}, {"VAR_HOUR", "hHours"}, {"VAR_MAPGROUP", "wMapGroup"}, {"VAR_MAPNUMBER", "wMapNumber"},
        {"VAR_ENVIRONMENT", "wEnvironment"}, {"VAR_CONTESTMINUTES", "wBugContestMinsRemaining"}, {"VAR_XCOORD", "wXCoord"}, {"VAR_YCOORD", "wYCoord"},
        {"VAR_SPECIALPHONECALL", "wSpecialPhoneCallID"}, {"VAR_BT_WIN_STREAK", "wNrOfBeatenBattleTowerTrainers"}, {"VAR_KURT_APRICORNS", "wKurtApricornQuantity"},
        {"VAR_CALLERID", "wCurCaller"}, {"VAR_BLUECARDBALANCE", "wBlueCardBalance"}, {"VAR_BUENASPASSWORD", "wBuenasPassword"}, {"VAR_KENJI_BREAK", "wKenjiBreakTimer"},
    };
    if (const auto found = ADDRESSES.find(name); found != ADDRESSES.end()){
        const int at = text().address(found->second);
        if (place != nullptr){
            *place = at;
        }
        return at == 0 ? 0 : get(at);
    }
    if (name == "VAR_BATTLERESULT"){
        return get(m_at.wBattleResult) & 0x3f;
    }
    if (name == "VAR_DEXCAUGHT"){
        return bits(m_at.wPokedexCaught, 32);
    }
    if (name == "VAR_DEXSEEN"){
        return bits(m_at.wPokedexSeen, 32);
    }
    if (name == "VAR_BADGES"){
        return bits(m_at.wJohtoBadges, 1) + bits(m_at.wKantoBadges, 1);
    }
    if (name == "VAR_FACING"){
        return facing();
    }
    if (name == "VAR_WEEKDAY"){
        return get(m_at.wCurDay) % 7;
    }
    if (name == "VAR_UNOWNCOUNT"){
        int count = 0;
        const int from = text().address("wUnownDex");
        while (count < 26 && get(from + count) != 0){
            count++;
        }
        return count;
    }
    if (name == "VAR_BOXSPACE"){
        return 20 - sram(m_at.sBoxCount);
    }
    note("variable " + name);
    return 0;
}

//
//  Commands
//

const std::set<std::string_view>& Game::simple_commands(){
    static const std::set<std::string_view> COMMANDS = {
        "scall", "farscall", "memcall", "sjump", "farsjump", "memjump", "stopandsjump", "ifequal", "ifnotequal", "iffalse", "iftrue", "ifgreater", "ifless",
        "jumpstd", "callstd", "checkmapscene", "setmapscene", "checkscene", "setscene", "setval", "addval", "random", "checkver", "readmem",
        "writemem", "loadmem", "readvar", "writevar", "loadvar", "giveitem", "takeitem", "checkitem", "givemoney", "takemoney", "checkmoney",
        "givecoins", "takecoins", "checkcoins", "addcellnum", "delcellnum", "checkcellnum", "checktime", "checkpoke", "checkevent", "clearevent",
        "setevent", "checkflag", "clearflag", "setflag", "wildon", "wildoff", "xycompare", "warpmod", "blackoutmod", "getmoney", "getcoins", "getnum",
        "getmonname", "getitemname", "getcurlandmarkname", "getlandmarkname", "gettrainername", "gettrainerclassname", "getstring", "writeunusedbyte",
        "closewindow", "closepokepic", "randomwildmon", "loadtemptrainer", "loadwildmon", "loadtrainer", "trainerflagaction", "winlosstext",
        "checkjustbattled", "setlasttalked", "faceplayer", "faceobject", "variablesprite", "disappear", "appear", "follow", "stopfollow", "moveobject",
        "writeobjectxy", "loademote", "turnobject", "changeblock", "writecmdqueue", "delcmdqueue", "playmusic", "encountermusic",
        "musicfadeout", "playmapmusic", "dontrestartmapmusic", "cry", "playsound", "warpsound", "autoinput", "sdefer", "warpcheck", "specialphonecall",
        "checkphonecall", "describedecoration", "swarm", "checksave", "loadpikachudata", "enableevents",
    };
    return COMMANDS;
}
const std::set<std::string_view>& Game::slow_commands(){
    static const std::set<std::string_view> COMMANDS = {
        "end", "endcallback", "endall", "reloadend", "scripttalkafter", "endifjustbattled", "callasm", "special", "memcallasm", "opentext", "reanchormap",
        "closetext", "farwritetext", "writetext", "repeattext", "yesorno", "loadmenu", "verticalmenu", "_2dmenu", "jumptextfaceplayer", "farjumptext",
        "jumptext", "waitbutton", "promptbutton", "pokepic", "startbattle", "reloadmapafterbattle", "reloadmap", "catchtutorial", "trainertext",
        "applymovement", "applymovementlasttalked", "showemote", "earthquake", "refreshmap", "waitsfx", "specialsound", "newloadmap", "pause",
        "deactivatefacing", "wait", "warp", "warpfacing", "pokemart", "elevator", "trade", "askforphonenumber", "phonecall", "hangup", "fruittree",
        "verbosegiveitem", "verbosegiveitemvar", "halloffame", "credits", "itemnotify", "pocketisfull", "givepoke", "giveegg", "changemapblocks",
    };
    return COMMANDS;
}

Game::Simple Game::simple_command(int line, const std::string_view& word, const std::vector<std::string>& arguments, int& next){
    const auto number_at = [&](size_t which, int otherwise = 0){
        return which < arguments.size() && !arguments[which].empty() ? (int)value(arguments[which]) : otherwise;
    };
    const int variable_now = get(m_at.wScriptVar);
    const auto result = [&](int64_t to){ set(m_at.wScriptVar, to); };
    const auto jump = [&](const std::string& label){
        next = text().find_from(line, label);
        if (next < 0){
            note("label " + label + " in " + text().place(line));
            next = line + 1;
            return Simple::DONE;
        }
        return Simple::JUMP;
    };
    const auto jump_if = [&](bool yes, const std::string& label){ return yes ? jump(label) : Simple::DONE; };
    const auto money_place = [&](const std::string& account){ return account == "YOUR_MONEY" ? m_at.wMoney : m_at.wMomsMoney; };

    if (word == "sjump" || word == "farsjump" || word == "stopandsjump"){
        return jump(arguments[0]);
    }
    if (word == "scall" || word == "farscall"){
        const Simple found = jump(arguments[0]);
        return found == Simple::JUMP ? Simple::CALL : found;
    }
    if (word == "iftrue"){
        return jump_if(variable_now != 0, arguments[0]);
    }
    if (word == "iffalse"){
        return jump_if(variable_now == 0, arguments[0]);
    }
    if (word == "ifequal"){
        return jump_if(variable_now == (number_at(0) & 0xff), arguments[1]);
    }
    if (word == "ifnotequal"){
        return jump_if(variable_now != (number_at(0) & 0xff), arguments[1]);
    }
    if (word == "ifgreater"){
        return jump_if(variable_now > (number_at(0) & 0xff), arguments[1]);
    }
    if (word == "ifless"){
        return jump_if(variable_now < (number_at(0) & 0xff), arguments[1]);
    }
    if (word == "jumpstd" || word == "callstd"){
        next = text().find(arguments[0]);
        if (next < 0){
            next = text().find(arguments[0] + "StdScript");
        }
        if (next < 0){
            note("standard script " + arguments[0]);
            next = line + 1;
            return Simple::DONE;
        }
        return word == "jumpstd" ? Simple::JUMP : Simple::CALL;
    }
    if (word == "memcall"){
        next = arguments[0].rfind("wPhoneScriptBank", 0) == 0 ? m_phone_script : m_call_script;
        if (next < 0){
            next = line + 1;
            return Simple::DONE;
        }
        return Simple::CALL;
    }
    if (word == "memjump"){
        next = m_queued_script;
        m_queued_script = -1;
        if (next < 0){
            next = line + 1;
            return Simple::DONE;
        }
        return Simple::JUMP;
    }

    if (word == "checkevent"){
        result(event(number_at(0)) ? 1 : 0);
    }else if (word == "setevent" || word == "clearevent"){
        set_event(number_at(0), word == "setevent");
    }else if (word == "checkflag"){
        result(engine_flag(number_at(0)) ? 1 : 0);
    }else if (word == "setflag" || word == "clearflag"){
        set_engine_flag(number_at(0), word == "setflag");
    }else if (word == "checkscene"){
        const int scene = scene_of(m_kept.map);
        if (scene >= 0){
            result(scene);
        }
    }else if (word == "setscene"){
        const auto own = map().own_names.find(arguments[0]);
        set_scene(m_kept.map, own != map().own_names.end() ? own->second : number_at(0));
    }else if (word == "checkmapscene" || word == "setmapscene"){
        const int there = m_data->map_index(arguments[0]);
        if (there < 0){
            note("map " + arguments[0]);
        }else if (word == "checkmapscene"){
            result(std::max(0, scene_of(there)));
        }else{
            const std::map<std::string, int>& names = m_data->maps[(size_t)there].own_names;
            const auto own = names.find(arguments[1]);
            set_scene(there, own != names.end() ? own->second : number_at(1));
        }
    }else if (word == "setval"){
        result(number_at(0));
    }else if (word == "addval"){
        result(variable_now + number_at(0));
    }else if (word == "random"){
        result(random(number_at(0)));
    }else if (word == "checkver"){
        result(text().knows("GS_VERSION") ? value("GS_VERSION") : 2);
    }else if (word == "readmem"){
        result(get(number_at(0)));
    }else if (word == "writemem"){
        set(number_at(0), variable_now);
    }else if (word == "loadmem"){
        set(number_at(0), number_at(1));
    }else if (word == "readvar"){
        result(variable(arguments[0]));
    }else if (word == "writevar" || word == "loadvar"){
        int place = 0;
        (void)variable(arguments[0], &place);
        if (place == 0){
            note("variable to write: " + arguments[0]);
        }else{
            set(place, word == "writevar" ? variable_now : number_at(1));
        }
    }else if (word == "giveitem"){
        const int item = arguments[0] == "ITEM_FROM_MEM" ? variable_now : number_at(0);
        result(receive_item(item, number_at(1, 1)) ? 1 : 0);
    }else if (word == "takeitem"){
        set(m_at.wCurItem, number_at(0));
        result(take_item(number_at(0), number_at(1, 1)) ? 1 : 0);
    }else if (word == "checkitem"){
        set(m_at.wCurItem, number_at(0));
        result(item_count(number_at(0)) > 0 ? 1 : 0);
    }else if (word == "givemoney" || word == "takemoney"){
        const int place = money_place(arguments[0]);
        const int amount = number_at(1);
        set_big(place, 3, std::clamp(big(place, 3) + (word == "givemoney" ? amount : -amount), 0, 999999));
    }else if (word == "checkmoney"){
        result(compare(big(money_place(arguments[0]), 3), number_at(1)));
    }else if (word == "givecoins" || word == "takecoins"){
        set_big(m_at.wCoins, 2, std::clamp(big(m_at.wCoins, 2) + (word == "givecoins" ? number_at(0) : -number_at(0)), 0, 9999));
    }else if (word == "checkcoins"){
        result(compare(big(m_at.wCoins, 2), number_at(0)));
    }else if (word == "addcellnum"){
        const int free = phone_entry(0);
        const bool full = phone_entry(number_at(0)) != 0 || free == 0;
        if (!full){
            set(free, number_at(0));
        }
        result(full ? 1 : 0);
    }else if (word == "delcellnum" || word == "checkcellnum"){
        const int entry = phone_entry(number_at(0));
        result((entry != 0) == (word == "checkcellnum") ? 1 : 0);
        if (entry != 0 && word == "delcellnum"){
            set(entry, 0);
        }
    }else if (word == "checktime"){
        result((number_at(0) >> time_of_day() & 1) != 0 ? 1 : 0);
    }else if (word == "checkpoke"){
        bool there = false;
        for (int c = 0; c < team_size(); c++){
            there = there || species_of(c) == number_at(0);
        }
        result(there ? 1 : 0);
    }else if (word == "wildon" || word == "wildoff"){
        const int bit = 1 << number("STATUSFLAGS_NO_WILD_ENCOUNTERS_F");
        set(m_at.wStatusFlags, word == "wildoff" ? get(m_at.wStatusFlags) | bit : get(m_at.wStatusFlags) & ~bit);
    }else if (word == "warpmod" || word == "blackoutmod"){
        const int there = m_data->map_index(arguments[word == "warpmod" ? 1 : 0]);
        if (there < 0){
            note("map of " + std::string(text().line(line).rest));
        }else if (word == "warpmod"){
            set(m_at.wBackupWarpNumber, number_at(0));
            set(m_at.wBackupMapGroup, m_data->maps[(size_t)there].group);
            set(m_at.wBackupMapNumber, m_data->maps[(size_t)there].number);
        }else{
            set(m_at.wLastSpawnMapGroup, m_data->maps[(size_t)there].group);
            set(m_at.wLastSpawnMapNumber, m_data->maps[(size_t)there].number);
        }
    }else if (word == "getmoney"){
        set_buffer(number_at(0), std::to_string(big(money_place(arguments[1]), 3)));
    }else if (word == "getcoins"){
        set_buffer(number_at(0), std::to_string(big(m_at.wCoins, 2)));
    }else if (word == "getnum"){
        set_buffer(number_at(0), std::to_string(variable_now));
    }else if (word == "getmonname"){
        const int kind = number_at(1) == 0 ? variable_now : number_at(1);
        set_buffer(number_at(0), kind > 0 && kind <= 251 ? species(kind).name : "");
    }else if (word == "getitemname"){
        const int item = number_at(1) == 0 ? variable_now : number_at(1);
        set_buffer(number_at(0), item > 0 && item < 256 ? item_name(item) : "");
    }else if (word == "getcurlandmarkname" || word == "getlandmarkname"){
        const size_t place = (size_t)(word == "getlandmarkname" ? number_at(1) : map().landmark);
        std::string name = place < m_data->landmarks.size() ? m_data->landmarks[place] : "";
        for (size_t at = name.find("<BSP>"); at != std::string::npos; at = name.find("<BSP>")){
            name.replace(at, 5, " ");
        }
        set_buffer(number_at(0), name);
    }else if (word == "gettrainername" || word == "gettrainerclassname"){
        const size_t kind = (size_t)number_at(1);
        std::string name;
        if (kind < m_data->trainers.size()){
            const TrainerClass& one = m_data->trainers[kind];
            const size_t which = word == "gettrainername" ? (size_t)number_at(2) - 1 : 0;
            name = word == "gettrainerclassname" ? one.name : which < one.trainers.size() ? one.trainers[which].name : "";
        }
        set_buffer(number_at(0), filled(name));
    }else if (word == "getstring"){
        const int from = text().find_from(line, arguments[1]);
        std::string words = from >= 0 ? Asm::unquote(text().arguments(from)[0]) : "";
        words = words.substr(0, words.find('@'));
        set_buffer(number_at(0), filled(words));
    }else if (word == "closewindow" || word == "closepokepic"){
        if (!m_windows.empty()){
            m_cells = m_windows.back();
            m_windows.pop_back();
            m_dirty = true;
        }
    }else if (word == "randomwildmon"){
        m_scripted_battle = false;
        m_trainer_battle = false;
    }else if (word == "loadpikachudata"){
        set(m_at.wTempWildMonSpecies, number("PIKACHU"));
        set(m_at.wCurPartyLevel, 5);
    }else if (word == "loadwildmon"){
        m_scripted_battle = true;
        m_trainer_battle = false;
        set(m_at.wTempWildMonSpecies, number_at(0));
        set(m_at.wCurPartyLevel, number_at(1));
    }else if (word == "loadtrainer" || word == "loadtemptrainer"){
        m_scripted_battle = true;
        m_trainer_battle = true;
        const std::vector<std::string> own = word == "loadtemptrainer" && m_trainer_line >= 0 ? text().arguments(m_trainer_line) : arguments;
        if (own.size() >= 2){
            set(m_at.wOtherTrainerClass, value(own[0]));
            set(m_at.wOtherTrainerID, value(own[1]));
        }
        if (word == "loadtemptrainer" && own.size() >= 6){
            m_win_text = text().find_from(m_trainer_line, own[4]);
            m_loss_text = own[5] == "0" ? -1 : text().find_from(m_trainer_line, own[5]);
        }
    }else if (word == "winlosstext"){
        m_win_text = arguments[0] == "0" ? -1 : text().find_from(line, arguments[0]);
        m_loss_text = arguments[1] == "0" ? -1 : text().find_from(line, arguments[1]);
    }else if (word == "trainerflagaction"){
        const std::vector<std::string> own = m_trainer_line >= 0 ? text().arguments(m_trainer_line) : std::vector<std::string>();
        if (own.size() >= 3){
            const int flag = (int)value(own[2]);
            result(0);
            if (arguments[0] == "CHECK_FLAG"){
                result(event(flag) ? 1 : 0);
            }else{
                set_event(flag, arguments[0] == "SET_FLAG");
            }
        }
    }else if (word == "checkjustbattled"){
        result(get(text().address("wRunningTrainerBattleScript")) != 0 ? 1 : 0);
    }else if (word == "setlasttalked"){
        set(m_at.hLastTalked, object_number(arguments[0]));
    }else if (word == "faceplayer"){
        const int person = body_of(get(m_at.hLastTalked));
        if (person > 0){
            face(person, std::max(0, way_to(person, 0)));
        }
    }else if (word == "faceobject"){
        const int one = body_of(object_number(arguments[0]));
        const int other = body_of(object_number(arguments[1]));
        if (one >= 0 && other >= 0 && way_to(one, other) >= 0){
            face(one, way_to(one, other));
        }
    }else if (word == "turnobject"){
        turn(object_number(arguments[0]), number_at(1));
    }else if (word == "variablesprite"){
        set(m_at.wVariableSprites + number_at(0) - number("SPRITE_VARS"), number_at(1));
    }else if (word == "disappear" || word == "appear"){
        appear(object_number(arguments[0]), word == "appear");
    }else if (word == "follow"){
        follow(object_number(arguments[0]), object_number(arguments[1]));
    }else if (word == "stopfollow"){
        stop_follow();
    }else if (word == "moveobject"){
        const int object = object_number(arguments[0]);
        if (object > 0 && object < 16){
            listed(object, Listed::X) = (uint8_t)(number_at(1) + 4);
            listed(object, Listed::Y) = (uint8_t)(number_at(2) + 4);
        }
    }else if (word == "writeobjectxy"){
        const int object = object_number(arguments[0]);
        const int number_here = body_of(object);
        if (number_here >= 0){
            listed(object, Listed::X) = body(number_here, Body::X);
            listed(object, Listed::Y) = body(number_here, Body::Y);
        }
    }else if (word == "changeblock"){
        change_block(number_at(0), number_at(1), number_at(2));
    }else if (word == "writecmdqueue"){
        //  cmdqueue TYPE, table
        const int entry = text().find_from(line, arguments[0]);
        const std::vector<std::string> own = entry >= 0 ? text().arguments(entry) : std::vector<std::string>();
        if (own.size() >= 2 && own[0] == "CMDQUEUE_STONETABLE"){
            for (int32_t& place : m_kept.queue_line){
                if (place < 0){
                    place = text().find_from(entry, own[1]);
                    break;
                }
            }
        }else{
            note("command queue of " + text().place(line));
        }
    }else if (word == "delcmdqueue"){
        result(m_kept.queue_line[0] < 0 ? 1 : 0);
        m_kept.queue_line[0] = -1;
    }else if (word == "sdefer"){
        m_deferred = text().find_from(line, arguments[0]);
    }else if (word == "warpcheck"){
        const int warp = warp_here();
        if (warp > 0 && use_warp(warp)){
            set(m_at.wEnabledPlayerEvents, 0xff);
            m_warp_check = true;
        }
    }else if (word == "enableevents"){
        m_warp_check = true;
    }else if (word == "specialphonecall"){
        set(m_at.wSpecialPhoneCallID, number_at(0));
    }else if (word == "checkphonecall"){
        result(get(m_at.wSpecialPhoneCallID) != 0 ? 1 : 0);
    }else if (word == "checksave"){
        result(saved_game() ? 1 : 0);
    }else if (simple_commands().count(word) == 0){
        return Simple::NOT_ONE;
    }
    //  (The others are only seen or heard.)
    return Simple::DONE;
}


Task<void> Game::run_label(std::string label){
    const int line = text().find(label);
    if (line < 0){
        note("script " + label);
        co_return;
    }
    co_await run_script(line);
}

Task<void> Game::run_script(int start){
    std::vector<int> calls;
    int line = start;
    const int before = m_script_line;
    if (m_trace != nullptr){
        tell("script " + text().place(start));
    }
    while (line >= 0 && line < text().size()){
        const std::string_view word = text().line(line).word;
        if (word.empty()){
            line++;
            continue;
        }
        m_script_line = line;
        const std::vector<std::string> arguments = text().arguments(line);
        int next = line + 1;
        const Simple kind = simple_command(line, word, arguments, next);
        if (kind == Simple::CALL){
            calls.push_back(line + 1);
        }
        if (kind != Simple::NOT_ONE){
            line = next;
            continue;
        }
        const auto number_at = [&](size_t which, int otherwise = 0){
            return which < arguments.size() && !arguments[which].empty() ? (int)value(arguments[which]) : otherwise;
        };

        bool ends = false;
        if (word == "end" || word == "endcallback"){
            ends = true;
        }else if (word == "endall"){
            calls.clear();
            ends = true;
        }else if (word == "opentext"){
            open_text();
            co_await Frames{4};
        }else if (word == "reanchormap"){
            window_on();
            co_await Frames{4};
        }else if (word == "closetext"){
            co_await Frames{4};
            close_text();
        }else if (word == "refreshmap"){
            if (!m_text_open){
                m_cells.fill(-1);
                m_dirty = true;
            }
            co_await Frames{4};
        }else if (word == "writetext" || word == "farwritetext"){
            co_await print(words_of(text().find_from(line, arguments[0])));
        }else if (word == "repeattext"){
            co_await print(words_of(m_repeat_text));
        }else if (word == "jumptext" || word == "farjumptext" || word == "jumptextfaceplayer"){
            if (word == "jumptextfaceplayer"){
                const int person = body_of(get(m_at.hLastTalked));
                if (person > 0){
                    face(person, std::max(0, way_to(person, 0)));
                }
            }
            open_text();
            co_await print(words_of(text().find_from(line, arguments[0])));
            co_await wait_button(false);
            close_text();
            ends = true;
        }else if (word == "waitbutton"){
            co_await wait_button(false);
        }else if (word == "promptbutton"){
            co_await wait_button(true);
        }else if (word == "yesorno"){
            const bool yes = co_await yes_no();
            set(m_at.wScriptVar, yes ? 1 : 0);
        }else if (word == "loadmenu"){
            m_menu = menu_shape(text().find_from(line, arguments[0]));
            m_windows.push_back(m_cells);
        }else if (word == "verticalmenu" || word == "_2dmenu"){
            const int chosen = co_await script_menu(m_menu);
            set(m_at.wScriptVar, chosen);
        }else if (word == "pokepic"){
            m_windows.push_back(m_cells);
            box(6, 4, 14, 13);
            window_on();
            co_await Frames{10};
        }else if (word == "special"){
            if (!co_await run_special(arguments[0])){
                note("special " + arguments[0]);
            }
            if (m_kept.on_map == 0){
                co_return;
            }
        }else if (word == "callasm"){
            const std::string name = text().whole_label(line, arguments[0]);
            if (!co_await run_routine(name)){
                note("callasm " + name);
            }
        }else if (word == "memcallasm"){
            co_await one_frame();
        }else if (word == "applymovement" || word == "applymovementlasttalked"){
            const bool talked = word == "applymovementlasttalked";
            const std::string& label = arguments[talked ? 0 : 1];
            const int object = talked ? get(m_at.hLastTalked) : object_number(arguments[0]);
            co_await apply_movement(object, label == "wMovementBuffer" ? m_moves_made : movement_codes(text().find_from(line, label)));
        }else if (word == "showemote"){
            const int object = object_number(arguments[1]);
            set(m_at.hLastTalked, object);
            set(m_at.wScriptVar, number_at(0));
            co_await apply_movement(object, std::vector<uint8_t>{0x3e, 0x47});
            co_await Frames{2 * number_at(2)};
            co_await apply_movement(object, std::vector<uint8_t>{0x3e, 0x47});
        }else if (word == "earthquake"){
            co_await apply_movement(0, std::vector<uint8_t>{0x46, (uint8_t)std::max(1, number_at(0) & 63), 0x47});
        }else if (word == "pause" || word == "wait"){
            co_await Frames{(word == "wait" ? 12 : 2) * std::max(1, number_at(0))};
        }else if (word == "deactivatefacing"){
            co_await pass(number_at(0));
        }else if (word == "waitsfx"){
            co_await Frames{16};
        }else if (word == "specialsound"){
            co_await Frames{40};
        }else if (word == "startbattle"){
            co_await battle();
            set(m_at.wScriptVar, get(m_at.wBattleResult) & 0x3f);
        }else if (word == "catchtutorial"){
            co_await Frames{300};
            set(m_at.hMapEntryMethod, number("MAPSETUP_RELOADMAP"));
            co_await enter_map();
        }else if (word == "reloadmapafterbattle"){
            set(m_at.wBattleType, 0);
            if ((get(m_at.wBattleResult) & 0x3f) == 1){
                next = script("Script_BattleWhiteout");
                set(m_at.wBattleResult, 0);
                window_on();
            }else{
                set(m_at.hMapEntryMethod, number("MAPSETUP_RELOADMAP"));
                co_await enter_map();
            }
        }else if (word == "reloadmap"){
            set(m_at.wBattleType, 0);
            set(m_at.hMapEntryMethod, number("MAPSETUP_RELOADMAP"));
            m_cells.fill(-1);
            co_await enter_map();
        }else if (word == "newloadmap" || word == "reloadend"){
            m_cells.fill(-1);
            m_text_open = false;
            window_off();
            set(m_at.hMapEntryMethod, number_at(0));
            co_await enter_map();
            ends = word == "reloadend";
        }else if (word == "warp" || word == "warpfacing"){
            const size_t from = word == "warpfacing" ? 1 : 0;
            const bool stays = arguments[from] == "NONE" || arguments[from] == "0";
            const int there = stays ? -1 : m_data->map_index(arguments[from]);
            if (there >= 0){
                set(m_at.wMapGroup, m_data->maps[(size_t)there].group);
                set(m_at.wMapNumber, m_data->maps[(size_t)there].number);
                set(m_at.wXCoord, number_at(from + 1));
                set(m_at.wYCoord, number_at(from + 2));
            }else if (!stays){
                note("map " + arguments[from]);
            }
            set(m_at.wDefaultSpawnpoint, 0xff);
            set(m_at.hMapEntryMethod, number(there < 0 ? "MAPSETUP_BADWARP" : "MAPSETUP_WARP"));
            m_cells.fill(-1);
            m_text_open = false;
            window_off();
            co_await enter_map();
            if (word == "warpfacing"){
                face(0, number_at(0));
            }
        }else if (word == "trainertext"){
            const std::vector<std::string> own = m_trainer_line >= 0 ? text().arguments(m_trainer_line) : std::vector<std::string>();
            const size_t which = 3 + (size_t)number_at(0);
            if (which < own.size()){
                co_await print(words_of(text().find_from(m_trainer_line, own[which])));
            }
        }else if (word == "scripttalkafter"){
            const std::vector<std::string> own = m_trainer_line >= 0 ? text().arguments(m_trainer_line) : std::vector<std::string>();
            next = own.size() >= 7 ? text().find_from(m_trainer_line, own[6]) : -1;
            ends = next < 0;
        }else if (word == "endifjustbattled"){
            ends = get(text().address("wRunningTrainerBattleScript")) != 0;
        }else if (word == "verbosegiveitem" || word == "verbosegiveitemvar"){
            const int item = arguments[0] == "ITEM_FROM_MEM" ? get(m_at.wScriptVar) : number_at(0);
            const int count = word == "verbosegiveitemvar" ? variable(arguments[1]) : number_at(1, 1);
            const bool got = receive_item(item, count);
            set(m_at.wScriptVar, got ? 1 : 0);
            name_item(item);
            set_buffer(1, item_name(item));
            co_await run_label("GiveItemScript");
            set(m_at.wScriptVar, got ? 1 : 0);
        }else if (word == "itemnotify" || word == "pocketisfull"){
            const int item = get(m_at.wCurItem);
            name_item(item);
            const char* const POCKETS[] = {"ITEM POCKET", "KEY POCKET", "BALL POCKET", "TM POCKET"};
            const int pocket = item > 0 ? m_data->items[(size_t)item].pocket : 1;
            set_buffer(0, POCKETS[std::clamp(pocket - 1, 0, 3)]);
            co_await print_label(word == "itemnotify" ? "PutItemInPocketText" : "PocketIsFullText");
        }else if (word == "fruittree"){
            set(text().address("wCurFruitTree"), number_at(0));
            next = script("FruitTreeScript");
        }else if (word == "pokemart"){
            co_await shop(number_at(0), number_at(1));
        }else if (word == "elevator"){
            const bool moved = co_await floor_menu(text().find_from(line, arguments[0]));
            set(m_at.wScriptVar, moved ? 1 : 0);
        }else if (word == "askforphonenumber"){
            const bool yes = co_await yes_no();
            const int free = phone_entry(0);
            set(m_at.wScriptVar, !yes ? 2 : free == 0 ? 1 : 0);
            if (yes && free != 0){
                set(free, number_at(0));
            }
        }else if (word == "givepoke"){
            const std::string own_name = arguments.size() > 4 && text().find_from(line, arguments[4]) >= 0 ? Asm::unquote(text().arguments(text().find_from(line, arguments[4]))[0]) : "";
            co_await give_pokemon_script(number_at(0), number_at(1), number_at(2), own_name.substr(0, own_name.find('@')));
        }else if (word == "giveegg"){
            const int member = add_to_team(number_at(0), number_at(1), 0, "EGG");
            if (member >= 0){
                set(m_at.wPartySpecies + member, 0xfd);
                set(mon(member) + Mon::HAPPINESS, species(number_at(0)).hatch);
                set_big(mon(member) + Mon::HP, 2, 0);
                set(m_at.wScriptVar, 2);
                tell("gets an egg");
            }else{
                set(m_at.wScriptVar, 0);
            }
        }else if (word == "trade"){
            //  Trades with people are no part of a story: they get no for an answer.
            co_await say("I'm looking for\na POKéMON.\rToo bad…");
        }else if (word == "phonecall"){
            m_phone_script = text().find_from(line, arguments[0]);
            co_await Frames{160};
        }else if (word == "hangup"){
            co_await Frames{120};
        }else if (word == "halloffame"){
            co_await special_HallOfFame();
            co_return;
        }else if (word == "credits"){
            co_await special_Credits();
            co_return;
        }else{
            note("command " + std::string(word) + " in " + text().place(line));
            if (text().line(line).word == "end_of_file" || word == "text" || word == "db" || word == "dw"){
                ends = true;
            }
        }
        line = next;
        if (ends){
            if (calls.empty()){
                break;
            }
            line = calls.back();
            calls.pop_back();
        }
    }
    m_script_line = before;
}


//
//  What takes longer
//

Task<void> Game::apply_movement(int object, std::vector<uint8_t> moves){
    const int number_here = body_of(object);
    if (number_here < 0){
        co_return;
    }
    freeze_all(true);
    freeze(number_here, false);
    if (get(m_at.wObjectFollow_Leader) == number_here && get(m_at.wObjectFollow_Follower) < 13){
        freeze(get(m_at.wObjectFollow_Follower), false);
    }
    m_moves = std::move(moves);
    body(number_here, Body::MOVEMENT) = (uint8_t)number("SPRITEMOVEDATA_SCRIPTED");
    body(number_here, Body::STEP_TYPE) = 0;
    body(number_here, Body::MOVE_INDEX) = 0;
    set(m_at.wStateFlags, get(m_at.wStateFlags) | 0x80);
    while ((get(m_at.wStateFlags) & 0x80) != 0){
        overworld_step();
        co_await Frames{2};
        if (body(number_here, Body::SPRITE) == 0){
            break;
        }
    }
    set(m_at.wStateFlags, get(m_at.wStateFlags) & 0x7f);
    freeze_all(false);
}

Game::MenuShape Game::menu_shape(int line) const{
    //  db flags; menu_coords left, top, right, bottom; dw data; db default.
    //  Data: db flags; db count; db "A@"... or flags; dn rows, cols; db spacing; dba names.
    MenuShape ret;
    int data = -1;
    for (int c = line; c >= 0 && c < text().size(); c++){
        const std::string_view word = text().line(c).word;
        const std::vector<std::string> arguments = text().arguments(c);
        if (word == "menu_coords"){
            ret.left = (int)value(arguments[0]);
            ret.top = (int)value(arguments[1]);
            ret.right = (int)value(arguments[2]);
            ret.bottom = (int)value(arguments[3]);
        }else if (word == "dw"){
            data = text().find_from(c, arguments[0]);
            break;
        }else if (!word.empty() && word != "db"){
            break;
        }
    }
    int place = 0;
    for (int c = data; c >= 0 && c < text().size(); c++){
        const std::string_view word = text().line(c).word;
        const std::vector<std::string> arguments = text().arguments(c);
        if (word.empty()){
            if (place > 0){
                break;
            }
            continue;
        }
        if (word == "dba" && ret.cols > 0){
            for (int k = text().find_from(c, arguments[0]); k >= 0 && text().line(k).word == "db"; k++){
                const std::string name = Asm::unquote(text().arguments(k)[0]);
                ret.entries.push_back(filled(name.substr(0, name.find('@'))));
            }
            break;
        }
        if (word == "dn"){
            ret.rows = (int)value(arguments[0]);
            ret.cols = (int)value(arguments[1]);
        }else if (word == "db" && !arguments[0].empty() && arguments[0][0] == '"'){
            const std::string name = Asm::unquote(arguments[0]);
            ret.entries.push_back(filled(name.substr(0, name.find('@'))));
        }else if (word == "db"){
            (place == 0 ? ret.flags : place == 1 ? ret.rows : ret.spacing) = (int)value(arguments[0]);
        }else{
            break;
        }
        place++;
    }
    return ret;
}
Task<int> Game::script_menu(MenuShape shape){
    const bool two = shape.cols > 0;
    const int spacing_top = (shape.flags & 1 << number("STATICMENU_NO_TOP_SPACING_F")) != 0 ? 1 : 2;
    box(shape.left, shape.top, shape.right, shape.bottom);
    window_on();
    Cursor cursor;
    cursor.x = shape.left + 1;
    cursor.y = shape.top + spacing_top;
    cursor.cols = two ? shape.cols : 1;
    cursor.rows = two ? shape.rows : (int)shape.entries.size();
    cursor.across = two ? shape.spacing : 0;
    cursor.flags = (shape.flags & 1 << number("STATICMENU_WRAP_F")) != 0 ? MENU_WRAP | (two ? MENU_WRAP_ACROSS : 0) : 0;
    cursor.filter = (shape.flags & 1 << number("STATICMENU_DISABLE_B_F")) != 0 ? A : A | B;
    for (size_t c = 0; c < shape.entries.size(); c++){
        const int row = two ? (int)c / cursor.cols : (int)c;
        const int column = two ? (int)c % cursor.cols : 0;
        write(cursor.x + 1 + column * cursor.across, cursor.y + 2 * row, shape.entries[c]);
    }
    const int button = co_await choose(cursor);
    co_return button == A ? (cursor.row - 1) * cursor.cols + cursor.col : 0;
}

//  An elevator: the floors from its table.
Task<bool> Game::floor_menu(int line){
    struct Floor{ std::string name; int warp = 0; int map = -1; };
    std::vector<Floor> floors;
    std::vector<std::string> names;
    for (int c = text().find("ElevatorFloorNames"); c >= 0 && text().line(c).word != "end_of_file"; c++){
        if (text().line(c).word == "dw"){
            const std::string name = Asm::unquote(text().line(text().find_from(c, text().arguments(c)[0])).rest);
            names.push_back(name.substr(0, name.find('@')));
        }
    }
    for (int c = line; c >= 0 && c < text().size() && text().line(c).word != "end_of_file"; c++){
        if (text().line(c).word == "elevfloor"){
            const std::vector<std::string> arguments = text().arguments(c);
            const size_t name = (size_t)value(arguments[0]);
            floors.push_back(Floor{name < names.size() ? names[name] : "?", (int)value(arguments[1]), m_data->map_index(arguments[2])});
        }else if (!floors.empty()){
            break;
        }
    }
    const int here = m_data->map_index(get(m_at.wBackupMapGroup), get(m_at.wBackupMapNumber));
    int now = -1;
    for (size_t c = 0; c < floors.size(); c++){
        if (floors[c].map == here){
            now = (int)c;
        }
    }
    if (now < 0){
        co_return false;
    }
    const Cells below = m_cells;
    window_on();
    co_await print_label("AskFloorElevatorText");
    box(0, 0, 9, 5);
    write(1, 2, "Now on:");
    write(4, 4, floors[(size_t)now].name);
    box(12, 1, 18, 9);
    set(m_at.wCurElevatorCount, (int)floors.size());
    for (size_t c = 0; c < floors.size(); c++){
        set(m_at.wCurElevatorCount + 1 + (int)c, 0);
    }
    List list;
    list.x = 13;
    list.y = 2;
    list.rows = 4;
    list.right = 18;
    list.count = (int)floors.size();
    list.pointer = m_at.wCurElevatorCount;
    list.draw = [&](int entry, int x, int y){ write(x, y, floors[(size_t)entry].name); };
    int button = 0;
    const int chosen = co_await scroll(list, button);
    m_cells = below;
    m_dirty = true;
    if (button != A || chosen < 0 || chosen >= (int)floors.size() || chosen == now || floors[(size_t)chosen].map < 0){
        co_return false;
    }
    const Map& there = m_data->maps[(size_t)floors[(size_t)chosen].map];
    set(m_at.wBackupWarpNumber, floors[(size_t)chosen].warp);
    set(m_at.wBackupMapGroup, there.group);
    set(m_at.wBackupMapNumber, there.number);
    co_return true;
}


//
//  What is not known
//

std::vector<std::string> Game::unknown(const Data& data){
    const Asm& lines = data.text();
    std::map<std::string, int> found;
    for (int c = 0; c < lines.size(); c++){
        const Line& line = lines.line(c);
        const std::string file = lines.file_name(line.file);
        const bool of_a_map = file.rfind("maps/", 0) == 0;
        if (!of_a_map && file != "engine/events/std_scripts.asm" && file.rfind("engine/phone/scripts/", 0) != 0){
            //  Elsewhere only what calls machine code from a script.
            if (line.word == "special"){
                const std::string name(line.rest);
                if (specials().count(name) == 0 && !harmless(name)){
                    found["special " + name + " (" + file + ")"]++;
                }
            }else if (line.word == "callasm"){
                const std::string name = lines.whole_label(c, line.rest);
                if (routines().count(name) == 0){
                    found["callasm " + name + " (" + file + ")"]++;
                }
            }
            continue;
        }
        if (line.word == "special"){
            const std::string name(line.rest);
            if (specials().count(name) == 0 && !harmless(name)){
                found["special " + name + " (" + file + ")"]++;
            }
        }else if (line.word == "callasm"){
            const std::string name = lines.whole_label(c, line.rest);
            if (routines().count(name) == 0){
                found["callasm " + name + " (" + file + ")"]++;
            }
        }else if (line.word == "readvar" || line.word == "loadvar" || line.word == "writevar" || line.word.empty()){
            continue;
        }else if (simple_commands().count(line.word) == 0 && slow_commands().count(line.word) == 0){
            //  Everything else has to be data that is read elsewhere.
            static const std::set<std::string_view> DATA = {
                "text", "line", "cont", "para", "next", "done", "prompt", "text_start", "text_ram", "text_decimal", "text_end", "text_far", "text_low",
                "text_promptbutton", "text_waitbutton", "text_pause", "text_today", "text_dots", "text_buffer", "db", "dw", "dba", "dbw", "dn", "bigdw",
                "object_const_def", "const", "def_scene_scripts", "scene_script", "scene_const", "def_callbacks", "callback", "def_warp_events",
                "warp_event", "def_coord_events", "coord_event", "def_bg_events", "bg_event", "def_object_events", "object_event", "trainer",
                "itemball", "hiddenitem", "conditional_event", "stonetable", "cmdqueue", "elevfloor", "menu_coords", "ugdoor_def", "end_of_file",
                "step", "turn_head", "turn_step", "slow_step", "big_step", "slow_slide_step", "slide_step", "fast_slide_step", "turn_away", "turn_in",
                "turn_waterfall", "slow_jump_step", "jump_step", "fast_jump_step", "remove_sliding", "set_sliding", "remove_fixed_facing", "fix_facing",
                "show_object", "hide_object", "step_end", "step_sleep", "remove_object", "step_loop", "step_stop", "teleport_from", "teleport_to",
                "skyfall", "step_dig", "step_bump", "tree_shake", "rock_smash", "return_dig", "skyfall_top", "add_stdscript", "DEF", "INCLUDE",
                "step_shake", "table_width", "assert_table_length", "assert", "phone", "hide_emote", "show_emote",
            };
            if (DATA.count(line.word) == 0){
                found["command " + std::string(line.word) + " (" + file + ")"]++;
            }
        }
    }
    std::vector<std::string> ret;
    for (const auto& one : found){
        ret.push_back(one.first + (one.second > 1 ? " *" + std::to_string(one.second) : ""));
    }
    return ret;
}


}
}
