/*  Game Boy Story Generator: what the two families of games have in common
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef GBStoryGen_GameBase_H
#define GBStoryGen_GameBase_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Asm.h"
#include "Game.h"

namespace GBStoryGen{


class GameBase : public Game{
public:
    explicit GameBase(std::string checkout) : m_root(std::move(checkout)){}

    virtual std::string source() const override;
    virtual const Map& map(const std::string& name) const override;
    virtual std::vector<std::string> map_names() const override{ return m_names; }
    virtual const Object& object(const std::string& map, const std::string& name) const override;

    virtual int event(const std::string& name) const override{ return m_events.get(name, "event"); }
    virtual int item(const std::string& name) const override{ return m_items.get(name, "item"); }
    virtual int move(const std::string& name) const override{ return m_moves.get(name, "move"); }
    virtual int badge(const std::string& name) const override;

    virtual std::vector<std::string> who_sets(const Cond& condition) const override;
    virtual bool can_set(const std::string& map, const Cond& condition) const override;
    virtual bool learns(const std::string& species, const std::string& machine) const override;
    virtual bool same_family(const std::string& species, const std::string& other) const override;
    virtual std::vector<Wild> wild(const std::string& map, const std::string& edition) const override;
    virtual std::vector<std::string> editions() const override{ return m_editions; }
    virtual std::vector<std::string> ways_out(const std::string& map) const override;
    virtual std::vector<std::string> leads_to(const std::string& map) const override;
    virtual std::vector<std::string> family(const std::string& species) const override;
    virtual std::vector<std::string> hidden(const std::string& map) const override;

protected:
    const std::string m_root;
    std::vector<std::string> m_editions;
    //  By edition: "_RED"
    std::map<std::string, std::set<std::string>> m_defines;
    std::vector<std::string> m_badges;

    Constants m_events;
    Constants m_items;
    Constants m_moves;

    std::vector<std::string> m_names;
    std::map<std::string, Map> m_maps;
    std::map<std::string, std::set<std::string>> m_more_ways;
    //  Doors that only say "to where one came from": the maps with a door to it.
    std::map<std::string, std::set<std::string>> m_doors_back;
    std::map<std::string, std::vector<std::string>> m_hidden;

    std::map<std::string, std::set<std::string>> m_learnsets;
    //  Species -> the first of its family
    std::map<std::string, std::string> m_family;
    std::map<std::pair<std::string, std::string>, std::vector<Wild>> m_wild;

    void read_evolutions(const std::string& file, const std::vector<std::pair<std::string, int>>& names);
    void read_learnsets(const std::string& folder);
    void add_wild(const std::string& map, const std::string& edition, const std::string& species, int level, int percent);
    //  Warps get the places where they come out.
    void finish_warps(const std::map<std::string, std::vector<int>>& numbers);
};

//  "NIDORAN_M", "NidoranM" -> "NIDORANM"
std::string plain_name(const std::string& name);


}
#endif
