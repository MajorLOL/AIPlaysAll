/*  AIPlaysAll Nintendo 3DS (Luma3DS InputRedirection and NTR-HR over Wi-Fi)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QString>
#include <QTransform>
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
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Measure.h"
#include "ClaudePlays/ClaudePlays_Ending.h"
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "ClaudePlays/ClaudePlays_External.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "ClaudePlays/ClaudePlays_Orders.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_3DSLink.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSPokemon.h"
#include "AIPlaysAll_UsumRngPrograms.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{

using namespace ClaudePlays;


const char* const LIST_NAME = "Nintendo 2DS/3DS";


namespace{

void put_u32(QByteArray& data, qsizetype at, uint32_t value){
    for (int b = 0; b < 4; b++){
        data[at + b] = (char)((value >> (8 * b)) & 0xff);
    }
}

uint32_t clamp_u32(double value, double low, double high){
    return (uint32_t)std::clamp(value, low, high);
}

}


QByteArray input_packet(const PadState& state){
    //  The buttons of the HID pad, held when their bit is 0.
    static const struct{
        const char* name;
        uint32_t bit;
    } PAD[] = {
        {"A", 0}, {"B", 1}, {"SELECT", 2}, {"START", 3}, {"RIGHT", 4}, {"LEFT", 5}, {"UP", 6}, {"DOWN", 7},
        {"R", 8}, {"L", 9}, {"X", 10}, {"Y", 11},
    };
    uint32_t pad = 0xfff;
    uint32_t extra = 0;     //  ZR and ZL, next to the C-stick
    uint32_t special = 0;   //  HOME
    for (const std::string& name : state.buttons){
        for (const auto& button : PAD){
            if (name == button.name){
                pad &= ~(1u << button.bit);
            }
        }
        if (name == "ZR"){
            extra |= 0x2;
        }else if (name == "ZL"){
            extra |= 0x4;
        }else if (name == "HOME"){
            special |= 0x1;
        }
    }

    uint32_t touch = 0x02000000;
    if (state.touch_x >= 0 && state.touch_y >= 0){
        const uint32_t x = clamp_u32((double)std::lround(0xfff * std::clamp(state.touch_x, 0, BOTTOM_WIDTH) / (double)BOTTOM_WIDTH), 0, 0xfff);
        const uint32_t y = clamp_u32((double)std::lround(0xfff * std::clamp(state.touch_y, 0, BOTTOM_HEIGHT) / (double)BOTTOM_HEIGHT), 0, 0xfff);
        touch = (1u << 24) | (y << 12) | x;
    }

    //  The circle pad: 0x800 in the middle, 0x5d0 to each side.
    const uint32_t cx = clamp_u32(std::clamp(state.circle_x, -1.0, 1.0) * 0x5d0 + 0x800, 0, 0xfff);
    const uint32_t cy = clamp_u32(std::clamp(state.circle_y, -1.0, 1.0) * 0x5d0 + 0x800, 0, 0xfff);
    const uint32_t circle = (state.circle_x == 0 && state.circle_y == 0) ? 0x007ff7ff : ((cy << 12) | cx);

    //  The C-stick, turned by 45 degrees as the console reads it.
    const double rx = std::clamp(state.cstick_x, -1.0, 1.0);
    const double ry = std::clamp(state.cstick_y, -1.0, 1.0);
    const uint32_t sx = clamp_u32((double)std::lround(0.70710678 * (rx + ry) * 0x7f + 0x80), 0, 0xff);
    const uint32_t sy = clamp_u32((double)std::lround(0.70710678 * (ry - rx) * 0x7f + 0x80), 0, 0xff);
    const uint32_t cstick = (sy << 24) | (sx << 16) | (extra << 8) | 0x81;

    QByteArray data(20, '\0');
    put_u32(data, 0, pad);
    put_u32(data, 4, touch);
    put_u32(data, 8, circle);
    put_u32(data, 12, cstick);
    put_u32(data, 16, special);
    return data;
}

namespace{
QByteArray ntr_packet(uint32_t sequence, uint32_t command, const std::vector<uint32_t>& args){
    QByteArray data(84, '\0');
    put_u32(data, 0, 0x12345678);
    put_u32(data, 4, sequence);
    put_u32(data, 8, 0);
    put_u32(data, 12, command);
    for (size_t c = 0; c < args.size() && c < 16; c++){
        put_u32(data, 16 + 4 * (qsizetype)c, args[c]);
    }
    put_u32(data, 80, 0);
    return data;
}
}

QByteArray ntr_start_packet(bool top, int priority, int quality, int qos){
    const uint32_t factor = (uint32_t)std::clamp(priority, 1, 255);
    const uint32_t q = (uint32_t)std::clamp(quality, 10, 100);
    const uint32_t bandwidth = (uint32_t)std::clamp(qos, 1, 105);
    return ntr_packet(3000, 901, {((top ? 1u : 0u) << 8) | factor, q, (bandwidth * 2) << 16});
}

QByteArray ntr_heartbeat_packet(uint32_t sequence){
    return ntr_packet(sequence, 0, {});
}


bool FrameAssembler::add(const char* data, size_t size, bool& top, QByteArray& jpeg){
    if (size < 4){
        return false;
    }
    const uint8_t frame = (uint8_t)data[0];
    const uint8_t flags = (uint8_t)data[1];
    const uint8_t index = (uint8_t)data[3];
    const bool is_top = (flags & 0x0f) == 1;
    const bool last = ((flags & 0xf0) >> 4) == 1;
    Partial& partial = m_screens[is_top ? 1 : 0];
    if (index == 0){
        partial.active = true;
        partial.frame = frame;
        partial.next = 0;
        partial.bytes.clear();
    }else if (!partial.active || partial.frame != frame || partial.next != index){
        //  A piece is missing: the picture is left out.
        partial.active = false;
        return false;
    }
    partial.bytes.append(data + 4, (qsizetype)(size - 4));
    partial.next = (uint8_t)(index + 1);
    if (!last){
        return false;
    }
    partial.active = false;
    if (partial.bytes.size() < 4 || !partial.bytes.endsWith(QByteArray("\xff\xd9", 2))){
        return false;
    }
    top = is_top;
    jpeg = partial.bytes;
    return true;
}

QImage upright(const QImage& raw){
    if (raw.isNull() || raw.width() >= raw.height()){
        return raw;
    }
    return raw.transformed(QTransform().rotate(-90));
}

QImage both_screens(const QImage& top, const QImage& bottom){
    QImage out(TOP_WIDTH, TOP_HEIGHT + BOTTOM_HEIGHT, QImage::Format_RGB32);
    out.fill(Qt::black);
    QPainter p(&out);
    if (!top.isNull()){
        p.drawImage(QRect(0, 0, TOP_WIDTH, TOP_HEIGHT), top);
    }
    if (!bottom.isNull()){
        p.drawImage(QRect((TOP_WIDTH - BOTTOM_WIDTH) / 2, TOP_HEIGHT, BOTTOM_WIDTH, BOTTOM_HEIGHT), bottom);
    }
    p.end();
    return out;
}

bool touch_point(int x, int y, int width, int height, int& screen_x, int& screen_y){
    if (width <= 0 || height <= 0){
        return false;
    }
    const double fx = (double)x * TOP_WIDTH / width;
    const double fy = (double)y * (TOP_HEIGHT + BOTTOM_HEIGHT) / height;
    const double left = (TOP_WIDTH - BOTTOM_WIDTH) / 2.0;
    if (fy < TOP_HEIGHT || fx < left || fx >= left + BOTTOM_WIDTH){
        return false;
    }
    screen_x = std::clamp((int)std::lround(fx - left), 0, BOTTOM_WIDTH - 1);
    screen_y = std::clamp((int)std::lround(fy - TOP_HEIGHT), 0, BOTTOM_HEIGHT - 1);
    return true;
}


namespace{


//  The console, by one of the routes of AIPlaysAll_3DSLink.h, and both its screens.
class ThreeDSConsole : public PlayConsole{
public:
    ThreeDSConsole(CancellableScope& scope, Pad& pad, Stream& stream, Language language)
        : m_scope(scope)
        , m_pad(pad)
        , m_stream(stream)
        , m_language(language)
    {}

    static const PadLayout& pad_layout(){
        static const PadLayout layout{
            "a Nintendo 3DS (the program works it over the network through Luma3DS, or through a control board on its "
            "buttons; its lower screen is a touch screen too, see the tool \"touch\"; ZL, ZR and the C-stick are on a "
            "New 3DS only)",
            {
                "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "SELECT",
                "UP", "DOWN", "LEFT", "RIGHT",
            },
            {"left_stick", "right_stick"},
            false,
            "a real Nintendo 3DS",
            "On a 3DS, A is usually yes and B usually no or back.",
            true,
        };
        return layout;
    }

    virtual const PadLayout& layout() const override{
        return pad_layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        PadState state;
        state.buttons = input.buttons;
        state.circle_x = input.stick_x;
        state.circle_y = input.stick_y;
        state.cstick_x = input.stick2_x;
        state.cstick_y = input.stick2_y;
        m_pad.hold(m_scope, state, duration);
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        PadState state;
        state.buttons = {name};
        const auto end = std::chrono::steady_clock::now() + duration;
        while (std::chrono::steady_clock::now() < end){
            m_pad.hold(m_scope, state, std::chrono::milliseconds(60));
            m_scope.wait_for(std::chrono::milliseconds(60));
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_scope.wait_for(duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        //  A picture that came after what was done. (None comes when nothing
        //  changed since the last one: that one is what the screens show.)
        m_stream.wait_newer(m_stream.latest().count, 1000);
        const Pictures now = m_stream.latest();
        if (m_stream.without_ms() >= NO_PICTURE_MS){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, no_picture_text(m_stream, "both screens"));
        }
        //  (A lower screen that never comes is not an old one: the AI knows.)
        const int64_t top_age = age_of(now.top_ms);
        const int64_t bottom_age = lower_screen_missing() ? top_age : age_of(now.bottom_ms);
        m_old_picture = old_picture_note(top_age, bottom_age);
        m_new_picture = pictures_are_new(top_age, bottom_age);
        if (now.top.isNull() && now.bottom.isNull()){
            return false;
        }
        const ImageRGB32 frame = QImage_to_ImageRGB32(now.both());
        use(frame);
        return true;
    }
    //  What has to be said with the picture of the last screen(): a screen of
    //  it is old. Empty: it is new.
    const std::string& old_picture() const{
        return m_old_picture;
    }
    //  The program on the 3DS sends the top screen only.
    bool lower_screen_missing() const{
        return m_stream.top_only();
    }
    virtual bool picture_is_new() const override{
        return m_new_picture;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
    }

    void touch(int x, int y, std::chrono::milliseconds duration){
        PadState state;
        state.touch_x = x;
        state.touch_y = y;
        m_pad.hold(m_scope, state, duration);
    }

private:
    CancellableScope& m_scope;
    Pad& m_pad;
    Stream& m_stream;
    const Language m_language;
    std::string m_old_picture;
    //  The stream did not stand still at the last screen().
    bool m_new_picture = true;
};


//  The tools of any game, and a touch on the lower screen.
class ThreeDSGame : public Game{
public:
    ThreeDSGame(ThreeDSConsole& console, GameFacts facts, AnyGameOptions options)
        : m_console(console)
        , m_options(options)
        , m_any(console, std::move(facts), options)
    {}

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> list = m_any.tools();
        PlayTool touch;
        touch.name = "touch";
        touch.description =
            "Touches the 3DS's lower screen (the touch screen) at a point and lets go. x and y are pixels of a "
            "picture of both screens as \"look\" sends it (" + std::to_string(m_options.picture_width) + " x " +
            std::to_string(m_options.picture_height) + ", 0, 0 at the top left): the top screen is the upper "
            "half, the lower screen is the lower half, with black on its left and right. Only a point on the "
            "lower screen can be touched. ms: how long, 50 to 3000 (100 when left out).";
        touch.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"x\":{\"type\":\"integer\",\"description\":\"from the left\"},"
            "\"y\":{\"type\":\"integer\",\"description\":\"from the top\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the touch lasts\"}"
            "},\"required\":[\"x\",\"y\"]}";
        list.push_back(std::move(touch));
        return list;
    }
    virtual std::string instructions() const override{
        return m_any.instructions() +
            "\n\nThe pictures show both screens of the 3DS: the top screen above, the lower screen (a touch "
            "screen) below it, narrower, with black on both sides. Many 3DS games have their menus or a map on "
            "the lower screen: use the tool \"touch\" for it." +
            (m_console.lower_screen_missing()
                ? " This time the lower screen cannot be shown: its half of the picture stays black, whatever is on it. It "
                  "does work. Go by the top screen, and touch only where you know what is there."
                : "");
    }
    virtual std::string screen() override{
        const std::string text = m_any.screen();
        return text + m_console.old_picture();
    }
    virtual std::string tried() const override{
        return m_any.tried();
    }
    virtual PlayResult run(const PlayCall& call) override{
        if (call.name != "touch"){
            PlayResult done = m_any.run(call);
            done.text += m_console.old_picture();
            return done;
        }
        PlayResult result;
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        if (!input.contains("x") || !input.contains("y")){
            result.is_error = true;
            result.text = "touch needs x and y.";
            return result;
        }
        const int x = input.value("x").toInt();
        const int y = input.value("y").toInt();
        int sx = 0;
        int sy = 0;
        if (!touch_point(x, y, m_options.picture_width, m_options.picture_height, sx, sy)){
            result.is_error = true;
            result.text = "That point is not on the lower screen: it is the lower half of the picture, from x = " +
                std::to_string(m_options.picture_width * (TOP_WIDTH - BOTTOM_WIDTH) / 2 / TOP_WIDTH) + " to " +
                std::to_string(m_options.picture_width * (TOP_WIDTH + BOTTOM_WIDTH) / 2 / TOP_WIDTH - 1) + ".";
            return result;
        }
        const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 100, 50, 3000);
        m_console.touch(sx, sy, std::chrono::milliseconds(ms));
        m_any.done(call);
        result.text = "Touched (" + std::to_string(x) + ", " + std::to_string(y) + ") for " + std::to_string(ms) +
            " ms. Look to see what it did.";
        return result;
    }

private:
    ThreeDSConsole& m_console;
    const AnyGameOptions m_options;
    AnyGame m_any;
};


class ThreeDSHost : public Host{
public:
    ThreeDSHost(ProgramEnvironment& env, CancellableScope& scope)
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
    "<b>Experimental:</b> new, and not tried on a 3DS yet: tell us how it goes. ";

//  On its own in the options, like BOARD_NEEDS: that way it can be translated.
const char* const WIFI_NEEDS =
    "<b>What it needs, over Wi-Fi:</b> a 3DS or 2DS with Luma3DS. For the buttons, turn on InputRedirection in the Rosalina "
    "menu (L, DOWN and SELECT, then Miscellaneous options). For the picture, a program on the 3DS; AIPlaysAll finds out which "
    "one runs. On a New 3DS or New 2DS: <a href=\"https://github.com/xzn/ntr-hr\">NTR-HR</a>, started with BootNTR Selector. On "
    "an older 3DS or 2DS: <a href=\"https://github.com/ChainSwordCS/ChirunoMod\">ChirunoMod</a>, with a few pictures a second; "
    "HzMod works there too, but sends only the top screen. (All of these are separate projects.) "
    "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/3DS-TESTING.md#the-picture-of-the-3ds\">How to start it, "
    "step by step</a>. Then the address of the 3DS in the setup (Settings, \"Open the setup\"). The 3DS and the computer on the "
    "same home network; for NTR-HR the firewall of this computer has to let UDP port 8001 in (Windows asks the first time). "
    "Close other 3DS viewers: only one program can take the picture. Games of the DS and the GBA cannot be played this way: "
    "Luma3DS and these programs do not run next to them.";

//  A screen as a small picture, to compare it with another.
ScreenThumb thumb_of(const QImage& picture){
    return picture.isNull() ? ScreenThumb() : screen_thumb(QImage_to_ImageRGB32(picture));
}
std::string percent_text(double part){
    return std::to_string((int)std::lround(part * 100)) + "%";
}

std::string save_picture(const QImage& picture){
    const QString folder = QString::fromStdString(USER_FILE_PATH()) + "3DS/";
    QDir().mkpath(folder);
    const QString file = folder + "3DS-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
    return picture.save(file) ? file.toStdString() : std::string();
}


//  ---- Connect the 3DS

//  What the test found, in a file that a tester can send us. The address of the
//  3DS is taken out.
class TestReport{
public:
    explicit TestReport(ProgramEnvironment& env)
        : m_env(env)
    {
        add(PROGRAM_NAME + " build " + PROGRAM_BUILD + ", Connect the 3DS, " + QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm").toStdString());
    }
    void add(const std::string& line){
        m_text += line + "\n";
    }
    //  In the log too.
    void say(const std::string& line, Color color = Color()){
        add(line);
        m_env.log(line, color);
    }
    void save(){
        QString text = QString::fromStdString(m_text);
        const QString host = QString::fromStdString(std::string(GlobalSettings::instance().N3DS_HOST)).trimmed();
        if (!host.isEmpty()){
            text.replace(host, "(address)");
        }
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "3DS/";
        QDir().mkpath(folder);
        QFile file(folder + "3DS-report-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".txt");
        if (file.open(QIODevice::WriteOnly | QIODevice::Text) && file.write(text.toUtf8()) >= 0){
            m_env.log("The report is saved. Send us this file, also when something does not work: " + file.fileName().toStdString(), COLOR_BLUE);
        }else{
            m_env.log("Could not save the report in " + folder.toStdString(), COLOR_ORANGE);
        }
    }

private:
    ProgramEnvironment& m_env;
    std::string m_text;
};

class ConnectProgram_Descriptor : public ComputerProgramDescriptor{
public:
    ConnectProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:3DSConnect",
            LIST_NAME, "Connect the 3DS",
            "",
            "Starts the picture, saves a picture of both screens, and presses HOME to test the buttons.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class ConnectProgram : public ComputerProgramInstance{
public:
    ConnectProgram()
        : SETUP_TEXT(
            EXPERIMENTAL + "<br>"
            "<b>What it does:</b> waits for a picture of both screens and saves it. "
            "Then it presses HOME, looks whether another screen opens, and presses HOME "
            "again to go back. Have a game open for that: on the HOME menu without one, HOME shows nothing. In a game of the DS "
            "it presses nothing: there HOME asks to close the game, and a DS has no HOME."
        )
        , QUALITY(
            "<b>Picture quality (10 to 100):</b><br>Of the JPEG pictures over Wi-Fi. Lower is quicker.",
            LockMode::LOCK_WHILE_RUNNING,
            75, 10, 100
        )
        , TEST_BUTTONS(
            "<b>Test the buttons with HOME:</b><br>The program presses HOME, looks whether the picture changes, and "
            "presses HOME again to go back. Off: nothing is pressed, and the buttons are not tested.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , SAVE_PICTURE(
            "<b>Save a picture of both screens</b> in the folder 3DS of the program's user files.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , TEST_PICTURE(
            "<b>Test the picture:</b><br>Off: for who only wants Shiny RNG and Trainer ID RNG (Ultra Sun and Ultra Moon). Those need no "
            "picture: no NTR-HR and no ChirunoMod.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , TEST_MEMORY(
            "<b>Test the debugger of Luma3DS:</b><br>For Shiny RNG and Trainer ID RNG. Turn it on in the Rosalina menu (Debugger options, "
            "\"Enable debugger\"), and have Ultra Sun or Ultra Moon open with the player in the world. Over Wi-Fi only.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(THE_REPORT);
        PA_ADD_STATIC(OVER_WIFI);
        PA_ADD_STATIC(OVER_BOARD);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(TEST_PICTURE);
        PA_ADD_OPTION(QUALITY);
        PA_ADD_OPTION(TEST_BUTTONS);
        PA_ADD_OPTION(SAVE_PICTURE);
        PA_ADD_OPTION(TEST_MEMORY);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Nintendo 2DS/3DS: Connect the 3DS, experimental)", COLOR_BLUE);
        TestReport report(env);
        try{
            test(env, scope, report);
        }catch (OperationFailedException& e){
            report.add("Stopped: " + e.message());
            report.save();
            throw;
        }catch (UserSetupError& e){
            report.add("Stopped: " + e.message());
            report.save();
            throw;
        }
        report.save();
    }

private:
    void test(ProgramEnvironment& env, CancellableScope& scope, TestReport& report) const{
        const bool wifi = LINK.route() == LinkOption::Route::WIFI;
        report.add(wifi ? "Route: Wi-Fi." : "Route: control board.");
        if (TEST_MEMORY && wifi && !LINK.ds_game()){
            env.log("Testing the debugger of Luma3DS...");
            const MemoryTest memory = test_the_memory(env.logger(), scope, TEST_BUTTONS);
            for (const std::string& line : memory.lines){
                report.say(line, memory.connected ? COLOR_BLUE : COLOR_ORANGE);
            }
            if (!memory.connected && TEST_PICTURE){
                env.log("Only Shiny RNG and Trainer ID RNG need the debugger.");
            }
        }
        if (!TEST_PICTURE){
            report.say("The picture was not tested: \"Test the picture\" is off.");
            return;
        }
        env.log("Testing the picture... (Only for Shiny RNG and Trainer ID RNG? Turn \"Test the picture\" off: they need none.)");
        const std::unique_ptr<Pad> link_pad = LINK.open_pad(env.logger(), scope);
        const std::unique_ptr<Stream> link_stream = LINK.make_stream(env.logger(), (int)(uint32_t)QUALITY, true);
        Pad& pad = *link_pad;
        Stream& stream = *link_stream;
        stream.start();
        QElapsedTimer timer;
        timer.start();
        wait_for_pictures(scope, stream, 20000, true);
        const Pictures first = stream.latest();
        const bool top_only = stream.top_only();
        report.say(
            std::string("The picture works: ") + (top_only ? "the top screen" : "both screens") + " came in " +
            std::to_string(timer.elapsed()) + " ms.",
            COLOR_BLUE
        );
        if (top_only){
            report.say(std::string("The shiny hunts need the lower screen too. ") + TOP_ONLY_ADVICE, COLOR_ORANGE);
        }

        //  How many pictures come, and how much the screens move by themselves.
        const ScreenThumb first_top = thumb_of(first.top);
        const ScreenThumb first_bottom = thumb_of(first.bottom);
        double top_moved = 0;
        double bottom_moved = 0;
        for (int c = 0; c < 10; c++){
            scope.wait_for(std::chrono::milliseconds(200));
            const Pictures now = stream.latest();
            top_moved = std::max(top_moved, thumb_difference(first_top, thumb_of(now.top)));
            bottom_moved = std::max(bottom_moved, thumb_difference(first_bottom, thumb_of(now.bottom)));
        }
        const Pictures before = stream.latest();
        report.say("About " + std::to_string((before.count - first.count) / 2) + " pictures a second came.", COLOR_BLUE);
        report.add(
            "The screens: " + std::to_string(before.top.width()) + " x " + std::to_string(before.top.height()) + " and " +
            std::to_string(before.bottom.width()) + " x " + std::to_string(before.bottom.height()) + "."
        );
        save(env, before, "");

        if (!TEST_BUTTONS || LINK.ds_game()){
            stream.stop();
            report.say(
                LINK.ds_game()
                    ? "The picture works. The buttons were not tested: a game of the DS has no HOME for it. Look at the saved picture: both "
                      "screens must be whole, and nothing else may be on it."
                    : "The picture works. The buttons were not tested: \"Test the buttons with HOME\" is off.",
                COLOR_ORANGE
            );
            return;
        }

        //  HOME, there and back: from a game to the HOME menu and to the game
        //  again (or from the HOME menu to the game that waits, and back).
        env.log("Pressing HOME, and HOME again to go back...");
        bool home_came = false;
        bool back_came = false;
        const Pictures home = press_home(scope, pad, stream, top_only, home_came);
        const Pictures back = press_home(scope, pad, stream, top_only, back_came);
        stream.stop();

        const ScreenThumb top = thumb_of(before.top);
        const ScreenThumb bottom = thumb_of(before.bottom);
        const double top_changed = thumb_difference(top, thumb_of(home.top));
        const double bottom_changed = thumb_difference(bottom, thumb_of(home.bottom));
        const ButtonTest test = !home_came || !back_came
            ? ButtonTest::UNSURE
            : std::max(
                button_test(top_moved, top_changed, thumb_difference(top, thumb_of(back.top))),
                top_only ? ButtonTest::NOTHING : button_test(bottom_moved, bottom_changed, thumb_difference(bottom, thumb_of(back.bottom)))
            );
        const std::string changed = "after HOME " + percent_text(top_changed) + " of the top screen" +
            (top_only ? std::string(" was") : " and " + percent_text(bottom_changed) + " of the lower screen were") + " different";
        const std::string redirection = LINK.route() == LinkOption::Route::BOARD
            ? "The port and the kind of control board in the options have to be those of the board in the 3DS"
            : "InputRedirection is turned on in the Rosalina menu (L, DOWN and SELECT, then Miscellaneous options), and it can be "
              "off again after a restart of the 3DS";
        switch (test){
        case ButtonTest::WORKS:
            report.say(
                std::string("The 3DS works: ") + (top_only ? "the top screen comes" : "both screens come") + " in, and HOME opened another screen and went back (" + changed + "). "
                "The other buttons, the circle pad and the touch were not tried; they go the same way. "
                "AI Plays (Nintendo 2DS/3DS) can play now.",
                COLOR_GREEN
            );
            return;
        case ButtonTest::UNSURE:
            save(env, home, " (after HOME)");
            report.say(
                "The picture works. Whether the buttons do is not certain: " +
                (home_came && back_came ? changed + ", but not clearly there and back" : std::string("no picture came for a while after HOME")) +
                ". Look at the 3DS while you run this again: it should open its HOME menu for four seconds. If it does not: " +
                redirection + ".",
                COLOR_ORANGE
            );
            return;
        case ButtonTest::NOTHING:
            break;
        }
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The picture works, but the buttons do not seem to arrive: HOME changed nothing on the screen. " + redirection +
            ". (Was the 3DS on its HOME menu with no game open, or in a game that refuses HOME at that moment? Then this "
            "says nothing: open a game and run it again.)"
        );
    }

    //  Presses HOME and gives the screens four seconds to change. "came": a
    //  picture came after the press.
    static Pictures press_home(CancellableScope& scope, Pad& pad, const Stream& stream, bool top_only, bool& came){
        PadState state;
        state.buttons = {"HOME"};
        pad.hold(scope, state, std::chrono::milliseconds(200));
        const int64_t pressed = clock_ms();
        scope.wait_for(std::chrono::seconds(4));
        const Pictures now = stream.latest();
        came = now.top_ms > pressed && (top_only || now.bottom_ms > pressed);
        return now;
    }
    void save(ProgramEnvironment& env, const Pictures& pictures, const std::string& what) const{
        if (!SAVE_PICTURE){
            return;
        }
        const std::string file = save_picture(pictures.both());
        env.log(file.empty() ? std::string("Could not save the picture.") : "Saved " + file + what + ".");
    }

    StaticTextOption SETUP_TEXT;
    StaticTextOption THE_REPORT{
        "<b>The report:</b> what the test finds goes into a text file in the folder 3DS of the program's user files (the log says "
        "where). Send us that file, also when something does not work: the program was never tried on a 3DS. The address of your "
        "3DS and your trainer ID are not in it. How to test step by step: "
        "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/3DS-TESTING.md\">the guide for testers</a>."
    };
    StaticTextOption OVER_WIFI{WIFI_NEEDS};
    StaticTextOption OVER_BOARD{BOARD_NEEDS};
    LinkOption LINK;
    SimpleIntegerOption<uint32_t> QUALITY;
    BooleanCheckBoxOption TEST_BUTTONS;
    BooleanCheckBoxOption SAVE_PICTURE;
    BooleanCheckBoxOption TEST_PICTURE;
    BooleanCheckBoxOption TEST_MEMORY;
};

std::unique_ptr<ComputerProgramInstance> ConnectProgram_Descriptor::make_instance() const{
    return std::make_unique<ConnectProgram>();
}


//  ---- AI Plays

class PlayProgram_Descriptor : public ComputerProgramDescriptor{
public:
    PlayProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:3DSClaudePlays",
            LIST_NAME, "AI Plays",
            "",
            "An AI plays the game on the 3DS toward a goal you give it: it looks at both screens and works the "
            "buttons, the circle pad and the touch screen.",
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_ds(false)
    {}
    //  The same for a game of the DS, on the tile of those (make_ds_play()).
    explicit PlayProgram_Descriptor(const std::string& ds_category)
        : ComputerProgramDescriptor(
            "AIPlaysAll:DSClaudePlays",
            ds_category, "AI Plays on a Real DS",
            "",
            "An AI plays the game on a DS or 3DS with a control board and a capture board built in, with its touch screen.",
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_ds(true)
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;

private:
    const bool m_ds;
};

const char* const DS_PLAY_TEXT =
    "<b>Experimental:</b> new, and not tried on a DS yet: tell us how it goes. <b>Many games save by themselves:</b> "
    "what the AI does in the game can be final. Where that matters, make a save of your own first.<br>"
    "<b>What it does:</b> an AI plays the game toward the goal below. It gets pictures of both screens and the text the "
    "program reads from them, presses the buttons and touches the lower screen.<br>"
    "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": the pictures go to its "
    "service, which bills you for each request. Without a key: let another AI program of your own play, such as Claude "
    "Code or Codex (see \"Who plays\").<br>"
    "<b>In an emulator instead?</b> That is \"AI Plays\" of this list.";

class PlayProgram : public ComputerProgramInstance{
public:
    explicit PlayProgram(bool ds)
        : m_known_games(ds ? known_games(GameId::NINTENDO_DS) : known_games_on("3ds"))
        , SETUP_TEXT(ds ? std::string(DS_PLAY_TEXT) :
            EXPERIMENTAL + "<b>Many games save by themselves:</b> what the AI does in the game can be final. Where "
            "that matters, make a save or a backup of your own first.<br>"
            "<b>What it does:</b> an AI plays the game toward the goal below. It gets "
            "pictures of both screens and the text the program reads from them, and works the 3DS: buttons "
            "pressed, buttons and sticks held, a button mashed, the lower screen touched.<br>"
            "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": the pictures go to its "
            "service, which bills you for each request (Anthropic, with your Claude API key). Without a key: let another AI program of "
            "your own play, such as Claude Code or Codex (see \"Who plays\").<br>Run \"Connect the 3DS\" once first."
        )
        , LINK(ds)
        , KNOWN_GAME(
            KNOWN_GAME_LABEL, known_games_database(m_known_games), LockMode::LOCK_WHILE_RUNNING, 0
        )
        , WHO()
        , GOAL(
            "<b>Goal:</b><br>What the AI should do, in your own words (any language). Say where the game is at, if "
            "that helps, and when the goal is reached. (Not used when another AI program plays: give the goal to that program.)",
            LockMode::LOCK_WHILE_RUNNING,
            "Look at the screens and say which game they show, where it is at and what could be done from here. "
            "Do not press anything.",
            "For example: Open the bag on the lower screen and tell me which items there are."
        )
        , ABOUT(
            "<b>About the game (optional):</b><br>Which game it is and what the AI should know about it: its "
            "controls, where the save is, what to stay away from. Without it the AI finds out from the screens.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            "For example: Pokemon Ultra Sun. The menu is X; the lower screen has the map."
        )
        , TEXT_LANGUAGE(
            "<b>Language of the text:</b><br>The language of the text in the game. The program reads text from the "
            "screens (the tool \"read_text\") in this language, and the AI is told which it is.",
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
            "some button presses, a touch, a wait.",
            LockMode::LOCK_WHILE_RUNNING,
            100, 1, 100000
        )
        , MAX_COST(
            "<b>Stop at a cost of (US dollars):</b><br>(Only when the program's AI plays.) Estimated from "
            "the public prices; the invoice is what counts. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING,
            0.50, 0, 1000
        )
        , QUALITY(
            "<b>Picture quality (10 to 100):</b><br>Of the JPEG pictures over Wi-Fi. Lower is quicker.",
            LockMode::LOCK_WHILE_RUNNING,
            75, 10, 100
        )
        , ALLOW_HOME(
            "<b>The AI may press HOME:</b><br>HOME leaves the game for the 3DS's HOME menu. Off: the program does "
            "not press it, whatever the AI asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , MEASURE_TIMING(MEASURE_TIMING_LABEL, LockMode::LOCK_WHILE_RUNNING, false)
        , PRESS_MS(PRESS_MS_LABEL, LockMode::LOCK_WHILE_RUNNING, 0, 0, 500)
        , VIDEO_DELAY_MS(VIDEO_DELAY_MS_LABEL, LockMode::LOCK_WHILE_RUNNING, 0, 0, 1000)
    {
        PA_ADD_OPTION(SETUP_TEXT);
        //  (The way over Wi-Fi is for games of the 3DS only. A DS has no HOME.)
        if (!ds){
            PA_ADD_STATIC(OVER_WIFI);
        }
        PA_ADD_STATIC(OVER_BOARD);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(KNOWN_GAME);
        add_option(TELL.ORDERS, "ORDERS");
        add_option(WHO.PLAYER, "PLAYER");
        add_option(WHO.PORT, "MCP_PORT");
        add_option(WHO.IDLE, "MCP_IDLE");
        PA_ADD_OPTION(GOAL);
        PA_ADD_OPTION(ABOUT);
        PA_ADD_OPTION(TEXT_LANGUAGE);
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_ACTIONS);
        PA_ADD_OPTION(MAX_COST);
        if (!ds){
            PA_ADD_OPTION(QUALITY);
            PA_ADD_OPTION(ALLOW_HOME);
        }
        add_option(TELL.ALOUD, "ALOUD");
        add_option(TELL.VIEWERS, "VIEWERS");
        PA_ADD_OPTION(MEASURE_TIMING);
        PA_ADD_OPTION(PRESS_MS);
        PA_ADD_OPTION(VIDEO_DELAY_MS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Nintendo 2DS/3DS: AI Plays, experimental)", COLOR_BLUE);

        const bool external = WHO.claude_code();
        const std::string goal = trimmed(GOAL);
        if (!external){
            if (goal.empty()){
                throw UserSetupError(env.logger(), "Write down a goal for the AI first.");
            }
            const std::string unavailable = PlaySession::why_unavailable(scope);
            if (!unavailable.empty()){
                throw UserSetupError(env.logger(), unavailable);
            }
        }

        AnyGameOptions options;
        options.picture_width = TOP_WIDTH;
        options.picture_height = TOP_HEIGHT + BOTTOM_HEIGHT;
        options.allow_home = ALLOW_HOME;
        options.external = external;
        //  How presses are played and how late the picture comes, over Wi-Fi
        //  (ClaudePlays_Consoles.cpp).
        {
            const ConsoleTraits traits = console_traits("3ds");
            const uint32_t press_ms = PRESS_MS;
            const uint32_t video_delay_ms = VIDEO_DELAY_MS;
            options.timing = timing_by_hand(traits.timing, press_ms, video_delay_ms);
            env.log(
                "Timing: " + timing_text(options.timing) +
                (press_ms > 0 || video_delay_ms > 0 ? " (set by hand). " : ". ") + traits.why
            );
        }

        GameFacts facts;
        facts.notes =
            "The console is a Nintendo 3DS. 3DS games use A, B, X, Y, L, R, START (often the pause menu), SELECT, "
            "the circle pad, the d-pad and the lower screen as a touch screen; a New 3DS has ZL, ZR and a C-stick "
            "too (the right stick here).";
        if (LINK.ds_game()){
            facts.notes =
                "The console plays a game of the Nintendo DS. DS games use A, B, X, Y, L, R, START, SELECT, the d-pad and the "
                "lower screen as a touch screen. There are no sticks, no ZL and no ZR: leave those alone.";
        }
        facts.user_notes = trimmed(ABOUT);
        //  A well-known game that the user picked: its controls.
        if (const KnownGame* known = chosen_known_game(m_known_games, KNOWN_GAME.current_value())){
            facts.name = known->name;
            facts.notes += " " + known->notes;
            if (!known->yes_no.empty()){
                facts.yes_no = known->yes_no;
            }
            env.log("Game: " + known->name, COLOR_BLUE);
        }
        const Language text_language = TEXT_LANGUAGE;
        if (text_language != Language::English){
            facts.text_language = language_data(text_language).name;
        }

        Limits limits;
        limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
        limits.max_cost = MAX_COST;
        const Model model = MODEL;

        const std::unique_ptr<Pad> link_pad = LINK.open_pad(env.logger(), scope);
        const std::unique_ptr<Stream> link_stream = LINK.make_stream(env.logger(), (int)(uint32_t)QUALITY, true);
        Pad& pad = *link_pad;
        Stream& stream = *link_stream;
        stream.start();
        try{
            wait_for_pictures(scope, stream, 20000, true);
            if (stream.top_only()){
                env.log(std::string("The AI sees only the top screen. ") + TOP_ONLY_ADVICE, COLOR_ORANGE);
            }
            ThreeDSConsole console(scope, pad, stream, text_language);
            //  Measured on this setup first, when asked (a menu that DOWN and UP
            //  move in on the screen).
            if (MEASURE_TIMING){
                options.timing = measured_timing(
                    console, "3ds", options.timing,
                    [&](const std::string& text, bool measured){
                        env.log(text, measured ? COLOR_BLUE : COLOR_ORANGE);
                    }
                );
            }else if ((uint32_t)PRESS_MS == 0 && (uint32_t)VIDEO_DELAY_MS == 0){
                //  Measured before on this console: that.
                options.timing = saved_timing("3ds", options.timing, [&](const std::string& text){
                    env.log(text, COLOR_BLUE);
                });
            }
            ThreeDSGame game(console, facts, options);
            ThreeDSHost host_of_play(env, scope);
            PlayerSession player(
                env.logger(), scope, host_of_play, game, TELL,
                (facts.name.empty() ? std::string("3DS") : facts.name) + ": AI Plays", external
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
        }catch (...){
            pad.release();
            stream.stop();
            throw;
        }
        pad.release();
        stream.stop();
    }

private:
    const std::vector<const KnownGame*> m_known_games;
    StaticTextOption SETUP_TEXT;
    StaticTextOption OVER_WIFI{WIFI_NEEDS};
    StaticTextOption OVER_BOARD{BOARD_NEEDS};
    LinkOption LINK;
    IntegerEnumDropdownOption KNOWN_GAME;
    WhoPlays WHO;
    //  The player tells the AI something, and a voice reads it out; viewers vote.
    PlayerOptions TELL;
    TextEditOption GOAL;
    TextEditOption ABOUT;
    OCR::LanguageOCROption TEXT_LANGUAGE;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    SimpleIntegerOption<uint32_t> QUALITY;
    BooleanCheckBoxOption ALLOW_HOME;
    BooleanCheckBoxOption MEASURE_TIMING;
    SimpleIntegerOption<uint32_t> PRESS_MS;
    SimpleIntegerOption<uint32_t> VIDEO_DELAY_MS;
};

std::unique_ptr<ComputerProgramInstance> PlayProgram_Descriptor::make_instance() const{
    return std::make_unique<PlayProgram>(m_ds);
}


//  ---- Pokémon Ultra Sun and Ultra Moon: a shiny hunt by soft resets

void press(Pad& pad, CancellableScope& scope, const std::vector<std::string>& buttons, int hold_ms, int wait_ms){
    PadState state;
    state.buttons = buttons;
    pad.hold(scope, state, std::chrono::milliseconds(hold_ms));
    scope.wait_for(std::chrono::milliseconds(wait_ms));
}

class UsumShinyReset_Descriptor : public ComputerProgramDescriptor{
public:
    UsumShinyReset_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:USUMShinyReset",
            USUM_LIST_NAME, "Shiny Hunt - Soft Reset",
            "",
            "Soft-reset a Pokémon that stands in the world (a legendary, an Ultra Beast) until it is shiny, by the "
            "time its battle takes to start.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}

    struct Stats : public StatsTracker{
        Stats()
            : resets(m_stats["Resets"])
            , not_judged(m_stats["Not judged"])
            , shinies(m_stats["Shinies"])
        {
            m_display_order.emplace_back("Resets");
            m_display_order.emplace_back("Not judged", HIDDEN_IF_ZERO);
            m_display_order.emplace_back("Shinies");
        }
        std::atomic<uint64_t>& resets;
        std::atomic<uint64_t>& not_judged;
        std::atomic<uint64_t>& shinies;
    };
    virtual std::unique_ptr<StatsTracker> make_stats() const override{
        return std::make_unique<Stats>();
    }
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class UsumShinyReset : public ComputerProgramInstance{
public:
    UsumShinyReset()
        : SETUP_TEXT(
            EXPERIMENTAL + "Run \"Connect the 3DS\" (in the list Nintendo 2DS/3DS) once first.<br>"
            "<b>Before you start:</b> save in front of the Pokémon, so that pressing A a few times starts its "
            "battle. The program resets the game (L + R + START + SELECT), presses A through the title and to "
            "the Pokémon, and times how long the battle takes until its menu shows on the lower screen. A shiny "
            "takes longer: it sparkles first. The first battle gives the picture of the menu, the second one checks "
            "it, and the next few give the normal time. When a battle takes the margin longer, the program "
            "stops there, saves a picture and sends it (Discord): see for yourself, and catch it.<br>"
            "<b>Not for a gift</b> (there is no battle to time: use \"Shiny Hunt - Gift Reset\"), <b>and not for a Pokémon that is never shiny in "
            "these games:</b> Tapu Koko, Tapu Lele, Tapu Bulu, Tapu Fini, Zygarde, Cosmog, Solgaleo, Lunala and "
            "Necrozma. The legendaries of the Ultra Wormholes and the Ultra Beasts can be.<br>"
            "<b>Look at the first pictures it saves</b> (the log says where): the lower screen must show the menu of "
            "the battle. When a battle cannot be judged the log says why; after 3 in a row the program learns the "
            "menu again, and after 6 it stops. Without a new picture from the 3DS it does not reset, but waits.<br>"
            "The idea of ShinyHunterUSUM (no code of it). The program gets no sound from the 3DS, so the time "
            "is the sign."
        )
        , TITLE_MS(
            "<b>Wait for the title (ms):</b><br>After the reset.",
            LockMode::LOCK_WHILE_RUNNING,
            9000, 2000, 60000
        )
        , CONTINUE_PRESSES(
            "<b>A to the game:</b><br>How many presses of A from the title until the player stands in the world.",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 20
        )
        , CONTINUE_MS(
            "<b>Wait after each of those (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            2500, 300, 20000
        )
        , TRIGGER_PRESSES(
            "<b>A to the battle:</b><br>How many presses of A at the Pokémon until its battle starts.",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 20
        )
        , TRIGGER_MS(
            "<b>Wait after each of those (ms):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1200, 200, 20000
        )
        , CALIBRATE(
            "<b>Battles to learn the normal time:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            3, 1, 20
        )
        , MARGIN_MS(
            "<b>Margin (ms):</b><br>How much longer than the normal time is a shiny. The sparkle takes about a "
            "second and a half.",
            LockMode::LOCK_WHILE_RUNNING,
            900, 200, 5000
        )
        , RESETS(
            "<b>Resets:</b><br>At most this many (0: until a shiny).",
            LockMode::LOCK_WHILE_RUNNING,
            0, 0, 100000
        )
        , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
        , NOTIFICATIONS({
            &NOTIFICATION_SHINY,
            &NOTIFICATION_PROGRAM_FINISH,
            &NOTIFICATION_ERROR_FATAL,
        })
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_STATIC(OVER_WIFI);
        PA_ADD_STATIC(OVER_BOARD);
        PA_ADD_OPTION(LINK);
        PA_ADD_OPTION(TITLE_MS);
        PA_ADD_OPTION(CONTINUE_PRESSES);
        PA_ADD_OPTION(CONTINUE_MS);
        PA_ADD_OPTION(TRIGGER_PRESSES);
        PA_ADD_OPTION(TRIGGER_MS);
        PA_ADD_OPTION(CALIBRATE);
        PA_ADD_OPTION(MARGIN_MS);
        PA_ADD_OPTION(RESETS);
        PA_ADD_OPTION(NOTIFICATIONS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Ultra Sun and Ultra Moon: Shiny Hunt - Soft Reset, experimental)", COLOR_BLUE);
        const std::unique_ptr<Pad> link_pad = LINK.open_pad(env.logger(), scope);
        const std::unique_ptr<Stream> link_stream = LINK.make_stream(env.logger(), 60, false);
        Pad& pad = *link_pad;
        Stream& stream = *link_stream;
        stream.start();
        wait_for_pictures(scope, stream, 20000);

        UsumShinyReset_Descriptor::Stats& stats = env.current_stats<UsumShinyReset_Descriptor::Stats>();
        const int64_t margin = (int64_t)(uint32_t)MARGIN_MS;
        const uint32_t limit = RESETS;
        ScreenThumb menu;               //  the lower screen in the battle
        bool confirmed = false;         //  ... seen in a second battle too
        std::vector<int64_t> normal;
        int misses = 0;                 //  in a row
        std::string name;               //  "Reset 12: "

        //  A battle that could not be judged. Throws when it was one too many.
        const auto miss = [&](const std::string& why, const Pictures& seen){
            misses++;
            stats.not_judged++;
            env.update_stats();
            const QImage both = seen.both();
            const std::string file = save_picture(both);
            env.log(name + why + (file.empty() ? std::string() : " Picture: " + file), COLOR_ORANGE);
            switch (after_miss(misses)){
            case AfterMiss::GO_ON:
                break;
            case AfterMiss::LEARN_AGAIN:
                env.log(std::to_string(misses) + " battles in a row were not judged: the menu and the normal time are learned again.", COLOR_ORANGE);
                menu = ScreenThumb();
                confirmed = false;
                normal.clear();
                break;
            case AfterMiss::STOP:
                throw OperationFailedExceptionWithScreenshot(
                    ErrorReportMode::NO_ERROR_REPORT,
                    std::to_string(misses) + " battles in a row could not be judged, so the hunt stopped. The last one: " + why +
                    " Do the waits and the presses of A fit your 3DS, does the save stand in front of the Pokémon, and do "
                    "the buttons arrive (InputRedirection on, or the right port of the control board)?",
                    nullptr, QImage_to_ImageRGB32(both)
                );
            }
        };

        for (uint32_t reset = 0; limit == 0 || reset < limit; reset++){
            name = "Reset " + std::to_string(reset + 1) + ": ";
            stats.resets++;
            env.update_stats();

            //  The battle that checks the menu gets twice the time to the world.
            //  With waits that are too short, the first one ends in the world
            //  instead of in a battle, and that screen would come back just as
            //  well: now it is there before the battle, and is found out.
            const int slower = menu.valid() && !confirmed ? 2 : 1;
            bool paused = false;
            reset_game(env, scope, pad, stream, menu, (int)(uint32_t)TITLE_MS * slower);
            for (uint32_t c = 0; c < (uint32_t)CONTINUE_PRESSES; c++){
                (void)new_picture(env, scope, stream, -1, paused);
                press(pad, scope, {"A"}, 100, (int)(uint32_t)CONTINUE_MS * slower);
            }
            const Pictures world = new_picture(env, scope, stream, -1, paused);
            const ScreenThumb before_battle = thumb_of(world.bottom);
            if (menu.valid() && same_screen(before_battle, menu)){
                if (!confirmed){
                    menu = ScreenThumb();
                }
                miss("the picture taken for the battle's menu is there before the battle too (are the waits before it too short?).", world);
                continue;
            }
            //  From here on always at the same pace, also when the picture stalls:
            //  the battle can start at an A before the last one, and a wait in
            //  between would take the time of the sparkle off a shiny.
            for (uint32_t c = 0; c + 1 < (uint32_t)TRIGGER_PRESSES; c++){
                press(pad, scope, {"A"}, 100, (int)(uint32_t)TRIGGER_MS);
            }
            press(pad, scope, {"A"}, 100, 0);
            const int64_t started = clock_ms();
            paused = false;

            if (!menu.valid()){
                //  The first battle: wait it out, and keep its menu.
                scope.wait_for(std::chrono::seconds(25));
                const Pictures seen = new_picture(env, scope, stream, clock_ms(), paused);
                const ScreenThumb picture = thumb_of(seen.bottom);
                if (!can_be_menu(picture, before_battle)){
                    miss("no battle: 25 seconds after the last A the lower screen is black, or as it was before.", seen);
                    continue;
                }
                menu = picture;
                confirmed = false;
                const std::string file = save_picture(seen.both());
                env.log(
                    name + "the lower screen of this battle is kept as its menu, and checked in the next one" +
                    (file.empty() ? std::string(".") : " (look at it: " + file + ")."),
                    COLOR_BLUE
                );
                continue;
            }

            int64_t elapsed = -1;
            Pictures before;                //  the picture of the lower screen before "seen"
            Pictures seen;
            for (;;){
                const Pictures now = new_picture(env, scope, stream, started, paused);
                if (now.bottom_ms != seen.bottom_ms){
                    before = seen;
                }
                seen = now;
                if (same_screen(thumb_of(seen.bottom), menu)){
                    elapsed = lower_screen_since(before, seen) - started;
                    break;
                }
                if (clock_ms() - started >= 45000){
                    break;
                }
                (void)stream.wait_newer(seen.count, 200);
            }
            if (elapsed < 0){
                if (confirmed){
                    miss("the battle menu did not show in 45 seconds.", seen);
                }else{
                    menu = ScreenThumb();
                    miss("the picture kept from the battle before did not come back in 45 seconds: it was not the menu.", seen);
                }
                continue;
            }
            if (!confirmed){
                //  Its time is not a normal one. After the longer waits the last A
                //  "to the game" can already have been one at the Pokémon: then the
                //  battle started an A earlier, and next to its time every normal
                //  battle would be a shiny.
                confirmed = true;
                env.log(name + "the menu came back in this battle: it is confirmed.", COLOR_BLUE);
                continue;
            }

            const std::string times = std::to_string(elapsed) + " ms" +
                (normal.empty() ? std::string() : ", normal " + std::to_string(median_ms(normal)) + " ms");
            const BattleTime verdict = judge_time(normal, elapsed, margin);
            if (verdict == BattleTime::TOO_SHORT){
                miss(times + ": too short for a battle that starts as the others did.", seen);
                continue;
            }
            misses = 0;
            if (verdict == BattleTime::LONGER){
                env.log(name + times + ": longer, a shiny?", COLOR_GREEN);
                stream.stop();
                shiny_found(env, stats, seen, times, paused);
                return;
            }
            //  (Not from a menu that was seen late.)
            const bool learning = !paused && normal.size() < (size_t)(uint32_t)CALIBRATE;
            if (learning){
                normal.push_back(elapsed);
            }
            env.log(name + times + (learning ? " (learning the normal time)." : "."), COLOR_BLUE);
        }
        stream.stop();
        env.log("The resets are over, without a shiny.", COLOR_ORANGE);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "The resets are over, without a shiny.");
    }

private:
    //  The pictures, once the lower screen's came after "after_ms" and is not
    //  old. The caller presses nothing until then: a reset while nothing is
    //  seen could throw a shiny away. "paused": set when it was waited for.
    //  Throws when it stays away.
    static Pictures new_picture(
        ProgramEnvironment& env, CancellableScope& scope, const Stream& stream, int64_t after_ms, bool& paused
    ){
        bool told = false;
        for (;;){
            scope.throw_if_cancelled();
            const Pictures now = stream.latest();
            if (now.bottom_ms > after_ms && !picture_too_old(age_of(now.bottom_ms))){
                if (told){
                    env.log("The picture of the lower screen is back.", COLOR_BLUE);
                }
                return now;
            }
            const int64_t without = stream.without_bottom_ms();
            if (without >= NO_PICTURE_MS){
                const std::string text = no_picture_text(stream, "the lower screen") +
                    " The hunt stopped, so that it does not reset a shiny it cannot see. The picture here is the last one that came.";
                throw OperationFailedExceptionWithScreenshot(
                    ErrorReportMode::NO_ERROR_REPORT, text, nullptr, QImage_to_ImageRGB32(now.both())
                );
            }
            if (!told && picture_too_old(without)){
                told = true;
                paused = true;
                env.log("No new picture of the lower screen: nothing is pressed until one comes.", COLOR_ORANGE);
            }
            scope.wait_for(std::chrono::milliseconds(20));
        }
    }

    //  Resets the game and waits for its title. A menu that was on the lower
    //  screen has to go: else the buttons do not arrive, and the same battle
    //  would be "judged" again and again.
    static void reset_game(
        ProgramEnvironment& env, CancellableScope& scope, Pad& pad, Stream& stream, const ScreenThumb& menu, int title_ms
    ){
        for (int attempt = 0;; attempt++){
            bool paused = false;
            const Pictures before = new_picture(env, scope, stream, -1, paused);
            bool gone = !menu.valid() || !same_screen(thumb_of(before.bottom), menu);
            stream.rest(RESET_REST_MS);
            press(pad, scope, {"L", "R", "START", "SELECT"}, 600, 0);
            const int64_t released = clock_ms();
            while (clock_ms() - released < title_ms){
                if (!gone){
                    const Pictures now = stream.latest();
                    gone = now.bottom_ms > released && !same_screen(thumb_of(now.bottom), menu);
                }
                scope.wait_for(std::chrono::milliseconds(100));
            }
            if (gone){
                return;
            }
            const Pictures now = new_picture(env, scope, stream, released, paused);
            if (!same_screen(thumb_of(now.bottom), menu)){
                return;
            }
            if (attempt > 0){
                throw OperationFailedExceptionWithScreenshot(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The battle's menu is still on the lower screen after two resets (L + R + START + SELECT): the buttons do not "
                    "arrive at the 3DS. Over Wi-Fi: turn InputRedirection off and on again in the Rosalina menu (L, DOWN and "
                    "SELECT, then Miscellaneous options), and start the hunt again. With a control board: look at its port and its "
                    "kind in the options.",
                    nullptr, QImage_to_ImageRGB32(now.both())
                );
            }
            env.log("The battle's menu is still there after the reset: the reset is done once more.", COLOR_ORANGE);
        }
    }

    //  The picture is saved, and sent with the message.
    void shiny_found(
        ProgramEnvironment& env, UsumShinyReset_Descriptor::Stats& stats, const Pictures& seen,
        const std::string& times, bool paused
    ){
        stats.shinies++;
        env.update_stats();
        const QImage both = seen.both();
        const std::string file = save_picture(both);
        const std::string late = paused
            ? " The picture of the 3DS stopped for a while during this battle, so it can also be a normal one that was seen late."
            : "";
        env.log("Stopped in the battle: look at the 3DS, and catch it." + late + " Picture: " + file, COLOR_GREEN);
        const ImageRGB32 picture = QImage_to_ImageRGB32(both);
        send_program_notification(
            env, NOTIFICATION_SHINY, COLOR_YELLOW,
            "Shiny found!",
            {
                {"How it was seen:", "Its battle took longer to start: " + times + "." + late},
                {"What now:", "The program stopped in the battle. Look at the 3DS, and catch it by hand."},
            },
            "", picture, true
        );
        Commentary::comment_on(Commentary::Event::SHINY, "a shiny Pokemon");
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "Stopped in the battle of a shiny.");
    }

    StaticTextOption SETUP_TEXT;
    StaticTextOption OVER_WIFI{WIFI_NEEDS};
    StaticTextOption OVER_BOARD{BOARD_NEEDS};
    LinkOption LINK;
    SimpleIntegerOption<uint32_t> TITLE_MS;
    SimpleIntegerOption<uint32_t> CONTINUE_PRESSES;
    SimpleIntegerOption<uint32_t> CONTINUE_MS;
    SimpleIntegerOption<uint32_t> TRIGGER_PRESSES;
    SimpleIntegerOption<uint32_t> TRIGGER_MS;
    SimpleIntegerOption<uint32_t> CALIBRATE;
    SimpleIntegerOption<uint32_t> MARGIN_MS;
    SimpleIntegerOption<uint32_t> RESETS;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;
};

std::unique_ptr<ComputerProgramInstance> UsumShinyReset_Descriptor::make_instance() const{
    return std::make_unique<UsumShinyReset>();
}


}   //  namespace



ThreeDSList::ThreeDSList()
    : PanelListDescriptor(LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(make_game_card(LIST_NAME, qRgb(0xc8, 0x1e, 0x2c)));
}

std::vector<PanelEntry> ThreeDSList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Nintendo 2DS/3DS (experimental) ----");
    ret.emplace_back(std::make_unique<ConnectProgram_Descriptor>());
    ret.emplace_back(std::make_unique<PlayProgram_Descriptor>());
    return ret;
}

size_t program_count(){
    return 2;
}

std::unique_ptr<PanelDescriptor> make_ds_play(){
    return std::make_unique<PlayProgram_Descriptor>(game_profile(GameId::NINTENDO_DS).category);
}



//  ---- Pokémon Ultra Sun and Ultra Moon

const char* const USUM_LIST_NAME = "Pokémon Ultra Sun and Ultra Moon";

int64_t median_ms(std::vector<int64_t> times){
    if (times.empty()){
        return 0;
    }
    std::sort(times.begin(), times.end());
    const size_t middle = times.size() / 2;
    return times.size() % 2 == 1 ? times[middle] : (times[middle - 1] + times[middle]) / 2;
}

bool shiny_by_timing(const std::vector<int64_t>& normal, int64_t ms, int64_t margin_ms){
    return !normal.empty() && ms >= median_ms(normal) + margin_ms;
}


//  ---- What the programs decide

bool picture_too_old(int64_t age_ms){
    return age_ms < 0 || age_ms > PICTURE_OLD_MS;
}

bool pictures_are_new(int64_t top_age_ms, int64_t bottom_age_ms){
    return
        top_age_ms >= 0 && top_age_ms <= PICTURE_NEW_MS &&
        bottom_age_ms >= 0 && bottom_age_ms <= PICTURE_NEW_MS;
}

bool ask_stream_again(int64_t no_picture_ms, int64_t since_last_try_ms, int tries){
    return no_picture_ms > PICTURE_OLD_MS && tries < 12 && (tries == 0 || since_last_try_ms > 5000);
}

std::string old_picture_note(int64_t top_age_ms, int64_t bottom_age_ms){
    const bool top = picture_too_old(top_age_ms);
    const bool bottom = picture_too_old(bottom_age_ms);
    if (!top && !bottom){
        return std::string();
    }
    const auto since = [](int64_t age_ms){
        return age_ms < 0 ? std::string("none came yet") : "the last one is " + std::to_string(age_ms / 1000) + " s old";
    };
    std::string note = " Careful: no new picture comes from the 3DS (";
    if (top){
        note += "top screen: " + since(top_age_ms);
    }
    if (bottom){
        note += std::string(top ? "; " : "") + "lower screen: " + since(bottom_age_ms);
    }
    return note + "), so what you see there can be over. Wait and look again before you press anything.";
}

bool same_screen(const ScreenThumb& first, const ScreenThumb& second){
    //  (Without a picture of one of them the difference is 1.)
    return thumb_difference(first, second) <= 0.08;
}
int64_t lower_screen_since(const Pictures& before, const Pictures& now){
    constexpr int STRIPS = 8;
    if (before.bottom.isNull() || before.bottom_last_ms <= before.bottom_ms || before.bottom.size() != now.bottom.size()){
        return now.bottom_ms;
    }
    const int width = now.bottom.width() / STRIPS;
    int first = STRIPS;
    //  (A strip is narrower than the cells of a ScreenThumb.)
    const auto strip = [&](const QImage& picture){
        return thumb_of(picture.copy((first - 1) * width, 0, width, picture.height()).scaled(4 * width, picture.height()));
    };
    while (first > 0){
        if (!same_screen(strip(before.bottom), strip(now.bottom))){
            break;
        }
        first--;
    }
    return first == STRIPS
        ? now.bottom_ms
        : before.bottom_ms + (before.bottom_last_ms - before.bottom_ms) * first / (STRIPS - 1);
}
bool can_be_menu(const ScreenThumb& picture, const ScreenThumb& before_battle){
    return picture.valid() && !thumb_is_black(picture) && !same_screen(picture, before_battle);
}

BattleTime judge_time(const std::vector<int64_t>& normal, int64_t ms, int64_t margin_ms){
    if (shiny_by_timing(normal, ms, margin_ms)){
        return BattleTime::LONGER;
    }
    return !normal.empty() && ms + margin_ms < median_ms(normal) ? BattleTime::TOO_SHORT : BattleTime::NORMAL;
}

AfterMiss after_miss(int in_a_row){
    return in_a_row >= 6 ? AfterMiss::STOP : in_a_row == 3 ? AfterMiss::LEARN_AGAIN : AfterMiss::GO_ON;
}

ButtonTest button_test(double moved, double changed, double back){
    if (changed >= std::max(0.30, 2 * moved) && back <= changed / 2){
        return ButtonTest::WORKS;
    }
    return changed <= std::max(0.02, 1.5 * moved) ? ButtonTest::NOTHING : ButtonTest::UNSURE;
}

UsumList::UsumList()
    : PanelListDescriptor(USUM_LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(make_game_card(USUM_LIST_NAME, qRgb(0xe0, 0x7a, 0x1c)));
}

std::vector<PanelEntry> UsumList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Ultra Sun and Ultra Moon on the 3DS (experimental) ----");
    ret.emplace_back(std::make_unique<UsumShinyReset_Descriptor>());
    add_usum_gift_programs(ret);
    add_usum_rng_programs(ret);
    return ret;
}

size_t usum_program_count(){
    return 1 + usum_gift_program_count() + usum_rng_program_count();
}


namespace{

class Test_ThreeDS_Timing : public UnitTest{
public:
    Test_ThreeDS_Timing()
        : UnitTest("AIPlaysAll::ThreeDS - a shiny by the time its battle takes")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        check(median_ms({}) == 0, "no times, no median");
        check(median_ms({300, 100, 200}) == 200, "the median of three");
        check(median_ms({100, 200, 300, 400}) == 250, "the median of four");
        const std::vector<int64_t> normal{8000, 8100, 7900};
        check(!shiny_by_timing(normal, 8500, 900), "a little longer is not a shiny");
        check(shiny_by_timing(normal, 9500, 900), "a second and a half longer is");
        check(!shiny_by_timing({}, 99999, 900), "without the normal time, nothing is a shiny");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_ThreeDS_Decisions : public UnitTest{
public:
    Test_ThreeDS_Decisions()
        : UnitTest("AIPlaysAll::ThreeDS - old pictures, the menu, misses and the button test")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(picture_too_old(-1), "no picture at all is too old");
        check(!picture_too_old(0) && !picture_too_old(1100), "a screen that stands still sends one a second");
        check(picture_too_old(3001) && picture_too_old(500000), "a picture of more than 3 seconds ago is too old");

        check(!ask_stream_again(2000, 60000, 0), "pictures come: NTR is left alone");
        check(ask_stream_again(3500, 0, 0), "nothing for 3 seconds: ask again");
        check(!ask_stream_again(5000, 1500, 1) && ask_stream_again(9000, 5500, 1), "then every 5 seconds");
        check(ask_stream_again(60000, 5500, 11) && !ask_stream_again(65000, 5500, 12), "and 12 times at most");

        check(old_picture_note(100, 900).empty(), "two new pictures need no words");
        check(pictures_are_new(0, 1100) && !pictures_are_new(100, 1900) && !pictures_are_new(-1, 100), "a stream that stands still");
        const std::string lower = old_picture_note(100, 12500);
        check(
            lower.find("lower screen: the last one is 12 s old") != std::string::npos && lower.find("top screen") == std::string::npos,
            "the old screen is named: " + lower
        );
        check(old_picture_note(-1, 4000).find("top screen: none came yet; lower screen") != std::string::npos, "both are named");

        const ScreenThumb black = made_up(0, 0);
        const ScreenThumb world = made_up(120, 0);
        const ScreenThumb battle = made_up(200, 0);
        const ScreenThumb battle_later = made_up(200, 5);   //  a small part of it blinks
        const ScreenThumb none;
        check(same_screen(battle, battle_later) && !same_screen(battle, world) && !same_screen(none, none), "the same screen");
        check(can_be_menu(battle, world), "another screen than before the battle can be its menu");
        check(can_be_menu(battle, black), "... also when it was black before");
        check(!can_be_menu(world, world), "the world is not the menu (no battle started, or no button arrives)");
        check(!can_be_menu(black, world) && !can_be_menu(none, world), "a black screen or no picture is not the menu");

        //  A picture in eight strips, 70 ms apart: the new screen came at the sixth.
        const auto lower_screen = [](int old_strips, int64_t first_ms, int64_t last_ms){
            Pictures pictures;
            pictures.bottom = QImage(BOTTOM_WIDTH, BOTTOM_HEIGHT, QImage::Format_RGB32);
            pictures.bottom.fill(qRgb(40, 160, 220));
            for (int y = 0; y < BOTTOM_HEIGHT; y++){
                for (int x = 0; x < old_strips * BOTTOM_WIDTH / 8; x++){
                    pictures.bottom.setPixel(x, y, qRgb(0, 0, 0));
                }
            }
            pictures.bottom_ms = first_ms;
            pictures.bottom_last_ms = last_ms;
            return pictures;
        };
        const Pictures menu_picture = lower_screen(0, 5600, 6090);
        check(lower_screen_since(lower_screen(5, 5000, 5490), menu_picture) == 5350, "the sixth strip has the new screen already");
        check(lower_screen_since(lower_screen(7, 5000, 5490), menu_picture) == 5490, "only the last one has");
        check(lower_screen_since(lower_screen(8, 5000, 5490), menu_picture) == 5600, "none has: it came with the new picture");
        check(lower_screen_since(lower_screen(5, 5000, 5000), menu_picture) == 5600, "pictures that come whole have one time");
        check(lower_screen_since(Pictures(), menu_picture) == 5600, "the first picture");

        const std::vector<int64_t> normal{9000, 9100, 8950};
        check(judge_time({}, 9000, 900) == BattleTime::NORMAL, "the first time is taken as it is");
        check(judge_time(normal, 9400, 900) == BattleTime::NORMAL && judge_time(normal, 8200, 900) == BattleTime::NORMAL, "near the normal time");
        check(judge_time(normal, 10500, 900) == BattleTime::LONGER, "a second and a half longer is a shiny");
        check(judge_time(normal, 20, 900) == BattleTime::TOO_SHORT, "at once: no battle was seen");
        check(judge_time({10500}, 9000, 900) == BattleTime::TOO_SHORT, "a normal time learned from a slow battle is found out");

        check(after_miss(1) == AfterMiss::GO_ON && after_miss(2) == AfterMiss::GO_ON, "a miss or two");
        check(after_miss(3) == AfterMiss::LEARN_AGAIN, "3 in a row: learn again");
        check(after_miss(4) == AfterMiss::GO_ON && after_miss(5) == AfterMiss::GO_ON, "a try with what was learned");
        check(after_miss(6) == AfterMiss::STOP && after_miss(7) == AfterMiss::STOP, "6 in a row: stop");

        check(button_test(0, 0.85, 0.01) == ButtonTest::WORKS, "the HOME menu and back to the game");
        check(button_test(0, 0, 0) == ButtonTest::NOTHING, "nothing changed");
        check(button_test(0.20, 0.25, 0.22) == ButtonTest::NOTHING, "a game that moves by itself");
        check(button_test(0, 0.10, 0) == ButtonTest::UNSURE, "a HOME menu that looks much like the screen before");
        check(button_test(0.05, 0.90, 0.88) == ButtonTest::UNSURE, "another scene that did not go back was not HOME");
        check(button_test(0.60, 1.00, 0.10) == ButtonTest::UNSURE, "a screen that moves this much says little");

        if (failures.empty()){
            return true;
        }
        return failures;
    }

private:
    //  One gray, with the first "changed" of each 100 cells inverted.
    static ScreenThumb made_up(uint8_t gray, int changed){
        ScreenThumb thumb;
        for (int c = 0; c < ScreenThumb::WIDTH * ScreenThumb::HEIGHT; c++){
            const uint8_t value = c % 100 < changed ? (uint8_t)(255 - gray) : gray;
            thumb.cells.insert(thumb.cells.end(), 3, value);
        }
        return thumb;
    }
};

}

void add_tests_ThreeDS(UnitTestDatabase& database){
    database.add<Test_ThreeDS_Timing>();
    database.add<Test_ThreeDS_Decisions>();
}



}
}
}
