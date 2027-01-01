/*  Sinnoh Story Generator: what the decompilation of Platinum holds
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  pret/pokeplatinum keeps its maps, events and scripts as text (JSON and
 *  assembly), and builds the cartridge's files from them. This gives the same
 *  things as the cartridge's files, so the rest of the tool sees no difference.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Decomp_Platinum_H
#define PokemonAutomation_SinnohStoryGen_Decomp_Platinum_H

#include "Assembler.h"
#include "Decomp.h"
#include "DistortionWorld.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <cstddef>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  An item that lies hidden: what its script number stands for.
struct HiddenItem{
    int item = 0;
    int count = 0;
};

class PlatinumFiles{
public:
    explicit PlatinumFiles(std::string root);

    const std::string& root() const{ return m_root; }
    const Constants& constants() const{ return m_constants; }
    int constant(const std::string& name) const;

    std::vector<MapHeader> headers() const;
    Names names() const;
    Matrix matrix(int id) const;
    std::string land_path(int id) const;
    //  The floors in a land file: they start at `at`.
    std::vector<HeightPlate> plates(const Bytes& data, size_t at) const;
    ZoneEvents events(int map) const;
    Bytes script_file(int id) const;
    //  False for a number of the cartridge whose file has nothing of its own.
    bool has_script_file(int id) const;
    //  Where the commands of a script file start.
    std::set<size_t> command_starts(int id) const;
    std::vector<std::string> messages(int bank) const;
    std::vector<Trainer> trainers() const;
    WildEncounters encounters(int map) const;
    //  How many of a hundred wild battles in the grass of a map are with this
    //  species, by day and by night, and its levels there.
    struct Wild{
        int chance = 0;
        int low = 0, high = 0;
    };
    Wild wild(int map, const std::string& species) const;
    //  "BIDOOF" and "HM06"
    bool can_learn(const std::string& species, const std::string& machine) const;
    //  The move of a TM or an HM.
    int move_of(int item) const;
    //  What it has become at this level, if it evolves by level.
    std::string grown(std::string species, int level) const;
    //  Balls, medicine and so on: used up on the way.
    bool is_used_up(int item) const;
    //  What the prize money of a class is multiplied with ("YOUNGSTER": 4).
    int prize_factor(const std::string& trainer_class) const;
    int price(int item) const;
    //  What the usual clerk sells with so many badges.
    std::vector<int> shop(int badges) const;
    //  And what one of the other clerks sells, by the number in his script.
    const std::vector<int>& special_shop(int number) const;
    //  By the script number, counted from 8000.
    const std::map<int, HiddenItem>& hidden_items() const{ return m_hidden_items; }
    //  The label of an event in its map's file, as "LOCALID_RIVAL".
    std::string object_label(int map, int id) const;
    //  The label of a script of a map ("TwinleafTown_Guitarist"), or empty.
    std::string script_label(int map, int script) const;
    FRLGStoryGen::Json json(const std::string& path) const;
    //  The floors that native code makes of the Distortion World.
    const DistortionWorld& distortion() const;
    //  Every script file, as numbers for script_file().
    int script_files() const{ return static_cast<int>(m_script_order.size()); }
    const std::string& script_file_name(int id) const{ return m_script_order.at(static_cast<size_t>(id)); }

private:
    struct Map{
        std::string stem;       //  "twinleaf_town"
        bool scripts = false;
        bool init = false;
        bool events = false;
    };
    const Map& map(int id) const;
    void read_constants();
    void read_scripts();
    Constants includes(const std::string& text, const std::string& name) const;
    const Constants& locals(const std::string& stem) const;
    const Constants& text_ids(const std::string& stem) const;
    std::string script_path(int id) const;
    Assembler::Result assemble(int id) const;
    int label_script(const Map& map, const std::string& label) const;
    const std::vector<std::string>& entries(const std::string& path) const;
    FRLGStoryGen::Json item_data(int item) const;
    int number(const FRLGStoryGen::Json& value, const Constants* more = nullptr) const;

private:
    std::string m_root;
    Constants m_constants;
    Assembler m_assembler;
    std::vector<Map> m_maps;                    //  By header
    std::map<std::string, int> m_stems;
    std::vector<std::string> m_script_order;    //  The files as the cartridge numbers them
    std::map<std::string, int> m_script_ids;
    std::vector<ScriptRange> m_ranges;
    std::map<std::string, int> m_common_labels; //  Script numbers of the common files
    std::vector<std::string> m_banks;           //  "twinleaf_town"
    std::map<std::string, int> m_land_ids;
    std::map<int, HiddenItem> m_hidden_items;
    FRLGStoryGen::Json m_groups;
    std::map<std::string, int> m_group_ids;
    std::map<std::string, int> m_prizes;
    mutable std::map<int, bool> m_used_up;
    std::vector<std::pair<int, int>> m_shop;    //  Item, how far the player has to be (1 to 6)
    std::map<int, std::vector<int>> m_special_shops;
    mutable std::map<std::string, std::unique_ptr<Constants>> m_locals;
    mutable std::map<std::string, std::unique_ptr<Constants>> m_text_ids;
    mutable std::map<std::string, std::unique_ptr<std::vector<std::string>>> m_entries;
    mutable std::unique_ptr<DistortionWorld> m_distortion;
};


//  Assembles every script file, and reads every script again with the reader of
//  the engine: it has to find commands only where the assembler wrote them.
//  Also reads the events, texts, wild Pokemon and trainers of all maps.
//  Throws when something is wrong. Returns how many commands there are.
size_t check_platinum_scripts(std::ostream& out, const Decomp& decomp);


}
}
#endif
