/*  Sinnoh Story Generator: reading Diamond's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Script.h"
#include "ScriptTable.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{




const char* Instruction::name() const{
    return script_command(opcode).name;
}


//  From the table in Diamond's LoadScriptsAndMessagesByMapId.
const ScriptRange SCRIPT_RANGES[] = {
    {10300, 977, 496},      //  Counterpart
    {10200, 373, 332},      //  Mystery gift
    {10150, 1042, 562},     //  TV interviews
    {10100, 1041, 563},     //  TV
    {10000, 375, 334},      //  Field moves
    {9950, 376, 335},       //  Pokedex ratings
    {9900, 365, 199},
    {9800, 206, 203},       //  Contests
    {9700, 387, 378},       //  Partners that follow
    {9600, 377, 199},       //  New game
    {9500, 464, 492},       //  Day Care
    {9400, 391, 381},       //  Poffins
    {9300, 372, 329},       //  Groups
    {9200, 388, 379},       //  Pokemon Center B1F
    {9100, 0, 9},           //  Communication club
    {9000, 207, 207},       //  Pokemon Center 2F
    {8970, 390, 7},         //  Poke Radar
    {8950, 463, 486},       //  Vs. Seeker
    {8900, 389, 380},       //  Chatot
    {8800, 462, 485},       //  Safari game
    {8000, 374, 333},       //  Hidden items
    {7000, 370, 325},       //  Items on the ground
    {5000, 1040, 199},      //  Double battles
    {3000, 1040, 199},      //  Battles
    {2800, 378, 350},       //  Berry trees
    {2500, 1, 13},          //  Signs
    {2000, 205, 199},       //  Common
};

ScriptPlace script_place(const MapHeader& map, int script){
    ScriptPlace ret;
    if (map.ranges != nullptr){
        for (const ScriptRange& range : *map.ranges){
            if (script >= range.first){
                ret.file = range.file;
                ret.messages = range.messages;
                ret.index = script - range.first;
                return ret;
            }
        }
        if (script < 1){
            throw DecompError("Platinum: script " + std::to_string(script) + " of " + map.name);
        }
    }
    for (const ScriptRange& range : SCRIPT_RANGES){
        if (script >= range.first){
            ret.file = range.file;
            ret.messages = range.messages;
            ret.index = script - range.first;
            return ret;
        }
    }
    if (script >= 1){
        ret.file = map.scripts;
        ret.messages = map.messages;
        ret.index = script - 1;
        ret.of_map = true;
        return ret;
    }
    ret.file = 369;
    ret.messages = 317;
    return ret;
}


std::vector<size_t> script_entries(const Bytes& file){
    std::vector<size_t> ret;
    size_t at = 0;
    //  A few files have no mark: there the first script ends the table.
    size_t first = file.size();
    while (at + 4 <= first && file.u16(at) != 0xFD13){
        size_t entry = at + 4 + file.u32(at);
        ret.emplace_back(entry);
        first = std::min(first, entry);
        at += 4;
    }
    return ret;
}


Instruction read_instruction(const Bytes& file, size_t at){
    Instruction ret;
    ret.at = at;
    ret.opcode = file.u16(at);
    if (file.platinum() && ret.opcode >= PLATINUM_FIRST){
        ret.opcode += PLATINUM_COMMANDS - PLATINUM_FIRST;
        if (ret.opcode >= PtOp::END){
            throw DecompError(file.name() + ": no command at " + std::to_string(at));
        }
    }else if (ret.opcode < 0 || static_cast<size_t>(ret.opcode) >= SCRIPT_COMMANDS){
        throw DecompError(file.name() + ": no command " + std::to_string(ret.opcode) + " at " + std::to_string(at));
    }
    at += 2;
    std::string params = script_command(ret.opcode).params;
    if (file.platinum()){
        switch (ret.opcode){
        case Op::ShowCurrentFloor: params = "bbhh"; break;
        case Op::StartFirstBattle: params = "h"; break;
        case Op::BattleTower_SendCommMessage: params = "hhh"; break;
        case Op::GivePoffin: params = "hhhhhhh"; break;
        default: break;
        }
    }
    if (params == "v"){
        int first;
        switch (ret.opcode){
        case Op::DoStrengthFunc:
        case Op::DoFlashFunc:
        case Op::DoDefogFunc:
            params = file.u8(at) == 2 ? "bh" : "b";
            break;
        case Op::DoGroupConnectionAction:
            first = file.u16(at);
            params = first <= 3 ? "hhh" : first <= 5 ? "hh" : "h";
            break;
        case Op::CallTVBroadcast:
            first = file.u16(at);
            params = first == 0 || first == 6 ? "hh" : first == 1 || first == 3 || first == 5 ? "hhhh" : first == 4 ? "hhh" : "h";
            break;
        case Op::MysteryGiftGive:
            first = file.u16(at);
            params = first >= 1 && first <= 3 ? "hh" : first == 5 || first == 6 ? "hhh" : "h";
            break;
        default:
            throw DecompError("unknown sizes of command " + std::to_string(ret.opcode));
        }
    }
    for (char ch : params){
        switch (ch){
        case 'b':
            ret.args.emplace_back(file.u8(at));
            at += 1;
            break;
        case 'h':
            ret.args.emplace_back(file.u16(at));
            at += 2;
            break;
        case 'l':
            ret.args.emplace_back(file.u32(at));
            at += 4;
            break;
        case 'r':{
            int64_t target = static_cast<int64_t>(at) + 4 + file.s32(at);
            at += 4;
            if (target < 0 || target >= static_cast<int64_t>(file.size())){
                throw DecompError(file.name() + ": jump out of the file at " + std::to_string(ret.at));
            }
            ret.args.emplace_back(target);
            break;
        }
        default:
            throw DecompError("bad script table");
        }
    }
    ret.next = at;
    return ret;
}

std::vector<MovementStep> read_movement(const Bytes& file, size_t at){
    std::vector<MovementStep> ret;
    while (true){
        MovementStep step;
        step.action = file.u16(at);
        step.count = file.u16(at + 2);
        at += 4;
        if (step.action == 254){
            return ret;
        }
        if (step.action > 153 || ret.size() > 1000){
            throw DecompError(file.name() + ": no movement at " + std::to_string(at));
        }
        ret.emplace_back(step);
    }
}


std::vector<Instruction> reachable(const Bytes& file, const std::vector<size_t>& starts){
    std::map<size_t, Instruction> seen;
    std::vector<size_t> todo = starts;
    while (!todo.empty()){
        size_t at = todo.back();
        todo.pop_back();
        while (seen.find(at) == seen.end()){
            Instruction instruction = read_instruction(file, at);
            size_t next = instruction.next;
            int opcode = instruction.opcode;
            const std::string params = script_command(opcode).params;
            if (opcode == Op::ApplyMovement){
                read_movement(file, static_cast<size_t>(instruction.args[1]));
            }else{
                size_t r = params.find('r');
                if (r != std::string::npos){
                    todo.emplace_back(static_cast<size_t>(instruction.args[r]));
                }
            }
            seen.emplace(at, std::move(instruction));
            if (opcode == Op::End || opcode == Op::GoTo || opcode == Op::Return || opcode == Op::ReturnCommonScript){
                break;
            }
            at = next;
        }
    }
    std::vector<Instruction> ret;
    for (auto& item : seen){
        ret.emplace_back(std::move(item.second));
    }
    return ret;
}


std::string one_line(const std::string& text){
    std::string ret;
    for (size_t i = 0; i < text.size(); i++){
        if (text[i] == '\\' && i + 1 < text.size()){
            ret += ' ';
            i++;
            if (text[i] == 'v'){
                ret += "\\v";
            }
            continue;
        }
        ret += text[i];
    }
    return ret;
}

std::string argument(const Decomp& decomp, const Instruction& instruction, size_t index, int messages){
    int64_t value = instruction.args[index];
    int number = static_cast<int>(value);
    std::string name = instruction.name();
    const std::string params = script_command(instruction.opcode).params;
    if (index < params.size() && params[index] == 'r'){
        return "->" + std::to_string(value);
    }
    if (number >= 0x4000 && number < 0x4200){
        return decomp.names().var(number);
    }
    if (number >= 0x8000 && number <= 0x8010){
        return decomp.names().var(number);
    }
    if (index == 0){
        if (name == "SetFlag" || name == "ClearFlag" || name == "CheckFlag" || name == "CheckFlagFromVar"){
            return decomp.names().flag(number);
        }
        if (name == "AddItem" || name == "RemoveItem" || name == "CanFitItem" || name == "CheckItem"){
            return decomp.names().item(number);
        }
        if (name == "Warp" && number < static_cast<int>(decomp.maps().size())){
            return decomp.map(number).name;
        }
        if (name.compare(0, 7, "Message") == 0){
            const std::vector<std::string>& bank = decomp.messages(messages);
            if (number >= 0 && static_cast<size_t>(number) < bank.size()){
                return std::to_string(number) + " \"" + one_line(bank[static_cast<size_t>(number)]).substr(0, 90) + "\"";
            }
        }
    }
    if (name == "StartTrainerBattle" || name == "StartTagBattle"){
        const std::vector<Trainer>& trainers = decomp.trainers();
        if (number > 0 && static_cast<size_t>(number) < trainers.size()){
            const Trainer& trainer = trainers[static_cast<size_t>(number)];
            return std::to_string(number) + " " + trainer.trainer_class + " " + trainer.name;
        }
    }
    if (name == "ApplyMovement" && index == 0 && number == 255){
        return "PLAYER";
    }
    return std::to_string(value);
}

void print_instruction(
    std::ostream& out, const Decomp& decomp, const Bytes& file,
    const Instruction& instruction, int messages
){
    static const char* CONDITIONS[] = {"<", "==", ">", "<=", ">=", "!="};
    out << "  " << instruction.at << ": " << instruction.name();
    for (size_t i = 0; i < instruction.args.size(); i++){
        out << (i == 0 ? " " : ", ");
        if ((instruction.opcode == Op::GoToIf || instruction.opcode == Op::CallIf) && i == 0 && instruction.args[0] < 6){
            out << CONDITIONS[instruction.args[0]];
        }else if (instruction.opcode == Op::ApplyMovement && i == 1){
            out << "[";
            bool first = true;
            for (const MovementStep& step : read_movement(file, static_cast<size_t>(instruction.args[1]))){
                out << (first ? "" : " ") << step.action << "x" << step.count;
                first = false;
            }
            out << "]";
        }else{
            out << argument(decomp, instruction, i, messages);
        }
    }
    out << "\n";
}

void print_script(std::ostream& out, const Decomp& decomp, const MapHeader& map, int script){
    ScriptPlace place = script_place(map, script);
    const Bytes& file = decomp.script_file(place.file);
    std::vector<size_t> entries = script_entries(file);
    out << "script " << script << " (file " << place.file << " #" << place.index << ")\n";
    if (static_cast<size_t>(place.index) >= entries.size()){
        out << "  no such script\n";
        return;
    }
    for (const Instruction& instruction : reachable(file, {entries[static_cast<size_t>(place.index)]})){
        print_instruction(out, decomp, file, instruction, place.messages);
    }
}

void print_scripts(std::ostream& out, const Decomp& decomp, const MapHeader& map){
    const Bytes& file = decomp.script_file(map.scripts);
    std::vector<size_t> entries = script_entries(file);
    for (const Instruction& instruction : reachable(file, entries)){
        for (size_t i = 0; i < entries.size(); i++){
            if (entries[i] == instruction.at){
                out << "script " << i + 1 << "\n";
            }
        }
        print_instruction(out, decomp, file, instruction, map.messages);
    }
}

size_t check_scripts(std::ostream& out, const Decomp& decomp){
    std::set<int> files;
    for (const MapHeader& map : decomp.maps()){
        files.insert(map.scripts);
        decomp.init_scripts(map.init_scripts);
    }
    if (decomp.platinum() != nullptr){
        for (const ScriptRange& range : *decomp.maps().front().ranges){
            files.insert(range.file);
        }
    }else{
        for (const ScriptRange& range : SCRIPT_RANGES){
            files.insert(range.file);
        }
    }
    size_t total = 0;
    size_t failed = 0;
    for (int id : files){
        const Bytes& file = decomp.script_file(id);
        std::vector<size_t> entries = script_entries(file);
        for (size_t i = 0; i < entries.size(); i++){
            try{
                total += reachable(file, {entries[i]}).size();
            }catch (const DecompError& e){
                failed++;
                out << "script file " << id << " #" << i << ": " << e.what() << "\n";
            }
        }
    }
    out << files.size() << " script files, " << total << " instructions, " << failed << " scripts that do not parse\n";
    if (failed != 0){
        throw DecompError("scripts that do not parse");
    }
    return total;
}


}
}
