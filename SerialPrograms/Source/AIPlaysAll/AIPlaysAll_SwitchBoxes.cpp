/*  AIPlaysAll: the boxes of Scarlet/Violet and Legends: Z-A, read from a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program and its test. Only for a modded Switch; what it does and
 *  where the numbers come from: see AIPlaysAll_SwitchBoxes.h.
 *
 */

#include <QElapsedTimer>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_SwitchBoxes.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SwitchBoxes{



namespace{

const char* const ADDRESS_FIELD = "Address of sys-botbase";

//  The name of the species, in English: from the Pokedex number, otherwise
//  the name the game gave it (when not nicknamed), otherwise its number.
std::string species_name(const Mon& mon){
    if (mon.national != 0){
        try{
            const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
            if (mon.national <= slugs.size()){
                const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slugs[mon.national - 1]);
                if (names != nullptr && !names->display_name().empty()){
                    return names->display_name();
                }
            }
        }catch (...){}     //  the list could not be read: the other ways below
    }
    if (!mon.nicknamed && !mon.nickname.empty()){
        return mon.nickname;
    }
    return "species " + std::to_string(mon.species_id);
}

std::string describe(const Mon& mon, const std::string& species){
    std::string text = species;
    if (mon.nicknamed && !mon.nickname.empty()){
        text += " \"" + mon.nickname + "\"";
    }
    if (mon.egg){
        text += " (egg)";
    }
    if (mon.level != 0){
        text += ", Lv. " + std::to_string(mon.level);
    }
    const std::string gender = gender_text(mon.gender);
    if (!gender.empty()){
        text += ", " + gender;
    }
    text += ", " + std::string(nature_name(mon.nature));
    text += ", IVs " + ivs_text(mon.ivs);
    const std::string tera = type_name(mon.tera);
    if (!tera.empty()){
        text += ", Tera " + tera;
    }
    if (mon.alpha){
        text += ", ALPHA";
    }
    if (mon.shiny){
        text += ", SHINY";
    }
    return text;
}


class BoxReader_Descriptor : public ComputerProgramDescriptor{
public:
    BoxReader_Descriptor(Game game)
        : ComputerProgramDescriptor(
            game == Game::LEGENDS_ZA ? "AIPlaysAll:LZABoxReader" : "AIPlaysAll:SVBoxReader",
            Pokemon::STRING_POKEMON + (game == Game::LEGENDS_ZA ? " LZA" : " SV"),
            "Box Reader (modded Switch only)",
            "",
            "Only for a modded Switch (custom firmware with sys-botbase): lists every " + Pokemon::STRING_POKEMON +
            " in the boxes, read from the game's memory, with IVs, nature and shiny. Not needed without a modded Switch.",
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_game(game)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;

private:
    Game m_game;
};


class BoxReader : public ComputerProgramInstance{
public:
    BoxReader(Game game)
        : m_game(game)
        , SETUP_TEXT(
            "<b><font color=\"red\">Only for a modded Switch.</font></b> This program needs a Switch with custom "
            "firmware that runs <a href=\"https://github.com/PokemonAutomation/sys-botbase-cpp\">sys-botbase 3</a> "
            "(a separate project, GPL-3.0). Most Switches are not modded: then you do not need this, and every other program "
            "works as before from the picture of the capture card.<br>"
            "<b>What it does:</b> like LiveHeX, it reads the boxes from the game's memory and lists every " +
            Pokemon::STRING_POKEMON + ": species, nickname, level, nature, IVs, shiny, and the Tera type (Scarlet/Violet) "
            "or alpha (Legends: Z-A). In the log, and in a CSV file (opens in Excel) in the folder UserFiles/SwitchBoxes. "
            "Only memory is read: nothing is written to the game and no button is pressed.<br>"
            "<b>What it needs:</b> the Switch and this computer on the same network, and the game running past its "
            "title screen, in one of the versions below. A newer version needs new numbers in AIPlaysAll first.<br>"
            "<b>Experimental:</b> not tried on a Switch yet. Tell us how it goes."
        )
        , VERSIONS_TEXT(
            std::string(game_name(game)) + ": " + known_versions(game) + "."
        )
        , ADDRESS(
            false,
            "<b>Address of sys-botbase (optional):</b><br>The Switch's IP address, with the port if it is not "
            "6000 (System Settings, Internet, shows the IP address). Empty: the address of the modded Switch that the "
            "setup asks for (Settings, \"Open the setup\").",
            LockMode::LOCK_WHILE_RUNNING,
            "", "192.168.1.90:6000"
        )
        , FIRST_BOX(
            "<b>First box:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, (uint32_t)BOX_COUNT
        )
        , LAST_BOX(
            "<b>Last box:</b><br>Each box takes a second or two over Wi-Fi.",
            LockMode::LOCK_WHILE_RUNNING,
            (uint32_t)BOX_COUNT, 1, (uint32_t)BOX_COUNT
        )
        , SAVE_CSV(
            "<b>Save a CSV file:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(VERSIONS_TEXT);
        PA_ADD_OPTION(ADDRESS);
        PA_ADD_OPTION(FIRST_BOX);
        PA_ADD_OPTION(LAST_BOX);
        PA_ADD_OPTION(SAVE_CSV);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (" + game_name(m_game) +
            ": Box Reader, modded Switch only, experimental)",
            COLOR_BLUE
        );
        const size_t first_box = (uint32_t)FIRST_BOX;
        const size_t last_box = (uint32_t)LAST_BOX;
        if (last_box < first_box){
            throw UserSetupError(env.logger(), "The last box comes before the first box.");
        }

        std::string host;
        uint16_t port = 6000;
        SysBot::resolve_address(env.logger(), ADDRESS, ADDRESS_FIELD, host, port);

        SysBot::Connection bot(env.logger(), scope);
        env.log("Connecting to sys-botbase at " + host + ":" + std::to_string(port) + "...");
        bot.connect(host, port);
        env.log("sys-botbase " + bot.ask("getVersion") + ".");

        const std::string title = bot.title_id();
        if (title.empty() || title == "0000000000000000"){
            throw UserSetupError(env.logger(), "No game is running on the Switch: start " + std::string(game_name(m_game)) + " first.");
        }
        if (!title_fits(m_game, title)){
            throw UserSetupError(
                env.logger(),
                "The game on the Switch is " + title + ", not " + game_name(m_game) + " (" + title_ids_text(m_game) + ")."
            );
        }
        const std::string version = bot.game_version();
        const std::vector<std::vector<uint64_t>> pointers = box_pointers(m_game, version);
        if (pointers.empty()){
            throw UserSetupError(
                env.logger(),
                "Version " + version + " of " + game_name(m_game) + " is not known here (" + known_versions(m_game) +
                " are). It needs new numbers in AIPlaysAll first."
            );
        }
        env.log(std::string(game_name(m_game)) + " " + version + ".");

        QElapsedTimer timer;
        timer.start();

        //  The first box with each pointer that the sources give, until one
        //  gives Pokemon that decrypt.
        uint64_t b1s1 = 0;
        std::vector<Slot> first;
        for (size_t c = 0; c < pointers.size() && b1s1 == 0; c++){
            try{
                const uint64_t address = bot.follow(pointers[c]);
                std::vector<Slot> box_slots = read_box(bot, address, first_box);
                size_t unreadable = 0;
                for (const Slot& slot : box_slots){
                    unreadable += slot.unreadable ? 1 : 0;
                }
                if (unreadable == 0){
                    b1s1 = address;
                    first = std::move(box_slots);
                }else{
                    env.log(
                        "Pointer " + std::to_string(c + 1) + " of " + std::to_string(pointers.size()) + ": " +
                        std::to_string(unreadable) + " slots do not decrypt.",
                        COLOR_ORANGE
                    );
                }
            }catch (OperationFailedException& e){
                env.log("Pointer " + std::to_string(c + 1) + " of " + std::to_string(pointers.size()) + ": " + e.message(), COLOR_ORANGE);
            }
        }
        if (b1s1 == 0){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The boxes were not found in memory. Is the game past its title screen (in the game itself, not a menu "
                "before it)? Otherwise this version needs other numbers."
            );
        }
        env.log("Box 1, slot 1 is at 0x" + SysBot::hex(b1s1) + ".");

        std::string csv = csv_header() + "\n";
        size_t count = 0;
        size_t shinies = 0;
        size_t unreadable = 0;
        for (size_t box = first_box; box <= last_box; box++){
            scope.throw_if_cancelled();
            const std::vector<Slot> box_slots = box == first_box ? first : read_box(bot, b1s1, box);
            size_t in_box = 0;
            for (size_t c = 0; c < box_slots.size(); c++){
                const Slot& slot = box_slots[c];
                if (slot.unreadable){
                    unreadable++;
                    env.log("Box " + std::to_string(box) + ", slot " + std::to_string(c + 1) + ": does not decrypt.", COLOR_ORANGE);
                    continue;
                }
                if (slot.mon.empty){
                    continue;
                }
                in_box++;
                count++;
                if (slot.mon.shiny){
                    shinies++;
                }
                const std::string name = species_name(slot.mon);
                const std::string line = "Box " + std::to_string(box) + ", slot " + std::to_string(c + 1) + ": " + describe(slot.mon, name);
                if (slot.mon.shiny){
                    env.log(line, COLOR_PURPLE);
                }else{
                    env.log(line);
                }
                csv += csv_line(box, c + 1, slot.mon, name) + "\n";
            }
            env.log("Box " + std::to_string(box) + ": " + std::to_string(in_box) + " " + Pokemon::STRING_POKEMON + ".", COLOR_BLUE);
        }

        const double seconds = (double)timer.elapsed() / 1000.;
        env.log(
            std::to_string(count) + " " + Pokemon::STRING_POKEMON + " in boxes " + std::to_string(first_box) + " to " +
            std::to_string(last_box) + ", " + std::to_string(shinies) + " shiny (" +
            QString::number(seconds, 'f', 1).toStdString() + " s)." +
            (unreadable == 0 ? std::string() : " " + std::to_string(unreadable) + " slots did not decrypt."),
            COLOR_GREEN
        );

        if (SAVE_CSV){
            const std::string folder = USER_FILE_PATH() + "SwitchBoxes/";
            Filesystem::create_directories(Filesystem::Path(folder));
            const std::string file = folder + (m_game == Game::LEGENDS_ZA ? "LegendsZA-" : "ScarletViolet-") + now_to_filestring() + ".csv";
            string_to_file(file, csv);
            env.log("Saved: " + file, COLOR_GREEN);
        }
    }

private:
    struct Slot{
        bool unreadable = false;
        Mon mon;
    };

    std::vector<Slot> read_box(SysBot::Connection& bot, uint64_t b1s1, size_t box) const{
        const size_t stride = slot_stride(m_game);
        std::vector<Slot> box_slots(SLOTS_PER_BOX);
        for (size_t c = 0; c < SLOTS_PER_BOX; c++){
            const uint64_t address = b1s1 + ((box - 1) * SLOTS_PER_BOX + c) * stride;
            std::vector<uint8_t> data = bot.peek_absolute(address, READ_SIZE);
            if (is_blank(data)){
                continue;
            }
            std::string error;
            if (!decrypt(data, error)){
                box_slots[c].unreadable = true;
                continue;
            }
            box_slots[c].mon = read_mon(m_game, data);
        }
        return box_slots;
    }

private:
    Game m_game;
    StaticTextOption SETUP_TEXT;
    StaticTextOption VERSIONS_TEXT;
    StringOption ADDRESS;
    SimpleIntegerOption<uint32_t> FIRST_BOX;
    SimpleIntegerOption<uint32_t> LAST_BOX;
    BooleanCheckBoxOption SAVE_CSV;
};

std::unique_ptr<ComputerProgramInstance> BoxReader_Descriptor::make_instance() const{
    return std::make_unique<BoxReader>(m_game);
}

}


std::unique_ptr<PanelDescriptor> make_BoxReader(Game game){
    return std::make_unique<BoxReader_Descriptor>(game);
}



namespace{

class Test_SwitchBoxes : public UnitTest{
public:
    Test_SwitchBoxes()
        : UnitTest("AIPlaysAll::SwitchBoxes - decrypting and reading the boxes of Scarlet/Violet and Legends: Z-A")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string failures = run_checks();
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SwitchBoxes(UnitTestDatabase& database){
    database.add<Test_SwitchBoxes>();
}



}
}
}
