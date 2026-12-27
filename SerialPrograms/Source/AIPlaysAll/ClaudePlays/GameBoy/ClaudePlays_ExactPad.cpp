/*  AIPlaysAll AI Plays: the pad of an emulator, frame by frame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_ExactPad.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

//  70224 clocks at 4194304 Hz.
const double FRAME_MILLISECONDS = 70224.0 * 1000.0 / 4194304.0;

std::string in_capitals(const std::string& text){
    std::string ret;
    for (const char ch : trimmed(text)){
        ret += (char)std::toupper((unsigned char)ch);
    }
    return ret;
}
std::string in_small(const std::string& text){
    std::string ret;
    for (const char ch : trimmed(text)){
        ret += (char)std::tolower((unsigned char)ch);
    }
    return ret;
}

bool is_button(const std::string& name){
    for (const char* button : {"A", "B", "START", "SELECT", "UP", "DOWN", "LEFT", "RIGHT"}){
        if (name == button){
            return true;
        }
    }
    return false;
}

std::vector<std::string> list_of(const QJsonValue& value){
    std::vector<std::string> ret;
    if (value.isString()){
        //  "RIGHT+A" or "RIGHT, A" for ["RIGHT", "A"].
        std::string word;
        for (const char ch : value.toString().toStdString() + "+"){
            if (ch == '+' || ch == ','){
                if (!trimmed(word).empty()){
                    ret.push_back(trimmed(word));
                }
                word.clear();
            }else{
                word += ch;
            }
        }
        return ret;
    }
    for (const QJsonValue& item : value.toArray()){
        if (item.isString()){
            ret.push_back(trimmed(item.toString().toStdString()));
        }
    }
    return ret;
}

}


std::chrono::milliseconds frames_time(int frames){
    return std::chrono::milliseconds((int64_t)std::llround(FRAME_MILLISECONDS * std::max(0, frames)));
}

void ExactPad::play(const std::vector<PadStep>& steps){
    bool played = false;
    for (const PadStep& step : steps){
        if (step.frames <= 0){
            continue;
        }
        if (step.buttons.empty()){
            m_console.wait(frames_time(step.frames));
        }else{
            PadInput input;
            input.buttons = step.buttons;
            m_console.hold(input, frames_time(step.frames));
        }
        m_frames += step.frames;
        played = true;
    }
    if (played){
        m_console.settle();
        m_console.stand_still();
    }
}
void ExactPad::hold(const std::vector<std::string>& buttons, int frames){
    play({PadStep{buttons, frames}});
}
void ExactPad::press(const std::string& button, int frames, int after){
    play({PadStep{{button}, frames}, PadStep{{}, after}});
}
void ExactPad::wait(int frames){
    play({PadStep{{}, frames}});
}


ToolInput::ToolInput(const PlayCall& call){
    const QJsonObject input =
        QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
    for (auto it = input.begin(); it != input.end(); ++it){
        const QJsonValue given = it.value();
        Value value;
        value.name = it.key().toStdString();
        if (given.isDouble()){
            value.kind = Value::Kind::NUMBER;
            value.number = given.toDouble();
        }else if (given.isBool()){
            value.kind = Value::Kind::YES_NO;
            value.yes = given.toBool();
        }else if (given.isString()){
            value.kind = Value::Kind::WORD;
            value.word = trimmed(given.toString().toStdString());
            value.words = list_of(given);
            //  A number that came as a word.
            bool good = false;
            const double number = given.toString().trimmed().toDouble(&good);
            if (good){
                value.number = number;
            }
        }else if (given.isArray()){
            const QJsonArray list = given.toArray();
            if (!list.isEmpty() && list.first().isObject()){
                value.kind = Value::Kind::STEPS;
                for (const QJsonValue& item : list){
                    const QJsonObject one = item.toObject();
                    PadStep step;
                    for (const std::string& name : list_of(one.value(QLatin1String("buttons")))){
                        step.buttons.push_back(in_capitals(name));
                    }
                    step.frames = (int)std::clamp(one.value(QLatin1String("frames")).toDouble(1), -1.0, 100000.0);
                    value.steps.push_back(std::move(step));
                }
            }else{
                value.kind = Value::Kind::WORDS;
                value.words = list_of(given);
            }
        }
        m_values.push_back(std::move(value));
    }
}

const ToolInput::Value* ToolInput::find(const std::string& name) const{
    for (const Value& value : m_values){
        if (value.name == name){
            return &value;
        }
    }
    return nullptr;
}
bool ToolInput::has(const std::string& name) const{
    return find(name) != nullptr;
}
int ToolInput::integer(const std::string& name, int fallback, int lowest, int highest) const{
    const Value* value = find(name);
    if (value == nullptr || (value->kind != Value::Kind::NUMBER && value->number == 0 && value->word != "0")){
        return fallback;
    }
    return (int)std::clamp(value->number, (double)lowest, (double)highest);
}
std::string ToolInput::word(const std::string& name) const{
    return in_small(text(name));
}
std::string ToolInput::text(const std::string& name) const{
    const Value* value = find(name);
    if (value == nullptr){
        return "";
    }
    if (value->kind == Value::Kind::WORDS && !value->words.empty()){
        return value->words[0];
    }
    return value->word;
}
bool ToolInput::yes(const std::string& name, bool fallback) const{
    const Value* value = find(name);
    if (value == nullptr){
        return fallback;
    }
    switch (value->kind){
    case Value::Kind::YES_NO:
        return value->yes;
    case Value::Kind::NUMBER:
        return value->number != 0;
    case Value::Kind::WORD:{
        const std::string small_word = in_small(value->word);
        return small_word == "true" || small_word == "yes" || small_word == "1";
    }
    default:
        return fallback;
    }
}
std::vector<std::string> ToolInput::words(const std::string& name) const{
    const Value* value = find(name);
    return value == nullptr ? std::vector<std::string>() : value->words;
}
std::vector<PadStep> ToolInput::steps(
    const std::string& name, int most_steps, int most_frames, std::string& problem
) const{
    problem.clear();
    const Value* value = find(name);
    if (value == nullptr || value->steps.empty()){
        problem = "\"" + name + "\" has to be a list like [{\"buttons\": [\"RIGHT\", \"A\"], \"frames\": 20}].";
        return {};
    }
    if ((int)value->steps.size() > most_steps){
        problem = "At most " + std::to_string(most_steps) + " steps in one call.";
        return {};
    }
    int frames = 0;
    for (const PadStep& step : value->steps){
        if (step.frames < 1){
            problem = "\"frames\" of a step is 1 or more.";
            return {};
        }
        frames += step.frames;
        for (const std::string& button : step.buttons){
            if (!is_button(button)){
                problem = "There is no button \"" + button + "\": a Game Boy has A, B, START, SELECT, UP, DOWN, LEFT and RIGHT.";
                return {};
            }
        }
        const auto held = [&](const char* button){
            return std::find(step.buttons.begin(), step.buttons.end(), button) != step.buttons.end();
        };
        if ((held("LEFT") && held("RIGHT")) || (held("UP") && held("DOWN"))){
            problem = "Two opposite directions cannot be held together.";
            return {};
        }
        if (held("A") && held("B") && held("START") && held("SELECT")){
            problem = "A, B, START and SELECT together reset the game.";
            return {};
        }
    }
    if (frames > most_frames){
        problem = "At most " + std::to_string(most_frames) + " frames in one call (60 are a second).";
        return {};
    }
    return value->steps;
}


PlayResult tool_result(std::string text){
    PlayResult result;
    result.text = std::move(text);
    return result;
}
PlayResult tool_error(std::string text){
    PlayResult result;
    result.text = std::move(text);
    result.is_error = true;
    return result;
}

std::string count_words(int count, const std::string& one, const std::string& more){
    return std::to_string(count) + " " + (count == 1 ? one : more);
}
int from_bcd(uint8_t value){
    return (value >> 4) * 10 + (value & 0x0f);
}


}
}
}
