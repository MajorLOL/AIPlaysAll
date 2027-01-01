/*  Mission Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cctype>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonLA_MissionReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


const ImageFloatBox MISSION_PANEL(0.681, 0.668, 0.292, 0.225);
const ImageFloatBox MAP_REGION_TITLE(0.050, 0.065, 0.240, 0.055);


MissionText mission_text_of(const std::string& lines){
    MissionText ret;
    size_t start = 0;
    while (start < lines.size()){
        size_t end = lines.find('\n', start);
        end = end == std::string::npos ? lines.size() : end;
        std::string line = lines.substr(start, end - start);
        start = end + 1;
        size_t letters = 0;
        for (const char c : line){
            letters += std::isalpha((unsigned char)c) ? 1 : 0;
        }
        //  Not the icons, and not the "R" of the button.
        if (letters < 4){
            continue;
        }
        while (!line.empty() && std::isspace((unsigned char)line.back())){
            line.pop_back();
        }
        if (ret.title.empty()){
            ret.title = line;
        }else{
            ret.objective += (ret.objective.empty() ? "" : " ") + line;
        }
    }
    return ret;
}

MissionText read_mission_text(const ImageViewRGB32& screen, Language language){
    return mission_text_of(
        OCR::ocr_read(language, extract_box_reference(screen, MISSION_PANEL), OCR::PageSegMode::AUTO)
    );
}


}
}
}
