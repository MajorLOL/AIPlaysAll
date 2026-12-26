/*  Video Source Option
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_VideoPipeline_VideoSourceOption_H
#define PokemonAutomation_VideoPipeline_VideoSourceOption_H

#include <map>
#include "VideoSourceDescriptor.h"

namespace PokemonAutomation{


//  VideoSourceOption manages VideoSourceDescriptor so user can switch between different
//  video sources. User can set new VideoSourceDescriptor to it. It also stores the current
//  video resolution.
//  It has a cache to store last used VideoSourceDescriptor for faster video source switch.
//  It is used as the input to build a VideoSession.
class VideoSourceOption{
public:
    VideoSourceOption();

    std::shared_ptr<const VideoSourceDescriptor> descriptor() const{
        return m_descriptor;
    }

    //  Use a cache to help create a VideoSourceDescriptor.
    //  The cache remembers the last used descriptor for each interface type. That way when
    //  the user switches back-and-forth between two interfaces, it will reload the previous
    //  one and return faster.
    //  If not found in cache, it will create a new one according to the type.
    void set_descriptor(std::shared_ptr<const VideoSourceDescriptor> descriptor);
    std::shared_ptr<const VideoSourceDescriptor> get_descriptor_from_cache(VideoSourceType type);

    //  AIPlaysAll: a source of this type was used before (it is in the cache).
    bool has_cached_descriptor(VideoSourceType type) const{
        return m_descriptor_cache.find(type) != m_descriptor_cache.end();
    }

    //  AIPlaysAll: "None" was picked by hand under "Video Input". Only then a
    //  program keeps no video; otherwise it takes the setup page's card. (The
    //  cache is no sign of that: the setup page's card itself lands in it when
    //  the session is made, before the saved settings are loaded.)
    bool m_none_chosen = false;

    //  AIPlaysAll: the camera was picked by hand there: the program keeps to it,
    //  whatever card is picked on the setup page (follows_setup_page() in
    //  VideoSession.cpp).
    bool m_camera_chosen = false;

    //  AIPlaysAll: a camera that is not there is looked for under another id
    //  (source_to_open() in VideoSession.cpp). Not in a program for more consoles
    //  than one: there it could take the card of another console. Not saved.
    bool m_find_moved_card = true;


public:
    void load_json(const JsonValue& json);
    JsonValue to_json() const;


public:
    Resolution m_resolution;
    VideoFormat m_format;
    FramesPerSecond m_fps;

private:
    std::shared_ptr<const VideoSourceDescriptor> m_descriptor;
    std::map<VideoSourceType, std::shared_ptr<const VideoSourceDescriptor>> m_descriptor_cache;
};


}
#endif
