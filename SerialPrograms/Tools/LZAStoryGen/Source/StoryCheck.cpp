/*  Legends: Z-A Story Generator: the ways of the story, tried on the map
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Story.h"
#include "Streets.h"

namespace PokemonAutomation{
namespace LZAStoryGen{


namespace{


//  In metres.
constexpr double STRAIGHT_ON = 60;      //  The longest step without the map.
constexpr double TO_LADDER = 3;
constexpr double TO_LIFT = 6;
constexpr double TO_BUILDING = 2;       //  A step on a roof ends on one.
constexpr double WAY_TO_PART = 12;      //  The last step to "at".
constexpr double DOOR = 10;             //  "at" is often a door in a building.
//  In degrees: how far the story may differ from the map about a ladder.
constexpr double LADDER_TURN = 60;


std::string metres_text(double metres){
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f", metres);
    return text;
}
std::string place_text(const Place& place){
    return "[" + metres_text(place.east) + ", " + metres_text(place.south) + "]";
}

double turn_between(double a, double b){
    return std::abs(std::remainder(a - b, 360.0));
}

const City::Ladder* nearest(const std::vector<City::Ladder>& ladders, const Place& place){
    const auto found = std::min_element(ladders.begin(), ladders.end(), [&](const City::Ladder& a, const City::Ladder& b){
        return metres_between(a.place, place) < metres_between(b.place, place);
    });
    return found == ladders.end() ? nullptr : &*found;
}

bool building_within(const City& city, const Place& place, double reach){
    for (double down = -reach; down <= reach; down += 0.5){
        for (double right = -reach; right <= reach; right += 0.5){
            if (std::hypot(right, down) <= reach && city.ground({place.east + right, place.south + down}) == 'b'){
                return true;
            }
        }
    }
    return false;
}

//  At least half of the metres are on buildings. `skipped`: not counted at the
//  beginning, as next to a ladder or a lift that stands on the street.
bool mostly_on_buildings(const City& city, const Place& from, const Place& to, double skipped){
    constexpr double SAMPLE = 0.5;
    const double metres = metres_between(from, to);
    int building = 0;
    int other = 0;
    for (double along = 0; along <= metres; along += SAMPLE){
        const double part = metres > 0 ? along / metres : 0;
        const char ground = city.ground({from.east + (to.east - from.east) * part, from.south + (to.south - from.south) * part});
        if (ground == 'b'){
            building++;
        }else if (ground != 'l' && ground != 'x' && along >= skipped){
            other++;
        }
    }
    return building >= other;
}


//  Walks a way step by step, and tells what does not go.
class Walk{
public:
    Walk(const City& city, const Streets& streets, const Mission& mission, const Part& part, const std::string& way, Mistakes& mistakes)
        : m_city(city)
        , m_streets(streets)
        , m_mission(mission)
        , m_part(part)
        , m_way(way)
        , m_mistakes(mistakes)
        , m_here(streets.start())
    {}

    void take(Step& step, size_t number){
        m_who = m_way + ", step " + std::to_string(number + 1) + " (" + name_of(step.kind) + ")";
        m_placed = step.whole;
        if (!step.whole){
            m_on = On::NOT_KNOWN;
            m_first = false;
            return;
        }
        if (m_city.ground(step.place) == 'o'){
            mistake(place_text(step.place) + " is not in the city");
        }
        switch (step.kind){
        case Step::Kind::WALK:
            if (m_on == On::ROOF){
                mistake("the player is on a roof there: a drop or a glide has to come before it");
            }else if (m_on != On::NOT_KNOWN){
                through_streets(step.place);
            }
            arrive(step.place, m_streets.open_ground(step.place, Streets::BESIDE) ? On::STREETS : On::NOT_KNOWN);
            break;
        case Step::Kind::LINE:
            if (m_first){
                through_streets(step.place, ": a \"walk\" to where the line begins has to come first");
            }else{
                straight_on(step.place);
            }
            arrive(step.place, ground_at(step.place));
            break;
        case Step::Kind::ROOF:
            if (m_on == On::STREETS){
                mistake("the player is in the streets there: a ladder, a lift or a \"line\" up some stairs has to come before it");
            }else if (straight_on(step.place) && m_on != On::NOT_KNOWN && !mostly_on_buildings(m_city, m_here, step.place, m_skipped)){
                mistake("more than half of the metres to " + place_text(step.place) + " are not on buildings");
            }
            if (!building_within(m_city, step.place, TO_BUILDING)){
                mistake("no building at " + place_text(step.place));
            }
            arrive(step.place, On::ROOF);
            break;
        case Step::Kind::CLIMB:
            climb(step);
            break;
        case Step::Kind::LIFT:{
            const bool known = std::any_of(m_city.holovators.begin(), m_city.holovators.end(), [&](const Place& place){
                return metres_between(place, step.place) <= TO_LIFT;
            });
            if (!known){
                mistake("no Holovator within " + metres_text(TO_LIFT) + " metres of " + place_text(step.place));
            }
            on_foot(step.place);
            arrive(step.place, On::ROOF, TO_LIFT);
            break;
        }
        case Step::Kind::DROP:
        case Step::Kind::GLIDE:
            if (m_first){
                mistake("a way starts in the streets: the player has to get up first");
            }else if (step.kind == Step::Kind::DROP){
                straight_on(step.place);
            }
            arrive(step.place, ground_at(step.place));
            break;
        case Step::Kind::HIT:
        case Step::Kind::PRESS:
            on_foot(step.place);
            arrive(step.place, m_on == On::STREETS && !m_streets.open_ground(step.place, Streets::BESIDE) ? On::NOT_KNOWN : m_on);
            break;
        }
        m_first = false;
    }

    //  The way ends at its part.
    void finish(const Place& at){
        m_who = m_way;
        if (!m_placed){
            return;
        }
        const double metres = metres_between(m_here, at);
        if (metres > WAY_TO_PART){
            mistake("ends " + metres_text(metres) + " metres from \"at\", more than " + metres_text(WAY_TO_PART));
        }else if (m_on == On::STREETS){
            through_streets(at, "", DOOR);
        }
    }

    const Streets::Route& walked() const{
        return m_walked;
    }

private:
    enum class On{
        STREETS,
        ROOF,
        //  Where a roof and a street are side by side on the map.
        EDGE,
        //  After a step that is wrong: what follows from it is not told too.
        NOT_KNOWN,
    };

    void mistake(const std::string& what) const{
        m_mistakes.add(m_mission, m_part, m_who + ": " + what);
    }

    void arrive(const Place& place, On on, double skipped = 0){
        m_here = place;
        m_on = on;
        m_skipped = skipped;
    }

    On ground_at(const Place& place) const{
        const bool open = m_streets.open_ground(place, 1.5);
        const bool building = building_within(m_city, place, TO_BUILDING);
        return open && building ? On::EDGE : open ? On::STREETS : On::ROOF;
    }

    bool find_way(const Place& to, double reach){
        const std::optional<Streets::Route> route = m_streets.way(m_here, to, reach);
        if (route){
            m_walked.metres += route->metres;
            m_walked.narrow_metres += route->narrow_metres;
        }
        return route.has_value();
    }
    void through_streets(const Place& to, const std::string& hint = "", double reach = Streets::BESIDE){
        if (find_way(to, reach)){
            return;
        }
        if (!m_streets.open_ground(to, reach)){
            mistake("no open ground within " + metres_text(reach) + " metres of " + place_text(to) + hint);
        }else{
            mistake("no way through the streets from " + place_text(m_here) + " to " + place_text(to) + hint);
        }
    }
    bool straight_on(const Place& to) const{
        const double metres = metres_between(m_here, to);
        if (m_on != On::NOT_KNOWN && metres > STRAIGHT_ON){
            mistake(place_text(to) + " is " + metres_text(metres) + " metres from the place before, more than " + metres_text(STRAIGHT_ON));
            return false;
        }
        return true;
    }
    //  Through the streets, or straight on when the player is on a roof.
    void on_foot(const Place& to){
        switch (m_on){
        case On::STREETS:
            through_streets(to);
            break;
        case On::EDGE:
            if (!find_way(to, Streets::BESIDE)){
                straight_on(to);
            }
            break;
        case On::ROOF:
            straight_on(to);
            break;
        case On::NOT_KNOWN:
            break;
        }
    }

    void climb(Step& step){
        if (!step.mapped){
            on_foot(moved(step.place, *step.degrees, -1.5));
            arrive(step.place, On::ROOF, TO_LADDER);
            return;
        }
        const City::Ladder* const ladder = nearest(m_city.ladders, step.place);
        if (ladder == nullptr || metres_between(ladder->place, step.place) > TO_LADDER){
            mistake("no ladder within " + metres_text(TO_LADDER) + " metres of " + place_text(step.place) +
                (ladder == nullptr ? "" : "; the nearest is at " + place_text(ladder->place)));
            arrive(step.place, On::NOT_KNOWN);
            return;
        }
        step.place = ladder->place;
        if (!step.degrees){
            step.degrees = ladder->degrees;
            if (!step.degrees){
                mistake("the map does not tell which way the player looks on this ladder: write it as the last value of the step");
                arrive(step.place, On::NOT_KNOWN);
                return;
            }
        }else if (ladder->degrees && turn_between(*step.degrees, *ladder->degrees) > LADDER_TURN){
            mistake("the player looks to " + metres_text(*ladder->degrees) + " degrees on this ladder by the map, not to " +
                metres_text(*step.degrees));
        }
        on_foot(moved(step.place, *step.degrees, -1.5));
        arrive(step.place, On::ROOF, TO_LADDER);
    }

    const City& m_city;
    const Streets& m_streets;
    const Mission& m_mission;
    const Part& m_part;
    const std::string& m_way;
    Mistakes& m_mistakes;

    std::string m_who;
    bool m_first = true;
    //  The last step has a place.
    bool m_placed = false;
    On m_on = On::STREETS;
    Place m_here;
    double m_skipped = 0;
    Streets::Route m_walked;
};


} // namespace


std::vector<std::string> check_ways(std::vector<Mission>& missions, const City& city, Mistakes& mistakes){
    const Streets streets(city);
    std::vector<std::string> lines;
    for (Mission& mission : missions){
        for (Part& part : mission.parts){
            if (part.at && city.ground(*part.at) == 'o'){
                mistakes.add(mission, part, "\"at\" " + place_text(*part.at) + " is not in the city");
                continue;
            }
            if (part.at && part.ways.empty() && !streets.way(streets.start(), *part.at, DOOR)){
                mistakes.add(mission, part,
                    "no way through the streets to within " + metres_text(DOOR) + " metres of \"at\" " + place_text(*part.at) +
                    ": it needs \"ways\", or a passage is missing"
                );
            }
            for (size_t c = 0; c < part.ways.size(); c++){
                const std::string which = "way " + std::to_string(c + 1);
                Walk walk(city, streets, mission, part, which, mistakes);
                for (size_t i = 0; i < part.ways[c].size(); i++){
                    walk.take(part.ways[c][i], i);
                }
                if (part.at && !part.ways[c].empty()){
                    walk.finish(*part.at);
                }
                lines.push_back(
                    "Mission " + std::to_string(mission.number) + ", \"" + part.name + "\", " + which + ": " +
                    metres_text(walk.walked().metres) + " metres through the streets from " + place_text(streets.start()) + ", " +
                    metres_text(walk.walked().narrow_metres) + " of them along walls"
                );
            }
        }
    }
    return lines;
}



}
}
