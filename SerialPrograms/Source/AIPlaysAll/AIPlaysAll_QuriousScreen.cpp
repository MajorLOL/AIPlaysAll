/*  AIPlaysAll Monster Hunter Rise: Sunbreak - Reading Qurious Crafting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After sunbreak-augment-automation
 *  (https://github.com/pace-menggoyang/sunbreak-augment-automation), MIT
 *  License, Copyright (c) 2026 pace-menggoyang.
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Rectangle.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "AIPlaysAll_QuriousScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  The part of the picture with the title, the questions and the skills.
const ImageFloatBox LOOK_AT(0.27, 0.09, 0.46, 0.67);

//  "Augmentation Results", the list of skills in the middle. In fractions of
//  the picture.
constexpr double TITLE_BOTTOM = 0.20;
constexpr double PAGE_TOP = 0.19;
constexpr double PAGE_BOTTOM = 0.26;
constexpr double NAME_LEFT = 0.422;         //  where the names start
constexpr double NAME_LEFT_MIN = 0.395;
constexpr double NAME_LEFT_MAX = 0.450;
constexpr double NAME_MARGIN = 0.003;
constexpr double NAME_WIDTH = 0.118;
constexpr double NAME_HEIGHT = 0.036;
constexpr double ROW_HEIGHT = 0.0681;
constexpr double ROWS_BOTTOM = 0.75;
//  Without the word "Skills" above them. On the later pages the list starts
//  at the top.
constexpr double FIRST_PAGE_TOP = 0.49;
constexpr double LATER_PAGE_TOP = 0.27;
//  From the middle of the word "Skills" to that of the first name, and the
//  most that it can be.
constexpr double FIRST_ROW = 0.03;
constexpr double FIRST_ROW_BELOW = 0.085;
//  The first name without that word: on the only page, on the first of more,
//  and on a later one.
constexpr double FIRST_NAME_ONLY = 0.524;
constexpr double FIRST_NAME_FIRST = 0.567;
constexpr double FIRST_NAME_LATER = 0.306;
constexpr size_t ROWS_ON_A_PAGE = 3;
//  The level stands lower than the name, to the right.
constexpr double VALUE_LEFT = 0.122;
constexpr double VALUE_WIDTH = 0.056;
constexpr double VALUE_TOP = 0.018;
constexpr double VALUE_HEIGHT = 0.036;

//  The questions are in the middle of the picture.
constexpr double QUESTION_TOP = 0.30;
const ImageFloatBox MIDDLE(0.38, 0.46, 0.24, 0.16);
constexpr int MIDDLE_COLUMNS = 8;
constexpr int MIDDLE_ROWS = 6;

std::u32string plain(const std::string& text){
    std::u32string out;
    for (char c : text){
        if (c >= 'A' && c <= 'Z'){
            out += (char32_t)(c - 'A' + 'a');
        }else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')){
            out += (char32_t)c;
        }
    }
    return out;
}

}


const std::vector<std::string>& qurious_skills(){
    static const std::vector<std::string> SKILLS{
        "Adrenaline Rush", "Affinity Sliding", "Agitator", "Ammo Up", "Artillery", "Attack Boost",
        "Ballistics", "Berserk", "Bladescale Hone", "Blast Attack", "Blast Resistance", "Blight Resistance",
        "Blood Awakening", "Blood Rite", "Bloodlust", "Bludgeoner", "Bombardier", "Botanist",
        "Bow Charge Plus", "Bubbly Dance", "Buildup Boost", "Burst", "Capture Master", "Carving Master",
        "Carving Pro", "Chameleos Blessing", "Charge Master", "Coalescence", "Constitution", "Counterstrike",
        "Critical Boost", "Critical Draw", "Critical Element", "Critical Eye", "Defense Boost", "Defiance",
        "Dereliction", "Diversion", "Divine Blessing", "Dragon Attack", "Dragon Conversion", "Dragonheart",
        "Earplugs", "Element Exploit", "Embolden", "Evade Extender", "Evade Window", "Fire Attack",
        "Flinch Free", "Focus", "Foray", "Fortify", "Free Meal", "Frenzied Bloodlust", "Frostcraft",
        "Furious", "Geologist", "Good Luck", "Grinder (S)", "Guard", "Guard Up", "Guts", "Handicraft",
        "Heaven-Sent", "Hellfire Cloak", "Heroics", "Horn Maestro", "Hunger Resistance", "Ice Attack",
        "Inspiration", "Intrepid Heart", "Item Prolonger", "Jump Master", "Kushala Blessing", "Latent Power",
        "Leap of Faith", "Load Shells", "Mail of Hellfire", "Marathon Runner", "Master Mounter",
        "Master's Touch", "Maximum Might", "Mind's Eye", "Muck Resistance", "Mushroomancer",
        "Normal/Rapid Up", "Offensive Guard", "Paralysis Attack", "Paralysis Resistance", "Partbreaker",
        "Peak Performance", "Pierce Up", "Poison Attack", "Poison Resistance", "Powder Mantle",
        "Power Prolonger", "Protective Polish", "Punishing Draw", "Quick Breath", "Quick Sheathe",
        "Rapid Fire Up", "Rapid Morph", "Razor Sharp", "Recoil Down", "Recovery Speed", "Recovery Up",
        "Redirection", "Reload Speed", "Resentment", "Resuscitate", "Shock Absorber", "Sleep Attack",
        "Sleep Resistance", "Slugger", "Sneak Attack", "Spare Shot", "Special Ammo Boost", "Speed Eating",
        "Speed Sharpening", "Spiribird's Call", "Spread Up", "Stamina Surge", "Stamina Thief",
        "Status Trigger", "Steadiness", "Stormsoul", "Strife", "Stun Resistance", "Teostra Blessing",
        "Thunder Alignment", "Thunder Attack", "Tremor Resistance", "Tune-Up", "Wall Runner",
        "Wall Runner (Boost)", "Water Attack", "Weakness Exploit", "Wide-Range", "Wind Alignment",
        "Wind Mantle", "Windproof", "Wirebug Whisperer",
    };
    return SKILLS;
}

std::string find_qurious_skill(const std::string& read){
    constexpr double ENOUGH = 0.75;
    constexpr double AHEAD = 0.05;

    const std::u32string text = plain(read);
    if (text.size() < 3){
        return "";
    }
    double best = 0;
    double second = 0;
    const std::string* found = nullptr;
    for (const std::string& skill : qurious_skills()){
        const std::u32string name = plain(skill);
        const size_t longest = std::max(name.size(), text.size());
        const double alike = 1 - (double)OCR::levenshtein_distance(name, text) / (double)longest;
        if (alike > best){
            second = best;
            best = alike;
            found = &skill;
        }else{
            second = std::max(second, alike);
        }
    }
    return found != nullptr && best >= ENOUGH && best - second >= AHEAD ? *found : std::string();
}


const char* qurious_screen_name(QuriousScreen screen){
    switch (screen){
    case QuriousScreen::OTHER:          return "no page or question that the program knows";
    case QuriousScreen::RESULTS:        return "Augmentation Results";
    case QuriousScreen::ASK_PROCEED:    return "Proceed with this transaction?";
    case QuriousScreen::ASK_KEEP:       return "Keep the previous results?";
    case QuriousScreen::ASK_APPLY:      return "Apply results?";
    case QuriousScreen::ASK_CONTINUE:   return "Continue Augmenting?";
    case QuriousScreen::GAME_ERROR:     return "A communication error has occurred";
    }
    return "";
}

std::string describe_qurious(const std::vector<QuriousRow>& rows){
    if (rows.empty()){
        return "no skills";
    }
    std::string text;
    for (const QuriousRow& row : rows){
        if (!text.empty()){
            text += ", ";
        }
        text += row.skill.empty() ? "\"" + row.read + "\" (not a skill that the program knows)" : row.skill;
        switch (row.value.kind){
        case QuriousValue::Kind::BLANK:
            break;
        case QuriousValue::Kind::UNCLEAR:
            text += " (level not clear)";
            break;
        case QuriousValue::Kind::CHANGE:
            text += (row.value.levels > 0 ? " +" : " ") + std::to_string(row.value.levels);
            break;
        case QuriousValue::Kind::GONE:
            text += " gone";
            break;
        }
    }
    return text;
}


bool qurious_says(const std::string& text, const std::string& phrase){
    const std::u32string part = plain(phrase);
    const std::u32string all = plain(text);
    if (part.empty() || all.size() + part.size() / 5 < part.size()){
        return false;
    }
    return OCR::levenshtein_distance_substring(part, all) <= part.size() / 5;
}



namespace{

enum class Ink : uint8_t{ NONE, GREEN, GOLD, RED };

//  Measured on the game: a level that goes up is (108, 164, 76), the highest
//  level of a skill (193, 143, 48), a level that goes down (187, 72, 67). A
//  sparkle is pink or white: more blue than green, or no colour at all.
Ink ink_of(uint32_t pixel){
    const int r = (int)(pixel >> 16 & 0xff);
    const int g = (int)(pixel >> 8 & 0xff);
    const int b = (int)(pixel & 0xff);
    if (std::max({r, g, b}) <= 90){
        return Ink::NONE;
    }
    if (g > r + 30 && g > b + 30){
        return Ink::GREEN;
    }
    if (r > g + 25 && g > b + 35){
        return Ink::GOLD;
    }
    if (r > g + 50 && b <= g + 15){
        return Ink::RED;
    }
    return Ink::NONE;
}

//  Columns with ink, next to each other: a letter, or a few that touch.
struct InkRun{
    int left = 0;
    int right = 0;
    int top = 0;
    int bottom = 0;
    int width() const{ return right - left + 1; }
    int height() const{ return bottom - top + 1; }
};

}

QuriousValue read_qurious_value(const ImageViewRGB32& box){
    using Kind = QuriousValue::Kind;
    const int width = (int)box.width();
    const int height = (int)box.height();
    if (width < 10 || height < 8){
        return {Kind::UNCLEAR, 0};
    }

    //  The colour of the text.
    std::array<int, 4> inks{};
    std::vector<Ink> pixels((size_t)width * height);
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            const Ink ink = ink_of(box.pixel(x, y));
            pixels[(size_t)y * width + x] = ink;
            inks[(size_t)ink]++;
        }
    }
    const int coloured = inks[1] + inks[2] + inks[3];
    if (coloured < width * height / 80){
        return {Kind::BLANK, 0};
    }
    Ink text = Ink::GREEN;
    for (Ink ink : {Ink::GOLD, Ink::RED}){
        if (inks[(size_t)ink] > inks[(size_t)text]){
            text = ink;
        }
    }
    if (inks[(size_t)text] * 10 < coloured * 6){
        return {Kind::UNCLEAR, 0};
    }

    //  Its letters.
    auto is_text = [&](int x, int y){ return pixels[(size_t)y * width + x] == text; };
    struct Column{
        int top = -1;
        int bottom = -1;
        int count = 0;
    };
    std::vector<Column> columns((size_t)width);
    for (int x = 0; x < width; x++){
        Column& column = columns[(size_t)x];
        for (int y = 0; y < height; y++){
            if (is_text(x, y)){
                column.top = column.top < 0 ? y : column.top;
                column.bottom = y;
                column.count++;
            }
        }
    }
    std::vector<InkRun> runs;
    for (int x = 0; x < width; x++){
        const Column& column = columns[(size_t)x];
        if (column.count == 0){
            continue;
        }
        if (runs.empty() || runs.back().right != x - 1){
            runs.push_back({x, x, column.top, column.bottom});
            continue;
        }
        runs.back().right = x;
        runs.back().top = std::min(runs.back().top, column.top);
        runs.back().bottom = std::max(runs.back().bottom, column.bottom);
    }
    //  Specks.
    runs.erase(
        std::remove_if(runs.begin(), runs.end(), [&](const InkRun& run){
            return run.width() * run.height() <= std::max(4, height / 9);
        }),
        runs.end()
    );
    if (runs.empty()){
        return {Kind::UNCLEAR, 0};
    }

    //  The letters stand on one line, and the first ("L" or "N") is a capital.
    const int top = runs.front().top;
    const int tall = runs.front().height();
    if (tall * 4 < height){
        return {Kind::UNCLEAR, 0};
    }

    //  The number: the last letter, without the sign when the two touch. The
    //  sign does not reach the top of the line.
    auto levels = [&]() -> int{
        if (runs.size() < 2){
            return 0;
        }
        InkRun digit = runs.back();
        if (digit.left - runs.front().right < tall / 3){
            return 0;
        }
        int high = digit.left;
        while (high <= digit.right && (columns[(size_t)high].count == 0 || columns[(size_t)high].top > top + tall / 5)){
            high++;
        }
        if (high > digit.right){
            return 0;
        }
        if (high - digit.left > tall / 4){
            digit.left = high;
        }
        int most = 0;
        for (int x = digit.left; x <= digit.right; x++){
            most = std::max(most, columns[(size_t)x].count);
        }
        const double wide = (double)digit.width() / tall;
        const double solid = (double)most / tall;
        //  A "1" is thin and has a stem. The game never adds more than 2.
        if (wide < 0.42 || (solid >= 0.8 && wide < 0.6)){
            return 1;
        }
        return wide <= 0.95 ? 2 : 0;
    };

    if (text != Ink::RED){
        const int up = levels();
        return up == 0 ? QuriousValue{Kind::UNCLEAR, 0} : QuriousValue{Kind::CHANGE, up};
    }

    //  Red: "Lv -1" has a minus, "None" has not. Either way it is a loss.
    for (size_t c = 1; c < runs.size(); c++){
        const InkRun& run = runs[c];
        const int middle = (run.top + run.bottom) / 2 - top;
        if (run.height() * 10 < tall * 3 && run.width() * 6 > tall && middle * 4 > tall && middle * 5 < tall * 4){
            return {Kind::CHANGE, -std::max(1, levels())};
        }
    }
    return {Kind::GONE, 0};
}



namespace{

std::optional<std::pair<int, int>> read_pages(const std::string& text){
    const size_t slash = text.find('/');
    if (slash == std::string::npos){
        return std::nullopt;
    }
    auto digit = [&](size_t start, int step) -> int{
        for (size_t c = start; c < text.size(); c += (size_t)step){
            if (text[c] >= '1' && text[c] <= '9'){
                return text[c] - '0';
            }
            if (text[c] != ' '){
                break;
            }
        }
        return 0;
    };
    const int page = digit(slash - 1, -1);
    const int pages = digit(slash + 1, 1);
    if (page < 1 || pages < page || pages > 5){
        return std::nullopt;
    }
    return std::pair<int, int>{page, pages};
}

//  The colour of a small strip around a word: the same strip every time.
QuriousColour colour_around(const ImageViewRGB32& picture, const QuriousLine& word){
    constexpr double WIDTH = 0.05;
    constexpr double HEIGHT = 0.03;
    const FloatPixel colour = image_average(extract_box_reference(
        picture, ImageFloatBox(word.middle_x() - WIDTH / 2, word.middle_y() - HEIGHT / 2, WIDTH, HEIGHT)
    ));
    return {colour.r, colour.g, colour.b};
}

}

double colour_change(const QuriousColour& x, const QuriousColour& y){
    double most = 0;
    for (size_t c = 0; c < x.size(); c++){
        most = std::max(most, std::abs(x[c] - y[c]));
    }
    return most;
}

bool same_middle(const std::vector<QuriousColour>& x, const std::vector<QuriousColour>& y){
    constexpr double OTHER_COLOUR = 12;
    constexpr int SPARKLES = 3;
    if (x.size() != y.size()){
        return false;
    }
    int others = 0;
    for (size_t c = 0; c < x.size(); c++){
        others += colour_change(x[c], y[c]) > OTHER_COLOUR ? 1 : 0;
    }
    return others <= SPARKLES;
}

QuriousView look_at_qurious(const ImageViewRGB32& picture, const std::vector<QuriousLine>& lines){
    QuriousView view;

    //  A question lies over the page, so it goes first.
    std::string title;
    std::string middle;
    for (const QuriousLine& line : lines){
        if (line.middle_y() < TITLE_BOTTOM){
            title += line.text + " ";
        }
        if (line.middle_y() > QUESTION_TOP){
            middle += line.text + " ";
        }
    }
    struct Phrase{
        QuriousScreen screen;
        const char* text;
    };
    static const Phrase PHRASES[] = {
        {QuriousScreen::GAME_ERROR,     "communication error"},
        {QuriousScreen::ASK_CONTINUE,   "continue augmenting"},
        {QuriousScreen::ASK_KEEP,       "keep the previous results"},
        {QuriousScreen::ASK_APPLY,      "apply results"},
        {QuriousScreen::ASK_PROCEED,    "proceed with this transaction"},
        {QuriousScreen::ASK_PROCEED,    "requires materials"},
    };
    for (const Phrase& phrase : PHRASES){
        if (!qurious_says(middle, phrase.text)){
            continue;
        }
        view.screen = phrase.screen;
        for (const QuriousLine& line : lines){
            if (line.middle_y() < QUESTION_TOP){
                continue;
            }
            const std::u32string word = plain(line.text);
            if (word == U"yes"){
                view.yes = colour_around(picture, line);
            }else if (word == U"no"){
                view.no = colour_around(picture, line);
            }
        }
        return view;
    }
    //  A question over the page that was not read well.
    const bool question = std::any_of(lines.begin(), lines.end(), [](const QuriousLine& line){
        return line.middle_y() > QUESTION_TOP && plain(line.text) == U"yes";
    });
    if (question || !qurious_says(title, "augmentation results")){
        return view;
    }
    view.screen = QuriousScreen::RESULTS;
    for (int row = 0; row < MIDDLE_ROWS; row++){
        for (int column = 0; column < MIDDLE_COLUMNS; column++){
            const FloatPixel colour = image_average(extract_box_reference(picture, ImageFloatBox(
                MIDDLE.x + MIDDLE.width * column / MIDDLE_COLUMNS, MIDDLE.y + MIDDLE.height * row / MIDDLE_ROWS,
                MIDDLE.width / MIDDLE_COLUMNS, MIDDLE.height / MIDDLE_ROWS
            )));
            view.middle.push_back({colour.r, colour.g, colour.b});
        }
    }

    //  The page, and the word above the skills.
    double head = 0;
    for (const QuriousLine& line : lines){
        const double y = line.middle_y();
        if (y > PAGE_TOP && y < PAGE_BOTTOM && line.middle_x() > 0.42 && line.middle_x() < 0.60){
            if (const auto pages = read_pages(line.text)){
                view.page = pages->first;
                view.pages = pages->second;
            }
        }
        if (y > PAGE_TOP && line.middle_x() > 0.42 && line.middle_x() < 0.60 && plain(line.text) == U"skills"){
            head = std::max(head, y);
        }
    }
    const double from = head > 0 ? head + 0.01 : view.page == 1 ? FIRST_PAGE_TOP : LATER_PAGE_TOP;

    //  The skills. A line without a level next to it is something else.
    auto value_at = [&](double left, double y){
        return read_qurious_value(extract_box_reference(
            picture, ImageFloatBox(left + VALUE_LEFT, y + VALUE_TOP, VALUE_WIDTH, VALUE_HEIGHT)
        ));
    };
    std::vector<double> places;
    for (const QuriousLine& line : lines){
        const double y = line.middle_y();
        if (y < from || y > ROWS_BOTTOM || line.x0 < NAME_LEFT_MIN || line.x0 > NAME_LEFT_MAX){
            continue;
        }
        //  An icon that was read as a letter.
        if (plain(line.text).size() < 3){
            continue;
        }
        //  The box of a name can have its icon in it, to the left.
        const double left = std::abs(line.x0 - NAME_LEFT) < 0.02 ? NAME_LEFT : line.x0;
        QuriousRow row;
        row.value = value_at(left, y);
        if (row.value.kind == QuriousValue::Kind::BLANK){
            continue;
        }
        row.read = line.text;
        row.skill = find_qurious_skill(line.text);
        if (row.skill.empty()){
            view.unread.push_back(y);
        }
        view.rows.push_back(std::move(row));
        places.push_back(y);
    }
    std::sort(places.begin(), places.end());
    for (size_t c = 1; c < places.size(); c++){
        view.gap |= places[c] - places[c - 1] > ROW_HEIGHT * 1.5;
    }
    if (head > 0 && !places.empty()){
        view.gap |= places.front() - head > FIRST_ROW_BELOW;
    }

    //  A level without a name next to it: that name was not read. The rows are
    //  where the names that were read say, or else where they always are.
    double first = head > 0 ? head + FIRST_ROW
        : view.page > 1 ? FIRST_NAME_LATER
        : view.pages > 1 ? FIRST_NAME_FIRST : FIRST_NAME_ONLY;
    if (!places.empty()){
        first = places.front() - std::max(0., std::round((places.front() - first) / ROW_HEIGHT)) * ROW_HEIGHT;
    }
    for (size_t c = 0; c < ROWS_ON_A_PAGE; c++){
        const double y = first + (double)c * ROW_HEIGHT;
        const bool read = std::any_of(places.begin(), places.end(), [=](double place){
            return std::abs(place - y) < ROW_HEIGHT / 2;
        });
        if (!read && value_at(NAME_LEFT, y).kind != QuriousValue::Kind::BLANK){
            view.gap = true;
            view.unread.push_back(y);
        }
    }
    return view;
}


std::vector<QuriousLine> read_qurious_lines(const ImageViewRGB32& picture){
    const ImageViewRGB32 part = extract_box_reference(picture, LOOK_AT);
    std::vector<QuriousLine> lines;
    if (part.width() == 0 || part.height() == 0){
        return lines;
    }
    for (const ML::PaddleOCRTextResult& found
        : OCR::ensure_paddle_ocr_instance(Language::English).detect_and_recognize(Language::English, part)
    ){
        const Rectangle<float> box = found.box.extent();
        lines.push_back({
            found.text,
            LOOK_AT.x + LOOK_AT.width * box.min_x / (double)part.width(),
            LOOK_AT.y + LOOK_AT.height * box.min_y / (double)part.height(),
            LOOK_AT.x + LOOK_AT.width * box.max_x / (double)part.width(),
            LOOK_AT.y + LOOK_AT.height * box.max_y / (double)part.height(),
        });
    }
    return lines;
}

QuriousView read_qurious(const ImageViewRGB32& picture){
    std::vector<QuriousLine> lines = read_qurious_lines(picture);
    QuriousView view = look_at_qurious(picture, lines);

    //  The search for text can miss a name. Its place is known, so read there.
    bool more = false;
    for (double y : view.unread){
        const std::string name = OCR::paddle_ocr_read(Language::English, extract_box_reference(
            picture, ImageFloatBox(NAME_LEFT - NAME_MARGIN, y - NAME_HEIGHT / 2, NAME_WIDTH, NAME_HEIGHT)
        ));
        if (find_qurious_skill(name).empty()){
            continue;
        }
        lines.erase(
            std::remove_if(lines.begin(), lines.end(), [=](const QuriousLine& line){
                return line.x0 >= NAME_LEFT_MIN && line.x0 <= NAME_LEFT_MAX && std::abs(line.middle_y() - y) < NAME_HEIGHT / 2;
            }),
            lines.end()
        );
        //  From top to bottom.
        lines.insert(
            std::find_if(lines.begin(), lines.end(), [=](const QuriousLine& line){ return line.middle_y() > y; }),
            {name, NAME_LEFT, y - NAME_HEIGHT / 2, NAME_LEFT + NAME_WIDTH, y + NAME_HEIGHT / 2}
        );
        more = true;
    }
    return more ? look_at_qurious(picture, lines) : view;
}



}
}
