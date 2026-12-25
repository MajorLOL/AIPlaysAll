/*  AIPlaysAll Reset Pictures: a picture of every reset of a shiny hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A shiny that the detector does not see is reset away and nobody knows. A
 *  clip is only made of a shiny that was seen (AIPlaysAll_ShinyClip.h). So the
 *  programs that reset also keep a small picture of the moment they look for
 *  the shiny, at every reset. Looking through them later is the one check that
 *  does not make the same mistake as the detector.
 *
 *  The idea is from pokeautom8r/pokeautom8r-frlg-rig (MIT), whose own check
 *  missed two shiny Bulbasaur, found weeks later in the pictures it had kept.
 *  No code of it is used.
 *
 *  Each run has a folder of its own:
 *
 *      Screenshots/ResetPictures/<program>-<time>/000001.jpg ...
 *      Screenshots/ResetPictures/<program>-<time>/index.html
 *
 *  index.html shows them all, the newest first, to scroll through in a
 *  browser. The option says how many are kept (the oldest go first, 0 is off),
 *  and AIPlaysAll_DiskCleanup removes the folders after 14 days. A failure to
 *  save never stops the hunt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ResetPictures_H
#define PokemonAutomation_AIPlaysAll_ResetPictures_H

#include <stddef.h>
#include <stdint.h>
#include <deque>
#include <string>
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{

class Logger;
class ImageViewRGB32;

namespace AIPlaysAll{


class ResetPicturesOption : public SimpleIntegerOption<uint16_t>{
public:
    ResetPicturesOption();
    //  With a text of its own, for a program that does not look for a shiny.
    explicit ResetPicturesOption(std::string label);
};


class ResetPictures{
public:
    ~ResetPictures();
    ResetPictures(const ResetPictures&) = delete;
    void operator=(const ResetPictures&) = delete;

    //  "program" is the name of the folder: "GiftReset".
    ResetPictures(Logger& logger, const std::string& program, const ResetPicturesOption& keep);

    //  For the test: in this folder (with a slash at the end).
    ResetPictures(Logger& logger, std::string folder, size_t keep);

    //  Keeps a small copy of "screen". Never throws.
    void add(const ImageViewRGB32& screen) noexcept;

private:
    struct Picture{
        std::string file;
        std::string time;
    };

    size_t keep() const;
    void add_picture(const ImageViewRGB32& screen);
    void write_page() noexcept;

private:
    Logger& m_logger;
    const std::string m_folder;
    const ResetPicturesOption* m_option;
    const size_t m_keep;

    uint64_t m_count = 0;
    size_t m_since_page = 0;
    bool m_failed = false;
    std::deque<Picture> m_pictures;
};


//  "000123.jpg"
std::string reset_picture_name(uint64_t number);

void add_tests_ResetPictures(UnitTestDatabase& database);


}
}
#endif
