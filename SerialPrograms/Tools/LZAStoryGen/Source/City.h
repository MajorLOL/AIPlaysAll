/*  Legends: Z-A Story Generator: Lumiose City
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Turns the map of tuchandra/plza (a picture and lists of ladders, lifts and
 *  wild zones) into what a square metre of the city is, in the metres that the
 *  game itself counts in.
 *
 */

#ifndef PokemonAutomation_LZAStoryGen_City_H
#define PokemonAutomation_LZAStoryGen_City_H

#include <optional>
#include <string>
#include <vector>
#include "../../FRLGStoryGen/Source/Json.h"

namespace PokemonAutomation{
namespace LZAStoryGen{


//  Metres. The game's x grows to the west and its z to the north, with the
//  city at x and z below 0: east = -x, south = -z.
struct Place{
    double east = 0;
    double south = 0;
};
double metres_between(const Place& a, const Place& b);
//  0 = north, 90 = east.
Place moved(const Place& place, double degrees, double metres);
//  A tenth of a metre or a degree. Half a tenth goes up, also when the last bits
//  of a calculation differ, as those of a sine do between two computers.
double rounded(double value);

//  The ground, a letter per square metre: s street, g grass, z wild zone,
//  b building, w water, l line (a curb, steps), x wall (the outline of a
//  building, a railing), o outside the city, and p a passage: drawn as a
//  building or a wall, but the player walks through it.
struct City{
    //  The place of the first letter of the first row.
    static constexpr int LEFT = -25;
    static constexpr int TOP = -25;
    static constexpr int SIDE = 1060;

    std::vector<std::string> rows;

    struct Ladder{
        Place place;
        //  Which way the player looks while climbing; none when the map does
        //  not tell which side of the ladder the wall is.
        std::optional<double> degrees;
    };
    std::vector<Ladder> ladders;
    std::vector<Place> holovators;

    struct FlyPoint{
        std::string name;
        std::string kind;
        Place place;
    };
    std::vector<FlyPoint> fly_points;

    struct Zone{
        int number = 0;
        Place middle;
        int lowest_level = 0;
        int highest_level = 0;
    };
    std::vector<Zone> zones;

    //  Outside for a place that is not on the map.
    char ground(const Place& place) const;
};

//  `folder`: a checkout of tuchandra/plza. `passages`: Story/passages.json.
City read_city(const std::string& folder, const std::string& passages);

//  What the program reads, and `check` and `story`.
FRLGStoryGen::Json city_json(const City& city);
City city_from_json(const FRLGStoryGen::Json& json);



}
}
#endif
