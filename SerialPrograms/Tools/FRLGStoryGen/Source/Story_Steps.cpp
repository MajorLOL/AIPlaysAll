/*  FRLG Story Generator: the story builder (the steps of the spec)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <regex>
#include "Story.h"
#include "StoryUtil.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

using namespace StoryUtil;


namespace{

const char* const RODS[3] = {"OLD ROD", "GOOD ROD", "SUPER ROD"};

bool fly_map_type(const std::string& t){
    return t == "MAP_TYPE_TOWN" || t == "MAP_TYPE_CITY" || t == "MAP_TYPE_ROUTE" || t == "MAP_TYPE_OCEAN_ROUTE";
}

//  True when the Pokemon an in-game trade of FireRed gives
//  (src/data/ingame_trades.h) holds a MAIL.
bool trade_holds_mail(const std::string& root, const std::string& species){
    static std::map<std::string, std::string> held;
    static bool done = false;
    if (!done){
        std::string text = read_file(join_path(root, "src/data/ingame_trades.h"));
        static const std::regex entry(R"(\[INGAME_TRADE_\w+\]\s*=\s*\{([\s\S]*?)\n    \})");
        static const std::regex sp(R"(\.species\s*=\s*SPECIES_(\w+))");
        static const std::regex item(R"(\.heldItem\s*=\s*(ITEM_\w+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), entry); it != std::sregex_iterator(); ++it){
            std::string body = (*it)[1].str();
            const std::string fr = "#if defined(FIRERED)";
            size_t p = body.find(fr);
            if (p != std::string::npos){
                std::string before = body.substr(0, p);
                std::string rest = body.substr(p + fr.size());
                std::string first = rest.substr(0, rest.find("#elif defined(LEAFGREEN)"));
                size_t e = rest.find("#endif");
                std::string after = e == std::string::npos ? "" : rest.substr(e + 6);
                body = before + first + after;
            }
            std::smatch ms, mi;
            if (std::regex_search(body, ms, sp) && std::regex_search(body, mi, item)){
                held[ms[1].str()] = mi[1].str();
            }
        }
        done = true;
    }
    std::string key;
    for (char c : species){
        if (c == '-'){
            continue;
        }
        key += (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
    }
    std::string found;
    bool any = false;
    for (const auto& kv : held){
        std::string name;
        for (char c : kv.first){
            if (c != '_'){
                name += c;
            }
        }
        if (name == key){
            found = kv.second;
            any = true;
        }
    }
    if (!any){
        throw StoryError("trade: " + species + " is not given by any in-game trade of FireRed");
    }
    return ends_with(found, "_MAIL");
}

}


XY Builder::nurse_xy(const MapData& pc) const{
    for (const MapObject& o : state_objects(state, pc)){
        if (ends_with(o.graphics, "NURSE")){
            return XY(o.x, o.y);
        }
    }
    throw StoryError("No nurse on " + pc.id);
}


void Builder::run_step(const Json& step, Steps& out){
    if (emerald){
        //  The steps Emerald adds (the former Python Emerald generate.py, Builder).
        if (truthy(step, "starter_pick")){
            //  The bag on Route 101 (special ChooseStarter): the C++ moves the
            //  cursor to its starter and answers YES.
            out.push_back(obj({{"type", "PRESS"}, {"label", label_or(step, "Starter")}, {"text", "STARTER"},
                               {"p0", 1}, {"p1", 0}}));
            return;
        }
        const Json* c = step.get("cutscene");
        const Json* answer = step.get("answer");
        if (c != nullptr && answer != nullptr && !answer->is_null() && !(answer->is_string() && answer->as_string() == "yes")){
            //  Questions answered in this order ("NO,YES"), the last one for
            //  the rest.
            std::string text = answer->as_string();
            for (char& ch : text){
                if (ch >= 'a' && ch <= 'z'){
                    ch = (char)(ch - 'a' + 'A');
                }
            }
            Json scene = obj({{"type", "CUTSCENE"}, {"label", label_or(step, "Cutscene")},
                              {"p0", c->items()[0]}, {"p1", c->items()[1]}, {"text", text}});
            if (truthy(step, "heals")){
                scene["p4"] = 2;
            }
            out.push_back(scene);
            return;
        }
        run_step_frlg(step, out);
        if (step.get("save") != nullptr && !out.empty() && out.back().get("type")->as_string() == "SAVE"){
            //  p1 = 1: the party has a Pokemon (the start menu has POKeMON:
            //  the C++ needs to know the rows of the start menu). 2: the menu
            //  has the POKeNAV as well.
            out.back()["p1"] = !state.flags.count("FLAG_SYS_POKEMON_GET") ? 0 : state.flags.count("FLAG_SYS_POKENAV_GET") ? 2 : 1;
        }
        return;
    }
    run_step_frlg(step, out);
}
void Builder::run_step_frlg(const Json& step, Steps& out){
    if (run_step_blocks(step, out)){
        return;
    }
    if (run_step_pc(step, out)){
        return;
    }
    if (run_step_misc(step, out)){
        return;
    }
    throw StoryError("Unknown step " + step.dump_ordered());
}


namespace{
//  Steps of a block, run into "sub".
template <typename Run>
Steps run_all(Run&& run, const Json& steps){
    Steps sub;
    for (const Json& s : steps.items()){
        run(s, sub);
    }
    return sub;
}
bool same_tile(const Pos& a, const Pos& b){
    return a.map == b.map && a.x == b.x && a.y == b.y;
}
}


//  Blocks of steps that the program may skip.
bool Builder::run_step_blocks(const Json& step, Steps& out){
    auto run = [this](const Json& s, Steps& o){ run_step(s, o); };
    if (const Json* f = step.get("fly")){
        //  Fly there (where the Fly map has it); without Fly, walk.
        const std::string& name = f->as_string();
        int index = -1;
        static const char* const HEALS[] = {
            "HEAL_LOCATION_PALLET_TOWN", "HEAL_LOCATION_VIRIDIAN_CITY", "HEAL_LOCATION_PEWTER_CITY",
            "HEAL_LOCATION_ROUTE4", "HEAL_LOCATION_CERULEAN_CITY", "HEAL_LOCATION_VERMILION_CITY",
            "HEAL_LOCATION_ROUTE10", "HEAL_LOCATION_LAVENDER_TOWN", "HEAL_LOCATION_CELADON_CITY",
            "HEAL_LOCATION_SAFFRON_CITY", "HEAL_LOCATION_FUCHSIA_CITY", "HEAL_LOCATION_CINNABAR_ISLAND",
            "HEAL_LOCATION_INDIGO_PLATEAU",
        };
        for (int i = 0; i < 13; i++){
            if (name == HEALS[i]){
                index = i;
            }
        }
        if (index < 0){
            throw StoryError("fly: unknown " + name);
        }
        auto fi = fly_destination(nullptr, index);
        std::string label = label_or(step, "Fly");
        if (!fi || !fly(*fi, label, out, nullptr, truthy(step, "force"))){
            const FlyPlace& h = fly_data()[(size_t)index];
            if (pos.map != h.map){
                walk_to(Target({Point(h.map, h.x, h.y)}), label + "_Walk", out, "STOP", NO_DIR, nullptr, true);
            }
        }
        return true;
    }
    if (const Json* u = step.get("unless_dex")){
        Pos start = pos;
        Steps sub = run_all(run, at(*u, "steps"));
        if (!same_tile(pos, start)){
            throw StoryError("unless_dex: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        std::vector<std::string> owned;
        for (const Json& s : at(*u, "owned").items()){
            owned.push_back(s.as_string());
        }
        out.push_back(obj({
            {"type", "SKIP_IF_DEX"}, {"label", label_or(step, "Enough species?")}, {"p0", (int)sub.size()},
            {"p1", at(*u, "count")}, {"p3", u->get("game_count") ? *u->get("game_count") : at(*u, "count")},
            {"text", join(owned, ",")},
        }));
        extend(out, sub);
        return true;
    }
    if (has(step, "unless_collected") || has(step, "collect_segment")){
        bool whole = has(step, "collect_segment");
        const Json& u = whole ? at(step, "collect_segment") : at(step, "unless_collected");
        Pos start = pos;
        Steps sub = run_all(run, at(u, "steps"));
        if (!whole && !same_tile(pos, start)){
            throw StoryError("unless_collected: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        std::vector<std::string> species;
        std::map<std::string, std::pair<int64_t, int64_t>> share;
        for (const Json& s : sub){
            if (type_of(s) == "DEX" && (int_or(s, "p2", 0) & 2)){
                for (const std::string& item : split(s.get("text")->as_string(), ",")){
                    std::vector<std::string> p = split(item, ":");
                    const std::string& slug = p[0];
                    if (std::find(species.begin(), species.end(), slug) == species.end()){
                        species.push_back(slug);
                    }
                    auto& best = share[slug];
                    best.first = std::max(best.first, (int64_t)std::stoll(p[1]));
                    best.second = std::max(best.second, (int64_t)std::stoll(p[2]));
                }
            }
        }
        if (species.empty()){
            throw StoryError(label_or(step, "?") + ": no place to catch at in these steps");
        }
        std::vector<std::string> text;
        for (const std::string& slug : species){
            text.push_back(slug + ":" + std::to_string(share[slug].first) + ":" + std::to_string(share[slug].second));
        }
        out.push_back(obj({
            {"type", "SKIP_IF_COLLECTED"}, {"label", label_or(step, "Anything to catch?")},
            {"p0", (int)sub.size()}, {"text", join(text, ",")},
        }));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("rod_wanted")){
        int rod = (int)at(*u, "rod").as_int();
        Steps sub = run_all(run, at(*u, "steps"));
        std::string label = label_or(step, std::string("The ") + RODS[rod] + "?");
        out.push_back(obj({
            {"type", "SKIP_IF_COLLECTED"}, {"label", label}, {"p0", (int)sub.size() + 1}, {"p1", rod + 1},
            {"text", RODS[rod]},
        }));
        out.push_back(obj({
            {"type", "SKIP_IF_ITEM"}, {"label", std::string(RODS[rod]) + " in the bag?"}, {"p0", (int)sub.size()},
            {"p1", 1}, {"p2", rod + 1}, {"text", RODS[rod]},
        }));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("walk_exact")){
        std::string label = label_or(step, "Walk");
        const std::string& map_id = at(*u, "map").as_string();
        if (pos.map != map_id){
            throw StoryError("walk_exact: the player is on " + pos.map + ", not on " + map_id + " (" + label + ")");
        }
        const MapData& m = d.map(map_id);
        Leg leg = new_leg(label);
        int x = pos.x;
        int y = pos.y;
        for (const Json& t : at(*u, "tiles").items()){
            XY n = xy_of(t);
            int dir = NO_DIR;
            for (int k = 0; k < 4; k++){
                if (n.first - x == DX[k] && n.second - y == DY[k]){
                    dir = k;
                }
            }
            if (dir == NO_DIR || !m.in_bounds(n.first, n.second) || m.tile(n.first, n.second).collision != 0){
                throw StoryError("walk_exact: (" + std::to_string(n.first) + "," + std::to_string(n.second)
                    + ") is not a free tile next to (" + std::to_string(x) + "," + std::to_string(y) + ") (" + label + ")");
            }
            add_run(leg, dir, RunKind::WALK);
            leg.points.emplace_back(map_id, n.first, n.second);
            x = n.first;
            y = n.second;
            pos = Pos{map_id, x, y, dir};
        }
        if (truthy(*u, "face")){
            leg.face = dir_of(at(*u, "face"));
            leg.end = "INTERACT";
            pos = Pos{map_id, x, y, leg.face};
        }
        close_leg(leg, out);
        return true;
    }
    if (const Json* u = step.get("unless_item")){
        Pos start = pos;
        Steps sub = run_all(run, at(*u, "steps"));
        if (!same_tile(pos, start)){
            throw StoryError("unless_item: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        out.push_back(obj({
            {"type", "SKIP_IF_ITEM"}, {"label", label_or(step, "In the bag already?")},
            {"p0", (int)sub.size()}, {"p1", int_or(*u, "pocket", 0)}, {"text", at(*u, "words")},
        }));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("x_items")){
        Pos start = pos;
        Steps sub = run_all(run, at(*u, "steps"));
        if (!same_tile(pos, start)){
            walk_to(Target({start.point()}), label_or(step, "X items") + "_Back", sub);
        }
        if (!same_tile(pos, start)){
            throw StoryError("x_items: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        out.push_back(obj({{"type", "SKIP_UNLESS_X_ITEMS"}, {"label", label_or(step, "X items?")}, {"p0", (int)sub.size()}}));
        extend(out, sub);
        return true;
    }
    if (has(step, "short_story") || has(step, "earn_money") || has(step, "early_bird")){
        //  Only with the option "Short story", or with "Earn money for the
        //  Elite Four" (in sets, each skipped on its own), or with "Zapdos and
        //  Articuno before the Elite Four". The story after it is made as if it
        //  was not there: it ends on the tile where it starts, and what it picks
        //  up, and the trainers it beats, are still there for the walks that
        //  follow.
        const bool earning = has(step, "earn_money");
        const bool bird = has(step, "early_bird");
        const Json& u = at(step, earning ? "earn_money" : bird ? "early_bird" : "short_story");
        const Pos start = pos;
        const WorldState saved_state = state;
        const bool saved_surf = surfing;
        const auto saved_came = maybe_came;
        const auto saved_at = maybe_at;
        const bool saved_has_strength = has_strength_used;
        const std::string saved_strength_map = strength_map;
        const size_t saved_strength_legs = strength_legs;
        const bool saved_has_saved = has_saved_consumables;
        const auto saved_saved_items = saved_items;
        const int64_t saved_saved_repel = saved_repel;
        const std::vector<Json> parts =
            earning ? at(u, "sets").items() :
            bird ? std::vector<Json>{at(u, "shop"), at(u, "trip"), at(u, "after")} :
            std::vector<Json>{at(u, "steps")};
        std::vector<Steps> sets;
        for (const Json& steps : parts){
            sets.push_back(run_all(run, steps));
            if (pos != start || surfing != saved_surf){
                throw StoryError(label_or(step, "Steps of an option") + ": the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
            }
        }
        if (bird){
            //  Each part behind a check of its own: the option, the balls that
            //  were bought, the bird in its party slot. Then the save.
            Json saving = Json::array();
            saving.push_back(obj({{"save", obj({{"dex", true}})}}));
            const Steps save_steps = run_all(run, saving);
            auto check = [&](const std::string& label, int mode, int64_t value, size_t skip){
                return obj({
                    {"type", "SKIP_UNLESS_BIRD"}, {"label", label}, {"p0", (int)skip}, {"p1", mode}, {"p2", value},
                    {"text", at(u, "species")},
                });
            };
            Steps all = sets[0];
            all.push_back(check("Enough balls for it?", 1, int_or(u, "balls", 0), sets[1].size() + (sets[2].empty() ? 0 : 1 + sets[2].size()) + save_steps.size()));
            extend(all, sets[1]);
            if (!sets[2].empty()){
                all.push_back(check("In its party slot?", 2, int_or(u, "slot", 0), sets[2].size()));
                extend(all, sets[2]);
            }
            extend(all, save_steps);
            sets.assign(1, all);
        }
        if ((!earning && !bird && state.defeated != saved_state.defeated) || state.items != saved_state.items
            || state.repel_left != saved_state.repel_left
        ){
            throw StoryError(label_or(step, "Steps of an option") + ": the steps change more than the bag (trainers, bought items, REPEL)");
        }
        state = saved_state;
        maybe_came = saved_came;
        maybe_at = saved_at;
        has_strength_used = saved_has_strength;
        strength_map = saved_strength_map;
        strength_legs = saved_strength_legs;
        has_saved_consumables = saved_has_saved;
        saved_items = saved_saved_items;
        saved_repel = saved_saved_repel;
        engine.invalidate();
        for (const Steps& sub : sets){
            Json check = obj({
                {"type", earning ? "SKIP_UNLESS_EARN" : bird ? "SKIP_UNLESS_BIRD" : "SKIP_UNLESS_SHORT"},
                {"label", label_or(step, earning ? "Earn money?" : bird ? "Catch it now?" : "Short story?")}, {"p0", (int)sub.size()},
            });
            if (bird){
                check["text"] = at(u, "species");
            }else if (truthy(u, "birds")){
                check["p1"] = 1;        //  Also with the birds before the League.
            }
            out.push_back(check);
            extend(out, sub);
        }
        return true;
    }
    if (const Json* u = step.get("unless_owned")){
        Pos start = pos;
        Steps sub = run_all(run, at(*u, "steps"));
        if (!truthy(*u, "segment") && !same_tile(pos, start)){
            throw StoryError("unless_owned: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        Json check = obj({
            {"type", "SKIP_IF_OWNED"}, {"label", label_or(step, "Owned already?")}, {"p0", (int)sub.size()},
            {"p1", int_or(*u, "count", 1)}, {"text", at(*u, "species")},
        });
        if (truthy(*u, "fossil")){
            const std::string& f = at(*u, "fossil").as_string();
            if (f != "DOME" && f != "HELIX"){
                throw StoryError("unless_owned: fossil " + f);
            }
            check["p2"] = f == "DOME" ? 1 : 2;
        }
        out.push_back(check);
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("fossil")){
        //  The fossil of Mt. Moon, as the option chooses it: both ways from
        //  the same spot and state, ending the same.
        WorldState saved_state = state;
        Pos saved_pos = pos;
        bool saved_surf = surfing;
        auto saved_came = maybe_came;
        auto saved_at = maybe_at;
        bool saved_has_strength = has_strength_used;
        std::string saved_strength_map = strength_map;
        size_t saved_strength_legs = strength_legs;
        struct End{
            WorldState state;
            Pos pos;
            bool surfing;
            bool has_strength;
            std::string strength_map;
            size_t strength_legs;
        };
        std::vector<End> ends;
        for (const char* which : {"DOME", "HELIX"}){
            state = saved_state;
            pos = saved_pos;
            surfing = saved_surf;
            maybe_came = saved_came;
            maybe_at = saved_at;
            has_strength_used = saved_has_strength;
            strength_map = saved_strength_map;
            strength_legs = saved_strength_legs;
            engine.invalidate();
            Steps sub = run_all(run, at(*u, which));
            out.push_back(obj({
                {"type", "SKIP_UNLESS_FOSSIL"}, {"label", std::string(which) + " FOSSIL?"},
                {"p0", (int)sub.size()}, {"text", which},
            }));
            extend(out, sub);
            ends.push_back(End{state, pos, surfing, has_strength_used, strength_map, strength_legs});
        }
        const End& dome = ends[0];
        const End& helix = ends[1];
        auto strength_eq = [](const End& a, const End& b){
            if (a.has_strength != b.has_strength){
                return false;
            }
            return !a.has_strength || (a.strength_map == b.strength_map && a.strength_legs == b.strength_legs);
        };
        if (dome.pos != helix.pos || dome.surfing != helix.surfing || !strength_eq(dome, helix)){
            throw StoryError("fossil: the two ways end at " + pos_repr(dome.pos) + " and " + pos_repr(helix.pos));
        }
        if (dome.state.defeated != helix.state.defeated || dome.state.items != helix.state.items
            || dome.state.repel_left != helix.state.repel_left || dome.state.has_escape != helix.state.has_escape
            || (dome.state.has_escape && (dome.state.escape_map != helix.state.escape_map
                || dome.state.escape_x != helix.state.escape_x || dome.state.escape_y != helix.state.escape_y))
        ){
            throw StoryError("fossil: the two ways leave the game in different states (trainers, items, REPEL)");
        }
        state = dome.state;
        state.flags.insert(helix.state.flags.begin(), helix.state.flags.end());
        if (const Json* blocked = u->get("blocked")){
            for (const auto& kv : blocked->members()){
                auto& mt = state.tile_overrides[kv.first];
                for (const Json& t : kv.second.items()){
                    mt[xy_of(t)] = obj({{"collision", 1}});
                }
                Json& ov = state.object_overrides[kv.first]["LOCALID_MIGUEL"];
                if (ov.is_null()){
                    ov = Json::object();
                }
                ov["hidden"] = true;
            }
        }
        engine.invalidate();
        return true;
    }
    if (const Json* u = step.get("unless_boxes")){
        Steps sub = run_all(run, at(*u, "steps"));
        if (sub.empty() || type_of(sub[0]) != "FLY" || type_of(sub.back()) != "SAVE"){
            throw StoryError("unless_boxes: the steps start with FLY and end with a save (" + label_or(step, "?") + ")");
        }
        size_t saves = 0;
        for (size_t i = 0; i + 1 < sub.size(); i++){
            if (type_of(sub[i]) == "SAVE"){
                saves++;
            }
        }
        if (count_type(sub, "BOXES") != 1 || saves != 0){
            throw StoryError("unless_boxes: one look at the boxes, and no save before the last step (" + label_or(step, "?") + ")");
        }
        out.push_back(obj({{"type", "SKIP_IF_BOXES"}, {"label", label_or(step, "The PC's boxes read?")}, {"p0", (int)sub.size()}}));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("unless_no_stones")){
        Steps sub = run_all(run, at(*u, "steps"));
        if (sub.empty() || type_of(sub[0]) != "FLY" || type_of(sub.back()) != "SAVE"){
            throw StoryError("unless_no_stones: the steps start with FLY and end with a save (" + label_or(step, "?") + ")");
        }
        if (count_type(sub, "STONES") != 1){
            throw StoryError("unless_no_stones: one step for the stones (" + label_or(step, "?") + ")");
        }
        Json check = obj({
            {"type", "SKIP_IF_NO_STONES"}, {"label", label_or(step, "Anything to evolve with a stone?")},
            {"p0", (int)sub.size()},
        });
        if (truthy(*u, "fetch")){
            const std::string& fetch = at(*u, "fetch").as_string();
            size_t p = fetch.find(" in ");
            std::string what = p == std::string::npos ? "" : fetch.substr(0, p);
            if (p == std::string::npos || (what != "Moon Stone" && what != "Sun Stone")){
                throw StoryError("unless_no_stones: fetch is \"Moon Stone in <place>\" or \"Sun Stone in <place>\" ("
                    + label_or(step, "?") + ": " + fetch + ")");
            }
            check["text"] = fetch;
        }
        out.push_back(check);
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("unless_no_levels")){
        Steps sub = run_all(run, at(*u, "steps"));
        std::string label = label_or(step, "?");
        if (sub.empty() || type_of(sub[0]) != "FLY" || type_of(sub.back()) != "SAVE"){
            throw StoryError("unless_no_levels: the steps start with FLY and end with a save (" + label + ")");
        }
        bool exp = truthy(*u, "exp");
        for (const char* kind : {"LEVEL_OUT", "RAISE", "LEVEL_IN"}){
            bool none = exp && std::string(kind) == "RAISE";
            if (count_type(sub, kind) != (none ? 0u : 1u)){
                throw StoryError(std::string("unless_no_levels: ") + (none ? "no" : "one") + " " + kind + " step (" + label + ")");
            }
        }
        bool friendship = truthy(*u, "friendship");
        if (exp && friendship){
            throw StoryError("unless_no_levels: exp and friendship do not go together (" + label + ")");
        }
        if (count_type(sub, "PACE") != (friendship ? 1u : 0u)){
            throw StoryError(std::string("unless_no_levels: ") + (friendship ? "one" : "no") + " PACE step (" + label + ")");
        }
        out.push_back(obj({
            {"type", "SKIP_IF_NO_LEVELS"}, {"label", label_or(step, "Anything to evolve by a level?")},
            {"p0", (int)sub.size()}, {"p1", exp ? 2 : friendship ? 1 : 0},
        }));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("unless_stones_in_bag")){
        Steps sub = run_all(run, at(*u, "steps"));
        if (count_type(sub, "BUY_STONES") != 1){
            throw StoryError("unless_stones_in_bag: one purchase of stones (" + label_or(step, "?") + ")");
        }
        if (!fly_map_type(d.map(pos.map).map_type)){
            throw StoryError("unless_stones_in_bag: the steps do not end outdoors (" + label_or(step, "?") + ", at " + pos_repr(pos) + ")");
        }
        out.push_back(obj({{"type", "SKIP_IF_STONES_IN_BAG"}, {"label", label_or(step, "Stones to buy?")}, {"p0", (int)sub.size()}}));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("if_left")){
        Pos start = pos;
        std::map<std::string, int64_t> items_before = state.items;
        Steps sub = run_all(run, at(*u, "steps"));
        if (!same_tile(pos, start)){
            throw StoryError("if_left: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        for (auto& kv : state.items){
            auto it = items_before.find(kv.first);
            kv.second = std::min(kv.second, it == items_before.end() ? (int64_t)0 : it->second);
        }
        state.repel_left = 0;
        engine.invalidate();
        std::vector<std::string> labels;
        for (const Json& l : at(*u, "labels").items()){
            labels.push_back(l.as_string());
        }
        out.push_back(obj({
            {"type", "SKIP_UNLESS_LEFT"}, {"label", label_or(step, "Left for later?")}, {"p0", (int)sub.size()},
            {"text", join(labels, ",")},
        }));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("unless_fly")){
        Pos start = pos;
        Steps sub = run_all(run, *u);
        if (!same_tile(pos, start)){
            throw StoryError("unless_fly: the steps end at " + pos_repr(pos) + ", not " + pos_repr(start));
        }
        out.push_back(obj({{"type", "SKIP_IF_FLY"}, {"label", label_or(step, "Fly known?")}, {"p0", (int)sub.size()}, {"p1", state.fly_slot}}));
        extend(out, sub);
        return true;
    }
    if (const Json* u = step.get("only")){
        for (const Json& v : at(*u, "variants").items()){
            if (v.as_string() == variant){
                for (const Json& s : at(*u, "steps").items()){
                    run_step(s, out);
                }
                break;
            }
        }
        return true;
    }
    return false;
}


//  Steps in front of a PC, the Day Care, the Game Corner, trades.
bool Builder::run_step_pc(const Json& step, Steps& out){
    auto run = [this](const Json& s, Steps& o){ run_step(s, o); };
    auto faces_pc = [&](const char* what){
        const MapData& m = d.map(pos.map);
        if (pos.f != UP || !m.in_bounds(pos.x, pos.y - 1)
            || d.behaviors().name(m.tile(pos.x, pos.y - 1).behavior) != "MB_PC"
        ){
            throw StoryError(std::string(what) + ": the player does not face a PC (" + label_or(step, "?") + ", at " + pos_repr(pos) + ")");
        }
    };
    auto after_walk = [&](const std::string& what){
        if (out.empty() || type_of(out.back()) != "WALK"){
            throw StoryError(what + " (" + label_or(step, "?") + ")");
        }
    };
    if (has(step, "boxes")){
        faces_pc("boxes");
        after_walk("boxes: not after the walk to the PC");
        out.push_back(obj({{"type", "BOXES"}, {"label", label_or(step, "The PC's boxes")}}));
        return true;
    }
    if (const Json* b = step.get("level_trip")){
        faces_pc("level_trip");
        after_walk("level_trip: not after the walk to the PC");
        Pos start = pos;
        Steps sub = run_all(run, at(*b, "steps"));
        if (pos != start){
            throw StoryError("level_trip: the steps do not end in front of the PC they start at (" + label_or(step, "?")
                + ": " + pos_repr(pos) + ", not " + pos_repr(start) + ")");
        }
        bool exp = truthy(*b, "exp");
        if (exp){
            if (sub.empty() || type_of(sub.back()) != "WALK" || any_type(sub, {"RAISE"})
                || !any_type(sub, {"HEAL"}) || !any_type(sub, {"FLY"})
            ){
                throw StoryError("level_trip (exp): no RAISE, a nurse, a FLY, the last step a walk to the PC (" + label_or(step, "?") + ")");
            }
        }else if (sub.empty() || type_of(sub.back()) != "WALK" || count_type(sub, "RAISE") != 1
            || any_type(sub, {"SAVE", "FLY"})
        ){
            throw StoryError("level_trip: one RAISE, the last step a walk to the PC, no save or FLY (" + label_or(step, "?") + ")");
        }
        out.push_back(obj({
            {"type", "LEVEL_OUT"}, {"label", label_or(step, "Out of the box")}, {"p0", (int)sub.size() + 1},
            {"p1", exp ? 2 : truthy(*b, "friendship") ? 1 : 0},
        }));
        extend(out, sub);
        out.push_back(obj({{"type", "LEVEL_IN"}, {"label", str_or(*b, "in_label", "Into the box")}}));
        return true;
    }
    if (has(step, "buy_stones")){
        after_walk("buy_stones: not after the walk to the clerk");
        out.push_back(obj({{"type", "BUY_STONES"}, {"label", label_or(step, "Buy stones")}}));
        return true;
    }
    if (has(step, "stones")){
        faces_pc("stones");
        after_walk("stones: not after the walk to the PC");
        out.push_back(obj({{"type", "STONES"}, {"label", label_or(step, "Stones")}}));
        return true;
    }
    if (const Json* b = step.get("daycare_trip")){
        faces_pc("daycare_trip");
        after_walk("daycare_trip: not after the walk to the PC");
        Pos start = pos;
        Steps sub = run_all(run, at(*b, "steps"));
        if (pos != start){
            throw StoryError("daycare_trip: the steps do not end in front of the PC they start at (" + label_or(step, "?")
                + ": " + pos_repr(pos) + ", not " + pos_repr(start) + ")");
        }
        if (sub.empty() || type_of(sub.back()) != "WALK" || any_type(sub, {"SAVE", "HEAL", "FLY"})){
            throw StoryError("daycare_trip: walks and the Day Care's steps only, the last one a walk to the PC; no save, nurse or FLY ("
                + label_or(step, "?") + ")");
        }
        for (const char* kind : {"DAYCARE_GIVE", "DAYCARE_STORE", "DAYCARE_TAKE", "HATCH"}){
            if (count_type(sub, kind) != 1){
                throw StoryError(std::string("daycare_trip: 1 ") + kind + " step(s) (" + label_or(step, "?") + ")");
            }
        }
        out.push_back(obj({
            {"type", "DAYCARE_OUT"}, {"label", label_or(step, "Parents out of the boxes")},
            {"text", at(*b, "baby")}, {"p0", (int)sub.size() + 1}, {"p1", int_or(*b, "skip_if_boxes_have", 0)},
        }));
        extend(out, sub);
        out.push_back(obj({{"type", "DAYCARE_END"}, {"label", str_or(*b, "end_label", "The parents are back")}}));
        return true;
    }
    if (const Json* w = step.get("daycare_wait")){
        Steps sub = run_all(run, at(*w, "steps"));
        std::vector<size_t> men;
        bool bad = false;
        for (size_t i = 0; i < sub.size(); i++){
            if (type_of(sub[i]) == "DAYCARE_MAN"){
                men.push_back(i);
                const Json* p0 = sub[i].get("p0");
                if (p0 == nullptr || p0->as_int() != 0){
                    bad = true;
                }
            }
        }
        if (men.empty() || type_of(sub.back()) != "DAYCARE_MAN" || bad){
            throw StoryError("daycare_wait: rounds that end with the man who gives the egg (" + label_or(step, "?") + ")");
        }
        for (size_t i : men){
            sub[i]["p1"] = (int)(sub.size() - i - 1);
        }
        extend(out, sub);
        return true;
    }
    if (const Json* b = step.get("daycare_man")){
        std::string label = label_or(step, "The Day Care man");
        run_step(obj({
            {"talk", obj({{"map", at(*b, "map")}, {"xy", at(*b, "xy")}, {"mode", "plain"}, {"counter", false}, {"dirs", list1("up")}})},
            {"label", label},
        }), out);
        if (pos.f != UP){
            throw StoryError("daycare_man: the player does not face up at " + pos_repr(pos) + " (" + label + ")");
        }
        bool reject = str_or(*b, "mode", "") == "reject";
        out.push_back(obj({
            {"type", "DAYCARE_MAN"}, {"label", label}, {"p0", reject ? 1 : 0}, {"p2", 1}, {"p3", 1}, {"dir", "up"},
        }));
        if (reject){
            XY xy = xy_of(at(*b, "xy"));
            auto& blocked = state.extra_blocked[at(*b, "map").as_string()];
            blocked.insert(xy);
            blocked.emplace(xy.first, xy.second - 1);
            engine.invalidate();
        }
        return true;
    }
    if (has(step, "daycare_give") || has(step, "daycare_take")){
        std::string kind = has(step, "daycare_give") ? "DAYCARE_GIVE" : "DAYCARE_TAKE";
        std::string lower = has(step, "daycare_give") ? "daycare_give" : "daycare_take";
        after_walk(lower + ": not after the walk to the woman");
        out.push_back(obj({{"type", kind}, {"label", label_or(step, kind)}}));
        return true;
    }
    if (has(step, "daycare_store")){
        faces_pc("daycare_store");
        after_walk("daycare_store: not after the walk to the PC");
        out.push_back(obj({{"type", "DAYCARE_STORE"}, {"label", label_or(step, "The baby into a box")}}));
        return true;
    }
    if (has(step, "egg_room") || has(step, "egg_back")){
        bool room = has(step, "egg_room");
        faces_pc(room ? "egg_room" : "egg_back");
        after_walk(std::string(room ? "egg_room" : "egg_back") + ": not after the walk to the PC");
        out.push_back(obj({
            {"type", room ? "EGG_ROOM" : "EGG_BACK"},
            {"label", label_or(step, room ? "Room for the egg" : "The hatched one into the box")},
        }));
        return true;
    }
    if (const Json* b = step.get("box_trip")){
        faces_pc("box_trip");
        after_walk("box_trip: not after the walk to the PC");
        Pos start = pos;
        Steps sub = run_all(run, at(*b, "steps"));
        if (pos != start){
            throw StoryError("box_trip: the steps do not end in front of the PC they start at (" + label_or(step, "?")
                + ": " + pos_repr(pos) + ", not " + pos_repr(start) + ")");
        }
        if (sub.empty() || type_of(sub.back()) != "WALK" || any_type(sub, {"SAVE", "HEAL", "FLY"})){
            throw StoryError("box_trip: walks only, the last one to the PC; no save, nurse or FLY (" + label_or(step, "?") + ")");
        }
        const std::string& give = at(*b, "give").as_string();
        out.push_back(obj({
            {"type", "BOX_OUT"}, {"label", label_or(step, "Out of the box: " + give)},
            {"text", give}, {"p0", (int)sub.size() + 1},
        }));
        extend(out, sub);
        out.push_back(obj({{"type", "BOX_IN"}, {"label", str_or(*b, "in_label", "Into the box")}}));
        return true;
    }
    if (const Json* c = step.get("coins")){
        after_walk("coins: not after the walk to the clerk or the machine");
        static const std::map<std::string, int> modes{{"buy", 0}, {"play", 1}, {"prize", 2}, {"look", 3}, {"settle", 4}};
        const std::string& mode = at(*c, "mode").as_string();
        auto it = modes.find(mode);
        if (it == modes.end()){
            throw StoryError("coins: mode is buy, play, prize, look or settle (" + label_or(step, "?") + ")");
        }
        if (mode == "prize" && !truthy(*c, "species")){
            throw StoryError("coins: the prize needs a species (" + label_or(step, "?") + ")");
        }
        out.push_back(obj({
            {"type", "COINS"}, {"label", label_or(step, "Coins: " + mode)}, {"p0", it->second},
            {"p1", int_or(*c, "p1", 0)}, {"p2", int_or(*c, "p2", 0)}, {"text", str_or(*c, "species", "")},
        }));
        return true;
    }
    if (const Json* t = step.get("trade")){
        after_walk("trade: not after the walk to the trader");
        const std::string& species = t->as_string();
        out.push_back(obj({
            {"type", "TRADE"}, {"label", label_or(step, "Trade for " + species)},
            {"text", species}, {"p0", trade_holds_mail(d.root(), species) ? 1 : 0},
        }));
        return true;
    }
    if (const Json* g = step.get("got")){
        const std::string& species = g->as_string();
        if (out.empty() || type_of(out.back()) != "CUTSCENE" || int_or(out.back(), "p4", 0) != 1){
            throw StoryError("got: not after the scene that hands the Pokemon over (cutscene(..., gift=True)): "
                + label_or(step, species));
        }
        out.push_back(obj({{"type", "GOT"}, {"label", label_or(step, "Got " + species)}, {"text", species}}));
        return true;
    }
    if (has(step, "joined")){
        Steps sub = run_all(run, at(at(step, "joined"), "steps"));
        if (out.empty() || type_of(out.back()) != "CUTSCENE"){
            throw StoryError("joined: not after a cutscene (" + label_or(step, "?") + ")");
        }
        out.back()["p3"] = (int)sub.size();
        extend(out, sub);
        return true;
    }
    if (const Json* r = step.get("rematch")){
        std::string label = label_or(step, "Rematch");
        Pos spot = pos;
        if (spot.f == NO_DIR){
            throw StoryError("rematch: the facing at " + pos_repr(spot) + " is not known (" + label + ")");
        }
        //  "far" is [map, x, y].
        const auto& fj = at(*r, "far").items();
        Point farp(fj[0].as_string(), (int)fj[1].as_int(), (int)fj[2].as_int());
        Point here = spot.point();
        Steps sub;
        int64_t loops = at(*r, "loops").as_int();
        FaceMap fm{{here, spot.f}};
        for (int64_t k = 0; k < loops; k++){
            walk_to(Target({farp}), label + "_Walk" + std::to_string(k + 1), sub);
            walk_to(Target({here}), label + "_Back" + std::to_string(k + 1), sub, "STOP", NO_DIR, &fm);
        }
        if (!all_walks(sub)){
            throw StoryError("rematch: the walk must be plain walking: " + label);
        }
        std::vector<int> leg_ids = walk_legs(sub);
        int walked = 0;
        for (int l : leg_ids){
            for (const StoryRunData& run_ : legs[(size_t)l].runs){
                walked += run_.count;
            }
        }
        if (walked < 110){
            throw StoryError("rematch: the walk has " + std::to_string(walked) + " steps, the VS SEEKER needs 100: " + label);
        }
        pos = spot;
        Json rematch = obj({
            {"type", "REMATCH"}, {"label", label}, {"p0", at(*r, "wins")}, {"p1", at(*r, "minutes")},
            {"p2", at(*r, "prize")}, {"legs_to_grass", int_list(leg_ids)}, {"at", pos_json(spot)},
        });
        if (const Json* next = r->get("next")){
            //  A second trainer, a few steps from the first one, faced the same
            //  way: the same use of the VS SEEKER asks both. "next" is [map, x, y],
            //  where the player stands for them.
            const auto& nj = next->items();
            const Point there(nj[0].as_string(), (int)nj[1].as_int(), (int)nj[2].as_int());
            FaceMap nm{{there, spot.f}};
            Steps over;
            walk_to(Target({there}), label + "_Next", over, "STOP", NO_DIR, &nm);
            const std::vector<int> over_ids = all_walks(over) ? walk_legs(over) : std::vector<int>();
            Steps back;
            walk_to(Target({here}), label + "_First", back, "STOP", NO_DIR, &fm);
            const std::vector<int> back_ids = all_walks(back) ? walk_legs(back) : std::vector<int>();
            if (over_ids.empty() || back_ids.empty()){
                throw StoryError("rematch: the way to the second trainer must be plain walking: " + label);
            }
            pos = spot;
            rematch["p3"] = at(*r, "next_prize");
            rematch["legs_to_nurse"] = int_list(over_ids);
            rematch["legs_back"] = int_list(back_ids);
        }
        if (truthy(*r, "earn")){
            rematch["p4"] = 1;
        }
        out.push_back(rematch);
        return true;
    }
    return false;
}


//  Everything else: walks, talks, scenes, battles, saves.
bool Builder::run_step_misc(const Json& step, Steps& out){
    if (const Json* sm = step.get("smash")){
        const MapData& m = d.map(at(*sm, "map").as_string());
        XY xy = xy_of(at(*sm, "xy"));
        if (!engine.view(m).smash_rock(xy.first, xy.second)){
            throw StoryError("smash: no Rock Smash rock (left) at " + m.id + " (" + std::to_string(xy.first) + ", " + std::to_string(xy.second) + ")");
        }
        if (!state.ability("rock_smash")){
            throw StoryError("smash: no ROCK SMASH yet (" + label_or(step, "?") + ")");
        }
        FaceMap gf = interact_goals(m, xy.first, xy.second);
        std::set<Point> goals;
        for (const auto& kv : gf){
            goals.insert(kv.first);
        }
        walk_to(Target(goals), label_or(step, "Rock") + "_ToRock", out, "STOP", NO_DIR, &gf);
        out.push_back(obj({{"type", "TALK_YES"}, {"label", "Rock Smash"}}));
        out.push_back(obj({{"type", "WAIT"}, {"label", "Rock Smash animation"}, {"p0", 2500}}));
        state.smash_done[m.id].insert(xy);
        engine.invalidate();
        return true;
    }
    if (has(step, "outside")){
        if (!fly_map_type(d.map(pos.map).map_type)){
            walk_to(Target::of_maps(outdoor_maps()), label_or(step, "Out"), out);
        }
        return true;
    }
    if (const Json* s = step.get("seagallop")){
        out.push_back(obj({{"type", "SEAGALLOP"}, {"label", label_or(step, "Seagallop")}, {"p0", *s}}));
        return true;
    }
    if (const Json* f = step.get("field_move")){
        const Json* face = step.get("face");
        //  The program opens the menu of this party slot: a slot that never
        //  learned the move stops the story there.
        const auto slot = taught_slots.find(f->as_string());
        if (slot != taught_slots.end() && slot->second != at(step, "slot").as_int()){
            throw StoryError(label_or(step, "Field move") + ": " + f->as_string() + " was taught to party slot " + std::to_string(slot->second));
        }
        out.push_back(obj({
            {"type", "FIELD_MOVE"}, {"label", label_or(step, "Field move")}, {"p0", at(step, "slot")},
            {"text", *f}, {"dir", face == nullptr ? Json(nullptr) : *face},
        }));
        if (truthy(step, "face")){
            pos.f = dir_of(*face);
        }
        return true;
    }
    if (const Json* s = step.get("stop")){
        out.push_back(obj({{"type", "STOP"}, {"label", label_or(step, "Stop")}, {"text", *s}}));
        return true;
    }
    if (const Json* r = step.get("require_dex")){
        std::vector<std::string> owned;
        for (const Json& s : at(*r, "owned").items()){
            owned.push_back(s.as_string());
        }
        out.push_back(obj({
            {"type", "SKIP_IF_DEX"}, {"label", label_or(step, "Enough species")}, {"p0", 0},
            {"p1", at(*r, "count")}, {"p2", 1}, {"text", join(owned, ",")},
        }));
        return true;
    }
    if (const Json* s = step.get("set")){
        set_state(*s);
        return true;
    }
    if (const Json* p = step.get("pos")){
        const Json* f = p->get("facing");
        pos = Pos{at(*p, "map").as_string(), (int)at(*p, "x").as_int(), (int)at(*p, "y").as_int(),
                  f == nullptr ? (int)NO_DIR : dir_of(*f)};
        surfing = truthy(*p, "surfing");
        return true;
    }
    if (const Json* g = step.get("goto")){
        std::set<Point> goals;
        const std::string& map_id = at(*g, "map").as_string();
        for (const Json& t : at(*g, "tiles").items()){
            XY xy = xy_of(t);
            goals.emplace(map_id, xy.first, xy.second);
        }
        size_t legs_before = legs.size();
        std::string label = label_or(step, "Goto");
        walk_to(Target(goals), label, out, truthy(*g, "trigger") ? "TRIGGER" : "STOP", NO_DIR, nullptr, true);
        if (truthy(*g, "bump")){
            if (legs.size() == legs_before){
                throw StoryError("bump: no walk to " + label);
            }
            make_bump(label);
        }
        return true;
    }
    if (const Json* t = step.get("talk")){
        const MapData& m = d.map(at(*t, "map").as_string());
        XY txy = has(*t, "object") ? object_xy(m, at(*t, "object").as_string()) : xy_of(at(*t, "xy"));
        int tx = txy.first;
        int ty = txy.second;
        std::vector<int> dirs;
        if (truthy(*t, "dirs")){
            for (const Json& dj : at(*t, "dirs").items()){
                dirs.push_back(dir_of(dj));
            }
        }else if (!has(*t, "object")){
            dirs = sign_dirs(m, tx, ty);
        }
        FaceMap gf = interact_goals(m, tx, ty, dirs, truthy(*t, "counter"));
        std::set<Point> goals;
        for (const auto& kv : gf){
            goals.insert(kv.first);
        }
        std::string label = label_or(step, "Talk");
        std::string target_key;
        bool has_target = false;
        for (const MapObject& o : state_objects(state, m)){
            if (o.x == tx && o.y == ty){
                target_key = o.key;
                has_target = true;
            }
        }
        bool was_defeated = has_target && state.is_defeated(m, target_key);
        std::string mode = str_or(*t, "mode", "talk");
        bool turning = false;
        if (mode == "battle" && has_target && !was_defeated){
            for (const MapObject& o : state_objects(state, m)){
                if (o.key == target_key && o.trainer && o.sight > 0 && fixed_facing_of(o.movement) == NO_DIR){
                    turning = true;
                }
            }
        }
        if (turning){
            auto mc = maybe_came.find(m.id);
            if (mc != maybe_came.end() && mc->second.count(target_key)){
                warnings.push_back(segment_id + ": " + label + " may have come to the player earlier on this map");
            }
            if (emerald){
                goals = unseen_sides(goals, gf, m, target_key, label);
            }
        }
        //  Route to the adjacent tile, then face the target.
        walk_to(Target(goals), label, out, "STOP", NO_DIR, &gf, true);
        engine.approached = {-1, ""};
        std::optional<Approach> approach;
        if (mode == "battle" && has_target){
            if (!was_defeated && state.is_defeated(m, target_key)){
                //  The trainer saw us on the way: that was the battle.
                return true;
            }
            if (turning){
                approach = mark_approach(out, m, txy, target_key);
            }
            state.defeated.emplace(m.id, target_key);
            engine.invalidate();
        }
        static const std::map<std::string, const char*> kinds{
            {"talk", "TALK"}, {"yes", "TALK_YES"}, {"no", "TALK_NO"}, {"battle", "TALK"}, {"heal", "HEAL"}, {"plain", nullptr},
        };
        auto kt = kinds.find(mode);
        if (kt == kinds.end()){
            throw StoryError("talk: unknown mode " + mode);
        }
        if (kt->second != nullptr){
            std::string kind = kt->second;
            Json ts = obj({{"type", kind}, {"label", label}});
            const Json* alt = t->get("alt_xy");
            if (alt != nullptr && !alt->is_null() && (kind == "TALK" || kind == "TALK_YES" || kind == "TALK_NO")){
                Json more = talk_alt(m, txy, xy_of(*alt), label);
                for (const auto& kv : more.members()){
                    ts[kv.first] = kv.second;
                }
            }
            if (truthy(*t, "given")){
                if (kind != "TALK_YES"){
                    throw StoryError("talk: \"given\" is for mode \"yes\" (" + label + ")");
                }
                ts["p0"] = 1;
            }
            if (truthy(*t, "patience")){
                if ((kind != "TALK" && kind != "TALK_YES") || ts.get("p2") != nullptr){
                    throw StoryError("talk: \"patience\" is for a plain talk or a YES (" + label + ")");
                }
                ts["p1"] = at(*t, "patience").as_int();
            }
            out.push_back(ts);
        }
        if (mode == "battle"){
            out.push_back(obj({{"type", "BATTLE"}, {"label", label}, {"p0", 30000}}));
        }
        if (approach){
            emit_back(*approach, label, out);
        }
        return true;
    }
    if (const Json* c = step.get("cutscene")){
        Json cs = obj({
            {"type", "CUTSCENE"}, {"label", label_or(step, "Cutscene")}, {"p0", c->items()[0]}, {"p1", c->items()[1]},
            {"text", str_or(step, "answer", "") == "yes" ? "YES" : ""},
        });
        if (truthy(step, "battles")){
            cs["p2"] = at(step, "battles");
        }
        const int flags = (truthy(step, "gift") ? 1 : 0) | (truthy(step, "heals") ? 2 : 0);
        if (flags){
            cs["p4"] = flags;
        }
        out.push_back(cs);
        return true;
    }
    if (const Json* b = step.get("battle")){
        Json bt = obj({
            {"type", "BATTLE"}, {"label", label_or(step, "Battle")}, {"p0", *b},
            {"p1", truthy(step, "legendary") ? 2 : truthy(step, "flee") ? 1 : 0},
        });
        int flags = (truthy(step, "weaken") ? 1 : 0) | (truthy(step, "later") ? 4 : 0);
        if (flags){
            bt["p2"] = flags;
        }
        out.push_back(bt);
        return true;
    }
    if (const Json* h = step.get("hall_of_fame")){
        out.push_back(obj({{"type", "RESET"}, {"label", label_or(step, "Hall of Fame")}, {"p0", *h}}));
        postgame = true;
        has_saved_consumables = true;
        saved_items = state.items;
        saved_repel = state.repel_left;
        return true;
    }
    if (has(step, "reload")){
        out.push_back(obj({{"type", "RESET"}, {"label", label_or(step, "Reload")}, {"p0", 0}}));
        has_strength_used = false;
        if (has_saved_consumables){
            state.items = saved_items;
            state.repel_left = saved_repel;
            engine.invalidate();
        }
        return true;
    }
    if (has(step, "rival1")){
        out.push_back(obj({{"type", "SCRIPTED_BATTLE"}, {"label", label_or(step, "Rival")}}));
        return true;
    }
    if (const Json* h = step.get("heal")){
        const MapData& pc = d.map(h->as_string());
        XY n = nurse_xy(pc);
        FaceMap gf = interact_goals(pc, n.first, n.second, {UP}, true);
        std::set<Point> goals;
        for (const auto& kv : gf){
            goals.insert(kv.first);
        }
        const bool stands_there = goals.count(pos.point()) != 0;
        walk_to(Target(goals), label_or(step, "To nurse"), out, "STOP", NO_DIR, nullptr, true);
        if (stands_there && pos.f != UP){
            //  In front of the nurse already, after a talk to someone next to
            //  that tile (the VS SEEKER woman of Vermilion City): turn first.
            //  The program holds the stick up and presses A at the same time,
            //  and the game takes the A first: it goes to whoever is faced.
            Leg leg = new_leg(label_or(step, "To nurse") + "_Face");
            leg.face = UP;
            leg.end = "INTERACT";
            close_leg(leg, out);
        }
        pos.f = UP;
        out.push_back(obj({{"type", "HEAL"}, {"label", "Heal at " + pc.name}, {"at", pos_json(pos)}}));
        return true;
    }
    if (has(step, "grind")){
        no_repel_here("grind");
        grind(step, out);
        return true;
    }
    if (const Json* s = step.get("save")){
        out.push_back(obj({{"type", "SAVE"}, {"label", "Save"}, {"p0", truthy(*s, "dex") ? 1 : 0}, {"at", pos_json(pos)}}));
        has_saved_consumables = true;
        saved_items = state.items;
        saved_repel = state.repel_left;
        return true;
    }
    if (const Json* t = step.get("teach")){
        const std::string& move = at(*t, "move").as_string();
        const bool tm = truthy(*t, "tm");
        Json taught = obj({
            {"type", "TEACH_HM"}, {"label", "Teach " + (tm ? move.substr(0, move.find('|')) : move)}, {"p0", at(*t, "hm_rank")},
            {"p1", at(*t, "party_slot")}, {"p2", int_or(*t, "forget", -1)}, {"text", move},
        });
        if (tm){
            taught["p3"] = 1;
        }
        out.push_back(taught);
        taught_slots[move.substr(0, move.find('|'))] = at(*t, "party_slot").as_int();
        return true;
    }
    if (has(step, "catch")){
        no_repel_here("catch");
        catch_step(step, out);
        return true;
    }
    if (has(step, "dex")){
        no_repel_here("dex");
        dex(step, out);
        return true;
    }
    if (has(step, "roam")){
        no_repel_here("roam");
        roam(step, out);
        return true;
    }
    if (const Json* e = step.get("elevator")){
        const MapData& m = d.map(at(*e, "map").as_string());
        std::string label = label_or(step, "Elevator");
        XY panel = xy_of(at(*e, "panel"));
        FaceMap gf = interact_goals(m, panel.first, panel.second);
        std::set<Point> goals;
        for (const auto& kv : gf){
            goals.insert(kv.first);
        }
        walk_to(Target(goals), label + "_Panel", out, "STOP", NO_DIR, &gf);
        out.push_back(obj({{"type", "ELEVATOR"}, {"label", label}, {"p0", at(*e, "from")}, {"p1", at(*e, "to")}}));
        XY ex = xy_of(at(*e, "exit"));
        walk_to(Target({Point(m.id, ex.first, ex.second)}), label + "_Exit", out);
        Leg leg = new_leg(label + "_Out");
        leg.push = dir_of(at(*e, "push"));
        leg.end = "WARP_PUSH";
        const auto& dest = at(*e, "dest").items();
        std::string dm = dest[0].as_string();
        leg.warp_to = dm;
        leg.dest_dark = gd.dark_maps.count(dm) != 0;
        leg.preview = d.warp_preview(m.id, dm);
        close_leg(leg, out);
        leave_map(m.id);
        pos = Pos{dm, (int)dest[1].as_int(), (int)dest[2].as_int(), dir_of(dest[3])};
        return true;
    }
    if (has(step, "probe")){
        probe(step, out);
        return true;
    }
    if (const Json* tv = step.get("trigger_var")){
        const MapData& m = d.map(at(*tv, "map").as_string());
        const std::string& var = at(*tv, "var").as_string();
        int64_t value = at(*tv, "value").as_int();
        std::set<Point> tiles;
        for (const Json& e : m.coord_events.items()){
            const Json* v = e.get("var");
            if (v == nullptr || !v->is_string() || v->as_string() != var){
                continue;
            }
            const Json* vv = e.get("var_value");
            std::string text = vv == nullptr ? "0" : vv->is_string() ? vv->as_string() : vv->dump();
            int64_t n = 0;
            if (python_int0(text, n) && n == value){
                tiles.emplace(m.id, (int)e.get("x")->as_int(), (int)e.get("y")->as_int());
            }
        }
        if (tiles.empty()){
            throw StoryError("No trigger " + var + "=" + std::to_string(value) + " on " + m.id);
        }
        walk_to(Target(tiles), label_or(step, "Trigger"), out, "TRIGGER");
        return true;
    }
    if (const Json* t = step.get("team")){
        out.push_back(obj({{"type", "TEAM"}, {"label", label_or(step, "Team")}, {"p0", *t}, {"at", pos_json(pos)}}));
        return true;
    }
    if (const Json* u = step.get("use_item")){
        Json ui = obj({{"type", "USE_ITEM"}, {"label", label_or(step, "Use item")}, {"p0", at(*u, "slot")}, {"text", at(*u, "words")}});
        if (truthy(*u, "give")){
            ui["p1"] = 1;
        }else if (truthy(*u, "if_there")){
            ui["p1"] = 2;
        }
        out.push_back(ui);
        return true;
    }
    if (const Json* b = step.get("buy")){
        Json bought = obj({{"type", "BUY"}, {"label", label_or(step, "Buy")}, {"p0", at(*b, "index")}, {"p1", at(*b, "quantity")}});
        if (truthy(*b, "wins")){
            bought["p4"] = at(*b, "wins");
        }
        if (truthy(*b, "keep")){
            if (truthy(*b, "kind") || at(*b, "keep").as_int() < 1000){
                throw StoryError("buy: \"keep\" is 1000 or more, and not for the healing items (" + label_or(step, "Buy") + ")");
            }
            bought["p3"] = at(*b, "keep");
        }
        if (truthy(*b, "kind")){
            const std::string& kind = at(*b, "kind").as_string();
            if (kind != "revive" && kind != "restore"){
                throw StoryError("buy: kind " + kind);
            }
            bought["p2"] = kind == "revive" ? 1 : 2;
            if (truthy(*b, "up_to")){
                bought["p3"] = 1;
            }
        }
        out.push_back(bought);
        if (truthy(*b, "item")){
            state.items[at(*b, "item").as_string()] += at(*b, "quantity").as_int();
        }
        return true;
    }
    if (const Json* h = step.get("heal_items")){
        static const std::map<std::string, int> modes{{"after_legendary", 1}, {"league_again", 2}, {"league_again_last", 3}};
        auto it = h->is_string() ? modes.find(h->as_string()) : modes.end();
        Json healed = obj({
            {"type", "HEAL_ITEMS"}, {"label", label_or(step, "Heal with items")},
            {"p0", it == modes.end() ? 0 : it->second},
        });
        if (truthy(step, "short_pp")){
            healed["p1"] = 1;
        }
        out.push_back(healed);
        return true;
    }
    if (has(step, "boulder")){
        boulder_puzzle(step, out);
        return true;
    }
    if (has(step, "switch_puzzle")){
        switch_puzzle(step, out);
        return true;
    }
    if (has(step, "oscillate")){
        oscillate(step, out);
        return true;
    }
    if (const Json* w = step.get("wait")){
        out.push_back(obj({{"type", "WAIT"}, {"label", label_or(step, "Wait")}, {"p0", *w}}));
        return true;
    }
    if (const Json* p = step.get("puzzle")){
        out.push_back(obj({{"type", "PUZZLE"}, {"label", *p}, {"text", *p}}));
        return true;
    }
    if (const Json* p = step.get("press")){
        out.push_back(obj({
            {"type", "PRESS"}, {"label", label_or(step, "Press")}, {"text", at(*p, "button")},
            {"p0", int_or(*p, "times", 1)}, {"p1", int_or(*p, "wait", 800)},
        }));
        return true;
    }
    return false;
}


//  Walk back and forth until a script starts (or for a count: PACE, HATCH,
//  DAYCARE_WALK) along the longest straight line with a wall at both ends.
void Builder::oscillate(const Json& step, Steps& out){
    const Json& o = at(step, "oscillate");
    const MapData& m = d.map(at(o, "map").as_string());
    const MapView& v = engine.view(m);
    auto plain = [&](int x, int y){
        if (!m.in_bounds(x, y)){
            return false;
        }
        Tile t = v.tile(x, y);
        if (t.collision || t.encounter || v.blocked(x, y) || v.has_sight(x, y) || v.trigger(x, y)){
            return false;
        }
        static const int D[9][2] = {{0, 0}, {0, 1}, {0, -1}, {1, 0}, {-1, 0}, {0, 2}, {0, -2}, {2, 0}, {-2, 0}};
        for (const auto& dd : D){
            if (m.warp_at(x + dd[0], y + dd[1]) >= 0){
                return false;
            }
        }
        return true;
    };
    auto wall = [&](int x, int y){
        if (!m.in_bounds(x, y)){
            return true;
        }
        return v.tile(x, y).collision != 0 && !v.trigger(x, y);
    };
    int64_t max_len = int_or(o, "max_len", 16);
    bool found = false;
    int best_n = 0;
    FaceMap best_ends;
    std::set<std::tuple<int, int, int>> seen;
    for (const Json& tj : at(o, "tiles").items()){
        XY txy = xy_of(tj);
        int tx = txy.first;
        int ty = txy.second;
        if (!plain(tx, ty)){
            continue;
        }
        Tile t0 = v.tile(tx, ty);
        auto same = [&](int x, int y){
            if (!plain(x, y)){
                return false;
            }
            Tile tn = v.tile(x, y);
            return tn.elevation == t0.elevation && tn.behavior == t0.behavior;
        };
        for (int dname : {(int)RIGHT, (int)DOWN}){
            int dx = DX[dname];
            int dy = DY[dname];
            int x = tx;
            int y = ty;
            while (same(x - dx, y - dy)){
                x -= dx;
                y -= dy;
            }
            if (!seen.emplace(x, y, dname).second){
                continue;
            }
            int n = 1;
            while (same(x + dx * n, y + dy * n)){
                n++;
            }
            if (n < 3 || n > max_len || !wall(x - dx, y - dy) || !wall(x + dx * n, y + dy * n)){
                continue;
            }
            FaceMap ends{
                {Point(m.id, x, y), dname},
                {Point(m.id, x + dx * (n - 1), y + dy * (n - 1)), opposite(dname)},
            };
            std::set<Point> goals;
            for (const auto& kv : ends){
                goals.insert(kv.first);
            }
            if (!route_cost(Target(goals))){
                continue;
            }
            if (!found || n > best_n){
                found = true;
                best_n = n;
                best_ends = ends;
            }
        }
    }
    std::string label = label_or(step, "Oscillate");
    if (found){
        std::set<Point> goals;
        for (const auto& kv : best_ends){
            goals.insert(kv.first);
        }
        walk_to(Target(goals), label_or(step, "Oscillate") + "_ToLine", out);
        int dir = best_ends.at(pos.point());
        Json at_json = {Json(pos.map), Json(pos.x), Json(pos.y), Json(dir_name(opposite(dir)))};
        if (const Json* h = o.get("hatch"); h != nullptr && h->truthy()){
            out.push_back(obj({
                {"type", "HATCH"}, {"label", label_or(step, "Hatch")}, {"dir", dir_name(dir)},
                {"p0", (at(*h, "cycles").as_int() + 1) * 255 + int_or(*h, "margin", 800)}, {"p1", best_n},
                {"text", at(*h, "species")}, {"at", at_json},
            }));
            pos.f = opposite(dir);
            return;
        }
        if (const Json* dc = o.get("daycare"); dc != nullptr && dc->truthy()){
            out.push_back(obj({
                {"type", "DAYCARE_WALK"}, {"label", label_or(step, "Walk")}, {"dir", dir_name(dir)},
                {"p0", at(*dc, "steps")}, {"p1", best_n}, {"at", at_json},
            }));
            pos.f = opposite(dir);
            return;
        }
        if (truthy(o, "pace")){
            out.push_back(obj({
                {"type", "PACE"}, {"label", label_or(step, "Pace")}, {"dir", dir_name(dir)},
                {"p1", best_n}, {"at", at_json},
            }));
            pos.f = opposite(dir);
            return;
        }
        out.push_back(obj({
            {"type", "OSCILLATE"}, {"label", label}, {"dir", dir_name(dir)},
            {"p0", int_or(o, "max_ms", 600000)}, {"p1", best_n},
        }));
        return;
    }
    if (truthy(o, "pace") || truthy(o, "hatch") || truthy(o, "daycare")){
        throw StoryError("pace: no straight line with a wall at both ends on " + m.id + " (" + label_or(step, "Pace") + ")");
    }
    FaceMap spots;
    for (const Json& tj : at(o, "tiles").items()){
        XY xy = xy_of(tj);
        int x = xy.first;
        int y = xy.second;
        if (!plain(x, y)){
            continue;
        }
        Tile t = v.tile(x, y);
        for (int dir = 0; dir < 4; dir++){
            int nx = x + DX[dir];
            int ny = y + DY[dir];
            if (!plain(nx, ny)){
                continue;
            }
            Tile tn = v.tile(nx, ny);
            if (tn.behavior != t.behavior || tn.elevation != t.elevation){
                continue;
            }
            spots[Point(m.id, x, y)] = dir;
            break;
        }
    }
    if (spots.empty()){
        throw StoryError("No place to walk back and forth on " + m.id);
    }
    std::set<Point> goals;
    for (const auto& kv : spots){
        goals.insert(kv.first);
    }
    walk_to(Target(goals), label + "_ToSpot", out);
    out.push_back(obj({
        {"type", "OSCILLATE"}, {"label", label}, {"text", dir_name(spots.at(pos.point()))},
        {"p0", int_or(o, "max_ms", 600000)},
    }));
}



}
}
