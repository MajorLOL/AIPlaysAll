/*  Panel List
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Logging/Logger.h"
#include "PanelList.h"
#include "ProgramDescriptor.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{



//  AIPlaysAll: the longest side of a game's logo, in pixels.
static constexpr size_t MAX_ICON_SIZE = 320;


PanelListDescriptor::PanelListDescriptor(
    std::string name,
    const std::string& icon_path,
    bool enabled
)
    : m_name(std::move(name))
    , m_enabled(enabled)
{
    if (!icon_path.empty()){
        try{
            m_icon = ImageRGB32(icon_path);
            //  AIPlaysAll: no larger than it is shown. Most logos are 256 pixels
            //  wide, a few were 500 to 837: with a copy for the list, the box and
            //  the page of games they took 20 MB of every window.
            //  (By halves first: scale_to() looks at no more than four pixels
            //  for each new one.)
            size_t longest = std::max(m_icon.width(), m_icon.height());
            while (longest > MAX_ICON_SIZE){
                const size_t wanted = std::max(MAX_ICON_SIZE, longest / 2);
                m_icon = m_icon.scale_to(m_icon.width() * wanted / longest, m_icon.height() * wanted / longest);
                longest = wanted;
            }
        }catch (FileException& e){
            e.log(global_logger_tagged());
        }
    }
}

std::vector<PanelListDescriptor::ProgramSummary> PanelListDescriptor::program_summaries() const{
    std::vector<ProgramSummary> ret;
    std::string section;
    for (const PanelEntry& entry : make_panels()){
        if (entry.descriptor == nullptr){
            section = entry.display_name;
            continue;
        }
        ProgramSummary summary{section, entry.display_name, entry.descriptor->description(), std::string(), std::string()};
        summary.tag = panel_standing_tag(entry.descriptor->standing(), &summary.tag_meaning);
        summary.runs = dynamic_cast<const ProgramDescriptor*>(entry.descriptor.get()) != nullptr;
        summary.identifier = entry.descriptor->identifier();
        //  AIPlaysAll: the program in which Claude, an AI, plays has the tag
        //  "AI Play" (in Claude's orange in the list) instead of its standing.
        if (entry.display_name == "AI Plays"){
            summary.tag = "AI Play";
            summary.tag_meaning = "AI Play: an AI plays the game. Expect mistakes.";
        }
        ret.emplace_back(std::move(summary));
    }
    return ret;
}

PanelListDescriptor::ProgramPanel PanelListDescriptor::make_program_panel(const std::string& name) const{
    ProgramPanel ret;
    for (PanelEntry& entry : make_panels()){
        if (entry.descriptor == nullptr || entry.display_name != name){
            continue;
        }
        ret.descriptor = std::shared_ptr<const PanelDescriptor>(std::move(entry.descriptor));
        ret.session = ret.descriptor->make_panel();
        break;
    }
    return ret;
}




}


