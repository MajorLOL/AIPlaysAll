/*  PokemonLZA - Lumiose City, for testing the pilot: donuts and portals
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What Mega Dimension has: Ansha in Hotel Z, distortions all over the city,
 *  and the portals of the Rogue Mega Pokemon.
 *
 */

#include <algorithm>
#include <chrono>
#include <iterator>
#include <utility>
#include "PokemonLZA_PilotLumiose.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


bool PilotLumioseGame::night() const{
    //  The nights of the main story are in other tests.
    if (nothing_left() || part_now().kind != PlanPart::Kind::SURVEY){
        return false;
    }
    constexpr Milliseconds DAY = std::chrono::minutes(16);
    constexpr Milliseconds NIGHT = std::chrono::minutes(8);
    return m_time % (DAY + NIGHT) >= DAY;
}

void PilotLumioseGame::new_distortions(){
    constexpr int MOST = 9;
    constexpr int ON_ROOFS = 3;
    m_distortions.clear();
    m_distortions_of_night = night();
    for (int c = 0; c < 4000 && (int)m_distortions.size() < MOST; c++){
        const CityPoint place{(double)m_dice.roll(60, 900), (double)m_dice.roll(40, 900)};
        const MinimapGround here = ground(place);
        const bool building = here == MinimapGround::BUILDING;
        const bool street = here != MinimapGround::WATER && here != MinimapGround::OUTSIDE && here != MinimapGround::LINE;
        if (street && building == ((int)m_distortions.size() < ON_ROOFS)){
            m_distortions.push_back({place, building});
        }
    }
}

CityPoint PilotLumioseGame::street_near(const CityPoint& place, double metres){
    for (int c = 0; c < 400; c++){
        const CityPoint beside = moved(place, m_dice.roll(0, 359), metres * m_dice.roll(20, 100) / 100);
        if (!solid(beside) && ground(beside) != MinimapGround::LINE && !m_city.yard(beside)){
            return beside;
        }
    }
    return place;
}

const PilotLumioseGame::Distortion* PilotLumioseGame::distortion_here() const{
    //  After the story there are distortions too.
    if (over() || (!nothing_left() && part_now().kind != PlanPart::Kind::SURVEY)){
        return nullptr;
    }
    const auto here = std::find_if(m_distortions.begin(), m_distortions.end(), [&](const Distortion& distortion){
        return distortion.on_roof == m_on_roof && distance(distortion.place, m_player) < 2.5;
    });
    return here != m_distortions.end() ? &*here : nullptr;
}

std::vector<PortalPlace> PilotLumioseGame::find_distortions(){
    time_passes(std::chrono::seconds(20));
    if (m_distortions.empty() || m_distortions_of_night != night()){
        new_distortions();
    }
    std::vector<PortalPlace> found;
    for (const Distortion& distortion : m_distortions){
        const double east = distortion.place.east + m_dice.roll(-20, 20) / 10.0;
        const double south = distortion.place.south + m_dice.roll(-20, 20) / 10.0;
        found.push_back({.place = {east, south}});
    }
    return found;
}


bool PilotLumioseGame::is_offered(const PlanDonuts& donuts) const{
    return donuts.special.empty() || std::any_of(m_order.begin() + (ptrdiff_t)m_turn, m_order.end(), [&](size_t part){
        const PlanPart& there = m_plan.parts()[part];
        return there.donuts && there.donuts->special == donuts.special;
    });
}

AnshaVisit PilotLumioseGame::make_donuts(const PlanDonuts& donuts){
    time_passes(std::chrono::minutes(4));
    if (!is_offered(donuts) && (nothing_left() || !m_options.any_donut)){
        return {AnshaEnd::NOT_OFFERED};
    }
    if (over() || !m_scenes.empty() || m_climb || m_lift_until || m_hyperspace || m_dice.chance(0.1)){
        return {AnshaEnd::FAILED};
    }
    m_on_roof = false;
    m_inside = false;
    m_platform.reset();
    m_player = {666, 881};
    to_street();
    const size_t made = std::min(m_berries, (size_t)donuts.count);
    if (made == 0){
        return {AnshaEnd::TOO_FEW_BERRIES};
    }
    m_berries -= made;
    m_donuts.insert(m_donuts.end(), made, donuts.special);
    m_specials_made += donuts.special.empty() ? 0 : made;
    if (nothing_left()){
        return {AnshaEnd::MADE, (int)made};
    }
    const PlanPart& part = part_now();
    if (part.kind == PlanPart::Kind::DONUTS && has_donut_for(part)){
        if (part.marker && m_dice.chance(0.5)){
            m_donut_talk = true;
        }else{
            part_done();
        }
    }
    return {AnshaEnd::MADE, (int)made};
}

std::string PilotLumioseGame::donut_wanted() const{
    return nothing_left() ? "" : part_now().donuts->special;
}

bool PilotLumioseGame::has_donut_for(const PlanPart& part) const{
    return std::find(m_donuts.begin(), m_donuts.end(), part.donuts->special) != m_donuts.end();
}

void PilotLumioseGame::into_portal(){
    m_scenes.push_back({PilotScene::TEXT, 1});
    if (m_donuts.empty()){
        return;
    }
    m_row = 0;
    m_scenes.push_back({PilotScene::LIST, 2});
    m_scenes.push_back({PilotScene::FADE, 40});
    m_scene_start = m_time;
    m_hyperspace = true;
}

void PilotLumioseGame::out_of_portal(){
    m_hyperspace = false;
    m_donuts.erase(std::find(m_donuts.begin(), m_donuts.end(), donut_wanted()));
    m_scenes.push_back({PilotScene::FADE, 40});
    m_scene_start = m_time;
}

SurveyVisit PilotLumioseGame::survey(){
    time_passes(std::chrono::minutes(6));
    SurveyVisit visit;
    if (!in_hyperspace() || over()){
        return visit;
    }
    if (nothing_left()){
        out_of_portal();
        return visit;   //  No survey, so no bar.
    }
    const int need = part_now().points;
    out_of_portal();
    new_distortions();
    m_points += need / 100 * m_dice.roll(0, m_options.survey_percent);
    if (m_points < need && std::exchange(m_goal_misread, false)){
        visit.full = true;
        visit.have = visit.need = need / 10;
    }else if (m_dice.chance(0.8)){
        visit.full = m_points >= need;
        if (!visit.full || m_dice.chance(0.5)){
            visit.have = std::min(m_points, need);
            visit.need = need;
        }
    }
    visit.knocked_out = m_dice.chance(0.1);
    if (m_points >= need){
        part_done();
    }
    return visit;
}

ArenaEnd PilotLumioseGame::arena(){
    time_passes(std::chrono::minutes(5));
    if (!in_hyperspace() || over()){
        return ArenaEnd::NOBODY;
    }
    out_of_portal();
    if (m_losses < m_options.losses){
        constexpr ArenaEnd ENDS[] = {ArenaEnd::LOST, ArenaEnd::NOT_CAUGHT, ArenaEnd::NOBODY};
        return ENDS[m_losses++ % std::size(ENDS)];
    }
    if (m_false_arenas < m_options.false_arenas){
        m_false_arenas++;
        return ArenaEnd::CAUGHT;
    }
    part_done();
    return ArenaEnd::CAUGHT;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
