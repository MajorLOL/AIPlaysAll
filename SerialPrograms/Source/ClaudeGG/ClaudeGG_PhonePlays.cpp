/*  Claude GG Claude Plays on an Android phone (through the agent on the Raspberry Pi)
 *
 *  Part of Claude GG (ClaudeGG before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
#include <QByteArray>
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
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Measure.h"
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "ClaudePlays/ClaudePlays_External.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "ClaudeGG_Mobile.h"
#include "ClaudeGG_PhonePlays.h"

namespace PokemonAutomation{
namespace ClaudeGG{
namespace PhonePlays{

using namespace ClaudePlays;


const char* const ANDROID_LIST_NAME = "Other Android games";


void phone_point(int x, int y, int width, int height, int screen_width, int screen_height, int& out_x, int& out_y){
    const int w = std::max(width, 1);
    const int h = std::max(height, 1);
    const int sw = std::max(screen_width, 1);
    const int sh = std::max(screen_height, 1);
    //  The middle of the picture's pixel, on the screen.
    out_x = std::clamp((int)std::lround(((double)x + 0.5) * sw / w - 0.5), 0, sw - 1);
    out_y = std::clamp((int)std::lround(((double)y + 0.5) * sh / h - 0.5), 0, sh - 1);
}

int picture_height(int width, int screen_width, int screen_height){
    double aspect = 20.0 / 9.0;
    if (screen_width > 0 && screen_height > 0){
        aspect = (double)std::max(screen_width, screen_height) / (double)std::min(screen_width, screen_height);
    }
    int height = (int)std::lround(width * aspect);
    height -= height % 2;
    return std::max(height, 2);
}

const char* phone_key(const std::string& button){
    if (button == "BACK")   return "BACK";
    if (button == "ENTER")  return "ENTER";
    if (button == "UP")     return "DPAD_UP";
    if (button == "DOWN")   return "DPAD_DOWN";
    if (button == "LEFT")   return "DPAD_LEFT";
    if (button == "RIGHT")  return "DPAD_RIGHT";
    if (button == "HOME")   return "HOME";
    return "";
}


namespace{


double steady_seconds(){
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}


//  The phone, worked through the agent, and its picture.
class PhoneConsole : public PlayConsole{
public:
    PhoneConsole(
        CancellableScope& scope, const MobileAgent& agent, MobileVideo* video,
        int screen_width, int screen_height, Language language
    )
        : m_scope(scope)
        , m_agent(agent)
        , m_video(video)
        , m_screen_width(screen_width)
        , m_screen_height(screen_height)
        , m_language(language)
    {}

    static const PadLayout& phone_layout(){
        static const PadLayout layout{
            "an Android phone (the program works it through a Raspberry Pi; it is a touch screen: see the tools "
            "\"tap\", \"swipe\" and \"type\"). Its buttons here are keys: BACK goes back, ENTER confirms typed "
            "text, the arrows move a focus where an app has one",
            {
                "BACK", "ENTER", "UP", "DOWN", "LEFT", "RIGHT",
            },
            {},
            false,
            "a real Android phone",
            "On a phone you tap what you want; BACK goes back or closes a window.",
            true,
        };
        return layout;
    }

    virtual const PadLayout& layout() const override{
        return phone_layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        //  A key of the phone is pressed and let go at once: it cannot be held.
        for (const std::string& name : input.buttons){
            key(name);
        }
        m_scope.wait_for(std::min(duration, std::chrono::milliseconds(3000)));
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        const auto end = std::chrono::steady_clock::now() + std::min(duration, std::chrono::milliseconds(10000));
        while (std::chrono::steady_clock::now() < end){
            key(name);
            m_scope.wait_for(std::chrono::milliseconds(150));
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_scope.wait_for(duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        QImage picture = fresh_picture();
        if (picture.isNull()){
            QString error;
            if (!m_agent.screen(picture, &error) || picture.isNull()){
                return false;
            }
        }
        const ImageRGB32 frame = QImage_to_ImageRGB32(picture.convertToFormat(QImage::Format_ARGB32));
        use(frame);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
    }

    int screen_width() const{ return m_screen_width; }
    int screen_height() const{ return m_screen_height; }

    //  The calls of the agent. False and "error": the agent or the phone said no.
    bool key(const std::string& button){
        const char* name = phone_key(button);
        if (name[0] == '\0'){
            return false;
        }
        QString error;
        const bool done = m_agent.key(QString::fromLatin1(name), &error);
        acted();
        return done;
    }
    bool tap(int x, int y, int ms, QString& error){
        const bool done = m_agent.tap(x, y, ms, &error);
        acted();
        return done;
    }
    bool swipe(int x1, int y1, int x2, int y2, int ms, QString& error){
        const bool done = m_agent.swipe(x1, y1, x2, y2, ms, &error);
        acted();
        return done;
    }
    bool type(const QString& text, QString& error){
        const bool done = m_agent.text(text, &error);
        acted();
        return done;
    }

private:
    void acted(){
        m_acted = steady_seconds();
    }
    //  A picture of the live video taken after the last action (the agent
    //  sends the last one again every second when the screen stands still).
    //  Null: the video gives none.
    QImage fresh_picture(){
        if (m_video == nullptr){
            return QImage();
        }
        QImage picture;
        quint64 serial = 0;
        double when = 0;
        if (!m_video->latest(picture, &serial, &when)){
            return QImage();
        }
        const double wanted = m_acted + 0.2;
        const double give_up = steady_seconds() + 2.5;
        while (when < wanted && steady_seconds() < give_up){
            m_scope.throw_if_cancelled();
            QImage newer;
            if (m_video->wait_newer(newer, serial, 300, &serial, &when)){
                picture = newer;
            }
        }
        return picture;
    }

    CancellableScope& m_scope;
    const MobileAgent& m_agent;
    MobileVideo* m_video;
    const int m_screen_width;
    const int m_screen_height;
    const Language m_language;
    double m_acted = 0;
};


PlayTool make_tool(const std::string& name, const std::string& description, const std::string& schema){
    PlayTool tool;
    tool.name = name;
    tool.description = description;
    tool.input_schema = schema;
    return tool;
}

PlayResult error_result(const std::string& text){
    PlayResult result;
    result.is_error = true;
    result.text = text;
    return result;
}


//  The tools of any game, and the touch screen.
class PhoneGame : public Game{
public:
    PhoneGame(PhoneConsole& console, GameFacts facts, AnyGameOptions options)
        : m_console(console)
        , m_options(options)
        , m_any(console, std::move(facts), options)
    {}

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> list = m_any.tools();
        const std::string size = std::to_string(m_options.picture_width) + " x " + std::to_string(m_options.picture_height);
        list.push_back(make_tool(
            "tap",
            "Taps the phone's screen at a point. x and y are pixels of a picture of the whole screen as \"look\" "
            "sends it (" + size + ", 0, 0 at the top left). ms: how long the finger stays down, 50 to 3000 (120 "
            "when left out; a long one is a long press).",
            "{\"type\":\"object\",\"properties\":{"
            "\"x\":{\"type\":\"integer\",\"description\":\"from the left\"},"
            "\"y\":{\"type\":\"integer\",\"description\":\"from the top\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the touch lasts\"}"
            "},\"required\":[\"x\",\"y\"]}"
        ));
        list.push_back(make_tool(
            "swipe",
            "Swipes a finger over the phone's screen from (x1, y1) to (x2, y2), pixels of a picture of the whole "
            "screen as \"look\" sends it (" + size + "). ms: how long the swipe takes, 50 to 3000 (300 when left "
            "out): short is a flick, long a slow drag. Scrolls a list, turns a page, throws a ball.",
            "{\"type\":\"object\",\"properties\":{"
            "\"x1\":{\"type\":\"integer\"},\"y1\":{\"type\":\"integer\"},"
            "\"x2\":{\"type\":\"integer\"},\"y2\":{\"type\":\"integer\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the swipe takes\"}"
            "},\"required\":[\"x1\",\"y1\",\"x2\",\"y2\"]}"
        ));
        list.push_back(make_tool(
            "type",
            "Types text into the field that has the focus (tap the field first). Letters, digits, spaces and . , _ "
            "@ : / + - only. Press ENTER afterwards when the app wants it.",
            "{\"type\":\"object\",\"properties\":{"
            "\"text\":{\"type\":\"string\"}"
            "},\"required\":[\"text\"]}"
        ));
        return list;
    }
    virtual std::string instructions() const override{
        return m_any.instructions() +
            "\n\nThe pictures are of the phone's screen, upright. Most of what you do on a phone is \"tap\" and "
            "\"swipe\"; the keys BACK and ENTER and the arrows are there too. After a tap or a swipe, look to see "
            "what it did: an app can take a moment to answer.";
    }
    virtual std::string screen() override{
        return m_any.screen();
    }
    virtual PlayResult run(const PlayCall& call) override{
        if (call.name != "tap" && call.name != "swipe" && call.name != "type"){
            return m_any.run(call);
        }
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        QString error;
        PlayResult result;
        if (call.name == "type"){
            const QString text = input.value("text").toString();
            if (text.isEmpty()){
                return error_result("type needs text.");
            }
            if (!m_console.type(text, error)){
                return error_result("The phone did not take the text: " + error.toStdString());
            }
            result.text = "Typed \"" + text.toStdString() + "\". Look to see what it did.";
            return result;
        }
        int sx = 0;
        int sy = 0;
        if (call.name == "tap"){
            int x = 0;
            int y = 0;
            if (!point(input, "x", "y", x, y, result)){
                return result;
            }
            const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 120, 50, 3000);
            to_screen(x, y, sx, sy);
            if (!m_console.tap(sx, sy, ms, error)){
                return error_result("The tap did not reach the phone: " + error.toStdString());
            }
            result.text = "Tapped (" + std::to_string(x) + ", " + std::to_string(y) + ") for " + std::to_string(ms) +
                " ms. Look to see what it did.";
            return result;
        }
        int x1 = 0;
        int y1 = 0;
        int x2 = 0;
        int y2 = 0;
        if (!point(input, "x1", "y1", x1, y1, result) || !point(input, "x2", "y2", x2, y2, result)){
            return result;
        }
        const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 300, 50, 3000);
        int ex = 0;
        int ey = 0;
        to_screen(x1, y1, sx, sy);
        to_screen(x2, y2, ex, ey);
        if (!m_console.swipe(sx, sy, ex, ey, ms, error)){
            return error_result("The swipe did not reach the phone: " + error.toStdString());
        }
        result.text = "Swiped from (" + std::to_string(x1) + ", " + std::to_string(y1) + ") to (" + std::to_string(x2) +
            ", " + std::to_string(y2) + ") in " + std::to_string(ms) + " ms. Look to see what it did.";
        return result;
    }

private:
    bool point(const QJsonObject& input, const char* xname, const char* yname, int& x, int& y, PlayResult& result) const{
        if (!input.contains(xname) || !input.contains(yname)){
            result = error_result(std::string("This needs ") + xname + " and " + yname + ".");
            return false;
        }
        x = input.value(xname).toInt();
        y = input.value(yname).toInt();
        if (x < 0 || y < 0 || x >= m_options.picture_width || y >= m_options.picture_height){
            result = error_result(
                "The points must be inside the picture: x 0 to " + std::to_string(m_options.picture_width - 1) +
                ", y 0 to " + std::to_string(m_options.picture_height - 1) + "."
            );
            return false;
        }
        return true;
    }
    void to_screen(int x, int y, int& sx, int& sy) const{
        phone_point(
            x, y, m_options.picture_width, m_options.picture_height,
            m_console.screen_width(), m_console.screen_height(), sx, sy
        );
    }

    PhoneConsole& m_console;
    const AnyGameOptions m_options;
    AnyGame m_any;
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


enum class Picture{
    SMALL,
    LARGE,
};

const std::string EXPERIMENTAL =
    "<b>Experimental:</b> new, and not tried on a phone yet: tell us how it goes. ";

const std::string NEEDS =
    "<b>What it needs:</b> the Android phone plugged into the Raspberry Pi with the Claude GG agent (the setup of "
    "the console \"Android phone\"), USB debugging allowed, and the phone's screen on and unlocked. The picture is "
    "the phone's live video through the Pi.";


class PlayProgram_Descriptor : public ComputerProgramDescriptor{
public:
    PlayProgram_Descriptor(bool pokemon_go)
        : ComputerProgramDescriptor(
            pokemon_go ? "ClaudeGG:PokemonGoClaudePlays" : "ClaudeGG:AndroidClaudePlays",
            pokemon_go ? Pokemon::STRING_POKEMON + " GO" : std::string(ANDROID_LIST_NAME),
            "Claude Plays",
            "",
            pokemon_go
                ? "Claude plays Pokémon GO on the phone toward a goal you give it: it looks at the phone's screen "
                  "and taps and swipes it through the Raspberry Pi."
                : "Claude plays a game or works an app on the phone toward a goal you give it: it looks at the "
                  "phone's screen and taps, swipes and types through the Raspberry Pi.",
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_pokemon_go(pokemon_go)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;

private:
    const bool m_pokemon_go;
};

class PlayProgram : public ComputerProgramInstance{
public:
    PlayProgram(bool pokemon_go)
        : m_pokemon_go(pokemon_go)
        , SETUP_TEXT(
            EXPERIMENTAL +
            (pokemon_go
                ? std::string("<b>Automating Pokémon GO is against Niantic's Terms of Service</b> and can get the "
                  "account banned. Use a spare account and do it at your own risk.<br>")
                : std::string("<b>What Claude does in an app can be final</b> (a purchase, a message sent, a "
                  "setting changed): give it a goal where that does not matter, and watch it.<br>")) +
            "<b>What it does:</b> Claude, the AI model of Anthropic, plays toward the goal below. It gets pictures "
            "of the phone's screen and the text the program reads from it, and taps, swipes, types and presses BACK "
            "on the phone. Every action goes through the Raspberry Pi, so it takes a moment: this is for menus "
            "and games that wait, not for quick action.<br>"
            "<b>Who pays:</b> with \"The program asks Claude\", your Claude API key in the panel \"Claude\" (each "
            "request is billed to you by Anthropic, and the pictures go to Anthropic). Without a key: let Claude "
            "Code play (see \"Who plays\").<br>" + NEEDS
        )
        , WHO()
        , GOAL(
            "<b>Goal:</b><br>What Claude should do, in your own words (any language). Say where the game or app is "
            "at, if that helps, and when the goal is reached. (Not used when Claude Code plays: give the goal to "
            "Claude Code.)",
            LockMode::LOCK_WHILE_RUNNING,
            "Look at the screen and say which app or game it shows, where it is at and what could be done from "
            "here. Do not tap anything.",
            pokemon_go
                ? "For example: Open the bag and tell me how many Poké Balls I have."
                : "For example: Open the settings of the game and turn the music off."
        )
        , ABOUT(
            "<b>About the game (optional):</b><br>Which game or app it is and what Claude should know about it: "
            "where things are, what to stay away from. Without it Claude finds out from the screen.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            "For example: Stardew Valley. The menu is the button at the top right."
        )
        , TEXT_LANGUAGE(
            "<b>Language of the text:</b><br>The language of the text on the phone. The program reads text from the "
            "screen (the tool \"read_text\") in this language, and Claude is told which it is.",
            LanguageSet{
                Language::English, Language::Japanese, Language::Spanish, Language::French, Language::German,
                Language::Italian, Language::Korean, Language::ChineseSimplified, Language::ChineseTraditional,
            },
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , MODEL(
            "<b>Model:</b><br>(Only when the program asks Claude.) The smallest model is the fastest and by far the "
            "cheapest, and enough for simple goals. A larger one finds its way better, and costs many times more.",
            {
                {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
                {Model::SONNET, "sonnet",   "Claude Sonnet 5.5 (about 20 times the price)"},
                {Model::OPUS,   "opus",     "Claude Opus 5.5 (about 40 times the price)"},
                {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Model::HAIKU
        )
        , MAX_ACTIONS(
            "<b>Stop after actions:</b><br>An action is one thing Claude has the program do: a look, a reading, "
            "a tap, a swipe, a wait.",
            LockMode::LOCK_WHILE_RUNNING,
            100, 1, 100000
        )
        , MAX_COST(
            "<b>Stop at a cost of (US dollars):</b><br>(Only when the program asks Claude.) Estimated from "
            "Anthropic's public prices; the invoice is what counts. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING,
            0.50, 0, 1000
        )
        , PICTURE(
            "<b>Pictures for Claude:</b><br>Of the whole screen, upright. The large one shows small text better and "
            "costs more tokens.",
            {
                {Picture::SMALL, "small", "270 wide (about 220 tokens a picture, cheapest)"},
                {Picture::LARGE, "large", "540 wide (about 900 tokens a picture)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Picture::SMALL
        )
        , ALLOW_HOME(
            "<b>Claude may press HOME:</b><br>HOME leaves the game for the phone's home screen. Off: the program "
            "does not press it, whatever Claude asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        add_option(WHO.PLAYER, "PLAYER");
        add_option(WHO.PORT, "MCP_PORT");
        add_option(WHO.IDLE, "MCP_IDLE");
        PA_ADD_OPTION(GOAL);
        PA_ADD_OPTION(ABOUT);
        PA_ADD_OPTION(TEXT_LANGUAGE);
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_ACTIONS);
        PA_ADD_OPTION(MAX_COST);
        PA_ADD_OPTION(PICTURE);
        PA_ADD_OPTION(ALLOW_HOME);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(
            PROGRAM_NAME + " build " + PROGRAM_BUILD + " (" +
            (m_pokemon_go ? Pokemon::STRING_POKEMON + " GO" : std::string("Android")) + ": Claude Plays, experimental)",
            COLOR_BLUE
        );

        const bool external = WHO.claude_code();
        const std::string goal = trimmed(GOAL);
        if (!external){
            if (goal.empty()){
                throw UserSetupError(env.logger(), "Write down a goal for Claude first.");
            }
            const std::string unavailable = PlaySession::why_unavailable(scope);
            if (!unavailable.empty()){
                throw UserSetupError(env.logger(), unavailable);
            }
        }

        GlobalSettings& global = GlobalSettings::instance();
        const QString host = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
        const int port = (int)global.MOBILE_PORT.current_value();
        if (host.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "The address of the Raspberry Pi is not set. Pick the Android phone as the console and fill in the "
                "Raspberry Pi (Settings)."
            );
        }
        const QString token = mobile_token();
        const MobileAgent agent(host, port, token);
        MobileInfo info;
        QString error;
        if (!agent.info(info, &error)){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "The Raspberry Pi at " + host.toStdString() + ":" + std::to_string(port) + " does not answer: " +
                    error.toStdString() + " " + mobile_problem(error).toStdString()
            );
        }
        env.log(
            "The phone: " + info.model.toStdString() + ", Android " + info.android.toStdString() + ", " +
                std::to_string(info.width) + " x " + std::to_string(info.height) + ".",
            COLOR_BLUE
        );

        const bool large = (Picture)PICTURE == Picture::LARGE;
        AnyGameOptions options;
        options.picture_width = large ? 540 : 270;
        options.picture_height = picture_height(options.picture_width, info.width, info.height);
        options.allow_home = ALLOW_HOME;
        options.external = external;
        //  Each key, tap and swipe is a call to the Pi and adb there: the
        //  phone has moved on by the time the call comes back. Apps animate
        //  a little after a tap.
        options.timing.press_ms = 100;
        options.timing.direction_ms = 100;
        options.timing.gap_ms = 250;
        options.timing.settle_ms = 400;
        options.timing.video_delay_ms = 200;

        GameFacts facts;
        if (m_pokemon_go){
            facts.name = Pokemon::STRING_POKEMON + " GO";
            facts.notes =
                "The game is Pokémon GO on an Android phone. Everything is done with the touch screen: tap a "
                "PokéStop to open it and swipe across its photo to spin it; tap a Pokémon on the map to catch it, "
                "then swipe up from the Poké Ball toward the Pokémon to throw (a quick swipe of about 200 ms); the "
                "Poké Ball button at the bottom of the map opens the menu. BACK closes most windows.";
        }else{
            facts.notes =
                "The console is an Android phone: the game or app is worked with taps and swipes on its touch "
                "screen, and the keys BACK, ENTER and the arrows.";
        }
        facts.user_notes = trimmed(ABOUT);
        const Language text_language = TEXT_LANGUAGE;
        if (text_language != Language::English){
            facts.text_language = language_data(text_language).name;
        }

        Limits limits;
        limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
        limits.max_cost = MAX_COST;
        const Model model = MODEL;

        //  The live picture of the phone, the size Claude gets (or the
        //  video's own when that is smaller).
        MobileVideo video(host, port, token, 10, options.picture_width >= 540 ? 540 : 360);
        video.start();
        PhoneConsole console(scope, agent, &video, info.width, info.height, text_language);
        PhoneGame game(console, facts, options);
        PhoneHost phone_host(env, scope);
        Ending ending;
        try{
            if (external){
                ending = serve_claude_code(env.logger(), phone_host, game, WHO, limits);
            }else{
                PlaySession claude(make_setup(game, model));
                env.log(
                    std::string("Claude Plays: ") + model_id(model) + ", at most " + std::to_string(limits.max_actions) +
                    " actions" + (limits.max_cost > 0 ? ", at most about " + money(limits.max_cost) : std::string(", no cost limit")) +
                    ". Goal: " + one_line(goal, 300),
                    COLOR_BLUE
                );
                ending = play(phone_host, game, claude, goal, limits);
            }
        }catch (...){
            video.stop();
            throw;
        }
        video.stop();
        if (ending.failed){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
        }
        env.log("Claude Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
    }

private:
    const bool m_pokemon_go;
    StaticTextOption SETUP_TEXT;
    WhoPlays WHO;
    TextEditOption GOAL;
    TextEditOption ABOUT;
    OCR::LanguageOCROption TEXT_LANGUAGE;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EnumDropdownOption<Picture> PICTURE;
    BooleanCheckBoxOption ALLOW_HOME;
};

std::unique_ptr<ComputerProgramInstance> PlayProgram_Descriptor::make_instance() const{
    return std::make_unique<PlayProgram>(m_pokemon_go);
}


}   //  namespace



AndroidList::AndroidList()
    : PanelListDescriptor(ANDROID_LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(make_game_card(ANDROID_LIST_NAME, qRgb(0x1e, 0x7a, 0x4a)));
}

std::vector<PanelEntry> AndroidList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Android (experimental) ----");
    ret.emplace_back(std::make_unique<PlayProgram_Descriptor>(false));
    return ret;
}

size_t android_program_count(){
    return 1;
}

std::unique_ptr<PanelDescriptor> make_pokemon_go_descriptor(){
    return std::make_unique<PlayProgram_Descriptor>(true);
}



}
}
}
