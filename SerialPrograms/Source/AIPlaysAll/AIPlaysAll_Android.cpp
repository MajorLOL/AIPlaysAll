/*  AIPlaysAll Android games (any game on the phone, over USB)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Ending.h"
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "ClaudePlays/ClaudePlays_External.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "ClaudePlays/ClaudePlays_Orders.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_PhonePlay.h"
#include "AIPlaysAll_PhoneRules.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_Android.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Android{

using namespace ClaudePlays;


const char* const ANDROID_LIST_NAME = "Android games";


void phone_point(
    int x, int y, int width, int height, int screen_width, int screen_height,
    int& phone_x, int& phone_y
){
    const double fx = width > 1 ? (double)x / (double)(width - 1) : 0.5;
    const double fy = height > 1 ? (double)y / (double)(height - 1) : 0.5;
    phone_x = std::clamp((int)std::lround(fx * (screen_width - 1)), 0, std::max(0, screen_width - 1));
    phone_y = std::clamp((int)std::lround(fy * (screen_height - 1)), 0, std::max(0, screen_height - 1));
}


namespace{


//  The phone, as the settings have it.
struct PhoneAddress{
    QString host;
    int port = 0;
};
PhoneAddress phone_of(Logger& logger){
    GlobalSettings& global = GlobalSettings::instance();
    PhoneAddress phone;
    phone.host = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
    phone.port = (int)global.MOBILE_PORT.current_value();
    if (phone.host.isEmpty()){
        //  No phone in the setup yet: the phone is on this computer's USB.
        logger.log("No phone in the setup yet: the phone on this computer's USB is used.");
        phone.host = "usb";
    }
    return phone;
}
//  (This computer makes a token for the phone on its own USB when the setup kept none.)
QString token_of(const PhoneAddress& phone){
    return PhoneUsb::is_usb(phone.host) ? PhoneUsb::agent_token() : mobile_token();
}
MobileAgent agent_of(Logger& logger){
    const PhoneAddress phone = phone_of(logger);
    return MobileAgent(phone.host, phone.port, token_of(phone));
}

void check_agent(Logger& logger, const MobileAgent& agent, MobileInfo& info){
    QString error;
    if (!agent.ping(&error)){
        throw UserSetupError(logger, "The agent of the phone does not answer: " + error.toStdString());
    }
    if (!agent.info(info, &error)){
        throw UserSetupError(logger, "The agent answers, but not about the phone: " + error.toStdString());
    }
}


//  A phone that is played with touches.
class TouchConsole : public PlayConsole{
public:
    static const PadLayout& phone_layout(){
        static const PadLayout layout{
            "an Android phone (the program works it over USB with ADB: the screen is a touch "
            "screen, see the tools \"touch\" and \"swipe\"; BACK is Android's back key)",
            {"BACK"},
            {},
            false,
            "a real Android phone",
            "On a phone, the game's own buttons on the screen are yes and no: touch them. BACK usually goes back or "
            "closes a window.",
            true,
        };
        return layout;
    }

    virtual const PadLayout& layout() const override{
        return phone_layout();
    }

    //  The screen as the last picture had it (0 before the first).
    virtual int width() const = 0;
    virtual int height() const = 0;

    //  In pixels of that screen.
    virtual void touch(int x, int y, int ms) = 0;
    virtual void swipe(int x1, int y1, int x2, int y2, int ms) = 0;

    //  For the rules (AIPlaysAll_PhoneRules.h): a new picture of the screen,
    //  read twice, the button under (x, y) of the screen and the whole
    //  screen. False: no picture came.
    virtual bool read_for_rules(int x, int y, std::string& button, std::string& whole) = 0;
    //  For the limits of a game: a new picture with the places of its text. Its
    //  pixels can be larger than those of the screen (the live picture). Nothing:
    //  no picture came.
    virtual std::optional<PhoneGame::Screen> read_screen() = 0;

    //  Something was done on the phone: the next picture must be one that came after it.
    virtual void acted(){}
};


//  The phone, worked through the agent, and its screen.
class PhoneConsole : public TouchConsole{
public:
    //  "video": the live picture of the agent, or null for a screenshot each
    //  time. "phone_width" x "phone_height": the screen as the agent says it
    //  is (upright), for the live picture, which is smaller. "reader": reads
    //  text with its places (null: read_screen() does not work).
    PhoneConsole(
        CancellableScope& scope, const MobileAgent& agent, MobileVideo* video,
        int phone_width, int phone_height, Language language, PhoneGame::Host* reader
    )
        : m_scope(scope)
        , m_agent(agent)
        , m_video(video)
        , m_phone_width(phone_width)
        , m_phone_height(phone_height)
        , m_language(language)
        , m_reader(reader)
    {}

    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        //  A key of Android is a press, not a hold: each one once, then the
        //  rest of the time waited.
        for (const std::string& name : input.buttons){
            key(name);
        }
        m_scope.wait_for(duration);
        acted();
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        const auto end = std::chrono::steady_clock::now() + duration;
        while (std::chrono::steady_clock::now() < end){
            key(name);
            m_scope.wait_for(std::chrono::milliseconds(150));
        }
        acted();
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_scope.wait_for(duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        QImage picture;
        if (!take(picture)){
            return false;
        }
        const ImageRGB32 frame = QImage_to_ImageRGB32(picture.convertToFormat(QImage::Format_ARGB32));
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        if (m_reader != nullptr){
            const QImage image = to_QImage_owning(picture);
            const PhoneGame::Screen words(image, m_reader->read(image));
            std::string text;
            for (const PhoneGame::TextLine& line : words.lines()){
                text += line.text.toStdString() + "\n";
            }
            return text;
        }
        return OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
    }

    virtual bool read_for_rules(int x, int y, std::string& button, std::string& whole) override{
        const double fx = m_width > 1 ? (double)x / (double)(m_width - 1) : 0.5;
        const double fy = m_height > 1 ? (double)y / (double)(m_height - 1) : 0.5;
        return screen([&](const ImageViewRGB32& picture){
            double bx = 0;
            double by = 0;
            double bw = 0;
            double bh = 0;
            phone_rule_button_box(fx, fy, bx, by, bw, bh);
            button = OCR::ocr_read(m_language, extract_box_reference(picture, ImageFloatBox(bx, by, bw, bh)), OCR::PageSegMode::AUTO);
            whole = OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
        });
    }

    virtual std::optional<PhoneGame::Screen> read_screen() override{
        QImage picture;
        if (m_reader == nullptr || !take(picture)){
            return std::nullopt;
        }
        return PhoneGame::Screen(picture, m_reader->read(picture));
    }

    virtual int width() const override{ return m_width; }
    virtual int height() const override{ return m_height; }

    virtual void touch(int x, int y, int ms) override{
        QString error;
        if (!m_agent.tap(x, y, ms, &error)){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The touch did not reach the phone: " + error.toStdString());
        }
        m_scope.wait_for(std::chrono::milliseconds(ms));
        acted();
    }
    virtual void swipe(int x1, int y1, int x2, int y2, int ms) override{
        QString error;
        if (!m_agent.swipe(x1, y1, x2, y2, ms, &error)){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The swipe did not reach the phone: " + error.toStdString());
        }
        m_scope.wait_for(std::chrono::milliseconds(ms));
        acted();
    }

    virtual void acted() override{
        if (m_video == nullptr){
            return;
        }
        const quint64 serial = m_video->newest();
        if (serial != 0){
            m_after = serial;
        }
    }

private:
    //  The screen as it is now: the live picture, or a screenshot. False: none came.
    bool take(QImage& picture){
        if (m_video != nullptr && live_picture(picture)){
            //  The live picture is smaller than the screen: the screen, turned
            //  as the picture is.
            const bool wide = picture.width() > picture.height();
            const int long_side = std::max(m_phone_width, m_phone_height);
            const int short_side = std::min(m_phone_width, m_phone_height);
            m_width = wide ? long_side : short_side;
            m_height = wide ? short_side : long_side;
            return true;
        }
        QString error;
        if (!m_agent.screen(picture, &error) || picture.isNull()){
            return false;
        }
        m_width = picture.width();
        m_height = picture.height();
        return true;
    }
    //  The newest live picture that came after the last action, waited for a
    //  moment: as JPEG a still screen sends its picture again about once a
    //  second, as H.264 only a change is sent, and at once. False: none came
    //  (the action changed nothing, or the stream is down), and a screenshot
    //  is taken.
    bool live_picture(QImage& picture){
        return m_video->wait_newer(picture, m_after, m_video->follows_screen() ? 700 : 2000) && !picture.isNull();
    }

    void key(const std::string& name){
        if (name != "BACK" && name != "HOME"){
            return;
        }
        QString error;
        if (!m_agent.key(QString::fromStdString(name), &error)){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "The key did not reach the phone: " + error.toStdString());
        }
    }

    CancellableScope& m_scope;
    const MobileAgent& m_agent;
    MobileVideo* m_video;
    const int m_phone_width;
    const int m_phone_height;
    const Language m_language;
    PhoneGame::Host* const m_reader;
    quint64 m_after = 0;
    int m_width = 0;
    int m_height = 0;
};


//  Any phone of AIPlaysAll_PhoneGame.h, for the tests.
class HostConsole : public TouchConsole{
public:
    explicit HostConsole(PhoneGame::Host& phone)
        : m_phone(phone)
    {}
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        for (const std::string& name : input.buttons){
            if (name == "BACK"){
                m_phone.back();
            }
        }
        wait(duration);
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        PadInput input;
        input.buttons.push_back(name);
        hold(input, duration);
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_phone.wait((int)duration.count());
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        const QImage picture = take();
        const ImageRGB32 frame = QImage_to_ImageRGB32(picture.convertToFormat(QImage::Format_ARGB32));
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{
        return PhoneGame::Screen(m_picture, m_phone.read(m_picture)).text_in().toStdString();
    }
    virtual int width() const override{ return m_picture.width(); }
    virtual int height() const override{ return m_picture.height(); }
    virtual void touch(int x, int y, int ms) override{ m_phone.tap(x, y, ms); }
    virtual void swipe(int x1, int y1, int x2, int y2, int ms) override{ m_phone.swipe(x1, y1, x2, y2, ms); }
    virtual bool read_for_rules(int x, int y, std::string& button, std::string& whole) override{
        const std::optional<PhoneGame::Screen> now = read_screen();
        button = phone_text_at(*now, QPoint(x, y));
        whole = now->text_in().toStdString();
        return true;
    }
    virtual std::optional<PhoneGame::Screen> read_screen() override{
        const QImage picture = take();
        return PhoneGame::Screen(picture, m_phone.read(picture));
    }

private:
    const QImage& take(){
        m_picture = m_phone.picture();
        return m_picture;
    }

    PhoneGame::Host& m_phone;
    QImage m_picture;
};


//  The tools of any game, a touch and a swipe, and those of the game itself.
class TouchGame : public Game{
public:
    //  "limits" and "tools" can be null.
    TouchGame(
        Logger& logger, TouchConsole& console, GameFacts facts, AnyGameOptions options, PhoneRules rules,
        const PhoneLimits* limits, std::unique_ptr<PhoneTools> tools
    )
        : m_logger(logger)
        , m_console(console)
        , m_options(options)
        , m_rules(rules)
        , m_limits(limits)
        , m_tools(std::move(tools))
        , m_any(console, std::move(facts), options)
    {}

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> list = m_any.tools();
        PlayTool touch;
        touch.name = "touch";
        touch.description =
            "Touches the phone's screen at a point and lets go. x and y are pixels of the last picture of the "
            "whole screen that \"look\" sent (0, 0 at the top left; the phone can turn, so the picture is upright "
            "or on its side as the screen is). ms: how long, 50 to 3000 (120 when left out; games made with Unity "
            "miss a very short touch).";
        touch.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"x\":{\"type\":\"integer\",\"description\":\"from the left\"},"
            "\"y\":{\"type\":\"integer\",\"description\":\"from the top\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the touch lasts\"}"
            "},\"required\":[\"x\",\"y\"]}";
        list.push_back(std::move(touch));
        PlayTool swipe;
        swipe.name = "swipe";
        swipe.description =
            "Puts a finger on the screen at (x1, y1), moves it to (x2, y2) and lets go, in pixels of the last "
            "picture of the whole screen as for \"touch\". ms: how long the move takes, 50 to 3000 (300 when left "
            "out). For scrolling, dragging and throwing.";
        swipe.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"x1\":{\"type\":\"integer\"},\"y1\":{\"type\":\"integer\"},"
            "\"x2\":{\"type\":\"integer\"},\"y2\":{\"type\":\"integer\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the move takes\"}"
            "},\"required\":[\"x1\",\"y1\",\"x2\",\"y2\"]}";
        list.push_back(std::move(swipe));
        if (m_tools){
            for (PlayTool& tool : m_tools->tools()){
                list.push_back(std::move(tool));
            }
        }
        return list;
    }
    virtual std::string instructions() const override{
        return m_any.instructions() +
            "\n\nThe pictures are of the phone's screen. Almost everything on a phone is done by touching: use the "
            "tools \"touch\" and \"swipe\". BACK is Android's back key; HOME leaves the game for the home screen. "
            "Each picture is taken after your last action is done." + phone_rule_instructions(m_rules) +
            (m_limits != nullptr ? phone_limits_instructions(*m_limits) : std::string()) +
            (m_tools && !m_tools->instructions().empty() ? "\n\n" + m_tools->instructions() : std::string());
    }
    virtual std::string screen() override{
        return m_any.screen();
    }
    virtual std::string tried() const override{
        return m_any.tried();
    }
    virtual PlayResult run(const PlayCall& call) override{
        if (call.name != "touch" && call.name != "swipe"){
            if (m_tools){
                if (std::optional<PlayResult> own = m_tools->run(call)){
                    m_console.acted();
                    if (!own->is_error){
                        m_any.done(call);
                    }
                    return std::move(*own);
                }
            }
            return m_any.run(call);
        }
        PlayResult result;
        int seen_width = 0;
        int seen_height = 0;
        if (!seen(seen_width, seen_height)){
            result.is_error = true;
            result.text = "Look first: the program needs a picture of the screen to know where to touch.";
            return result;
        }
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        const auto inside = [&](const char* nx, const char* ny, int& px, int& py) -> bool{
            if (!input.contains(nx) || !input.contains(ny)){
                result.is_error = true;
                result.text = call.name + " needs " + nx + " and " + ny + ".";
                return false;
            }
            const int x = input.value(nx).toInt();
            const int y = input.value(ny).toInt();
            if (x < 0 || y < 0 || x >= seen_width || y >= seen_height){
                result.is_error = true;
                result.text = std::string(nx) + " and " + ny + " must be inside the last picture: 0 to " +
                    std::to_string(seen_width - 1) + " and 0 to " + std::to_string(seen_height - 1) + ".";
                return false;
            }
            phone_point(x, y, seen_width, seen_height, m_console.width(), m_console.height(), px, py);
            return true;
        };
        if (call.name == "touch"){
            int px = 0;
            int py = 0;
            if (!inside("x", "y", px, py)){
                return result;
            }
            const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 120, 50, 3000);
            //  What Claude may not do: the button under the finger and the
            //  screen are read first (AIPlaysAll_PhoneRules.h).
            if (m_limits != nullptr){
                if (!within_limits(px, py, "touch", result)){
                    return result;
                }
            }else if (m_rules.any()){
                std::string button;
                std::string whole;
                if (!m_console.read_for_rules(px, py, button, whole)){
                    result.is_error = true;
                    result.text = "Not touched: the program could not read the screen first. Look, and try again.";
                    return result;
                }
                const std::string why = phone_rule_refusal(button, whole, m_rules);
                if (!why.empty()){
                    m_logger.log(
                        "AI Plays: a touch refused: " + why + ". The button: " + one_line(button, 80) +
                        ". The screen: " + one_line(whole, 200),
                        COLOR_ORANGE
                    );
                    result.is_error = true;
                    result.text = "Not touched: " + why + " (the button reads \"" + one_line(button, 60) +
                        "\"). Touch something else, or press BACK to leave this screen.";
                    return result;
                }
            }
            m_console.touch(px, py, ms);
            m_any.done(call);
            result.text = "Touched (" + std::to_string(input.value("x").toInt()) + ", " +
                std::to_string(input.value("y").toInt()) + ") for " + std::to_string(ms) + " ms. Look to see what it did.";
            return result;
        }
        int x1 = 0;
        int y1 = 0;
        int x2 = 0;
        int y2 = 0;
        if (!inside("x1", "y1", x1, y1) || !inside("x2", "y2", x2, y2)){
            return result;
        }
        const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 300, 50, 3000);
        //  A swipe that ends on the button it began on is a touch to a game.
        if (m_limits != nullptr && !within_limits(x1, y1, "swipe", result)){
            return result;
        }
        m_console.swipe(x1, y1, x2, y2, ms);
        m_any.done(call);
        result.text = "Swiped in " + std::to_string(ms) + " ms. Look to see what it did.";
        return result;
    }

private:
    //  May a finger come down on (x, y) of the screen, by the limits of this game? The
    //  screen is read as it is now. False: "result" says why not.
    bool within_limits(int x, int y, const std::string& what, PlayResult& result){
        const std::optional<PhoneGame::Screen> now = m_console.read_screen();
        if (!now || now->width() <= 0 || now->height() <= 0){
            result.is_error = true;
            result.text = "No " + what + " made: the program could not read the screen first. Look, and try again.";
            return false;
        }
        int px = 0;
        int py = 0;
        phone_point(x, y, m_console.width(), m_console.height(), now->width(), now->height(), px, py);
        const std::string why = phone_touch_refusal(*now, QPoint(px, py), *m_limits, m_rules);
        if (why.empty()){
            return true;
        }
        const std::string button = one_line(phone_text_at(*now, QPoint(px, py)), 80);
        m_logger.log(
            "AI Plays: a " + what + " refused: " + why + ". The button: " + button +
            ". The screen: " + one_line(now->text_in().toStdString(), 200),
            COLOR_ORANGE
        );
        result.is_error = true;
        result.text = "No " + what + " made: " + why +
            (button.empty() ? std::string() : " (the button reads \"" + button + "\")") +
            ". Press BACK to leave this screen, or go on elsewhere.";
        return false;
    }

    //  The size of the last whole picture Claude saw: the screen as it
    //  stood, fitted to as many pixels as the picture asked for
    //  (area_picture() of ClaudePlays_AnyGame.cpp does the same).
    bool seen(int& width, int& height) const{
        if (m_console.width() <= 0 || m_console.height() <= 0){
            return false;
        }
        fit_picture(
            (double)m_console.width(), (double)m_console.height(),
            m_options.picture_width, m_options.picture_height, width, height
        );
        return width > 0 && height > 0;
    }

    Logger& m_logger;
    TouchConsole& m_console;
    const AnyGameOptions m_options;
    const PhoneRules m_rules;
    const PhoneLimits* const m_limits;
    const std::unique_ptr<PhoneTools> m_tools;
    AnyGame m_any;
};


//  What the AI is told about the game of a preset.
GameFacts facts_of(const PhonePreset& preset, const PlayTopic* topic){
    GameFacts facts;
    facts.name = preset.game;
    facts.notes =
        "The console is an Android phone. Phone games are played by touching the screen: tapping buttons, "
        "swiping and dragging. BACK closes a window or goes back.";
    if (!preset.notes.empty()){
        facts.notes += " " + preset.notes;
    }
    if (topic != nullptr){
        facts.notes += std::string("\n\nThe player chose to play: ") + topic->name + ".\n" + topic->notes;
    }
    return facts;
}

AnyGameOptions game_options(bool large){
    AnyGameOptions options;
    options.picture_width = large ? 648 : 432;
    options.picture_height = large ? 1152 : 768;
    return options;
}


//  A game on a phone of the tests, with all that it needs.
class HostGame : public Game{
public:
    HostGame(
        Logger& logger, PhoneGame::Host& phone, const PhonePreset& preset, const PlayTopic* topic, const PhoneRules& rules
    )
        : m_console(phone)
        , m_game(
            logger, m_console, facts_of(preset, topic), game_options(preset.large_pictures), rules,
            preset.limits ? &*preset.limits : nullptr,
            preset.make_tools ? preset.make_tools(phone, topic) : nullptr
        )
    {}
    virtual std::vector<PlayTool> tools() const override{ return m_game.tools(); }
    virtual std::string instructions() const override{ return m_game.instructions(); }
    virtual std::string screen() override{ return m_game.screen(); }
    virtual std::string tried() const override{ return m_game.tried(); }
    virtual PlayResult run(const PlayCall& call) override{ return m_game.run(call); }

private:
    HostConsole m_console;
    TouchGame m_game;
};


class PhoneHost : public Host{
public:
    PhoneHost(ProgramEnvironment& env, CancellableScope& scope)
        : m_env(env)
        , m_scope(scope)
    {}
    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual void show(const std::string& text, Color color) override{
        //  No video panel for this program: what would be on it goes in the log.
        (void)text;
        (void)color;
    }
    virtual void count(uint64_t actions, const PlayUsage& usage) override{
        (void)actions;
        (void)usage;
    }
    virtual CancellableScope& scope() override{
        return m_scope;
    }

private:
    ProgramEnvironment& m_env;
    CancellableScope& m_scope;
};


const std::string EXPERIMENTAL =
    "<b>Experimental:</b> new, and not tried on a phone yet: tell us how it goes. ";

const std::string NEEDS =
    "<b>What it needs:</b> the phone on this computer's USB, as for Pokemon GO (the setup, console "
    "\"Android phone\"; Settings, \"Open the setup\"): USB debugging on. No board and no capture card: the picture "
    "is a screenshot of the phone.";


//  ---- Connect the phone

class ConnectProgram_Descriptor : public ComputerProgramDescriptor{
public:
    ConnectProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:AndroidConnect",
            ANDROID_LIST_NAME, "Connect the phone",
            "",
            "Checks that the program reaches the phone over USB, and saves a picture of its screen.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class ConnectProgram : public ComputerProgramInstance{
public:
    ConnectProgram()
        : SETUP_TEXT(
            EXPERIMENTAL + NEEDS + "<br>"
            "<b>What it does:</b> asks the agent which phone it has, takes a picture of the screen and saves it, "
            "and says how long the picture took."
        )
        , SAVE_PICTURE(
            "<b>Save a picture of the phone's screen</b> in the folder Android of the program's user files.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(SAVE_PICTURE);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        (void)scope;
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Android games: Connect the phone, experimental)", COLOR_BLUE);
        const MobileAgent agent = agent_of(env.logger());
        MobileInfo info;
        check_agent(env.logger(), agent, info);
        env.log(
            "The phone: " + info.model.toStdString() + ", Android " + info.android.toStdString() + ", " +
            std::to_string(info.width) + " x " + std::to_string(info.height) + " (agent " + info.version.toStdString() + ").",
            COLOR_BLUE
        );
        QElapsedTimer timer;
        timer.start();
        QImage picture;
        QString error;
        if (!agent.screen(picture, &error) || picture.isNull()){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The agent answers, but gave no picture of the screen: " + error.toStdString()
            );
        }
        env.log(
            "The picture works: " + std::to_string(picture.width()) + " x " + std::to_string(picture.height()) +
            ", in " + std::to_string(timer.elapsed()) + " ms.",
            COLOR_BLUE
        );
        if (SAVE_PICTURE){
            const QString folder = QString::fromStdString(USER_FILE_PATH()) + "Android/";
            QDir().mkpath(folder);
            const QString file = folder + "Android-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
            if (picture.save(file)){
                env.log("Saved " + file.toStdString() + ".");
            }else{
                env.log("Could not save " + file.toStdString() + ".", COLOR_ORANGE);
            }
        }
        env.log("The phone works. AI Plays (Android games) can play now.", COLOR_GREEN);
    }

private:
    StaticTextOption SETUP_TEXT;
    BooleanCheckBoxOption SAVE_PICTURE;
};

std::unique_ptr<ComputerProgramInstance> ConnectProgram_Descriptor::make_instance() const{
    return std::make_unique<ConnectProgram>();
}


//  ---- AI Plays

enum class Picture{
    SMALL,
    LARGE,
};


//  The two programs for any game and for Pokemon GO.
std::string any_game_setup(const std::string& warning){
    return EXPERIMENTAL + warning +
        "<b>What it does:</b> an AI plays the game toward the goal below. It gets "
        "pictures of the phone's screen and the text the program reads from it, and touches and swipes the "
        "screen, or presses BACK. Each step waits for the AI to think, so this is for games that wait (puzzles, "
        "cards, menus, turn by turn), not for quick action.<br>"
        "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": the pictures go to its "
        "service, which bills you for each request (Anthropic, with your Claude API key). Without a key: let another AI program of "
        "your own play, such as Claude Code or Codex (see \"Who plays\").<br>" + NEEDS + " Run \"Connect the phone\" once first, and open the "
        "game on the phone yourself.";
}
PhonePreset make_any_game(){
    PhonePreset preset;
    preset.identifier = "AIPlaysAll:AndroidClaudePlays";
    preset.list_name = ANDROID_LIST_NAME;
    preset.description =
        "An AI plays a game on the Android phone toward a goal you give it: it looks at the phone's screen "
        "and touches and swipes it, over USB.";
    preset.setup = any_game_setup(
        "<b>Many games save by themselves, and some spend money:</b> what the AI does in the "
        "game can be final. Stay away from games with purchases in them, or turn purchases off in the Play "
        "Store first.<br>"
    );
    preset.goal =
        "Look at the screen and say which game it shows, where it is at and what could be done from here. "
        "Do not touch anything.";
    preset.goal_example = "For example: Play today's daily puzzle and stop when it is solved.";
    preset.about_example = "For example: Mini Metro. Drag from a station to another to draw a line.";
    return preset;
}
const PhonePreset& any_game_preset(){
    static const PhonePreset preset = make_any_game();
    return preset;
}
PhonePreset make_pokemon_go(){
    PhonePreset preset = make_any_game();
    preset.identifier = "AIPlaysAll:PokemonGoClaudePlays";
    preset.list_name = Pokemon::STRING_POKEMON + " GO";
    preset.description =
        "An AI plays Pokemon GO on the phone toward a goal you give it: it looks at the phone's screen "
        "and touches and swipes it, over USB.";
    preset.setup = any_game_setup(
        "<b>Automating Pokemon GO is against Niantic's Terms of Service</b> and can get the account "
        "banned: use a spare account, at your own risk. What the AI does in the game is final (an item "
        "thrown away, a Pokemon transferred): give it a goal where that does not matter, and watch it.<br>"
    );
    preset.game = Pokemon::STRING_POKEMON + " GO";
    preset.notes =
        "The game is Pokemon GO: tap a PokeStop to open it and swipe across its photo to spin it; tap a "
        "Pokemon on the map to catch it, then swipe up from the Poke Ball toward the Pokemon to throw it "
        "(a quick swipe of about 200 ms); the Poke Ball button at the bottom of the map opens the menu.";
    preset.pokemon_go_rules = true;
    return preset;
}
const PhonePreset& pokemon_go_preset(){
    static const PhonePreset preset = make_pokemon_go();
    return preset;
}


class PlayProgram_Descriptor : public ComputerProgramDescriptor{
public:
    PlayProgram_Descriptor(const PhonePreset& preset)
        : ComputerProgramDescriptor(
            preset.identifier, preset.list_name, "AI Plays", "", preset.description,
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_preset(preset)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;

private:
    const PhonePreset& m_preset;
};

IntegerEnumDropdownDatabase topic_database(const PhonePreset& preset){
    IntegerEnumDropdownDatabase database;
    for (size_t index = 0; index < preset.topics.size(); index++){
        database.add(index, preset.topics[index].slug, preset.topics[index].name);
    }
    return database;
}

class PlayProgram : public ComputerProgramInstance{
public:
    PlayProgram(const PhonePreset& preset)
        : m_preset(preset)
        , SETUP_TEXT(preset.setup)
        , WHO()
        , TOPIC(preset.topics.empty() ? nullptr : std::make_unique<IntegerEnumDropdownOption>(
            "<b>What to play:</b><br>The AI is told how this part of the game works, which buttons it has and when to "
            "stop.",
            topic_database(preset),
            LockMode::LOCK_WHILE_RUNNING,
            0
        ))
        , GOAL(
            preset.topics.empty()
                ? "<b>Goal:</b><br>What the AI should do, in your own words (any language). Say where the game is at, if "
                  "that helps, and when the goal is reached. (Not used when another AI program plays: give the goal to that program.)"
                : "<b>Goal:</b><br>What the AI should do, in your own words (any language), and when it is done. Empty: "
                  "the usual goal of what you chose above, where it has one. (Not used when another AI program plays: "
                  "give the goal to that program.)",
            LockMode::LOCK_WHILE_RUNNING,
            preset.goal,
            preset.goal_example
        )
        , ABOUT(
            "<b>About the game (optional):</b><br>Which game it is and what the AI should know about it: its "
            "controls, what to stay away from. Without it the AI finds out from the screen.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            preset.about_example
        )
        , TEXT_LANGUAGE(
            "<b>Language of the text:</b><br>The language of the text in the game. The program reads text from the "
            "screen (the tool \"read_text\") in this language, and the AI is told which it is.",
            LanguageSet{
                Language::English, Language::Japanese, Language::Spanish, Language::French, Language::German,
                Language::Italian, Language::Korean, Language::ChineseSimplified, Language::ChineseTraditional,
            },
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , MODEL(
            "<b>Model:</b><br>(Only when the program's AI plays.) The smallest model is the fastest and by far the "
            "cheapest, and enough for simple goals. A larger one finds its way better, and costs many times more.",
            {
                {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
                {Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
                {Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
                {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Model::HAIKU
        )
        , MAX_ACTIONS(
            "<b>Stop after actions:</b><br>An action is one thing the AI has the program do: a look, a reading, "
            "a touch, a swipe, a wait.",
            LockMode::LOCK_WHILE_RUNNING,
            preset.max_actions, 1, 100000
        )
        , MAX_COST(
            "<b>Stop at a cost of (US dollars):</b><br>(Only when the program's AI plays.) Estimated from "
            "the public prices; the invoice is what counts. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING,
            preset.max_cost, 0, 1000
        )
        , PICTURE(
            "<b>Pictures for the AI:</b><br>Of the whole screen, in its own shape. The large one shows small text "
            "better and costs more tokens.",
            {
                {Picture::SMALL, "small", "As many pixels as 432 x 768 (about 442 tokens a picture)"},
                {Picture::LARGE, "large", "As many pixels as 648 x 1152 (about 995 tokens)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            preset.large_pictures ? Picture::LARGE : Picture::SMALL
        )
        , LIVE(
            "<b>Live picture:</b><br>The AI looks at the live picture of the phone (a fraction of a second, 720 "
            "wide) in place of a screenshot (a second or more, at full size). Off, or when no live picture comes: "
            "screenshots.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , ALLOW_HOME(
            "<b>The AI may press HOME:</b><br>HOME leaves the game for the phone's home screen. Off: the program "
            "does not press it, whatever the AI asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , RULES(preset.pokemon_go_rules)
    {
        PA_ADD_OPTION(SETUP_TEXT);
        add_option(TELL.ORDERS, "ORDERS");
        add_option(WHO.PLAYER, "PLAYER");
        add_option(WHO.PORT, "MCP_PORT");
        add_option(WHO.IDLE, "MCP_IDLE");
        if (TOPIC){
            add_option(*TOPIC, "TOPIC");
        }
        PA_ADD_OPTION(GOAL);
        PA_ADD_OPTION(ABOUT);
        if (!preset.limits){
            PA_ADD_OPTION(TEXT_LANGUAGE);
        }
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_ACTIONS);
        PA_ADD_OPTION(MAX_COST);
        PA_ADD_OPTION(PICTURE);
        PA_ADD_OPTION(LIVE);
        PA_ADD_OPTION(ALLOW_HOME);
        add_option(TELL.ALOUD, "ALOUD");
        PA_ADD_OPTION(RULES);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (" + m_preset.list_name + ": AI Plays, experimental)",
            COLOR_BLUE
        );

        const bool external = WHO.claude_code();
        const PlayTopic* topic = TOPIC ? &m_preset.topics[TOPIC->current_value()] : nullptr;
        const std::string goal = phone_play_goal(topic, GOAL);
        if (!external){
            if (goal.empty()){
                throw UserSetupError(env.logger(), "Write down a goal for the AI first.");
            }
            const std::string unavailable = PlaySession::why_unavailable(scope);
            if (!unavailable.empty()){
                throw UserSetupError(env.logger(), unavailable);
            }
        }

        AnyGameOptions options = game_options((Picture)PICTURE == Picture::LARGE);
        options.allow_home = ALLOW_HOME;
        options.external = external;
        //  A screenshot over ADB is a second or more: the picture is taken
        //  after the touch, so it is never late; a touch takes as long as it
        //  is asked to.
        options.timing = console_traits("mobile").timing;

        GameFacts facts = facts_of(m_preset, topic);
        facts.user_notes = trimmed(ABOUT);
        //  (The limits of a game are read in English.)
        const Language text_language = m_preset.limits ? Language::English : (Language)TEXT_LANGUAGE;
        if (text_language != Language::English){
            facts.text_language = language_data(text_language).name;
        }

        Limits limits;
        limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
        limits.max_cost = MAX_COST;
        const Model model = MODEL;

        const PhoneAddress phone = phone_of(env.logger());
        const MobileAgent agent(phone.host, phone.port, token_of(phone));
        MobileInfo info;
        check_agent(env.logger(), agent, info);
        env.log(
            "The phone: " + info.model.toStdString() + ", Android " + info.android.toStdString() + ".",
            COLOR_BLUE
        );

        //  A game with an app of its own: the phone is woken and the game brought to the front. The same
        //  phone reads the screen for the limits, and is what the tools of the game's own play on.
        std::unique_ptr<PhoneGame::AgentPhone> own_phone;
        if (!m_preset.package.empty()){
            PhoneGame::PhoneOptions phone_options;
            phone_options.game = QString::fromStdString(m_preset.game);
            phone_options.package = QString::fromStdString(m_preset.package);
            own_phone = std::make_unique<PhoneGame::AgentPhone>(env, scope, phone_options);
            env.log("Starting " + m_preset.game + ".");
            own_phone->start_app(phone_options.package);
            own_phone->wait(3000);
        }

        //  The live picture of the agent (screenrecord, or scrcpy when the agent
        //  is started with it): a fraction of a second in place of a screenshot
        //  of a second or more. Without a picture in ten seconds: screenshots.
        std::unique_ptr<MobileVideo> video;
        if (LIVE && info.width > 0 && info.height > 0){
            video = std::make_unique<MobileVideo>(phone.host, phone.port, token_of(phone), 10, 720, true, true);
            video->start();
            QImage first;
            if (video->wait_newer(first, 0, 10000)){
                env.log("The live picture of the phone works: " + std::to_string(first.width()) + " x " + std::to_string(first.height()) + ".", COLOR_BLUE);
            }else{
                env.log("No live picture came (" + video->error().toStdString() + "): a screenshot each time instead.", COLOR_ORANGE);
                video->stop();
                video.reset();
            }
        }

        PhoneConsole console(scope, agent, video.get(), info.width, info.height, text_language, own_phone.get());
        const PhoneRules rules = RULES.rules();
        if (rules.any() && text_language != Language::English){
            env.log("What the AI may not do: the program knows the English words of these screens only.", COLOR_ORANGE);
        }
        if (!rules.any()){
            env.log("What the AI may not do: every rule is off. The AI can buy, delete and sign out.", COLOR_ORANGE);
        }
        if (m_preset.limits){
            env.log(m_preset.limits->never_spent + " are never spent, whatever the options say.", COLOR_BLUE);
        }
        TouchGame game(
            env.logger(), console, facts, options, rules, m_preset.limits ? &*m_preset.limits : nullptr,
            own_phone && m_preset.make_tools ? m_preset.make_tools(*own_phone, topic) : nullptr
        );
        PhoneHost host(env, scope);
        PlayerSession player(
            env.logger(), scope, host, game, TELL,
            (facts.name.empty() ? std::string("Phone") : facts.name) + ": AI Plays", external
        );
        Ending ending;
        if (external){
            ending = serve_claude_code(env.logger(), player.host(), player.game(), WHO, limits);
        }else{
            PlaySession::Setup setup = make_setup(player.game(), model);
            setup.viewers = player.viewers();
            PlaySession claude(std::move(setup));
            env.log(
                "AI Plays: " + PlaySession::who_answers(scope, model_id(model)) + ", at most " + std::to_string(limits.max_actions) +
                " actions" + (limits.max_cost > 0 ? ", at most about " + money(limits.max_cost) : std::string(", no cost limit")) +
                ". Goal: " + one_line(goal, 300),
                COLOR_BLUE
            );
            ending = play(player.host(), player.game(), claude, goal, limits);
            if (ending.failed){
                player.ended(scope, ending);
                throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
            }
        }
        env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
        player.ended(scope, ending);
        note_ending(ending);
    }

private:
    const PhonePreset& m_preset;
    StaticTextOption SETUP_TEXT;
    WhoPlays WHO;
    const std::unique_ptr<IntegerEnumDropdownOption> TOPIC;
    //  The player tells the AI something, and a voice reads it out (ClaudePlays_Orders.h).
    PlayerOptions TELL;
    TextEditOption GOAL;
    TextEditOption ABOUT;
    OCR::LanguageOCROption TEXT_LANGUAGE;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EnumDropdownOption<Picture> PICTURE;
    BooleanCheckBoxOption LIVE;
    BooleanCheckBoxOption ALLOW_HOME;
    PhoneRulesOption RULES;
};

std::unique_ptr<ComputerProgramInstance> PlayProgram_Descriptor::make_instance() const{
    return std::make_unique<PlayProgram>(m_preset);
}


class Test_Android : public UnitTest{
public:
    Test_Android()
        : UnitTest("AIPlaysAll::Android - a touch on the picture lands on the phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        int x = -1;
        int y = -1;
        phone_point(0, 0, 432, 768, 1080, 1920, x, y);
        check(x == 0 && y == 0, "the top left");
        phone_point(431, 767, 432, 768, 1080, 1920, x, y);
        check(x == 1079 && y == 1919, "the bottom right");
        phone_point(216, 384, 432, 768, 1080, 1920, x, y);
        check(std::abs(x - 540) <= 2 && std::abs(y - 960) <= 2, "the middle");
        //  On its side: the picture is wide, and so is the screen.
        phone_point(767, 0, 768, 432, 1920, 1080, x, y);
        check(x == 1919 && y == 0, "the top right of a turned phone");
        phone_point(5000, -3, 432, 768, 1080, 1920, x, y);
        check(x == 1079 && y == 0, "kept inside the screen");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_PhoneRules : public UnitTest{
public:
    Test_PhoneRules()
        : UnitTest("AIPlaysAll::Android - what Claude may not do on the phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string failures = phone_rules_test_failures();
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace



AndroidList::AndroidList()
    : PanelListDescriptor(ANDROID_LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(make_game_card(ANDROID_LIST_NAME, qRgb(0x3d, 0xa3, 0x5d)));
}

std::vector<PanelEntry> AndroidList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Android games (experimental) ----");
    ret.emplace_back(std::make_unique<ConnectProgram_Descriptor>());
    ret.emplace_back(make_phone_play(any_game_preset()));
    return ret;
}

std::unique_ptr<PanelDescriptor> make_pokemon_go_claude_plays(){
    return make_phone_play(pokemon_go_preset());
}

std::unique_ptr<PanelDescriptor> make_phone_play(const PhonePreset& preset){
    return std::make_unique<PlayProgram_Descriptor>(preset);
}

std::string phone_play_goal(const PlayTopic* topic, const std::string& written){
    const std::string own = trimmed(written);
    if (topic == nullptr || std::string(topic->goal).empty()){
        return own;
    }
    return own.empty() ? std::string(topic->goal) : own;
}

std::unique_ptr<Game> make_phone_play_game(
    Logger& logger, PhoneGame::Host& phone, const PhonePreset& preset, const PlayTopic* topic, const PhoneRules& rules
){
    return std::make_unique<HostGame>(logger, phone, preset, topic, rules);
}

std::string phone_preset_failures(const PhonePreset& preset){
    std::string failures;
    const auto needs = [&](const std::string& text, const char* what){
        if (trimmed(text).empty()){
            failures += preset.identifier + ": no " + what + "\n";
        }
    };
    needs(preset.identifier, "identifier");
    needs(preset.list_name, "tile");
    needs(preset.description, "description");
    needs(preset.setup, "text for the page");
    needs(preset.goal_example, "example of a goal");
    std::set<std::string> slugs;
    std::set<std::string> names;
    for (const PlayTopic& topic : preset.topics){
        needs(topic.slug, "slug of a topic");
        needs(topic.name, "name of a topic");
        needs(topic.notes, "explanation of a topic");
        if (!slugs.insert(topic.slug).second || !names.insert(topic.name).second){
            failures += preset.identifier + ": two topics are called " + topic.name + "\n";
        }
    }
    if (preset.limits){
        needs(preset.package, "package, which its limits need");
        needs(preset.game, "name of the game");
        needs(preset.limits->never_spent, "currency that is never spent");
        if (preset.limits->currencies.empty()){
            failures += preset.identifier + ": its limits name no currency\n";
        }
    }
    return failures;
}

size_t android_program_count(){
    return 2;
}

void add_tests_Android(UnitTestDatabase& database){
    database.add<Test_Android>();
    database.add<Test_PhoneRules>();
}



}
}
}
