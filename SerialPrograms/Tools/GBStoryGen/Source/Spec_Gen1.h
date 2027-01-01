/*  Game Boy Story Generator: what the stories of Red, Blue and Yellow share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Yellow has the same world as Red and Blue, with a few other people in it and
 *  another team. Each function is a segment of both stories; "plan" says who
 *  is in the team, and "prepare" is what is trained and bought before.
 *
 */

#ifndef GBStoryGen_Spec_Gen1_H
#define GBStoryGen_Spec_Gen1_H

#include <string>
#include <vector>
#include "Spec.h"

namespace GBStoryGen{
namespace Gen1{


struct Plan{
    bool yellow = false;
    //  Who learns the moves for the way ("PARAS|ODDISH").
    std::string cut;
    std::string fly;
    std::string surf;
    std::string strength;
};

using Steps = std::vector<Step>;

//  The steps one after the other.
Steps join(std::initializer_list<Steps> parts);
//  A battle with somebody who does not have to be fought: for the experience.
Step also_fight(const std::string& map, const std::string& person, const std::string& event_name, const std::string& label);
//  An item ball. "flag" is its toggle.
Step pick_up(const std::string& map, const std::string& person, const std::string& flag, const std::string& label);
//  A TM that makes somebody better, but that the story does not need.
Step better(const std::string& machine, const std::string& who);


//  Chapter 0: the parcel for Professor Oak.
Segment parcel();
Segment pokedex();

//  Chapter 2: Mt. Moon.
Segment fossil(const Steps& prepare, const Steps& inside);
Segment to_cerulean(const Plan& plan);

//  Chapter 3: Bill, Vermilion City, the S.S. Anne.
Segment bill(const Steps& prepare);
Segment to_vermilion(const Steps& dig);
Segment body_slam();
Segment crew();
Segment ss_anne(const Plan& plan);

//  Chapter 4: two badges.
Segment route_11();
Segment misty(const Steps& prepare);
Segment surge(const Steps& prepare);

//  Chapter 5: the Rock Tunnel.
Segment to_lavender(const Steps& prepare);
Segment to_celadon();

//  Chapter 6: Celadon City.
Segment drinks(const Steps& ice_beam);
Segment hm_fly(const Plan& plan);
Segment game_corner();
Segment lift_key(const Plan& plan);
Segment silph_scope(const Plan& plan);
Segment erika(const Steps& prepare);

//  Chapter 7: the Pokemon Tower.
Segment tower_rival();
Segment marowak();
Segment poke_flute(const Plan& plan);

//  Chapter 8: Silph Co.
Segment card_key(const Steps& prepare);
Segment silph_guards();
//  "machines": what is picked up and taught on the way.
Segment silph_rival(const Steps& machines);
Segment silph_giovanni(const Plan& plan);

//  Chapter 9: Fuchsia City.
Segment snorlax();
Segment route_13();
Segment to_fuchsia();
Segment safari_zone(const Plan& plan);
Segment koga(const Steps& prepare);

//  Chapter 10: Cinnabar Island.
Segment to_cinnabar();
Segment secret_key();
Segment blaine(const Steps& prepare);

//  Chapter 11: the last two badges.
Segment sabrina(const Steps& prepare);
Segment viridian_giovanni(const Steps& prepare);

//  Chapter 12: the League.
Segment last_rival(const Steps& prepare);
Segment route_23(const Steps& prepare);
Segment victory_road();
Segment elite_four(const Steps& prepare);

//  The same segment in another place of the other story: its number is another one.
Segment renumbered(Segment segment, const std::string& id);

//  The titles of the chapters, the same in both.
std::vector<std::string> chapters();


}
}
#endif
