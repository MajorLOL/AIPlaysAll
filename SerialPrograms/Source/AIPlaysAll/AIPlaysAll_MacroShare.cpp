/*  AIPlaysAll Macro Share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <exception>
#include <map>
#include <random>
#include <set>
#include <system_error>
#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "Controllers/ControllerTypeStrings.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_JoyconState.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_MacroShare.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



namespace{

const int FORMAT = 1;

//  What a file can hold at most. Far more than a macro needs, and little
//  enough that no file makes the program run out of memory.
const size_t MOST_MACROS = 200;
const size_t MOST_PICTURES = 200;
const size_t MOST_ROWS = 1000;
const size_t MOST_VALUES = 2000000;
const int MOST_DEPTH = 16;
const int64_t MOST_STEP_MS = 24 * 3600 * 1000;
//  Of a whole screen, and of all the screens together, in pixels: Start loads
//  every picture of the table as a whole screen, of four bytes a pixel.
const int64_t MOST_WIDTH = 7680;
const int64_t MOST_HEIGHT = 4320;
const uint64_t MOST_PIXELS = 128 * 1000 * 1000;
//  Of a name, so that the path of its file is not too long for Windows.
const size_t MOST_NAME = 60;
//  Of a name in a file: no file has a longer one.
const size_t MOST_FILE_NAME = 255;
//  Of the console: one of ClaudePlays_Games.cpp ("xbox360").
const int MOST_CONSOLE = 40;

QString qs(const std::string& text){
    return QString::fromStdString(text);
}

std::string lower(std::string text){
    for (char& c : text){
        if (c >= 'A' && c <= 'Z'){
            c = (char)(c - 'A' + 'a');
        }
    }
    return text;
}

//  A text of a file for a label: no control characters, none that turn the
//  direction of the text around, and not too long.
QString clean_text(const QString& text, int most, bool lines){
    QString out;
    for (const QChar c : text){
        if (c == '\n' && lines){
            out += c;
            continue;
        }
        const ushort code = c.unicode();
        const bool turns = (code >= 0x202a && code <= 0x202e) || (code >= 0x2066 && code <= 0x2069);
        if (turns || (c.category() == QChar::Other_Control && !c.isSpace())){
            continue;
        }
        out += c.isSpace() ? QChar(' ') : c;
    }
    out = out.trimmed();
    if (out.size() > most){
        out.truncate(out.at(most - 1).isHighSurrogate() ? most - 1 : most);
    }
    return out;
}

QString text_of(const JsonObject& file, const char* key, int most, bool lines = false){
    return clean_text(qs(file.get_string_default(key)), most, lines);
}


//  True when the text has more brackets in each other, or more values, than a
//  file of ours: parse_json() calls itself for each bracket, and each value
//  takes many times its place in the file.
bool too_much_json(const QByteArray& bytes){
    int depth = 0;
    size_t values = 0;
    bool quoted = false;
    for (qsizetype c = 0; c < bytes.size(); c++){
        const char at = bytes[c];
        if (quoted){
            if (at == '\\'){
                c++;
            }else if (at == '"'){
                quoted = false;
            }
            continue;
        }
        switch (at){
        case '"':
            quoted = true;
            break;
        case '[':
        case '{':
            values++;
            if (++depth > MOST_DEPTH){
                return true;
            }
            break;
        case ']':
        case '}':
            depth--;
            break;
        case ',':
            values++;
            break;
        default:
            break;
        }
        if (values > MOST_VALUES){
            return true;
        }
    }
    return false;
}


void clamp_stick(JoystickPosition& stick){
    stick.x = std::clamp(stick.x, -1.0, 1.0);
    stick.y = std::clamp(stick.y, -1.0, 1.0);
}
void clamp_sticks(ProControllerState& state){
    clamp_stick(state.left_joystick);
    clamp_stick(state.right_joystick);
}
void clamp_sticks(JoyconState& state){
    clamp_stick(state.joystick);
}

//  Reads the steps as presses of this kind of pad and writes them anew:
//  nothing else of the file goes along. What is wrong, or empty.
template <typename State>
QString clean_history(const JsonArray& history, SharedMacro& out){
    std::set<std::string> buttons;
    State state;
    for (const JsonValue& item : history){
        const JsonObject* step = item.to_object();
        int64_t ms = 0;
        if (step == nullptr || (!step->read_integer(ms, "ms") && !step->read_integer(ms, "duration_in_ms"))){
            return tr_ui("The macro \"%1\" has a step without a time.").arg(qs(out.name));
        }
        if (ms < 0 || ms > MOST_STEP_MS){
            return tr_ui("The macro \"%1\" has a step with a time that cannot be right.").arg(qs(out.name));
        }
        if (ms == 0){
            //  Playing skips these too.
            continue;
        }
        try{
            state.load_json(*step);
        }catch (const std::exception&){
            return tr_ui("The macro \"%1\" has a button that AIPlaysAll does not know.").arg(qs(out.name));
        }catch (const Exception&){
            return tr_ui("The macro \"%1\" has a button that AIPlaysAll does not know.").arg(qs(out.name));
        }
        clamp_sticks(state);
        JsonObject clean = state.to_json();
        const std::string pressed = clean.get_string_default("buttons");
        for (size_t from = 0; from < pressed.size();){
            const size_t to = std::min(pressed.find(' ', from), pressed.size());
            if (to > from){
                buttons.insert(pressed.substr(from, to - from));
            }
            from = to + 1;
        }
        clean["ms"] = ms;
        out.ms += (uint64_t)ms;
        out.history.push_back(std::move(clean));
    }
    if (out.history.empty()){
        return tr_ui("The macro \"%1\" has no steps.").arg(qs(out.name));
    }
    out.buttons.assign(buttons.begin(), buttons.end());
    return QString();
}

//  A macro as it is in its file ("controller_class" and "history"). What is
//  wrong, or empty.
QString read_macro(const std::string& name, const JsonObject& file, SharedMacro& out){
    out = SharedMacro();
    out.name = name;
    const JsonArray* history = file.get_array("history");
    if (history == nullptr){
        return tr_ui("The macro \"%1\" has no steps.").arg(qs(name));
    }
    out.controller = CONTROLLER_CLASS_STRINGS().get_enum(
        file.get_string_default("controller_class"), ControllerClass::None
    );
    switch (out.controller){
    case ControllerClass::NintendoSwitch_ProController:
        return clean_history<ProControllerState>(*history, out);
    case ControllerClass::NintendoSwitch_LeftJoycon:
    case ControllerClass::NintendoSwitch_RightJoycon:
        return clean_history<JoyconState>(*history, out);
    case ControllerClass::HID_Keyboard:
        return tr_ui(
            "\"%1\" is a recording of a keyboard. Those cannot be shared: what was typed while it recorded, a "
            "password too, is in them."
        ).arg(qs(name));
    default:
        return tr_ui("The macro \"%1\" was made with a kind of controller that AIPlaysAll does not know.").arg(qs(name));
    }
}

//  The macro of that name in the folder of the macros.
QString load_local_macro(const std::string& name, SharedMacro& out){
    JsonValue json;
    try{
        json = load_json_file(macro_path(name));
    }catch (const Exception&){
    }catch (const std::exception&){
    }
    const JsonObject* file = json.to_object();
    if (file == nullptr){
        return tr_ui("The macro \"%1\" cannot be read.").arg(qs(name));
    }
    return read_macro(name, *file, out);
}

JsonObject macro_file(const SharedMacro& macro, const std::string& console, const std::string& game){
    JsonObject file;
    file["controller_class"] = CONTROLLER_CLASS_STRINGS().get_string(macro.controller);
    file["console"] = console;
    file["game"] = game;
    file["history"] = macro.history.clone();
    return file;
}


struct PixelBox{
    size_t left = 0;
    size_t top = 0;
    size_t width = 0;
    size_t height = 0;
};
//  The pixels that a part of a picture touches.
PixelBox pixels_of(const ImageFloatBox& part, size_t width, size_t height){
    //  12.0000001 pixels are 12.
    const double slack = 0.001;
    auto range = [&](double from, double size, size_t whole, size_t& start, size_t& count){
        const double most = (double)whole;
        const double first = std::clamp(std::floor(from * most + slack), 0.0, most - 1);
        const double last = std::clamp(std::ceil((from + size) * most - slack), first + 1, most);
        start = (size_t)first;
        count = (size_t)(last - first);
    };
    PixelBox box;
    range(part.x, part.width, width, box.left, box.width);
    range(part.y, part.height, height, box.top, box.height);
    return box;
}

bool same_part(const ImageFloatBox& x, const ImageFloatBox& y){
    const double same = 0.000001;
    return
        std::abs(x.x - y.x) < same && std::abs(x.y - y.y) < same &&
        std::abs(x.width - y.width) < same && std::abs(x.height - y.height) < same;
}
bool same_pixels(const ImageViewRGB32& x, const ImageViewRGB32& y){
    if (x.width() != y.width() || x.height() != y.height()){
        return false;
    }
    for (size_t row = 0; row < x.height(); row++){
        for (size_t column = 0; column < x.width(); column++){
            if (((x.pixel(column, row) ^ y.pixel(column, row)) & 0xffffff) != 0){
                return false;
            }
        }
    }
    return true;
}

//  A picture of a file: a PNG and nothing else, of this size.
ImageRGB32 read_png(const QByteArray& png, size_t width, size_t height){
    QBuffer buffer;
    buffer.setData(png);
    if (!buffer.open(QIODevice::ReadOnly)){
        return ImageRGB32();
    }
    QImageReader reader(&buffer, "png");
    reader.setAutoDetectImageFormat(false);
    if (reader.size() != QSize((int)width, (int)height)){
        return ImageRGB32();
    }
    const QImage image = reader.read().convertToFormat(QImage::Format_RGB32);
    if (image.width() != (int)width || image.height() != (int)height){
        return ImageRGB32();
    }
    return QImage_to_ImageRGB32(image);
}

QString not_a_macro(){
    return tr_ui("This is not a macro of AIPlaysAll, or the file is damaged.");
}

QString read_picture(const JsonObject& file, uint64_t& pixels, SharedPicture& out){
    int64_t width = 0;
    int64_t height = 0;
    ImageFloatBox part;
    if (!file.read_integer(width, "screen_width") || !file.read_integer(height, "screen_height") ||
        !file.read_float(part.x, "x") || !file.read_float(part.y, "y") ||
        !file.read_float(part.width, "width") || !file.read_float(part.height, "height") ||
        width < 64 || width > MOST_WIDTH || height < 36 || height > MOST_HEIGHT ||
        part.x < 0 || part.y < 0 || part.width <= 0 || part.height <= 0 ||
        part.x + part.width > 1.000001 || part.y + part.height > 1.000001
    ){
        return not_a_macro();
    }
    out.screen_width = (size_t)width;
    out.screen_height = (size_t)height;
    out.part = part;
    const PixelBox box = pixels_of(part, out.screen_width, out.screen_height);
    pixels += (uint64_t)out.screen_width * out.screen_height;
    if (pixels > MOST_PIXELS){
        return tr_ui("This file is too large.");
    }
    const std::string* png = file.get_string("png");
    const auto decoded = QByteArray::fromBase64Encoding(
        png == nullptr ? QByteArray() : QByteArray::fromStdString(*png), QByteArray::AbortOnBase64DecodingErrors
    );
    if (decoded){
        out.cut = read_png(*decoded, box.width, box.height);
    }
    return out.cut ? QString() : tr_ui("The picture \"%1\" cannot be read.").arg(qs(out.name));
}


const std::map<MacroStepAction, std::string>& action_names(){
    static const std::map<MacroStepAction, std::string> names{
        {MacroStepAction::PLAY,     "play"},
        {MacroStepAction::WAIT,     "wait"},
        {MacroStepAction::IF_SEEN,  "if-seen"},
        {MacroStepAction::STOP,     "stop"},
        {MacroStepAction::PAUSE,    "pause"},
    };
    return names;
}

JsonObject write_page(const MacroPage& page){
    JsonObject out;
    out["what"] = page.what == MacroPage::What::STEPS ? "steps" : "macro";
    out["name"] = page.name;
    out["rounds"] = page.rounds;
    out["pause_ms"] = page.pause_ms;
    out["speed"] = page.speed;
    out["until"] = page.until_goal ? "goal" : "rounds";
    out["difference"] = page.difference;
    if (page.what == MacroPage::What::STEPS){
        JsonArray rows;
        for (const MacroStep& step : page.steps){
            JsonObject row;
            row["do"] = action_names().at(step.action);
            row["picture"] = step.picture;
            row["seconds"] = step.seconds;
            row["macro"] = step.macro;
            row["otherwise"] = step.otherwise;
            rows.push_back(std::move(row));
        }
        out["steps"] = std::move(rows);
    }
    return out;
}

//  Leaves out what the page does not use: the name when it plays a table that
//  does not stop at a goal, and what an earlier choice left in a cell that
//  does not show.
void only_what_it_uses(MacroPage& page){
    if (page.what == MacroPage::What::MACRO){
        page.steps.clear();
    }else if (!page.until_goal){
        page.name.clear();
    }
    for (MacroStep& step : page.steps){
        const std::vector<std::string> plays = step.macros();
        const auto used = [&](const std::string& name){
            return std::find(plays.begin(), plays.end(), name) != plays.end() ? name : std::string();
        };
        step.macro = used(step.macro);
        step.otherwise = step.action == MacroStepAction::PLAY ? std::string() : used(step.otherwise);
        step.picture = step.looks() ? step.picture : std::string();
    }
}

bool read_page(const JsonObject& file, MacroPage& page){
    page = MacroPage();
    const std::string what = file.get_string_default("what");
    if (what != "macro" && what != "steps"){
        return false;
    }
    page.what = what == "steps" ? MacroPage::What::STEPS : MacroPage::What::MACRO;
    page.name = macro_file_name(file.get_string_default("name"));
    //  (The numbers of the options of the page.)
    file.read_integer(page.rounds, "rounds", 0, 1000000000);
    file.read_integer(page.pause_ms, "pause_ms", 0, 600000);
    file.read_integer(page.speed, "speed", 10, 1000);
    file.read_integer(page.difference, "difference", 0, 100);
    page.until_goal = file.get_string_default("until") == "goal";
    if (page.what == MacroPage::What::MACRO){
        return true;
    }
    const JsonArray* rows = file.get_array("steps");
    if (rows == nullptr || rows->size() > MOST_ROWS){
        return false;
    }
    for (const JsonValue& item : *rows){
        const JsonObject* row = item.to_object();
        if (row == nullptr){
            return false;
        }
        MacroStep step;
        const std::string action = row->get_string_default("do");
        const auto found = std::find_if(
            action_names().begin(), action_names().end(),
            [&](const std::pair<const MacroStepAction, std::string>& name){ return name.second == action; }
        );
        if (found == action_names().end()){
            return false;
        }
        step.action = found->first;
        step.picture = macro_file_name(row->get_string_default("picture"));
        row->read_integer(step.seconds, "seconds", 0, 86400);
        step.macro = macro_file_name(row->get_string_default("macro"));
        step.otherwise = macro_file_name(row->get_string_default("otherwise"));
        page.steps.push_back(std::move(step));
    }
    only_what_it_uses(page);
    return true;
}


//  The macros and the pictures that a page plays with.
void names_of(const MacroPage& page, std::set<std::string>& macros, std::set<std::string>& pictures){
    if (page.what == MacroPage::What::MACRO){
        macros.insert(page.name);
    }else{
        for (const MacroStep& step : page.steps){
            for (const std::string& macro : step.macros()){
                macros.insert(macro);
            }
            if (step.looks()){
                pictures.insert(step.picture);
            }
        }
    }
    if (page.until_goal){
        pictures.insert(page.name);
    }
}

//  What a page still needs of these macros and pictures, for the user.
QString missing_in(const MacroPage& page, const std::set<std::string>& macros, const std::set<std::string>& pictures){
    std::set<std::string> need_macros;
    std::set<std::string> need_pictures;
    names_of(page, need_macros, need_pictures);
    if (need_macros.count("") != 0 || need_pictures.count("") != 0){
        return page.what == MacroPage::What::MACRO
            ? tr_ui("Fill in the name of the macro on the page first.")
            : tr_ui("The table \"Steps with pictures\" is not finished: a name is missing in it.");
    }
    for (const std::string& name : need_macros){
        if (macros.count(name) == 0){
            return tr_ui("There is no macro with the name \"%1\".").arg(qs(name));
        }
    }
    for (const std::string& name : need_pictures){
        if (pictures.count(name) == 0){
            return tr_ui("There is no picture with the name \"%1\".").arg(qs(name));
        }
    }
    if (page.what == MacroPage::What::STEPS && !macro_steps_problem(
        page.steps,
        [&](const std::string& name){ return macros.count(name) != 0; },
        [&](const std::string& name){ return pictures.count(name) != 0; }
    ).empty()){
        return tr_ui("The table \"Steps with pictures\" is not finished. Press Start with it first: the log says what is missing.");
    }
    return QString();
}

//  (A name that is too long for a file is an error of the system.)
bool is_there(const std::string& path){
    try{
        return Filesystem::exists(Filesystem::Path(path));
    }catch (const std::exception&){
        return false;
    }
}

//  Gives each cell of the comparison of a whole screen the average that it has
//  in "wanted". The comparison looks at some of the pixels only: in a smaller
//  picture those are others, and a cell with small text in it comes out
//  different.
void match_cells(ImageRGB32& picture, const ClaudePlays::ScreenThumb& wanted){
    const size_t columns = (size_t)ClaudePlays::ScreenThumb::WIDTH;
    const size_t rows = (size_t)ClaudePlays::ScreenThumb::HEIGHT;
    //  (Again for the pixels that were almost black or white already.)
    for (int attempt = 0; attempt < 4; attempt++){
        const ClaudePlays::ScreenThumb now = ClaudePlays::screen_thumb(picture);
        if (!now.valid() || now.cells.size() != wanted.cells.size()){
            return;
        }
        for (size_t row = 0; row < rows; row++){
            for (size_t column = 0; column < columns; column++){
                const size_t cell = 3 * (row * columns + column);
                int add[3];
                for (size_t channel = 0; channel < 3; channel++){
                    add[channel] = (int)wanted.cells[cell + channel] - (int)now.cells[cell + channel];
                }
                if (add[0] == 0 && add[1] == 0 && add[2] == 0){
                    continue;
                }
                for (size_t y = picture.height() * row / rows; y < picture.height() * (row + 1) / rows; y++){
                    for (size_t x = picture.width() * column / columns; x < picture.width() * (column + 1) / columns; x++){
                        const uint32_t pixel = picture.pixel(x, y);
                        const auto moved = [&](int shift, int by){
                            return (uint32_t)std::clamp((int)((pixel >> shift) & 0xff) + by, 0, 255) << shift;
                        };
                        picture.pixel(x, y) = 0xff000000 | moved(16, add[0]) | moved(8, add[1]) | moved(0, add[2]);
                    }
                }
            }
        }
    }
}

}


ImageRGB32 SharedPicture::screen() const{
    ImageRGB32 out(screen_width, screen_height);
    out.fill(0xff000000);
    const PixelBox box = pixels_of(part, screen_width, screen_height);
    for (size_t row = 0; row < std::min(box.height, cut.height()); row++){
        for (size_t column = 0; column < std::min(box.width, cut.width()); column++){
            out.pixel(box.left + column, box.top + row) = 0xff000000 | cut.pixel(column, row);
        }
    }
    return out;
}


SharedPicture make_shared_picture(const std::string& name, const ImageViewRGB32& picture, const ImageFloatBox& part){
    //  The comparison has 64 x 36 cells at most, of 6 x 6 pixels at least. So
    //  a part of this size is enough, if the cells come out the same: noise,
    //  or a thin line on the edge of a cell, can make a difference. A whole
    //  screen is a little larger, so that it can still be read.
    const bool all = part.x <= 0 && part.y <= 0 && part.width >= 1 && part.height >= 1;
    const double enough_width = 64 * (all ? 10 : 6);
    const double enough_height = 36 * (all ? 10 : 6);
    const double most_difference = 0.005;

    const double width = (double)picture.width();
    const double height = (double)picture.height();
    double scale = std::max(enough_width / (part.width * width), enough_height / (part.height * height));
    const QImage whole = to_QImage_ref(picture);
    SharedPicture out;
    out.name = name;
    out.part = part;
    while (true){
        scale = std::min(scale, 1.0);
        out.screen_width = (size_t)std::max(1.0, std::round(width * scale));
        out.screen_height = (size_t)std::max(1.0, std::round(height * scale));
        const PixelBox box = pixels_of(part, out.screen_width, out.screen_height);
        const QRect cut((int)box.left, (int)box.top, (int)box.width, (int)box.height);
        const QImage small = scale < 1
            ? whole.scaled((int)out.screen_width, (int)out.screen_height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            : whole;
        out.cut = QImage_to_ImageRGB32(small.copy(cut).convertToFormat(QImage::Format_RGB32));
        if (scale >= 1){
            return out;
        }
        if (all){
            match_cells(out.cut, ClaudePlays::screen_thumb(picture));
        }
        MacroGoal goal;
        goal.picture = out.screen();
        goal.part = part;
        if (macro_goal_difference(goal, picture) <= most_difference){
            return out;
        }
        scale *= 1.5;
    }
}


QString collect_macro_share(Logger& logger, const MacroPage& page, MacroShare& out){
    out.page = page;
    out.macros.clear();
    out.pictures.clear();

    //  The names as they are in the folder: "a/b" is the file "a_b".
    out.page.name = macro_file_name(page.name);
    only_what_it_uses(out.page);
    for (MacroStep& step : out.page.steps){
        step.macro = macro_file_name(step.macro);
        step.otherwise = macro_file_name(step.otherwise);
        step.picture = macro_file_name(step.picture);
    }

    std::set<std::string> macros;
    std::set<std::string> pictures;
    names_of(out.page, macros, pictures);
    std::set<std::string> here_macros;
    std::set<std::string> here_pictures;
    for (const std::string& name : macros){
        if (!name.empty() && is_there(macro_path(name))){
            here_macros.insert(name);
        }
    }
    for (const std::string& name : pictures){
        if (!name.empty() && is_there(macro_goal_path(name))){
            here_pictures.insert(name);
        }
    }
    const QString missing = missing_in(out.page, here_macros, here_pictures);
    if (!missing.isEmpty()){
        return missing;
    }
    if (macros.size() > MOST_MACROS || pictures.size() > MOST_PICTURES || out.page.steps.size() > MOST_ROWS){
        return tr_ui("This is too much for one file.");
    }

    for (const std::string& name : macros){
        SharedMacro macro;
        const QString problem = load_local_macro(name, macro);
        if (!problem.isEmpty()){
            return problem;
        }
        out.macros.push_back(std::move(macro));
    }
    uint64_t pixels = 0;
    for (const std::string& name : pictures){
        try{
            const MacroGoal goal = load_macro_goal(logger, name);
            out.pictures.push_back(make_shared_picture(name, goal.picture, goal.part));
        }catch (const Exception&){
            return tr_ui("The picture \"%1\" cannot be read.").arg(qs(name));
        }
        //  (Reading the file has the same limit.)
        pixels += (uint64_t)out.pictures.back().screen_width * out.pictures.back().screen_height;
        if (pixels > MOST_PIXELS){
            return tr_ui("This is too much for one file.");
        }
    }
    return QString();
}


QByteArray write_macro_share(const MacroShare& share){
    JsonObject file;
    file["aiplaysall_macro"] = FORMAT;
    file["made_with"] = PROGRAM_VERSION;
    file["title"] = share.title.toStdString();
    file["about"] = share.about.toStdString();
    file["author"] = share.author.toStdString();
    file["game"] = share.game.toStdString();
    file["console"] = share.console;
    file["play"] = write_page(share.page);
    JsonArray macros;
    for (const SharedMacro& macro : share.macros){
        JsonObject item;
        item["name"] = macro.name;
        item["controller_class"] = CONTROLLER_CLASS_STRINGS().get_string(macro.controller);
        item["history"] = macro.history.clone();
        macros.push_back(std::move(item));
    }
    file["macros"] = std::move(macros);
    JsonArray pictures;
    for (const SharedPicture& picture : share.pictures){
        JsonObject item;
        item["name"] = picture.name;
        item["screen_width"] = picture.screen_width;
        item["screen_height"] = picture.screen_height;
        item["x"] = picture.part.x;
        item["y"] = picture.part.y;
        item["width"] = picture.part.width;
        item["height"] = picture.part.height;
        QBuffer png;
        png.open(QIODevice::WriteOnly);
        to_QImage_ref(picture.cut).convertToFormat(QImage::Format_RGB888).save(&png, "PNG");
        item["png"] = png.data().toBase64().toStdString();
        pictures.push_back(std::move(item));
    }
    file["pictures"] = std::move(pictures);
    return QByteArray::fromStdString(file.dump(1));
}


QString read_macro_share(const QByteArray& bytes, const QString& file_name, MacroShare& out){
    out = MacroShare();
    if (bytes.size() > MACRO_SHARE_BYTES || too_much_json(bytes)){
        return tr_ui("This file is too large.");
    }
    const JsonValue json = parse_json(bytes.toStdString());
    const JsonObject* file = json.to_object();
    if (file == nullptr){
        return not_a_macro();
    }

    if (file->get_value("aiplaysall_macro") == nullptr){
        //  A macro from the folder UserSettings/Macros.
        if (file->get_array("history") == nullptr){
            return not_a_macro();
        }
        QString name = file_name;
        name.remove(QString(".json"), Qt::CaseInsensitive);
        out.page.name = macro_file_name(name.toStdString());
        if (out.page.name.empty()){
            out.page.name = "Macro";
        }
        out.page.has_settings = false;
        out.title = qs(out.page.name);
        out.game = text_of(*file, "game", MACRO_SHARE_TITLE);
        out.console = text_of(*file, "console", MOST_CONSOLE).toStdString();
        out.macros.emplace_back();
        return read_macro(out.page.name, *file, out.macros.back());
    }

    const int64_t format = file->get_integer_default("aiplaysall_macro");
    if (format > FORMAT){
        return tr_ui("This file was made with a newer AIPlaysAll. Update AIPlaysAll first (About).");
    }
    const JsonObject* play = file->get_object("play");
    const JsonArray* macros = file->get_array("macros");
    const JsonArray* pictures = file->get_array("pictures");
    if (format < 1 || play == nullptr || macros == nullptr || pictures == nullptr || !read_page(*play, out.page)){
        return not_a_macro();
    }
    if (macros->size() > MOST_MACROS || pictures->size() > MOST_PICTURES){
        return tr_ui("This file is too large.");
    }
    out.title = text_of(*file, "title", MACRO_SHARE_TITLE);
    out.about = text_of(*file, "about", MACRO_SHARE_ABOUT, true);
    out.author = text_of(*file, "author", MACRO_SHARE_AUTHOR);
    out.game = text_of(*file, "game", MACRO_SHARE_TITLE);
    out.console = text_of(*file, "console", MOST_CONSOLE).toStdString();

    std::set<std::string> macro_names;
    for (const JsonValue& item : *macros){
        const JsonObject* macro = item.to_object();
        const std::string name = macro == nullptr ? "" : macro_file_name(macro->get_string_default("name"));
        if (name.empty() || name.size() > MOST_FILE_NAME || !macro_names.insert(name).second){
            return not_a_macro();
        }
        out.macros.emplace_back();
        const QString problem = read_macro(name, *macro, out.macros.back());
        if (!problem.isEmpty()){
            return problem;
        }
    }
    std::set<std::string> picture_names;
    uint64_t pixels = 0;
    for (const JsonValue& item : *pictures){
        const JsonObject* picture = item.to_object();
        const std::string name = picture == nullptr ? "" : macro_file_name(picture->get_string_default("name"));
        if (name.empty() || name.size() > MOST_FILE_NAME || !picture_names.insert(name).second){
            return not_a_macro();
        }
        out.pictures.emplace_back();
        out.pictures.back().name = name;
        const QString problem = read_picture(*picture, pixels, out.pictures.back());
        if (!problem.isEmpty()){
            return problem;
        }
    }
    if (!missing_in(out.page, macro_names, picture_names).isEmpty()){
        return tr_ui("This file is not complete: it plays a macro, or looks for a picture, that is not in it.");
    }
    if (out.title.isEmpty()){
        out.title = tr_ui("Macro without a title");
    }
    return QString();
}


namespace{

//  What a name stands for in a file: a macro, a picture, or both (a macro and
//  its goal picture have the same name).
struct SharedName{
    const SharedMacro* macro = nullptr;
    const SharedPicture* picture = nullptr;
};

enum class Place{
    EMPTY,      //  Nothing has this name yet.
    SAME,       //  The same macro and picture are there already.
    OTHER,      //  Something else has this name.
};
Place place_of(Logger& logger, const std::string& name, const SharedName& item){
    if (!is_there(macro_path(name)) && !is_there(macro_goal_path(name)) && !is_there(macro_goal_box_path(name))){
        return Place::EMPTY;
    }
    if (item.macro != nullptr){
        SharedMacro here;
        if (!is_there(macro_path(name)) || !load_local_macro(name, here).isEmpty() ||
            here.controller != item.macro->controller || here.history != item.macro->history
        ){
            return Place::OTHER;
        }
    }
    if (item.picture != nullptr){
        if (!is_there(macro_goal_path(name))){
            return Place::OTHER;
        }
        try{
            const MacroGoal here = load_macro_goal(logger, name);
            if (!same_part(here.part, item.picture->part) || !same_pixels(here.picture, item.picture->screen())){
                return Place::OTHER;
            }
        }catch (const Exception&){
            return Place::OTHER;
        }
    }
    return Place::SAME;
}

//  Names that Windows keeps for itself, with any extension.
bool is_reserved(const std::string& name){
    const std::string text = lower(name);
    if (text == "con" || text == "prn" || text == "aux" || text == "nul"){
        return true;
    }
    return text.size() == 4 && (text.substr(0, 3) == "com" || text.substr(0, 3) == "lpt") && text[3] >= '0' && text[3] <= '9';
}

//  "name", or "name 2", "name 3" ... no longer than MOST_NAME.
std::string numbered(const std::string& name, size_t number){
    const std::string tail = number == 1 ? std::string() : " " + std::to_string(number);
    //  (A long name in Japanese is "____1" as a file: its start says nothing.)
    const std::string start = macro_file_name(name.substr(0, MOST_NAME - tail.size()));
    return (start.empty() ? std::string("Macro") : start) + tail;
}

}


MacroShareAdded add_macro_share(Logger& logger, const MacroShare& share){
    std::map<std::string, SharedName> names;
    for (const SharedMacro& macro : share.macros){
        names[macro.name].macro = &macro;
    }
    for (const SharedPicture& picture : share.pictures){
        names[picture.name].picture = &picture;
    }

    MacroShareAdded ret;
    std::vector<std::string> written;
    const auto undo = [&](const QString& problem){
        for (const std::string& path : written){
            std::error_code error;
            Filesystem::remove(Filesystem::Path(path), error);
        }
        MacroShareAdded failed;
        failed.problem = problem;
        return failed;
    };
    const QString cannot = tr_ui("Nothing was added: the folder of the macros cannot be written. Is the disk full?");
    try{
        Filesystem::create_directories(Filesystem::Path(SETTINGS_PATH() + "Macros/"));

        //  First a name for everything, then the files. (Windows and macOS see
        //  "Walk" and "walk" as one file.)
        std::map<std::string, std::string> here;
        std::set<std::string> taken;
        std::set<std::string> to_write;
        for (const auto& item : names){
            for (size_t number = 1;; number++){
                const std::string name = numbered(item.first, number);
                if (is_reserved(name) || taken.count(lower(name)) != 0){
                    continue;
                }
                const Place place = place_of(logger, name, item.second);
                if (place == Place::OTHER){
                    continue;
                }
                taken.insert(lower(name));
                here[item.first] = name;
                if (place == Place::EMPTY){
                    to_write.insert(item.first);
                }else{
                    ret.same += item.second.macro != nullptr ? 1 : 0;
                    ret.same += item.second.picture != nullptr ? 1 : 0;
                }
                if (name != item.first){
                    ret.renamed.emplace_back(item.first, name);
                }
                break;
            }
        }

        for (const auto& item : names){
            ret.macros += item.second.macro != nullptr ? 1 : 0;
            ret.pictures += item.second.picture != nullptr ? 1 : 0;
            if (to_write.count(item.first) == 0){
                continue;
            }
            const std::string& name = here[item.first];
            if (item.second.macro != nullptr){
                const std::string path = macro_path(name);
                written.push_back(path);
                macro_file(*item.second.macro, share.console, share.game.toStdString()).dump(path);
            }
            if (item.second.picture != nullptr){
                written.push_back(macro_goal_path(name));
                written.push_back(macro_goal_box_path(name));
                save_macro_goal(logger, name, item.second.picture->screen(), item.second.picture->part);
            }
            //  A full disk is not always noticed while writing.
            if (place_of(logger, name, item.second) != Place::SAME){
                return undo(cannot);
            }
        }

        ret.page = share.page;
        const auto rename = [&](std::string& name){
            const auto found = here.find(name);
            if (found != here.end()){
                name = found->second;
            }
        };
        rename(ret.page.name);
        for (MacroStep& step : ret.page.steps){
            rename(step.picture);
            rename(step.macro);
            rename(step.otherwise);
        }
    }catch (const Exception& e){
        logger.log("Adding a shared macro: " + e.message(), COLOR_RED);
        return undo(cannot);
    }catch (const std::exception& e){
        logger.log(std::string("Adding a shared macro: ") + e.what(), COLOR_RED);
        return undo(cannot);
    }
    logger.log(
        //  (The log is HTML: no text of the file in it.)
        "A shared file was added: " + std::to_string(ret.macros) + " macro(s), " +
        std::to_string(ret.pictures) + " picture(s), " + std::to_string(ret.same) + " of them were here already.",
        COLOR_BLUE
    );
    return ret;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  Names for a test, in the folder of the macros of this installation. Their
//  files are gone again after the test, and so are the folders that were not
//  there before.
class TestNames{
public:
    TestNames()
        : name("AIPlaysAll test " + std::to_string(std::random_device{}()))
        , m_settings(SETTINGS_PATH())
        , m_folder(SETTINGS_PATH() + "Macros/")
        , m_had_settings(Filesystem::exists(m_settings))
        , m_had_folder(Filesystem::exists(m_folder))
    {
        Filesystem::create_directories(m_folder);
    }
    ~TestNames(){
        for (const Filesystem::Path& file : files()){
            std::error_code error;
            Filesystem::remove(file, error);
        }
        if (!m_had_folder){
            Filesystem::remove_no_throw(m_folder);
        }
        if (!m_had_settings){
            Filesystem::remove_no_throw(m_settings);
        }
    }
    std::vector<Filesystem::Path> files() const{
        std::vector<Filesystem::Path> found;
        for (const Filesystem::Path& file : Filesystem::list_directory(m_folder)){
            if (file.filename().string().rfind(name, 0) == 0){
                found.push_back(file);
            }
        }
        return found;
    }

    const std::string name;

private:
    const Filesystem::Path m_settings;
    const Filesystem::Path m_folder;
    const bool m_had_settings;
    const bool m_had_folder;
};

//  A screen with a pattern and the noise of a capture card.
ImageRGB32 test_picture(size_t width, size_t height, double moved){
    ImageRGB32 picture(width, height);
    uint32_t random = 1;
    for (size_t row = 0; row < height; row++){
        const double y = (double)row / (double)height;
        for (size_t column = 0; column < width; column++){
            const double x = (double)column / (double)width;
            random = random * 1103515245 + 12345;
            const double noise = (double)((random >> 16) % 13) - 6;
            const auto color = [&](double value){
                return (uint32_t)std::clamp(value + noise, 0.0, 255.0);
            };
            picture.pixel(column, row) = 0xff000000 |
                (color(128 + 100 * std::sin(20 * x + moved)) << 16) |
                (color(128 + 100 * std::sin(15 * y + moved)) << 8) |
                color(x > 0.5 ? 200 : 60);
        }
    }
    return picture;
}

JsonObject test_step(const std::string& buttons, int64_t ms){
    JsonObject step;
    if (!buttons.empty()){
        step["buttons"] = buttons;
    }
    step["ms"] = ms;
    return step;
}
JsonObject test_macro(const std::string& buttons, int64_t ms){
    JsonArray history;
    history.push_back(test_step(buttons, ms));
    JsonObject right = test_step("", 100);
    right["lxf"] = 0.7;
    right["lyf"] = 0.1;
    history.push_back(std::move(right));
    history.push_back(test_step("", 40));
    JsonObject file;
    file["controller_class"] = CONTROLLER_CLASS_STRINGS().get_string(ControllerClass::NintendoSwitch_ProController);
    file["history"] = std::move(history);
    return file;
}


class Test_MacroShare : public UnitTest{
public:
    Test_MacroShare()
        : UnitTest("AIPlaysAll::MacroShare - a macro to a file and back")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const TestNames names;
        const std::string walk = names.name + " Walk";
        const std::string fight = names.name + " Fight";
        const std::string battle = names.name + " Battle";
        test_macro("B", 500).dump(macro_path(walk));
        test_macro("A HOME", 250).dump(macro_path(fight));
        const ImageFloatBox box(0.6, 0.1, 0.3, 0.2);
        const ImageRGB32 screen = test_picture(1920, 1080, 0);
        save_macro_goal(logger, battle, screen, box);
        save_macro_goal(logger, walk, screen, ImageFloatBox(0, 0, 1, 1));

        MacroPage page;
        page.what = MacroPage::What::STEPS;
        page.name = walk;
        page.rounds = 0;
        page.pause_ms = 1500;
        page.speed = 150;
        page.until_goal = true;
        page.difference = 7;
        page.steps = {
            {MacroStepAction::PLAY, "left over", 5, walk, "left over"},
            {MacroStepAction::WAIT, battle, 20, fight, walk},
            {MacroStepAction::PAUSE, "left over", 3, "left over", ""},
        };
        MacroShare made;
        QString problem = collect_macro_share(logger, page, made);
        check(problem.isEmpty(), "collected: " + problem.toStdString());
        check(made.macros.size() == 2 && made.pictures.size() == 2, "two macros and two pictures, each once");
        made.title = "Catch them";
        made.about = "Start in the grass.\nEnglish game.";
        made.author = "Somebody";
        made.game = "PlayStation 3";
        made.console = "ps3";
        const QByteArray bytes = write_macro_share(made);
        check(!bytes.contains("left over"), "what an earlier choice left in the table is not in the file");
        check(!bytes.contains(QByteArray::fromStdString(SETTINGS_PATH())), "no folder of this computer in the file");

        MacroShare read;
        problem = read_macro_share(bytes, "x.macro.json", read);
        check(problem.isEmpty(), "read back: " + problem.toStdString());
        check(
            read.title == made.title && read.about == made.about && read.author == made.author &&
            read.game == made.game && read.console == "ps3",
            "the texts"
        );
        const MacroPage& back = read.page;
        check(
            back.what == MacroPage::What::STEPS && back.name == walk && back.rounds == 0 && back.pause_ms == 1500 &&
            back.speed == 150 && back.until_goal && back.difference == 7,
            "the settings"
        );
        check(
            back.steps.size() == 3 && back.steps[1].action == MacroStepAction::WAIT && back.steps[1].picture == battle &&
            back.steps[1].seconds == 20 && back.steps[1].macro == fight && back.steps[1].otherwise == walk &&
            back.steps[2].action == MacroStepAction::PAUSE && back.steps[2].seconds == 3,
            "the rows of the table"
        );
        check(read.macros.size() == 2 && read.macros[0].name == fight && read.macros[0].ms == 390, "the time of a macro");
        check(
            read.macros.size() == 2 && read.macros[0].buttons == std::vector<std::string>{"A", "HOME"},
            "the buttons of a macro"
        );

        //  On the same computer everything is there already.
        const size_t before = names.files().size();
        MacroShareAdded added = add_macro_share(logger, read);
        check(added.problem.isEmpty() && added.macros == 2 && added.pictures == 2, "added");
        //  (Fight and Walk are the same. Battle was saved as it was on the
        //  screen, and in the file it is small and cut.)
        check(added.same == 1 && added.renamed.size() == 2, "the pictures here are not the ones of the file");
        const std::string battle_2 = battle + " 2";
        const std::string walk_2 = walk + " 2";
        check(
            added.page.name == walk_2 && added.page.steps.size() == 3 && added.page.steps[0].macro == walk_2 &&
            added.page.steps[1].picture == battle_2 && added.page.steps[1].macro == fight &&
            added.page.steps[1].otherwise == walk_2,
            "the page has the new names"
        );
        check(names.files().size() == before + 4, "the picture and box of Battle, and the macro and picture of Walk");
        MacroGoal here = load_macro_goal(logger, battle_2);
        check(macro_goal_difference(here, screen) < 0.01, "the added picture is seen on the screen");
        check(macro_goal_difference(here, test_picture(1920, 1080, 2)) > 0.3, "and not on another one");
        check((here.picture.pixel(5, 5) & 0xffffff) == 0, "black outside of the box");

        added = add_macro_share(logger, read);
        check(added.problem.isEmpty() && added.same == 4 && names.files().size() == before + 4, "a second time nothing is new");
        check(added.page.name == walk_2, "and the page still has the names of the first time");

        //  One macro, without a picture.
        page = MacroPage();
        page.name = walk;
        problem = collect_macro_share(logger, page, made);
        check(problem.isEmpty() && made.macros.size() == 1 && made.pictures.empty(), "one macro: " + problem.toStdString());
        page.name = names.name + " nothing";
        check(!collect_macro_share(logger, page, made).isEmpty(), "a macro that is not there");
        page.name = "";
        check(!collect_macro_share(logger, page, made).isEmpty(), "a macro without a name");
        page.name = fight;
        page.until_goal = true;
        check(!collect_macro_share(logger, page, made).isEmpty(), "a goal picture that is not there");

        //  The file of a macro as Record writes it.
        problem = read_macro_share(QByteArray::fromStdString(test_macro("A", 100).dump()), "My walk.json", read);
        check(
            problem.isEmpty() && read.macros.size() == 1 && read.page.name == "My walk" &&
            read.page.what == MacroPage::What::MACRO && !read.page.has_settings,
            "a macro of Record: " + problem.toStdString()
        );

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_MacroSharePicture : public UnitTest{
public:
    Test_MacroSharePicture()
        : UnitTest("AIPlaysAll::MacroShare - a picture is small and has only its box")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const std::vector<ImageFloatBox> parts{
            {0, 0, 1, 1}, {0.6, 0.1, 0.3, 0.2}, {0.9, 0.05, 0.04, 0.05}, {0.0, 0.93, 1.0, 0.07}, {0.123, 0.234, 0.5, 0.5},
        };
        for (const auto& size : std::vector<std::pair<size_t, size_t>>{{1920, 1080}, {1280, 720}, {640, 480}}){
            const ImageRGB32 screen = test_picture(size.first, size.second, 0);
            const ImageRGB32 other = test_picture(size.first, size.second, 2);
            for (const ImageFloatBox& part : parts){
                const std::string what =
                    std::to_string(size.first) + " wide, box at " + std::to_string(part.x) + ", " + std::to_string(part.y);
                const SharedPicture shared = make_shared_picture("x", screen, part);
                const PixelBox box = pixels_of(part, shared.screen_width, shared.screen_height);
                check(shared.cut.width() == box.width && shared.cut.height() == box.height, what + ": the size of the cut");
                check(shared.cut.width() * shared.cut.height() <= 900 * 540, what + ": it is not small");
                MacroGoal goal;
                goal.picture = shared.screen();
                goal.part = part;
                check(macro_goal_difference(goal, screen) <= 0.02, what + ": it is not seen on its own screen");
                check(macro_goal_difference(goal, other) > 0.2, what + ": it is seen on another screen");
            }
        }

        //  A screen full of small text: light and dark points, in lines.
        ImageRGB32 text(1920, 1080);
        uint32_t random = 7;
        for (size_t row = 0; row < text.height(); row++){
            for (size_t column = 0; column < text.width(); column++){
                random = random * 1103515245 + 12345;
                const bool light = (row / 12) % 2 == 0 && (column / 2 + row / 2 + column / 97) % 5 < 2;
                const uint32_t color = (light ? 230 : 20) + ((random >> 16) % 5);
                text.pixel(column, row) = 0xff000000 | color << 16 | color << 8 | color;
            }
        }
        const SharedPicture shared = make_shared_picture("x", text, {0, 0, 1, 1});
        check(shared.screen_width == 640 && shared.screen_height == 360, "small text: it is not small");
        MacroGoal goal;
        goal.picture = shared.screen();
        check(macro_goal_difference(goal, text) <= 0.005, "small text: it is not seen on its own screen");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_MacroShareBad : public UnitTest{
public:
    Test_MacroShareBad()
        : UnitTest("AIPlaysAll::MacroShare - files that are no good")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const TestNames names;
        //  A good file, changed by "change" before it is read.
        const std::string good_name = names.name + " Good";
        const auto file_with = [&](const std::function<void(JsonObject&)>& change){
            MacroShare share;
            share.title = "Good";
            share.page.name = good_name;
            share.page.until_goal = true;
            share.macros.emplace_back();
            SharedMacro& macro = share.macros.back();
            if (!read_macro(good_name, test_macro("A", 100), macro).isEmpty()){
                failures += "the good macro\n";
            }
            share.pictures.push_back(make_shared_picture(good_name, test_picture(640, 360, 0), {0.5, 0.5, 0.25, 0.25}));
            JsonValue json = parse_json(write_macro_share(share).toStdString());
            change(json.to_object_throw());
            return QByteArray::fromStdString(json.dump());
        };
        const auto refused = [&](const std::string& what, const std::function<void(JsonObject&)>& change){
            MacroShare read;
            check(!read_macro_share(file_with(change), "x.json", read).isEmpty(), "taken: " + what);
        };
        const auto macro_of = [](JsonObject& file) -> JsonObject&{
            return file.get_array_throw("macros")[0].to_object_throw();
        };
        const auto step_of = [&](JsonObject& file) -> JsonObject&{
            return macro_of(file).get_array_throw("history")[0].to_object_throw();
        };
        const auto picture_of = [](JsonObject& file) -> JsonObject&{
            return file.get_array_throw("pictures")[0].to_object_throw();
        };

        MacroShare read;
        check(read_macro_share(file_with([](JsonObject&){}), "x.json", read).isEmpty(), "the good file is taken");
        for (const char* text : {"", "hello", "[]", "{}", "{\"aiplaysall_macro\": 1}", "{\"history\": 3}", "{\"history\": []}"}){
            check(!read_macro_share(text, "x.json", read).isEmpty(), std::string("taken: ") + text);
        }
        check(!read_macro_share(QByteArray(1000000, '['), "x.json", read).isEmpty(), "a million brackets");
        check(!read_macro_share("[" + QByteArray("1,").repeated(3000000) + "1]", "x.json", read).isEmpty(), "millions of values");

        refused("a newer version", [](JsonObject& file){ file["aiplaysall_macro"] = 2; });
        refused("no page", [](JsonObject& file){ file["play"] = 3; });
        refused("something else to do", [](JsonObject& file){ file.get_object_throw("play")["what"] = "record"; });
        refused("a macro that is not in the file", [](JsonObject& file){ file.get_object_throw("play")["name"] = "Other"; });
        refused("no macros", [](JsonObject& file){ file["macros"] = JsonArray(); });
        refused("no pictures", [](JsonObject& file){ file["pictures"] = JsonArray(); });
        refused("a keyboard", [&](JsonObject& file){
            macro_of(file)["controller_class"] = CONTROLLER_CLASS_STRINGS().get_string(ControllerClass::HID_Keyboard);
        });
        refused("an unknown controller", [&](JsonObject& file){ macro_of(file)["controller_class"] = "Hammer"; });
        refused("no name", [&](JsonObject& file){ macro_of(file)["name"] = "///"; });
        refused("an unknown button", [&](JsonObject& file){ step_of(file)["buttons"] = "A FORMAT"; });
        refused("an unknown d-pad", [&](JsonObject& file){ step_of(file)["dpad"] = "sideways"; });
        refused("a time below 0", [&](JsonObject& file){ step_of(file)["ms"] = -5; });
        refused("a time without an end", [&](JsonObject& file){ step_of(file)["ms"] = (int64_t)1 << 62; });
        refused("no time", [&](JsonObject& file){ step_of(file)["ms"] = "long"; });
        refused("a picture that is none", [&](JsonObject& file){ picture_of(file)["png"] = "aGVsbG8="; });
        refused("a picture that is not base64", [&](JsonObject& file){ picture_of(file)["png"] = "!!"; });
        refused("a picture of another size", [&](JsonObject& file){ picture_of(file)["width"] = 0.4; });
        refused("a box outside of the screen", [&](JsonObject& file){ picture_of(file)["x"] = 0.9; });
        refused("a screen as large as a house", [&](JsonObject& file){ picture_of(file)["screen_width"] = 1000000; });
        refused("too many large screens", [&](JsonObject& file){
            JsonObject& picture = picture_of(file);
            const PixelBox box = pixels_of({0.5, 0.5, 0.005, 0.01}, 7680, 4320);
            const SharedPicture cut = make_shared_picture("x", test_picture(box.width, box.height, 0), {0, 0, 1, 1});
            QBuffer png;
            png.open(QIODevice::WriteOnly);
            to_QImage_ref(cut.cut).save(&png, "PNG");
            picture["png"] = png.data().toBase64().toStdString();
            picture["screen_width"] = 7680;
            picture["screen_height"] = 4320;
            picture["x"] = 0.5;
            picture["y"] = 0.5;
            picture["width"] = 0.005;
            picture["height"] = 0.01;
            JsonArray& pictures = file.get_array_throw("pictures");
            for (int c = 0; c < 4; c++){
                JsonValue again = pictures[0].clone();
                again.to_object_throw()["name"] = "Other " + std::to_string(c);
                pictures.push_back(std::move(again));
            }
        });
        refused("a name that no file has", [&](JsonObject& file){
            const std::string name(300, 'x');
            macro_of(file)["name"] = name;
            picture_of(file)["name"] = name;
            file.get_object_throw("play")["name"] = name;
        });
        refused("two with one name", [&](JsonObject& file){
            JsonArray& macros = file.get_array_throw("macros");
            JsonValue again = macros[0].clone();
            macros.push_back(std::move(again));
        });

        //  What is put right.
        check(
            read_macro_share(file_with([&](JsonObject& file){
                JsonObject& step = step_of(file);
                step["lxf"] = 50;
                step["ryf"] = -1.5;
                step["else"] = "not ours";
                file["console"] = std::string(1000, 'x');
                file["title"] = QString(u"A\u202e title\n\tof two lines").toStdString() + std::string(500, 'x');
                file.get_object_throw("play")["speed"] = 1000000;
            }), "x.json", read).isEmpty(),
            "a stick that goes too far"
        );
        if (!read.macros.empty() && !read.macros[0].history.empty()){
            const JsonObject& step = read.macros[0].history[0].to_object_throw();
            check(step.get_double_default("lxf") == 1.0 && step.get_double_default("ryf") == -1.0, "the stick is at its end");
            check(step.get_value("else") == nullptr, "nothing else of the file goes along");
        }
        check(read.page.speed == 1000, "the speed is one of the page");
        check(read.console.size() == (size_t)MOST_CONSOLE, "the console is a short text");
        check(read.title.startsWith("A title  of two lines") && read.title.size() == MACRO_SHARE_TITLE, "the title: " + read.title.toStdString());

        //  Names that are no good as a file.
        const auto added_as = [&](const std::string& name){
            MacroShare share;
            share.page.name = name;
            share.macros.emplace_back();
            if (!read_macro(name, test_macro("A", 100), share.macros.back()).isEmpty()){
                return std::string();
            }
            const MacroShareAdded added = add_macro_share(logger, share);
            return added.problem.isEmpty() ? added.page.name : added.problem.toStdString();
        };
        const std::string longer = names.name + " " + std::string(200, 'x');
        check(added_as(longer) == longer.substr(0, MOST_NAME), "a long name");
        check(added_as(good_name) == good_name, "a name that is free");
        check(is_reserved("Con") && is_reserved("lpt1") && !is_reserved("Conny") && !is_reserved("com"), "names that Windows keeps");
        const std::string japanese = std::string(100, '_') + "1";
        check(numbered(japanese, 1) == "Macro" && numbered(japanese, 2) == "Macro 2", "a name without a letter at the start");
        {
            MacroPage page;
            page.name = std::string(2000, 'x');
            page.until_goal = true;
            MacroShare made;
            check(!collect_macro_share(logger, page, made).isEmpty(), "a name that is too long for a file");
        }
        check(numbered("con", 2) == "con 2" && numbered(longer, 12).size() == MOST_NAME, "names with a number");

        //  Two names that are one file on Windows and macOS.
        MacroShare two;
        two.page.name = good_name;
        for (const std::string& name : {names.name + " two", names.name + " TWO"}){
            two.macros.emplace_back();
            check(read_macro(name, test_macro(name.back() == 'O' ? "A" : "B", 100), two.macros.back()).isEmpty(), "one of two");
        }
        check(add_macro_share(logger, two).renamed.size() == 1, "one of the two gets a number");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}


void add_tests_MacroShare(UnitTestDatabase& database){
    database.add<Test_MacroShare>();
    database.add<Test_MacroSharePicture>();
    database.add<Test_MacroShareBad>();
}



}
}
