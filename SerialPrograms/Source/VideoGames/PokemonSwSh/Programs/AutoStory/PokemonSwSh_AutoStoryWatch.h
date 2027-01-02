/*  PokemonSwSh AutoStory: what to watch for on the way
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Shared by the walks of a plan (PokemonSwSh_AutoStoryWalks.h) and the ones
 *  without a route (PokemonSwSh_AutoStoryExplore.h).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryWatch_H
#define PokemonAutomation_PokemonSwSh_AutoStoryWatch_H

#include <optional>
#include <string>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  What takes the player off the overworld, by the kind of end of a walk.
enum class StorySeen{
    OVERWORLD,
    BATTLE,
    DIALOG,
    FADE_BLACK,
    FADE_WHITE,
};
StorySeen seen_on(const StoryScreen& screen);
const char* story_seen_name(StorySeen seen);


//  The banners that show on the way of a walk.
class StoryAreaWatch{
public:
    //  "expected": the English name of the area. "": none, so nothing is watched.
    StoryAreaWatch(SwShStoryBackend& backend, const std::string& expected);

    void add(const std::optional<StoryAreaBanner>& banner);
    bool reached() const{
        return !m_expected.empty() && m_name == m_expected;
    }

    //  An English banner with a name that is not one of the known ones shows.
    bool unread() const{
        return m_unread.has_value();
    }
    //  Reads its text, once the stick is let go.
    void read();

    //  For a walk that ends as soon as the area shows: which banner is not the
    //  one that it is looking for.
    void look_at_start();
    //  The first leg is behind the player.
    void left_start(){
        m_at_start = false;
    }

    //  The banner slides in a moment after the player came into the area.
    void wait_for_late_banner();
    //  Another area than the expected one.
    StoryResult wrong_area() const;
    Pokemon::StoryFailure no_banner() const;

private:
    void found(std::string name);

    SwShStoryBackend& m_backend;
    const std::string m_expected;
    const bool m_knows_names;
    //  The last one that showed.
    std::optional<std::string> m_name;
    //  Shows, and the program does not know it. And the last one that was read.
    std::optional<StoryAreaBanner> m_unread;
    std::optional<StoryAreaBanner> m_read;

    bool m_at_start = false;
    std::optional<StoryAreaBanner> m_start;
};


//  Turns a free camera, to the right if "degrees" is more than 0. Nothing else is
//  looked at.
void turn_free_camera(SwShStoryBackend& backend, double degrees);
//  After a battle, which put it behind the player: back to where it was when they
//  went that way.
void turn_free_camera_back(SwShStoryBackend& backend, double degrees);



}
}
}
#endif
