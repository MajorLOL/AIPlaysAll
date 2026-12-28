/*  AIPlaysAll AI Plays: what the tools of a game on a console are made with
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonValue>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/ImageManip.h"
#include "Controllers/ControllerSession.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace RoutineHelp{


PlayResult says(std::string text){
    PlayResult result;
    result.text = std::move(text);
    return result;
}
PlayResult refused(std::string why){
    PlayResult result;
    result.is_error = true;
    result.text = std::move(why);
    return result;
}


QJsonObject input_of(const PlayCall& call){
    return QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
}
int64_t number_of(const QJsonObject& input, const char* name, int64_t if_missing, int64_t low, int64_t high){
    const QJsonValue value = input.value(name);
    const double number = value.isDouble() ? value.toDouble() : (double)if_missing;
    return (int64_t)std::min(std::max(number, (double)low), (double)high);
}
std::string text_of(const QJsonObject& input, const char* name){
    return input.value(name).toString().trimmed().toLower().toStdString();
}


std::string json_names(const std::vector<std::string>& names){
    std::string list = "[";
    for (const std::string& name : names){
        list += (list.size() == 1 ? "\"" : ",\"") + name + "\"";
    }
    return list + "]";
}
PlayTool tool_of(const char* name, const char* description, const std::string& properties, const char* required){
    PlayTool tool;
    tool.name = name;
    tool.description = description;
    tool.input_schema = "{\"type\":\"object\",\"properties\":{" + properties + "}" +
        (*required == '\0' ? std::string() : ",\"required\":[" + std::string(required) + "]") + "}";
    return tool;
}


std::string on_one_line(const std::string& text){
    std::string line;
    for (const char c : text){
        const bool space = c == '\n' || c == '\r' || c == ' ';
        if (!space){
            line += c;
        }else if (!line.empty() && line.back() != ' '){
            line += ' ';
        }
    }
    while (!line.empty() && line.back() == ' '){
        line.pop_back();
    }
    return line;
}
std::string read_part(PlayConsole& console, VideoStream& stream, const ImageFloatBox& box){
    const VideoSnapshot snapshot = stream.video().snapshot();
    if (!snapshot){
        return "";
    }
    return on_one_line(console.read_text(extract_box_reference(snapshot, box)));
}
std::string plain_letters(const std::string& text){
    std::string plain;
    for (const char c : text){
        const char letter = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        plain += letter == 'i' || letter == '1' || letter == '|' ? 'l' : letter;
    }
    return plain;
}
bool is_about_evolving(const std::string& text){
    const std::string plain = plain_letters(text);
    //  In the languages of the game (in Italian and Spanish as in English).
    for (const char* word : {
        "evol", "\xc3\xa9volu", "\xc3\x89volu", "entwlckel",
        "\xe9\x80\xb2\xe5\x8c\x96", "\xe3\x81\x97\xe3\x82\x93\xe3\x81\x8b", "\xe8\xbf\x9b\xe5\x8c\x96", "\xec\xa7\x84\xed\x99\x94",
    }){
        if (plain.find(word) != std::string::npos){
            return true;
        }
    }
    return false;
}
std::string numbered(const std::vector<std::string>& texts){
    std::string list;
    for (size_t c = 0; c < texts.size(); c++){
        list += "\n" + std::to_string(c + 1) + ". " + texts[c];
    }
    return list;
}


bool within(
    ControllerContext<NintendoSwitch::ProController>& context, std::chrono::milliseconds limit,
    const std::function<void(ControllerContext<NintendoSwitch::ProController>&)>& routine
){
    {
        ControllerContext<NintendoSwitch::ProController> sub(context);
        Twitch::DeviationWatch watch(sub, limit.count(), []{ return false; }, limit.count());
        try{
            routine(sub);
            sub.wait_for_all_requests();
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            context.wait_for_all_requests();
            return false;
        }
    }
    return true;
}


}
}
}
}
