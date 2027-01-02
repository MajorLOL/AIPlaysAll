/*  Sinnoh Story Generator: what the cartridges of Diamond and Pearl hold
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The maps, events and scripts come from Decomp.h. This is the rest that the
 *  story of the real games needs, read from pret/pokediamond: JSON tables, C
 *  tables, and two tables that are still bytes in the assembly there.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Decomp_Diamond_H
#define PokemonAutomation_SinnohStoryGen_Decomp_Diamond_H

#include "Decomp.h"
#include "GameFacts.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


class DiamondFiles : public GameFacts{
public:
    //  `decomp` outlives this, and has its names already.
    DiamondFiles(const Decomp& decomp, bool pearl);

    std::string game() const override{ return m_pearl ? "pearl" : "diamond"; }
    std::string repository() const override{ return "pret/pokediamond"; }
    int version() const override{ return m_pearl ? 11 : 10; }
    //  field_move.c
    int surf_badge() const override{ return 4; }
    int defog_badge() const override{ return 3; }

    int constant(const std::string& name) const override;
    Wild wild(int map, const std::string& species) const override;
    bool can_learn(const std::string& species, const std::string& machine) const override;
    int move_of(int item) const override;
    std::string grown(std::string species, int level) const override;
    bool is_used_up(int item) const override;
    int prize_factor(const std::string& trainer_class) const override;
    int price(int item) const override;
    std::vector<int> shop(int badges) const override;
    const std::vector<int>& special_shop(int number) const override;
    const std::map<int, HiddenItem>& hidden_items() const override{ return m_hidden_items; }

private:
    std::string text(const std::string& path) const;
    void read_constants();
    void read_items();
    void read_pokemon();
    void read_shops();
    void read_hidden_items();
    void read_prizes();

private:
    struct Mon{
        std::vector<int> tms, hms;
        std::string grows_to;       //  By level alone; empty: it does not
        int grows_at = 0;
    };
    const Mon& mon(const std::string& species) const;

private:
    const Decomp* m_decomp;
    bool m_pearl;
    std::map<std::string, int> m_constants;     //  "ITEM_POTION", "FLAG_...", "VAR_...", "MOVE_CUT"
    std::map<int, std::pair<int, bool>> m_items;        //  Price, and whether it is used up
    std::vector<int> m_machine_moves;           //  TM01 to HM08
    std::map<std::string, Mon> m_mons;
    std::map<std::string, int> m_prizes;
    std::vector<std::pair<int, int>> m_shop;    //  Item, how far the player has to be (1 to 6)
    std::vector<std::vector<int>> m_special_shops;
    std::map<int, HiddenItem> m_hidden_items;
};


//  The bytes of a table in an assembly file, from its label to the next one.
std::vector<uint8_t> assembly_bytes(const std::string& text, const std::string& label);


}
}
#endif
