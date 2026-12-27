/*  AIPlaysAll Gen 3 Wild Pokemon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "AIPlaysAll_Gen3Wild.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace FrlgMemory;


uint32_t gen3_shiny_value(const PartyMon& mon){
    return (mon.ot_id & 0xFFFF) ^ (mon.ot_id >> 16) ^ (mon.pid & 0xFFFF) ^ (mon.pid >> 16);
}

std::array<int, 6> gen3_ivs(const PartyMon& mon){
    auto iv = [&](int place){
        return (int)((mon.ivs_egg_ability >> (5 * place)) & 31);
    };
    //  In the game Speed comes before the two specials.
    return {iv(0), iv(1), iv(2), iv(4), iv(5), iv(3)};
}

const char* gen3_nature(const PartyMon& mon){
    static const char* const NATURES[25] = {
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty",
        "Bold", "Docile", "Relaxed", "Impish", "Lax",
        "Timid", "Hasty", "Serious", "Jolly", "Naive",
        "Modest", "Mild", "Quiet", "Bashful", "Rash",
        "Calm", "Gentle", "Sassy", "Careful", "Quirky",
    };
    return NATURES[mon.pid % 25];
}

std::string gen3_details(const PartyMon& mon){
    std::string ivs;
    for (int iv : gen3_ivs(mon)){
        ivs += (ivs.empty() ? "" : "/") + std::to_string(iv);
    }
    return std::string(gen3_nature(mon)) + ", IVs " + ivs + " (HP/Atk/Def/SpA/SpD/Spe), shiny value " +
        tostr_u_commas(gen3_shiny_value(mon));
}


//  Where the game keeps the other side's Pokemon. 0: a game not known here.
static uint32_t opponent_address(const ReadMemory& read){
    const std::vector<uint8_t> code = read(0x080000AC, 4);
    if (code.size() != 4){
        return 0;
    }
    const std::string game(code.begin(), code.begin() + 3);
    const bool japanese = code[3] == 'J';

    if (game == "BPR" || game == "BPG"){            //  FireRed, LeafGreen
        return japanese ? 0x02023F8C : 0x0202402C;
    }
    if (game == "BPE" && !japanese){                //  Emerald
        return 0x02024744;
    }
    if ((game == "AXV" || game == "AXP") && code[3] == 'E'){    //  Ruby, Sapphire
        return 0x030045C0;
    }
    return 0;
}

bool gen3_memory_is_known(const ReadMemory& read){
    return opponent_address(read) != 0;
}

std::optional<PartyMon> read_gen3_opponent(const ReadMemory& read){
    const uint32_t address = opponent_address(read);
    if (address == 0){
        return std::nullopt;
    }
    const std::vector<uint8_t> bytes = read(address, PARTY_MON_BYTES);
    return bytes.size() == PARTY_MON_BYTES ? decode_party_mon(bytes.data()) : std::nullopt;
}

bool can_read_gen3_memory(NintendoSwitch::ProController& controller){
    return dynamic_cast<NintendoSwitch::ProController_MgbaLink*>(&controller) != nullptr;
}

bool gen3_memory_is_known(Logger& logger, NintendoSwitch::ProController& controller){
    const auto* mgba = dynamic_cast<NintendoSwitch::ProController_MgbaLink*>(&controller);
    if (mgba == nullptr){
        return false;
    }
    try{
        return gen3_memory_is_known([mgba](uint32_t address, size_t bytes){
            return mgba->read_memory(address, bytes);
        });
    }catch (ConnectionException& e){
        logger.log("The game's memory could not be read on mGBA: " + e.message(), COLOR_ORANGE);
        return false;
    }
}

std::optional<PartyMon> read_gen3_opponent(Logger& logger, NintendoSwitch::ProController& controller){
    const auto* mgba = dynamic_cast<NintendoSwitch::ProController_MgbaLink*>(&controller);
    if (mgba == nullptr){
        return std::nullopt;
    }
    try{
        return read_gen3_opponent([mgba](uint32_t address, size_t bytes){
            return mgba->read_memory(address, bytes);
        });
    }catch (ConnectionException& e){
        logger.log("The game's memory could not be read on mGBA: " + e.message(), COLOR_ORANGE);
        return std::nullopt;
    }
}



namespace{

//  100 bytes as the game has them, for a PID whose parts are in the order
//  growth, attacks, EVs, misc (PID % 24 == 0).
std::vector<uint8_t> made_up_mon(uint32_t pid, uint32_t ot_id, uint16_t species, uint32_t ivs){
    std::vector<uint8_t> data(PARTY_MON_BYTES, 0);
    auto put = [&](size_t at, uint32_t value, size_t bytes){
        for (size_t i = 0; i < bytes; i++){
            data[at + i] = (uint8_t)(value >> (8 * i));
        }
    };
    put(0x00, pid, 4);
    put(0x04, ot_id, 4);
    put(0x1C, (uint16_t)(species + (ivs & 0xFFFF) + (ivs >> 16)), 2);
    for (size_t at = 0x20; at < 0x50; at += 4){
        const uint32_t plain = at == 0x20 ? species : at == 0x48 ? ivs : 0;
        put(at, plain ^ pid ^ ot_id, 4);
    }
    put(0x54, 7, 1);
    put(0x56, 20, 2);
    put(0x58, 20, 2);
    return data;
}

class Test_Gen3Wild : public UnitTest{
public:
    Test_Gen3Wild()
        : UnitTest("AIPlaysAll::Gen3Wild")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  PID 0x00010098 is 24 * 2737; its nature 65688 % 25 = 13, Jolly.
        const uint32_t pid = 0x00010098;
        const uint32_t ivs = 31u | (30u << 5) | (29u << 10) | (28u << 15) | (27u << 20) | (26u << 25);
        const std::vector<uint8_t> mon = made_up_mon(pid, 0, 277, ivs);

        struct Game{
            const char* code;
            uint32_t address;
        };
        for (const Game& game : {
            Game{"BPRE", 0x0202402C}, Game{"BPGS", 0x0202402C}, Game{"BPRJ", 0x02023F8C},
            Game{"BPEE", 0x02024744}, Game{"AXVE", 0x030045C0}, Game{"AXPE", 0x030045C0},
        }){
            const std::optional<PartyMon> seen = read_gen3_opponent([&](uint32_t address, size_t bytes){
                std::vector<uint8_t> ret(bytes, 0);
                if (address == 0x080000AC){
                    std::copy_n(game.code, 4, ret.begin());
                }else if (address == game.address){
                    std::copy_n(mon.begin(), std::min(bytes, mon.size()), ret.begin());
                }
                return ret;
            });
            if (!seen || seen->national != 252){
                return std::string("The Treecko was not found in ") + game.code;
            }
            if (gen3_shiny_value(*seen) != 0x99 || seen->is_shiny()){
                return "The shiny value is " + std::to_string(gen3_shiny_value(*seen));
            }
            const std::string text = gen3_details(*seen);
            if (text != "Jolly, IVs 31/30/29/27/26/28 (HP/Atk/Def/SpA/SpD/Spe), shiny value 153"){
                return "The details are: " + text;
            }
        }

        //  Another game, or no Pokemon there.
        for (const std::string code : {"BPEJ", "AXVJ", "ABCD", "BPRE"}){
            const std::optional<PartyMon> seen = read_gen3_opponent([&](uint32_t address, size_t bytes){
                std::vector<uint8_t> ret(bytes, 0);
                if (address == 0x080000AC){
                    std::copy_n(code.begin(), 4, ret.begin());
                }
                return ret;
            });
            if (seen){
                return "A Pokemon was found in " + code + " without one.";
            }
            const bool known = gen3_memory_is_known([&](uint32_t, size_t){
                return std::vector<uint8_t>(code.begin(), code.end());
            });
            if (known != (code == "BPRE")){
                return code + (known ? " is known." : " is not known.");
            }
        }
        return true;
    }
};

}

void add_tests_Gen3Wild(UnitTestDatabase& database){
    database.add<Test_Gen3Wild>();
}


}
}
