/*  Link Trade: words on the screen
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch_LinkTradeFlow.h"
#include "NintendoSwitch_LinkTradeWords.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


std::string plain_words(const std::string& text){
    std::string ret;
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ret += (char)(ch - 'A' + 'a');
        }else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            ret += ch;
        }
    }
    return ret;
}

bool is_trade_line(const std::string& text){
    //  The arrow in front of it can cover the first letter, or read as one.
    const std::string words = plain_words(text);
    const auto is = [&](const std::string& rest){
        return words.ends_with(rest) && words.size() <= rest.size() + 2;
    };
    return is("fferup") || is("radeit");
}

bool is_yes(const std::string& text){
    const std::string words = plain_words(text);
    return words == "yes" || words == "es";
}

int box_number(const std::string& title){
    const std::string words = plain_words(title);
    if (words.size() < 4 || words.size() > 5 || !words.starts_with("box") || words[3] == '0'){
        return 0;
    }
    int number = 0;
    for (size_t c = 3; c < words.size(); c++){
        if (words[c] < '0' || words[c] > '9'){
            return 0;
        }
        number = 10 * number + (words[c] - '0');
    }
    return number <= LINK_TRADE_BOXES ? number : 0;
}


std::string read_words(const ImageViewRGB32& screen, const ImageFloatBox& box){
    return OCR::ensure_paddle_ocr_instance(Language::English).recognize(
        Language::English, extract_box_reference(screen, box)
    );
}

std::string read_words_after_arrow(const ImageViewRGB32& screen, const ImageFloatBox& arrow, double width){
    //  The arrow moves to and fro, up to the first letter.
    const double left = arrow.x + 1.02 * arrow.width;
    return read_words(screen, ImageFloatBox(
        left, std::max(arrow.y - 0.10 * arrow.height, 0.0),
        std::min(width, 1.0 - left), 1.20 * arrow.height
    ));
}

std::vector<std::string> read_all_words(const ImageViewRGB32& screen, const ImageFloatBox& box){
    std::vector<std::string> ret;
    const ImageViewRGB32 image = extract_box_reference(screen, box);
    for (const ML::PaddleOCRTextResult& line : OCR::ensure_paddle_ocr_instance(Language::English).detect_and_recognize(Language::English, image)){
        std::string words = plain_words(line.text);
        if (!words.empty()){
            ret.emplace_back(std::move(words));
        }
    }
    return ret;
}

bool has_words(const std::vector<std::string>& lines, std::initializer_list<const char*> words){
    return std::all_of(words.begin(), words.end(), [&](const char* word){
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line){
            return line.find(word) != std::string::npos;
        });
    });
}

bool is_free_question(const std::vector<std::string>& lines){
    //  A line can end anywhere in the question.
    std::string text;
    for (const std::string& line : lines){
        text += line;
    }
    const auto has = [&](const char* words){ return text.find(words) != std::string::npos; };
    if (has("stop") || has("cancel") || has("quit") || has("leave") || has("endthe") || has("release")){
        return false;
    }
    return (has("wanttosee") && has("offering")) || has("save");
}

std::string joined(const std::vector<std::string>& lines){
    std::string ret;
    for (const std::string& line : lines){
        ret += ret.empty() ? "" : " / ";
        ret += line;
    }
    return ret;
}



}
}
