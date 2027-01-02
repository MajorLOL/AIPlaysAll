/*  AIPlaysAll Auto Story of the DS games: a made-up memory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Writes the same structures into four empty megabytes that the real game
 *  has in its memory, so that DsStory_Memory reads them back. For the tests of
 *  the reader and for the made-up game that the tests of the story play: no
 *  game file is needed for either.
 *
 *  Everything has a fixed place, so each call replaces what the same call
 *  wrote before. A made-up game can write all of its state after every loop.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_PretendMemory_H
#define PokemonAutomation_AIPlaysAll_DsStory_PretendMemory_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "DsStory_Memory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


struct Gen4Layout;


class PretendMemory{
public:
    //  A cartridge of Pokemon Platinum (US) whose save data has been read, and
    //  which shows nothing yet (Scene::LOADING).
    explicit PretendMemory(uint8_t revision = 0);
    //  The same for another game that is known (gen4_layouts).
    explicit PretendMemory(const Gen4Layout& game);

    const Gen4Layout& layout() const{ return *m_layout; }

    const uint8_t* ram() const{ return m_ram.data(); }
    uint8_t* ram(){ return m_ram.data(); }
    size_t bytes() const{ return m_ram.size(); }

    //  Another cartridge in the header. The rest stays as it is.
    void set_game(const std::string& code, uint8_t revision);

public:
    //  What the save holds. Works on every screen.
    //
    //  "tile", "height", "motion" and "moving" need a map to be seen.
    void set_player(const PlayerState& player);
    void set_flag(uint16_t id, bool value);
    void set_var(uint16_t id, uint16_t value);
    void set_trainer_defeated(uint16_t trainer, bool value);
    void set_party(const std::vector<Pokemon>& party);
    void set_bag(const Bag& bag);
    void set_boxed_pokemon(const std::vector<Pokemon>& pokemon);
    //  Nothing happens in a game without such rooms.
    void set_drawn_door(const std::optional<DrawnDoor>& door);
    //  What the cartridge holds. At the start: a save, and it is this game's.
    void set_save_info(const SaveInfo& info);

    //  Buttons, fades and texts.
    void set_frame(const UiFrame& frame);

public:
    //  The field. "player_free" is what the rest makes of it: no task, no pause,
    //  no fade, and a player who stands still.
    void show_field(const FieldState& field);
    //  The people and things, without the player ("set_player" places him).
    void set_objects(const std::vector<MapObject>& objects);
    //  The world, and the four pieces of it around x and z that are loaded.
    //  "height" may be empty: all flat. "slope": how much higher the southern edge
    //  of a tile is than its northern one; the height is that of its middle.
    void set_map(
        const MapGrid& grid, int x, int z,
        const std::function<Tile(int x, int z)>& tile,
        const std::function<double(int x, int z)>& height = nullptr,
        const std::function<double(int x, int z)>& slope = nullptr
    );
    //  What belongs to the tasks SCRIPT, START_MENU and SHOP of "show_field".
    void set_script(const ScriptState& script);
    void set_start_menu(const StartMenuState& menu);
    void set_shop(const ShopState& shop);

    //  A screen without anything in it. "running" false: it is being built.
    void show(Scene scene, uint32_t state = 0, bool running = true);

    //  Screens with their contents.
    void show(const BattleState& battle);
    void show(const BagMenuState& bag);         //  shows what "set_bag" wrote
    void show(const PartyMenuState& party);
    void show(const OptionsState& options);
    void show(const StarterState& starter);
    void show(const MainMenuState& menu);
    void show(const RowanIntroState& intro);
    void show(const MoveTutorState& tutor);
    void show(const TownMapState& map);
    //  These come on top of others: the keyboard on BATTLE and ROWAN_INTRO, the
    //  summary on EVOLUTION and MOVE_TUTOR, the evolution on BATTLE. Show those
    //  first. FIELD: opened from the field.
    void show(const NamingState& naming, Scene below = Scene::FIELD);
    void show(const SummaryState& summary, Scene below = Scene::FIELD);
    void show(const EvolutionState& evolution, Scene below = Scene::FIELD);

public:
    void write_u8(uint32_t address, uint8_t value);
    void write_u16(uint32_t address, uint16_t value);
    void write_u32(uint32_t address, uint32_t value);
    void write_text(uint32_t address, const std::string& text, uint32_t max_letters);

    //  The bytes of a Pokemon as the game keeps them: hidden and shuffled.
    static std::vector<uint8_t> encode_pokemon(const Pokemon& pokemon, bool in_party);

private:
    //  The place that goes by this name, the same one each time. "fresh" makes
    //  it all zero.
    uint32_t place(const std::string& name, uint32_t bytes);
    uint32_t fresh(const std::string& name, uint32_t bytes);
    uint32_t save_block(uint32_t id) const;

    //  The system tasks: function to data.
    void set_task(uint32_t function, uint32_t data);
    void remove_screen_tasks();
    void write_tasks();

    void write_field(uint32_t map, uint32_t child);
    void write_manager(uint32_t manager, Scene scene, uint32_t state, bool running, uint32_t data, uint32_t arguments);
    //  Puts a screen in front and gives it its data.
    void open(Scene scene, uint32_t state, bool running, uint32_t data, uint32_t arguments);

    //  The floor of a piece of the map, in the two ways that the games keep it.
    //  "height_at" and "slope_at" go by tiles of the piece.
    using OfTile = std::function<double(int column, int row)>;
    uint32_t write_plates(const std::string& number, const OfTile& height_at, const OfTile& slope_at);
    uint32_t write_triangles(const std::string& number, const OfTile& height_at, const OfTile& slope_at);

    uint32_t write_menu(const std::string& name, const MenuState& menu);
    uint32_t write_list(const std::string& name, const MenuState& menu);
    void write_script_context(const std::string& name, uint32_t context, ScriptWait wait, uint32_t function, uint32_t position);
    void write_script_text(const std::string& name, uint32_t context, ScriptWait wait, uint16_t bank, int message);
    void write_party(uint32_t address, const std::vector<Pokemon>& party);
    void write_battler(uint32_t context, const Battler& battler);
    void write_question(const BattleState& battle, uint32_t subscreen);

private:
    std::vector<uint8_t> m_ram;
    const Gen4Layout* m_layout;
    std::map<std::string, uint32_t> m_places;
    uint32_t m_next_place;
    std::map<uint32_t, uint32_t> m_tasks;
    FieldState m_field;
    bool m_has_map = false;
};


}
}
}
#endif
