/*  AIPlaysAll TAS movies (.r08 and .r16m)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdio>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_TasMovie.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

const char* const NES_BUTTONS[8] = {"A", "B", "Select", "Start", "Up", "Down", "Left", "Right"};
const char* const SNES_BUTTONS[12] = {"B", "Y", "Select", "Start", "Up", "Down", "Left", "Right", "A", "X", "L", "R"};

//  NTSC frame rates: 60.0988 frames a second on both.
constexpr double NTSC_FPS = 60.0988;

bool ends_with(const std::string& text, const std::string& end){
    if (text.size() < end.size()){
        return false;
    }
    for (size_t c = 0; c < end.size(); c++){
        char a = text[text.size() - end.size() + c];
        if (a >= 'A' && a <= 'Z'){
            a = (char)(a - 'A' + 'a');
        }
        if (a != end[c]){
            return false;
        }
    }
    return true;
}

}


bool tas_system_of(const std::string& path, TasSystem& system){
    if (ends_with(path, ".r08")){
        system = TasSystem::NES;
        return true;
    }
    if (ends_with(path, ".r16m")){
        system = TasSystem::SNES;
        return true;
    }
    return false;
}


bool read_tas_movie(TasSystem system, const std::vector<uint8_t>& bytes, TasMovie& movie, std::string& error){
    movie = TasMovie();
    movie.system = system;
    const size_t frame_bytes = system == TasSystem::NES ? 2 : 16;
    movie.controllers = system == TasSystem::NES ? 2 : 8;
    if (bytes.empty()){
        error = "The file has no frames.";
        return false;
    }
    if (bytes.size() % frame_bytes != 0){
        error = "The file is " + std::to_string(bytes.size()) + " bytes, not whole frames of " +
            std::to_string(frame_bytes) + ".";
        return false;
    }
    const size_t frames = bytes.size() / frame_bytes;
    movie.pads.reserve(frames * movie.controllers);
    for (size_t frame = 0; frame < frames; frame++){
        const uint8_t* data = bytes.data() + frame * frame_bytes;
        if (system == TasSystem::NES){
            movie.pads.push_back(data[0]);
            movie.pads.push_back(data[1]);
        }else{
            for (size_t controller = 0; controller < 8; controller++){
                movie.pads.push_back((uint16_t)((data[controller * 2] << 8) | data[controller * 2 + 1]));
            }
        }
    }
    return true;
}


std::string tas_buttons(TasSystem system, uint16_t mask){
    std::string text;
    const bool nes = system == TasSystem::NES;
    const int count = nes ? 8 : 12;
    const int top = nes ? 7 : 15;
    for (int c = 0; c < count; c++){
        if (mask & (1u << (top - c))){
            if (!text.empty()){
                text += " + ";
            }
            text += nes ? NES_BUTTONS[c] : SNES_BUTTONS[c];
        }
    }
    return text.empty() ? "nothing" : text;
}


std::string describe_tas_movie(const TasMovie& movie){
    const size_t frames = movie.frames();
    const double seconds = (double)frames / NTSC_FPS;
    char time[32];
    std::snprintf(time, sizeof(time), "%d:%05.2f", (int)(seconds / 60), seconds - 60 * (int)(seconds / 60));
    std::string text = std::string(movie.system == TasSystem::NES ? "NES" : "SNES") + " movie: " +
        std::to_string(frames) + " frames, " + time + " on an NTSC console.";
    for (size_t controller = 0; controller < movie.controllers; controller++){
        size_t pressed = 0;
        for (size_t frame = 0; frame < frames; frame++){
            pressed += movie.pad(frame, controller) != 0 ? 1 : 0;
        }
        if (pressed == 0){
            continue;
        }
        const size_t port = movie.system == TasSystem::NES ? controller + 1 : controller / 4 + 1;
        text += " Port " + std::to_string(port);
        if (movie.system == TasSystem::SNES){
            text += std::string(", controller ") + (char)('A' + controller % 4);
        }
        text += ": " + std::to_string(pressed) + " frames with a button.";
    }
    return text;
}



namespace{

class Test_TasMovie : public UnitTest{
public:
    Test_TasMovie()
        : UnitTest("AIPlaysAll::TasMovie - the frames of .r08 and .r16m files")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        TasSystem system = TasSystem::NES;
        check(tas_system_of("run.R08", system) && system == TasSystem::NES, "an .r08 is the NES");
        check(tas_system_of("C:\\runs\\smw.r16m", system) && system == TasSystem::SNES, "an .r16m is the SNES");
        check(!tas_system_of("run.bk2", system), "a .bk2 is not read");

        //  NES: port 1 presses A, then Up + Right; port 2 nothing, then Start.
        TasMovie nes;
        std::string error;
        check(read_tas_movie(TasSystem::NES, {0x80, 0x00, 0x09, 0x10}, nes, error), "two NES frames");
        check(nes.frames() == 2 && nes.controllers == 2, "the NES has two frames of two controllers");
        if (nes.frames() == 2){
            check(tas_buttons(TasSystem::NES, nes.pad(0, 0)) == "A", "A: " + tas_buttons(TasSystem::NES, nes.pad(0, 0)));
            check(tas_buttons(TasSystem::NES, nes.pad(1, 0)) == "Up + Right", "Up + Right: " + tas_buttons(TasSystem::NES, nes.pad(1, 0)));
            check(tas_buttons(TasSystem::NES, nes.pad(0, 1)) == "nothing", "nothing on port 2");
            check(tas_buttons(TasSystem::NES, nes.pad(1, 1)) == "Start", "Start on port 2");
        }
        check(!read_tas_movie(TasSystem::NES, {0x80, 0x00, 0x09}, nes, error), "half a frame is refused");
        check(!read_tas_movie(TasSystem::NES, {}, nes, error), "an empty file is refused");

        //  SNES: port 1 controller A presses B + R, port 2 controller A presses Y.
        std::vector<uint8_t> frame(16, 0);
        frame[0] = 0x80;
        frame[1] = 0x10;
        frame[8] = 0x40;
        TasMovie snes;
        check(read_tas_movie(TasSystem::SNES, frame, snes, error), "one SNES frame");
        check(snes.frames() == 1 && snes.controllers == 8, "the SNES has eight controllers a frame");
        if (snes.frames() == 1){
            check(tas_buttons(TasSystem::SNES, snes.pad(0, 0)) == "B + R", "B + R: " + tas_buttons(TasSystem::SNES, snes.pad(0, 0)));
            check(tas_buttons(TasSystem::SNES, snes.pad(0, 4)) == "Y", "Y on port 2: " + tas_buttons(TasSystem::SNES, snes.pad(0, 4)));
            const std::string text = describe_tas_movie(snes);
            check(text.find("1 frames, 0:00.02") != std::string::npos && text.find("Port 2, controller A") != std::string::npos,
                "the description: " + text);
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_TasMovie(UnitTestDatabase& database){
    database.add<Test_TasMovie>();
}



}
}
