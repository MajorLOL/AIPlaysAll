/*  AIPlaysAll Shiny Clip
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdio>
#include <exception>
#include <filesystem>
#include <mutex>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Recording/StreamHistorySession.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "GameConsole/ConsoleProgram.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_ShinyClip.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


std::string clip_file_name(const std::string& program, const std::string& time){
    std::string name = "Shiny";
    std::string part;
    for (const char c : program){
        const bool fine = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (fine){
            part += c;
        }else if (c == ' '){
            part += '-';
        }
    }
    if (!part.empty()){
        name += "-" + part;
    }
    std::string stamp;
    for (const char c : time){
        const bool fine = (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (fine){
            stamp += c;
        }
    }
    if (!stamp.empty()){
        name += "-" + stamp;
    }
    return name + ".mp4";
}

std::string clip_size_text(uint64_t bytes){
    char text[32];
    if (bytes >= 1024ull * 1024){
        std::snprintf(text, sizeof(text), "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    }else{
        std::snprintf(text, sizeof(text), "%llu KB", (unsigned long long)((bytes + 1023) / 1024));
    }
    return text;
}

bool clip_can_be_sent(uint64_t bytes){
    return bytes > 0 && bytes <= CLIP_SEND_LIMIT;
}


ShinyClipScope::ShinyClipScope(const StreamHistorySession& history)
    : m_history(history)
{
    m_history.add_clip_user();
}
ShinyClipScope::~ShinyClipScope(){
    m_history.remove_clip_user();
}


std::string save_shiny_clip(VideoStream& stream, const std::string& program){
    const std::string folder = SCREENSHOTS_PATH() + "ShinyClips/";
    const std::string name = clip_file_name(program, now_to_filestring());
    const std::string path = folder + name;
    try{
        Filesystem::create_directories(Filesystem::Path(folder));
        if (!stream.history().save_clip(path, CLIP_VIDEO_BYTES)){
            stream.log(
                "No clip of the shiny: \"Stream History\" is off in the settings (or its \"History (seconds)\" is 0), "
                "has nothing in it yet, or could not be written.",
                COLOR_ORANGE
            );
            return std::string();
        }
    }catch (OperationCancelledException&){
        throw;
    }catch (const Exception& e){
        stream.log("No clip of the shiny: " + e.message(), COLOR_ORANGE);
        return std::string();
    }catch (const std::exception& e){
        stream.log(std::string("No clip of the shiny: ") + e.what(), COLOR_ORANGE);
        return std::string();
    }
    std::error_code error;
    const uint64_t size = (uint64_t)std::filesystem::file_size(std::filesystem::path(path), error);
    if (error || size == 0){
        stream.log("No clip of the shiny: the file " + name + " was not written.", COLOR_ORANGE);
        return std::string();
    }
    stream.log(
        "A clip of the shiny is saved: " + name + " (" + clip_size_text(size) + ") in Screenshots/ShinyClips.",
        COLOR_BLUE
    );
    return path;
}

void send_shiny_clip(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings,
    const std::string& program
){
    const std::string path = save_shiny_clip(stream, program);
    if (path.empty()){
        return;
    }
    std::error_code error;
    const uint64_t size = (uint64_t)std::filesystem::file_size(std::filesystem::path(path), error);
    if (error || !clip_can_be_sent(size)){
        stream.log(
            "The clip (" + clip_size_text(size) + ") is over what a message takes (" +
            clip_size_text(CLIP_SEND_LIMIT) + "): it stays in the folder.",
            COLOR_ORANGE
        );
        return;
    }
    const std::string name = std::filesystem::path(path).filename().string();
    send_program_notification_with_file(
        env, settings,
        COLOR_YELLOW,
        "Shiny clip",
        {{"Clip:", name + " (" + clip_size_text(size) + ")"}},
        "",
        path
    );
}


bool OneClipPerShiny::first(const void* video, WallClock now){
    const auto iter = m_last.find(video);
    //  (Later than now: the computer's clock was set back.)
    if (iter != m_last.end() && iter->second <= now && now - iter->second < SAME_SHINY){
        return false;
    }
    m_last[video] = now;
    return true;
}

std::string clip_program_name(const std::string& identifier){
    std::string name = identifier;
    for (char& c : name){
        if (c == ':'){
            c = '-';
        }
    }
    return name;
}

void send_shiny_clip_once(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings
){
    {
        static std::mutex lock;
        static OneClipPerShiny clips;
        std::lock_guard<std::mutex> lg(lock);
        if (!clips.first(&stream.history(), current_time())){
            stream.log("No second clip of the same shiny.");
            return;
        }
    }
    send_shiny_clip(env, stream, settings, clip_program_name(env.program_info().program_id));
}
void send_shiny_clip_once(ProgramEnvironment& env, EventNotificationOption& settings){
    GameConsole::ConsoleProgramEnvironment* const one = dynamic_cast<GameConsole::ConsoleProgramEnvironment*>(&env);
    if (one != nullptr){
        send_shiny_clip_once(env, one->console(), settings);
    }
}


std::string shiny_species_text(const std::string& species){
    if (species.empty()){
        return "not read";
    }
    const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(species);
    if (names != nullptr && !names->display_name().empty()){
        return names->display_name();
    }
    //  A slug (only small letters, digits and dashes) that is not known.
    bool slug = true;
    for (const char c : species){
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')){
            slug = false;
        }
    }
    if (!slug){
        return species;
    }
    std::string text;
    bool start = true;
    for (const char c : species){
        if (c == '-'){
            text += ' ';
            start = true;
        }else{
            text += start && c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
            start = false;
        }
    }
    return text;
}

std::vector<std::pair<std::string, std::string>> shiny_found_fields(
    const std::string& species,
    std::vector<std::pair<std::string, std::string>> fields
){
    std::vector<std::pair<std::string, std::string>> out;
    if (!species.empty()){
        out.emplace_back("Species:", shiny_species_text(species));
    }
    for (auto& field : fields){
        if (!field.second.empty()){
            out.emplace_back(std::move(field));
        }
    }
    return out;
}

void send_shiny_found(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings,
    const std::string& program,
    const std::string& species,
    std::vector<std::pair<std::string, std::string>> fields,
    const std::function<void()>& before_clip
){
    stream.log(
        "A shiny" + (species.empty() ? std::string() : " " + shiny_species_text(species)) +
        ": the message \"Shiny found\" with the picture of the screen.",
        COLOR_BLUE
    );
    send_program_notification(
        env, settings,
        COLOR_YELLOW,
        "Shiny found!",
        shiny_found_fields(species, std::move(fields)),
        "",
        stream.video().snapshot(),
        true
    );
    if (before_clip){
        before_clip();
    }
    send_shiny_clip(env, stream, settings, program);
    //  A line of the commentator on the stream (AIPlaysAll_Commentary.h).
    Commentary::comment_on(
        Commentary::Event::SHINY,
        species.empty() ? std::string("a shiny Pokemon") : "a shiny " + shiny_species_text(species)
    );
}


}
}
