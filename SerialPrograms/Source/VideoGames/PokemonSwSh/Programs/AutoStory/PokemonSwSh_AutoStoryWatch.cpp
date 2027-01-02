/*  PokemonSwSh AutoStory: what to watch for on the way
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <format>
#include <utility>
#include "PokemonSwSh_AutoStoryWatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


StorySeen seen_on(const StoryScreen& screen){
    if (screen.battle_slot){
        return StorySeen::BATTLE;
    }
    switch (screen.fade){
    case StoryFade::BLACK:
        return StorySeen::FADE_BLACK;
    case StoryFade::WHITE:
        return StorySeen::FADE_WHITE;
    case StoryFade::NONE:
        break;
    }
    return screen.dialog == StoryDialog::NONE ? StorySeen::OVERWORLD : StorySeen::DIALOG;
}
const char* story_seen_name(StorySeen seen){
    switch (seen){
    case StorySeen::OVERWORLD:  return "the overworld";
    case StorySeen::BATTLE:     return "a battle";
    case StorySeen::DIALOG:     return "a dialog";
    case StorySeen::FADE_BLACK: return "a black fade";
    case StorySeen::FADE_WHITE: return "a white fade";
    }
    return "";
}


StoryAreaWatch::StoryAreaWatch(SwShStoryBackend& backend, const std::string& expected)
    : m_backend(backend)
    , m_expected(expected)
    , m_knows_names(backend.is_english())
{}

void StoryAreaWatch::found(std::string name){
    if (name != m_name){
        m_name = std::move(name);
        m_backend.log_detail(std::format("Walk: the banner of an area showed ({}).", m_knows_names ? *m_name : "its name is not read"));
    }
}

void StoryAreaWatch::add(const std::optional<StoryAreaBanner>& banner){
    if (m_expected.empty() || !banner){
        return;
    }
    if (m_knows_names){
        if (std::optional<std::string> name = area_on_banner(*banner)){
            found(std::move(*name));
        }else if (!m_read || !same_area_name(*banner, *m_read)){
            m_unread = banner;
        }
        return;
    }
    //  Without the names of this language, a banner is all there is to see.
    //  A loaded save can show the one of the area that the walk starts in.
    if (m_at_start){
        m_start = banner;
    }
    if (m_start && same_area_name(*banner, *m_start)){
        return;
    }
    found(m_expected);
}

void StoryAreaWatch::read(){
    m_read = m_unread;
    m_unread.reset();
    const std::string text = m_backend.read_area_name();
    if (!text.empty()){
        found(is_area_name(text, m_expected) ? m_expected : text);
    }
}

void StoryAreaWatch::look_at_start(){
    if (m_expected.empty() || m_knows_names){
        return;
    }
    m_at_start = true;
    m_backend.wait_for(5s, [&]{
        add(m_backend.read_area_banner());
        return m_start.has_value();
    });
}

void StoryAreaWatch::wait_for_late_banner(){
    m_backend.wait_for(5s, [&]{
        add(m_backend.read_area_banner());
        return reached();
    });
}

StoryResult StoryAreaWatch::wrong_area() const{
    if (m_expected.empty() || !m_name || reached()){
        return std::nullopt;
    }
    return StoryFailure{
        .code = "wrong_area",
        .detail = std::format("the walk led into {} instead of {}", *m_name, m_expected)
    };
}
StoryFailure StoryAreaWatch::no_banner() const{
    return StoryFailure{
        .code = "no_area_banner",
        .detail = std::format(
            "the name of {} did not show{}", m_expected,
            m_knows_names ? " (is Game Language the language of the game?)" : ""
        )
    };
}


void turn_free_camera(SwShStoryBackend& backend, double degrees){
    //  A full turn of the camera takes 3.9 seconds.
    constexpr double MS_PER_DEGREE = 10.8;
    constexpr Milliseconds SETTLE = 300ms;
    const Milliseconds hold((int64_t)std::llround(std::abs(degrees) * MS_PER_DEGREE));
    if (hold > 0ms){
        backend.turn_camera(degrees > 0 ? 1 : -1, hold, SETTLE);
    }
}
void turn_free_camera_back(SwShStoryBackend& backend, double degrees){
    const double turned = std::fmod(degrees + 180 + 360, 360) - 180;
    if (std::llround(turned) != 0){
        backend.log_detail(std::format("Walk: turning the camera back by {:.0f} degrees.", turned));
        turn_free_camera(backend, -turned);
    }
}



}
}
}
