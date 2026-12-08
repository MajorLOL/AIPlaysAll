/*  FRLG Story Generator: the story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


namespace{

//  From here on the story flies (the Indigo Plateau is out of reach on
//  foot once Victory Road is reset, the places are far apart): with
//  another starter (no Pokemon of its team learns FLY) these segments only
//  stop the program.
Json fly_only(const Json& segments){
    Json others = Json::array();
    for (const std::string& v : STARTERS){
        if (!can_fly(v)){
            others.push_back(v);
        }
    }
    Json out = Json::array();
    for (const Json& s : segments.items()){
        Json seg = s;
        seg["steps"] = L(
            only(strings(FLY_VARIANTS), seg["steps"]),
            only(others, L(obj({
                {"stop", "The story after the Sevii Islands (the National POKeDEX) is only "
                         "played with Charmander so far (it needs FLY)."},
                {"label", "Not with this starter"},
            })))
        );
        out.push_back(std::move(seg));
    }
    return out;
}

Json build(){
    //  One chapter after the other, as Python builds them (the operands of a
    //  + have no order of their own in C++), each named when it fails.
    Json (*const chapters[])() = {
        CHAPTER0, CHAPTER1, CHAPTER2, CHAPTER3, CHAPTER4, CHAPTER5, CHAPTER6, CHAPTER7, CHAPTER8, CHAPTER9, CHAPTER10,
        CHAPTER11, CHAPTER12, CHAPTER13, CHAPTER14, CHAPTER15, CHAPTER16, CHAPTER17, CHAPTER18, CHAPTER19, CHAPTER20,
    };
    Json segments = arr();
    Json fly = arr();
    for (size_t c = 0; c < sizeof(chapters) / sizeof(chapters[0]); c++){
        Json chapter;
        try{
            chapter = chapters[c]();
        }catch (const std::exception& e){
            throw std::runtime_error("Chapter " + std::to_string(c) + ": " + e.what());
        }
        if (c < 13){
            segments += chapter;
        }else{
            fly += chapter;
        }
    }
    segments += fly_only(fly);

    //  Metatiles that map scripts change when a map loads (ON_LOAD
    //  setmetatile), in their state at the start of the game.
    Json initial_state = obj({
        {"script_tiles", {
            {"MAP_CELADON_CITY_GAME_CORNER", "CeladonCity_GameCorner_EventScript_HideRocketHideout"},
            {"MAP_ROCKET_HIDEOUT_B1F", "RocketHideout_B1F_EventScript_SetBarrier"},
            {"MAP_ROCKET_HIDEOUT_B4F", "RocketHideout_B4F_EventScript_SetBarrier"},
            //  Victory Road: a rock barrier on each floor until a boulder is
            //  pushed onto its floor switch (VAR_MAP_SCENE_VICTORY_ROAD_*). The
            //  3F one at (12, 12) stood in the route to that floor's boulder.
            {"MAP_VICTORY_ROAD_1F", "VictoryRoad_1F_EventScript_SetRockBarrier"},
            {"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_SetRockBarrier1"},
            {"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_SetRockBarrier2"},
            {"MAP_VICTORY_ROAD_3F", "VictoryRoad_3F_EventScript_SetRockBarrier"},
        }},
    });
    return obj({{"segments", segments}, {"initial_state", initial_state}});
}

}

const Json& story_spec(){
    static const Json spec = build();
    return spec;
}



}
}
}
