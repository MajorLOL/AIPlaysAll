/*  AIPlaysAll Home
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QColor>
#include <QString>
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Games.h"
#include "Showdown/Showdown.h"
#include "AIPlaysAll_Home.h"
#include "AIPlaysAll_WiiU.h"
#include "AIPlaysAll_Vita.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_PokemonDS.h"
#include "AIPlaysAll_3DSPokemon.h"
#include "AIPlaysAll_Android.h"
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{



namespace{

//  The game of the phone: Pokémon GO (the list of Mobile/, see AIPlaysAll_PokemonGo.h).
bool is_pokemon_go(const QString& name){
    return name.startsWith("Pok") && name.endsWith(" GO", Qt::CaseSensitive);
}

}

QStringList consoles_of_game(const QString& name){
    //  The other games of the phone (AIPlaysAll_Android.h), and those with a tile of their own (AIPlaysAll_PhoneGame.h).
    if (is_pokemon_go(name) || name == Android::ANDROID_LIST_NAME || PhoneGame::own_lists().contains(name)){
        return QStringList{"mobile"};
    }
    //  The list of the Wii U (AIPlaysAll_WiiU.h): its GamePad is a Raspberry Pi.
    if (name == WiiU::WIIU_LIST_NAME){
        return QStringList{"wiiu"};
    }
    //  The list of the PlayStation Vita (AIPlaysAll_Vita.h): over the network.
    if (name == Vita::VITA_LIST_NAME){
        return QStringList{"vita"};
    }
    //  The list of the Nintendo 2DS and 3DS (AIPlaysAll_3DS.h): over the network.
    if (name == ThreeDS::LIST_NAME || name == ThreeDS::USUM_LIST_NAME || name == ThreeDS::XY_LIST_NAME || name == PokemonDS::LIST_NAME){
        return QStringList{"3ds"};
    }
    //  Pokemon Showdown is a game of the PC: its battles go over the network, without a console.
    if (name == QString::fromStdString(Showdown::list_name())){
        return QStringList{"steam"};
    }
    //  Games of the Switch 2 alone.
    if (name.endsWith(" Pokopia") || name == "Splatoon Raiders"){
        return QStringList{"switch2"};
    }
    //  The list of another console (the AI Plays of the PlayStation 3 and
    //  of the original Xbox).
    const std::vector<std::string> others = ClaudePlays::consoles_of_list(name.toStdString());
    if (!others.empty()){
        QStringList consoles;
        for (const std::string& console : others){
            consoles.append(QString::fromStdString(console));
        }
        return consoles;
    }
    return QStringList{"switch", "switch2"};
}

QStringList consoles_of_program(const QString& id){
    //  Ruby, Sapphire and Emerald: the bonus disc with Jirachi is a disc of the GameCube, the rest of the
    //  list is played on a Switch.
    if (id == "PokemonRSE:ShinyJirachi" || id == "PokemonRSE:JirachiCalculator"){
        return QStringList{"gamecube"};
    }
    if (id.startsWith("PokemonRSE:")){
        return QStringList{"switch", "switch2"};
    }
    //  Pokemon XD: these two know only the buttons of the GameCube app. The others have the option "Console".
    if (id == "PokemonXD:ShinyEevee" || id == "PokemonXD:ClaudePlays"){
        return QStringList{"switch2"};
    }
    //  Tools for a board and the Switch 2.
    if (id == "NintendoSwitch:SwitchWake" || id == "NintendoSwitch:Switch2Wireless"){
        return QStringList{"switch2"};
    }
    return QStringList();
}

bool game_is_for_console(const HomeGame& game, const QString& console_code){
    return game.consoles.isEmpty() || console_code.isEmpty() || game.consoles.contains(console_code);
}
bool program_is_for_console(const HomeProgram& program, const HomeGame& game, const QString& console_code){
    return game_is_for_console(game, console_code) &&
        (program.consoles.isEmpty() || console_code.isEmpty() || program.consoles.contains(console_code));
}
int programs_on_console(
    const std::vector<HomeGame>& games, const std::vector<HomeProgram>& programs, int game, const QString& console_code
){
    if (game < 0 || game >= (int)games.size()){
        return 0;
    }
    const HomeGame& info = games[(size_t)game];
    int count = info.programs;
    for (const HomeProgram& program : programs){
        if (program.game == game && !program_is_for_console(program, info, console_code)){
            count--;
        }
    }
    return count;
}

bool is_retro_console(const QString& console_code){
    return ClaudePlays::is_blueretro_console(console_code.toStdString());
}
QString console_of_old_retro(const QString& game){
    for (const QString& console : consoles_of_game(game)){
        if (is_retro_console(console)){
            return console;
        }
    }
    return "gamecube";
}

QString short_game_name(const QString& name){
    //  The series' name is the first word, with an accented letter in it.
    if (name.startsWith("Pok", Qt::CaseInsensitive)){
        const qsizetype space = name.indexOf(' ');
        if (space > 0 && space <= 8 && space + 1 < name.size()){
            const QString rest = name.mid(space + 1);
            //  Not for the ones that would be left as "Home" or "GO".
            if (rest.compare("Home", Qt::CaseInsensitive) != 0 && !is_pokemon_go(name)){
                return rest;
            }
        }
    }
    return name;
}

void game_label_colors(const QString& name, QColor& first, QColor& second){
    struct Entry{
        const char* word;
        QRgb first;
        QRgb second;
    };
    //  The pairs of versions first: each half of the label gets a version.
    static const Entry ENTRIES[] = {
        //  (Pokémon GO is found by its name below: "GO" is in too many others.)
        {"FireRed",         0xffdf5230, 0xff3f9d4e},
        {"Scarlet",         0xffd8402b, 0xff7a4cc4},
        {"Sword",           0xff2f8fd6, 0xffd23a5a},
        {"Brilliant",       0xff4f8fe6, 0xffe38bb0},
        {"Let's Go",        0xffe3b437, 0xff9a693b},
        {"Ruby",            0xffc23048, 0xff2f62c0},
        //  (Those of the Game Boy, in the built-in emulator.)
        {"Red, Blue",       0xffc0392b, 0xff2f62c0},
        {"Gold, Silver",    0xffc9971f, 0xff8e95a3},
        {"Game Boy",        0xff3f6b52, 0xff8fa03c},
        {"Ultra Sun",       0xffe07a1c, 0xff3a4cc0},
        {" DS games",       0xff3c5aa8, 0xff8f94a3},
        {" X and Y",        0xff2f6fb8, 0xffc23b4a},
        {"Arceus",          0xff5c6ea8, 0xff5c6ea8},
        {"Z-A",             0xff27a587, 0xff27a587},
        {"Pokopia",         0xffe2875c, 0xffe2875c},
        {"Champions",       0xff5a4be0, 0xffc81e50},
        {"Showdown",        0xff3a4f88, 0xff7d92c8},
        {"Home",            0xff2c9c93, 0xff2c9c93},
        {"Zelda",           0xff4c8c68, 0xff4c8c68},
        {"Splatoon Raiders", 0xff12a08e, 0xffe8572c},
        {"Inazuma",         0xff1f5fb8, 0xfff2a81c},
        {"Splatoon",        0xffe6d21c, 0xff5b2bd6},
        {"Battle Network",  0xff2a5fb4, 0xffd8402b},
        {"Star Force",      0xff1f3f8a, 0xff3aa0e0},
        {"Animal Crossing", 0xff3a8658, 0xfff0c94a},
        {"Hunter Rise",     0xff8c2b33, 0xffe0b04a},
        {"Hunter XX",       0xff6b4a24, 0xff4f7a5a},
        {"Hunter Stories",  0xff2c667a, 0xffd9793a},
        {"Dragon Quest",    0xff6e7430, 0xff3f8fd0},
        {" Snap",           0xff2c7d86, 0xfff2c22e},
        {"Paper Mario",     0xff7c3a6e, 0xffe0b04a},
        {"Suika Game",      0xff3f8a3c, 0xffd8464a},
        {"Balatro",         0xff2e6b58, 0xffb8323c},
        {"Gale of Darkness", 0xff4a3a86, 0xff8a8f9c},
        {"Colosseum",       0xffa85a24, 0xffc8a04a},
        {"Android",         0xff3da35d, 0xff3da35d},
        //  (Before Arknights: its name has that word too.)
        {"Endfield",        0xff34372f, 0xffe3cf2a},
        {"Arknights",       0xff2b2f36, 0xff22a7d0},
        {"Azur Lane",       0xff2f6fd0, 0xffe8b23a},
        {"Fate/Grand",      0xff1f3d7a, 0xffc9a24b},
        {"Forza",           0xffc83a6e, 0xff2a2a3a},
        {"Gran Turismo",    0xff1c2c5e, 0xffd8282f},
        //  The list for whatever else is on the screen (ClaudePlays).
        {"Other Games",     0xff5a55b8, 0xff5a55b8},
    };
    if (is_pokemon_go(name)){
        first = QColor(0x2f, 0x7f, 0xd6);
        second = QColor(0xd2, 0x3a, 0x3a);
        return;
    }
    for (const Entry& entry : ENTRIES){
        if (name.contains(QLatin1String(entry.word), Qt::CaseInsensitive)){
            first = QColor(entry.first);
            second = QColor(entry.second);
            return;
        }
    }
    first = QColor(0x67, 0x6d, 0x84);
    second = first;
}



}
}
