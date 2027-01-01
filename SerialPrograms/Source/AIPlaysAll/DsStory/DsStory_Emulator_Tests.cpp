/*  AIPlaysAll Auto Story of the DS games: tests of the DS emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With a made-up core in this file, so without an emulator and without a game:
 *  what the program tells a core, what it makes of the answers, and above all
 *  that no save gets lost.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include <QTemporaryDir>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "DsStory_Emulator.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

using namespace Libretro;

namespace{


using Bytes = std::vector<uint8_t>;

class Failures{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += what + "\n";
        }
    }
    //  "run" must fail with a text for the player that has "part" in it.
    void refused(const std::string& part, const std::function<void()>& run){
        try{
            run();
            check(false, "Not refused: " + part);
        }catch (const UserSetupError& e){
            check(e.message().find(part) != std::string::npos, "Instead of \"" + part + "\": " + e.message());
        }
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_text;
};

Bytes load(const std::string& path){
    std::string text;
    file_to_string(path, text);
    return Bytes(text.begin(), text.end());
}
//  One byte of a save. -1: it is not there.
int byte_at(const Bytes& bytes, size_t at){
    return at < bytes.size() ? (int)bytes[at] : -1;
}
void store(const std::string& path, const Bytes& bytes){
    FileIO file(path, FileMode::WRITE | FileMode::BINARY);
    file.write(bytes.data(), bytes.size());
}



//
//  The made-up core
//

enum class Declares{
    VARIABLES,
    V1,
    V1_INTL,
    V2,
    V2_INTL,
};
enum class Saves{
    IN_MEMORY,      //  as melonDS DS
    IN_FILE,        //  as DeSmuME
    IN_FILE_LATE,   //  as melonDS: only at the next reset
};

struct FakeCore{
    //  What it is.
    unsigned version = 1;
    const char* name = "Fake";
    const char* extensions = "nds|ids";
    bool need_fullpath = false;
    bool takes_game = true;
    const char* message = nullptr;
    Declares declares = Declares::V2;
    Saves saves = Saves::IN_MEMORY;
    PixelFormat format = PixelFormat::XRGB8888;
    unsigned width = 256;
    unsigned height = 384;
    size_t ram_bytes = DsConsole::RAM_BYTES;

    //  What the program gave it.
    EnvironmentCallback environment = nullptr;
    VideoCallback video = nullptr;
    AudioBatchCallback audio = nullptr;
    InputStateCallback input = nullptr;
    LogFunction log = nullptr;
    std::string save_path;
    std::string game_path;
    size_t game_bytes = 0;

    //  The DS.
    Bytes ram;
    Bytes save;
    bool save_changed = false;
    std::vector<uint32_t> pixels32;
    std::vector<uint16_t> pixels16;
    bool same_picture = false;
    std::function<void()> on_run;
    int inits = 0;
    int deinits = 0;
    int loads = 0;
    int unloads = 0;
    int resets = 0;

    std::string option(const char* key) const{
        Variable variable{key, nullptr};
        return environment(ENV_GET_VARIABLE, &variable) && variable.value != nullptr ? variable.value : "(none)";
    }
    void write_save_file(){
        store(save_path, save);
        save_changed = false;
    }
};
FakeCore* fake = nullptr;

void fake_declare(){
    static const Variable VARIABLES[] = {
        {"melonds_screen_layout", "Screen Layout; Left/Right|Top/Bottom|Hybrid"},
        {"melonds_touch_mode", "Touch; Mouse|Touch"},
        {"melonds_screen_gap", "Gap; 1|2"},
        {"other", "Something; first|second"},
        {nullptr, nullptr},
    };
    static const OptionV1 V1[] = {
        {"melonds_screen_layout", "", "", {{"Left/Right", nullptr}, {"Top/Bottom", nullptr}, {nullptr, nullptr}}, "Left/Right"},
        {"melonds_touch_mode", "", "", {{"Mouse", nullptr}, {"Touch", nullptr}, {nullptr, nullptr}}, "Mouse"},
        {"melonds_screen_gap", "", "", {{"1", nullptr}, {"2", nullptr}, {nullptr, nullptr}}, "1"},
        {"other", "", "", {{"zero", nullptr}, {"first", nullptr}, {nullptr, nullptr}}, "first"},
        {nullptr, nullptr, nullptr, {}, nullptr},
    };
    static const OptionV2 V2[] = {
        {"melonds_screen_layout", "", "", "", "", "", {{"Left/Right", nullptr}, {"Top/Bottom", nullptr}, {nullptr, nullptr}}, "Left/Right"},
        {"melonds_touch_mode", "", "", "", "", "", {{"Mouse", nullptr}, {"Touch", nullptr}, {nullptr, nullptr}}, "Mouse"},
        {"melonds_screen_gap", "", "", "", "", "", {{"1", nullptr}, {"2", nullptr}, {nullptr, nullptr}}, "1"},
        {"other", "", "", "", "", "", {{"zero", nullptr}, {"first", nullptr}, {nullptr, nullptr}}, "first"},
        {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, {}, nullptr},
    };
    static const OptionsV2 ALL{nullptr, V2};
    static const OptionsV1Intl V1_INTL{V1, nullptr};
    static const OptionsV2Intl V2_INTL{&ALL, nullptr};

    //  The interface has them without "const".
    auto send = [](unsigned command, const void* data){
        fake->environment(command, const_cast<void*>(data));
    };
    switch (fake->declares){
    case Declares::VARIABLES:   send(ENV_SET_VARIABLES, VARIABLES); break;
    case Declares::V1:          send(ENV_SET_CORE_OPTIONS, V1); break;
    case Declares::V1_INTL:     send(ENV_SET_CORE_OPTIONS_INTL, &V1_INTL); break;
    case Declares::V2:          send(ENV_SET_CORE_OPTIONS_V2, &ALL); break;
    case Declares::V2_INTL:     send(ENV_SET_CORE_OPTIONS_V2_INTL, &V2_INTL); break;
    }
}
bool fake_load_game(const GameInfo* game){
    fake->loads++;
    fake->game_path = game->path;
    fake->game_bytes = game->size;
    if (fake->message != nullptr){
        Message message{fake->message, 60};
        fake->environment(ENV_SET_MESSAGE, &message);
    }
    if (!fake->takes_game){
        return false;
    }
    PixelFormat format = fake->format;
    fake->environment(ENV_SET_PIXEL_FORMAT, &format);

    fake->ram.assign(fake->ram_bytes, 0);
    fake->save.assign(0x1000, 0);
    if (fake->saves != Saves::IN_MEMORY){
        const char* folder = nullptr;
        fake->environment(ENV_GET_SAVE_DIRECTORY, &folder);
        fake->save_path =
            std::string(folder) + "/" + Filesystem::Path(fake->game_path).stem().string() + ".sav";
        const Bytes file = load(fake->save_path);
        fake->save.assign(0x1000, 0xff);
        std::copy(file.begin(), file.end(), fake->save.begin());
    }
    return true;
}
void fake_run(){
    if (fake->on_run){
        fake->on_run();
    }
    if (fake->saves == Saves::IN_FILE && fake->save_changed){
        fake->write_save_file();
    }
    const size_t pixels = (size_t)fake->width * fake->height;
    if (fake->same_picture){
        fake->video(nullptr, fake->width, fake->height, 0);
    }else if (fake->format == PixelFormat::XRGB8888){
        fake->pixels32.resize(pixels);
        fake->video(fake->pixels32.data(), fake->width, fake->height, (size_t)fake->width * 4);
    }else{
        fake->pixels16.resize(pixels);
        fake->video(fake->pixels16.data(), fake->width, fake->height, (size_t)fake->width * 2);
    }
    const int16_t sound[4] = {1, 2, 3, 4};
    fake->audio(sound, 2);
}
void fake_reset(){
    fake->resets++;
    if (fake->saves == Saves::IN_FILE_LATE && fake->save_changed){
        fake->write_save_file();
    }
    //  In another place, as with melonDS DS.
    Bytes ram(fake->ram_bytes, 0);
    fake->ram.swap(ram);
}

LibretroApi fake_api(){
    LibretroApi api;
    api.api_version = []{ return fake->version; };
    api.set_environment = [](EnvironmentCallback callback){
        fake->environment = callback;
        LogInterface log{};
        callback(ENV_GET_LOG_INTERFACE, &log);
        fake->log = log.log;
        fake_declare();
    };
    api.set_video_refresh = [](VideoCallback callback){ fake->video = callback; };
    api.set_audio_sample = [](AudioSampleCallback){};
    api.set_audio_sample_batch = [](AudioBatchCallback callback){ fake->audio = callback; };
    api.set_input_poll = [](InputPollCallback){};
    api.set_input_state = [](InputStateCallback callback){ fake->input = callback; };
    api.init = []{ fake->inits++; };
    api.deinit = []{ fake->deinits++; };
    api.get_system_info = [](SystemInfo* info){
        info->library_name = fake->name;
        info->library_version = "1.0";
        info->valid_extensions = fake->extensions;
        info->need_fullpath = fake->need_fullpath;
    };
    api.get_system_av_info = [](SystemAvInfo* info){ info->timing.sample_rate = 32768; };
    api.load_game = fake_load_game;
    api.unload_game = []{ fake->unloads++; };
    api.run = fake_run;
    api.reset = fake_reset;
    api.serialize_size = []{ return fake->ram.size() + 100; };
    api.serialize = [](void* data, size_t bytes){
        memset(data, 0, bytes);
        memcpy(data, fake->ram.data(), fake->ram.size());
        return true;
    };
    api.unserialize = [](const void* data, size_t bytes){
        if (bytes != fake->ram.size() + 100){
            return false;
        }
        memcpy(fake->ram.data(), data, fake->ram.size());
        return true;
    };
    api.get_memory_data = [](unsigned id) -> void*{
        if (id == MEMORY_SYSTEM_RAM){
            return fake->ram.data();
        }
        return id == MEMORY_SAVE_RAM && fake->saves == Saves::IN_MEMORY ? fake->save.data() : nullptr;
    };
    api.get_memory_size = [](unsigned id) -> size_t{
        if (id == MEMORY_SYSTEM_RAM){
            return fake->ram.size();
        }
        return id == MEMORY_SAVE_RAM && fake->saves == Saves::IN_MEMORY ? fake->save.size() : 0;
    };
    return api;
}

//  A folder with a made-up game in it, and the made-up core. One at a time: the
//  tests run beside each other, and there is only one DS emulator.
Mutex one_at_a_time;

class Setup{
public:
    Setup()
        : m_lock(one_at_a_time)
        , folder(m_folder.path().toStdString() + "/")
        , rom(folder + "game.nds")
        , sav(folder + "AIPlaysAll/game.sav")
        , game(0x400, 0)
    {
        fake = &core;
        memcpy(game.data(), "FAKE GAME\0\0\0TEST", 16);
        game[0x21] = 0x02;      //  0x100 bytes at 0x200, and at 0x300
        game[0x2d] = 0x01;
        game[0x31] = 0x03;
        game[0x3d] = 0x01;
        store(rom, game);
    }
    ~Setup(){
        fake = nullptr;
    }
    DsEmulatorOptions options() const{
        DsEmulatorOptions ret;
        ret.api = fake_api();
        ret.rom_path = rom;
        ret.speed = 0;
        return ret;
    }

private:
    LockGuard<Mutex> m_lock;
    QTemporaryDir m_folder;
public:
    FakeCore core;
    std::string folder;
    std::string rom;
    std::string sav;
    Bytes game;
};



//
//  The tests
//

class Test_Options : public UnitTest{
public:
    Test_Options() : UnitTest("AIPlaysAll::DsStory::Emulator - options of the core"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        for (Declares declares : {
            Declares::VARIABLES, Declares::V1, Declares::V1_INTL, Declares::V2, Declares::V2_INTL
        }){
            Setup setup;
            setup.core.declares = declares;
            const std::string way = " (way " + std::to_string((int)declares) + ")";
            DsEmulator ds(logger, setup.options());
            failures.check(setup.core.option("melonds_screen_layout") == "Top/Bottom", "The layout" + way);
            failures.check(setup.core.option("melonds_touch_mode") == "Touch", "The touch" + way);
            failures.check(setup.core.option("melonds_screen_gap") == "1", "A value that the core does not have" + way);
            failures.check(setup.core.option("other") == "first", "An option that we do not know" + way);
            failures.check(setup.core.option("nothing") == "(none)", "An option that is not there" + way);
        }

        Setup setup;
        DsEmulator ds(logger, setup.options());
        const EnvironmentCallback environment = setup.core.environment;
        bool changed = true;
        failures.check(environment(ENV_GET_VARIABLE_UPDATE, &changed) && !changed, "The options do not change");
        failures.check(environment(ENV_GET_INPUT_BITMASKS, nullptr), "All buttons at once");
        int something[16] = {};
        failures.check(!environment(ENV_SET_HW_RENDER, something), "No graphics card");
        failures.check(!environment(23, something), "No rumble");
        const char* folder = nullptr;
        failures.check(environment(ENV_GET_SYSTEM_DIRECTORY, &folder) && Filesystem::is_directory(folder), "The system folder");
        PixelFormat format = (PixelFormat)7;
        failures.check(!environment(ENV_SET_PIXEL_FORMAT, &format), "An unknown kind of pixels");
        setup.core.log((int)LogLevelOfCore::INFO, "A line of the made-up core: %d, %s\n", 5, "text");
        return failures.result();
    }
};


struct Shape{
    const char* name;
    unsigned width;
    unsigned height;
    unsigned scale;
    unsigned bottom_x;
    unsigned bottom_y;
};
const Shape SHAPES[] = {
    {"above each other",    256,  384, 1,   0, 192},
    {"with a gap",          256,  400, 1,   0, 208},
    {"twice as large",      512,  768, 2,   0, 384},
    {"beside each other",   512,  192, 1, 256,   0},
    {"beside, with a gap",  522,  192, 1, 266,   0},
    {"beside, three times", 1536, 576, 3, 768,   0},
};

class Test_Picture : public UnitTest{
public:
    Test_Picture() : UnitTest("AIPlaysAll::DsStory::Emulator - picture"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        for (const Shape& shape : SHAPES){
            for (PixelFormat format : {PixelFormat::XRGB8888, PixelFormat::RGB565, PixelFormat::XRGB1555}){
                Setup setup;
                FakeCore& core = setup.core;
                core.width = shape.width;
                core.height = shape.height;
                core.format = format;
                //  Red goes with x, green with y, blue is the screen.
                core.pixels32.assign((size_t)shape.width * shape.height, 0x00123456);
                core.pixels16.assign((size_t)shape.width * shape.height, 0x5555);
                for (unsigned screen = 0; screen < 2; screen++){
                    for (unsigned y = 0; y < 192 * shape.scale; y++){
                        for (unsigned x = 0; x < 256 * shape.scale; x++){
                            const uint32_t r = x / shape.scale / 8;
                            const uint32_t g = y / shape.scale / 8;
                            const uint32_t b = screen * 31;
                            const size_t at =
                                (size_t)(y + screen * shape.bottom_y) * shape.width + x + screen * shape.bottom_x;
                            core.pixels32[at] = (r << 19) | (g << 11) | (b << 3);
                            core.pixels16[at] = (uint16_t)(
                                format == PixelFormat::RGB565 ? (r << 11) | (g << 6) | b : (r << 10) | (g << 5) | b
                            );
                        }
                    }
                }

                auto options = setup.options();
                options.feed = std::make_shared<PictureFeed>();
                const std::shared_ptr<PictureFeed> feed = options.feed;
                DsEmulator ds(logger, std::move(options));
                ds.frame();
                core.same_picture = true;
                ds.frame();
                const std::vector<uint32_t> picture = ds.picture();
                size_t wrong = 0;
                for (unsigned y = 0; y < 384; y++){
                    for (unsigned x = 0; x < 256; x++){
                        const uint32_t pixel = picture[(size_t)y * 256 + x];
                        const bool good =
                            (pixel >> 24) == 0xff &&
                            ((pixel >> 19) & 31) == x / 8 &&
                            ((pixel >> 11) & 31) == y % 192 / 8 &&
                            ((pixel >> 3) & 31) == (y < 192 ? 0u : 31u);
                        wrong += good ? 0 : 1;
                    }
                }
                failures.check(
                    wrong == 0,
                    std::string(shape.name) + ", kind " + std::to_string((int)format) + ": " + std::to_string(wrong) + " pixels wrong"
                );
                uint64_t serial = 0;
                std::vector<uint32_t> shown;
                failures.check(feed->newer(serial, shown) && shown == picture, "The page gets the picture");
                failures.check(!feed->newer(serial, shown), "And only once");
                failures.check(ds.latest_picture() == picture, "The latest picture");
            }
        }
        {
            //  Black and white stay black and white.
            Setup setup;
            setup.core.format = PixelFormat::RGB565;
            setup.core.pixels16.assign(256 * 384, 0xffff);
            setup.core.pixels16[0] = 0;
            DsEmulator ds(logger, setup.options());
            ds.frame();
            failures.check(ds.last_picture()[0] == 0xff000000 && ds.last_picture()[1] == 0xffffffff, "Black and white");
        }
        {
            Setup setup;
            setup.core.width = 300;
            DsEmulator ds(logger, setup.options());
            failures.refused("300 x 384", [&]{ ds.frame(); });
        }
        return failures.result();
    }
};


class Test_Input : public UnitTest{
public:
    Test_Input() : UnitTest("AIPlaysAll::DsStory::Emulator - buttons and touch"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        static const std::pair<Button, Joypad> BUTTONS[] = {
            {BUTTON_A, JOYPAD_A}, {BUTTON_B, JOYPAD_B}, {BUTTON_X, JOYPAD_X}, {BUTTON_Y, JOYPAD_Y},
            {BUTTON_L, JOYPAD_L}, {BUTTON_R, JOYPAD_R}, {BUTTON_START, JOYPAD_START}, {BUTTON_SELECT, JOYPAD_SELECT},
            {BUTTON_UP, JOYPAD_UP}, {BUTTON_DOWN, JOYPAD_DOWN}, {BUTTON_LEFT, JOYPAD_LEFT}, {BUTTON_RIGHT, JOYPAD_RIGHT},
        };
        {
            Setup setup;
            DsEmulator ds(logger, setup.options());
            uint16_t mask = 0;
            uint16_t single = 0;
            int pressed = 0;
            int other_player = 0;
            setup.core.on_run = [&]{
                const InputStateCallback input = setup.core.input;
                mask = (uint16_t)input(0, DEVICE_JOYPAD, 0, JOYPAD_MASK);
                single = 0;
                for (unsigned id = 0; id < 16; id++){
                    single = (uint16_t)(single | (input(0, DEVICE_JOYPAD, 0, id) << id));
                }
                pressed = input(0, DEVICE_POINTER, 0, POINTER_PRESSED);
                other_player = input(1, DEVICE_JOYPAD, 0, JOYPAD_MASK);
            };
            for (const auto& [button, joypad] : BUTTONS){
                ds.frame(button);
                failures.check(mask == 1u << joypad && single == mask, "Button " + std::to_string(button));
            }
            ds.frame(BUTTON_A | BUTTON_UP);
            failures.check(mask == ((1u << JOYPAD_A) | (1u << JOYPAD_UP)) && other_player == 0, "Two buttons");
            ds.frame();
            failures.check(mask == 0 && single == 0 && pressed == 0, "None");
        }
        for (const Shape& shape : SHAPES){
            Setup setup;
            setup.core.width = shape.width;
            setup.core.height = shape.height;
            DsEmulator ds(logger, setup.options());
            ds.frame();

            //  As the cores reckon it, all three the same.
            int at_x = 0;
            int at_y = 0;
            int pressed = 0;
            setup.core.on_run = [&]{
                const InputStateCallback input = setup.core.input;
                pressed = input(0, DEVICE_POINTER, 0, POINTER_PRESSED);
                at_x = (input(0, DEVICE_POINTER, 0, POINTER_X) + 0x8000) * (int)shape.width / 0x10000;
                at_y = (input(0, DEVICE_POINTER, 0, POINTER_Y) + 0x8000) * (int)shape.height / 0x10000;
            };
            int wrong = 0;
            for (int c = 0; c < 256; c++){
                const Touch touch{c, c * 191 / 255};
                ds.frame(BUTTON_NONE, touch);
                const int scale = (int)shape.scale;
                const bool good =
                    pressed == 1 &&
                    (at_x - (int)shape.bottom_x) / scale == touch.x && (at_y - (int)shape.bottom_y) / scale == touch.y;
                wrong += good ? 0 : 1;
            }
            failures.check(wrong == 0, std::string(shape.name) + ": " + std::to_string(wrong) + " places wrong");
        }
        return failures.result();
    }
};


class Test_MemoryAndStates : public UnitTest{
public:
    Test_MemoryAndStates() : UnitTest("AIPlaysAll::DsStory::Emulator - memory and states"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        std::vector<uint8_t> state;
        {
            Setup setup;
            Bytes& ram = setup.core.ram;
            DsEmulator ds(logger, setup.options());
            ram[0x1234] = 5;
            failures.check(ds.ram() == ram.data() && ds.ram()[0x1234] == 5, "The memory");
            state = ds.save_state();
            failures.check(!state.empty() && state.size() < ram.size() / 2, "A state without its empty end");
            ram[0x1234] = 6;
            failures.check(ds.load_state(state) && ds.ram()[0x1234] == 5, "Back to the state");
            const uint8_t* before = ds.ram();
            ds.wait(3);
            ds.reset();
            failures.check(ds.ram() == ram.data() && ds.ram() != before, "The memory after a reset");
            ds.wait(2);
            failures.check(ds.frames() == 5, "The pictures count on");
            failures.check(!ds.load_state({}) && !ds.load_state(Bytes(100, 'x')), "Not a state");
            Bytes longer = state;
            longer.resize(ram.size() * 2);
            failures.check(!ds.load_state(longer), "Too long a state");
        }
        {
            Setup setup;
            setup.core.name = "Another";
            DsEmulator ds(logger, setup.options());
            failures.check(!ds.load_state(state), "A state of another core");
        }
        for (size_t bytes : {(size_t)0, DsConsole::RAM_BYTES / 2}){
            Setup setup;
            setup.core.ram_bytes = bytes;
            failures.refused("does not show the memory", [&]{ DsEmulator ds(logger, setup.options()); });
            failures.check(setup.core.unloads == 1 && setup.core.deinits == 1, "Closed after that");
        }
        return failures.result();
    }
};


class Test_Save : public UnitTest{
public:
    Test_Save() : UnitTest("AIPlaysAll::DsStory::Emulator - save of the cartridge"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        for (Saves saves : {Saves::IN_MEMORY, Saves::IN_FILE, Saves::IN_FILE_LATE}){
            const std::string way = " (way " + std::to_string((int)saves) + ")";
            Setup setup;
            FakeCore& core = setup.core;
            core.saves = saves;
            if (saves == Saves::IN_FILE_LATE){
                core.name = "melonDS";
            }
            auto game_saves = [&](uint8_t value){
                core.on_run = [&, value]{
                    core.save[5] = value;
                    core.save_changed = true;
                    core.on_run = nullptr;
                };
            };

            //  A new cartridge.
            {
                DsEmulator ds(logger, setup.options());
                ds.wait(3);
                ds.write_save();
                failures.check(!Filesystem::exists(setup.sav), "Nothing saved, nothing written" + way);
                failures.check(core.save[5] == 0xff, "A new chip is all ones" + way);
                game_saves(1);
                ds.frame();
                if (saves != Saves::IN_FILE_LATE){
                    ds.write_save();
                    failures.check(load(setup.sav) == core.save, "Written while it runs" + way);
                }
            }
            failures.check(load(setup.sav) == core.save && core.save[5] == 1, "Written at the end" + way);
            failures.check(!Filesystem::exists(setup.folder + "AIPlaysAll/core/game.sav"), "The core's file is gone" + way);

            //  Goes on with it.
            {
                DsEmulator ds(logger, setup.options());
                failures.check(core.save[5] == 1 && core.save[6] == 0xff, "The save is back in the cartridge" + way);
                failures.check(load(setup.sav + ".bak") == load(setup.sav), "As it was at the start" + way);
                game_saves(2);
                ds.frame();
                ds.reset();
                failures.check(byte_at(load(setup.sav), 5) == 2, "Written at a reset" + way);
            }
            failures.check(byte_at(load(setup.sav + ".bak"), 5) == 1, "The old one is still there" + way);

            //  The core gives up, or the program is stopped.
            try{
                auto options = setup.options();
                options.on_frame = [&]{
                    if (core.save[5] == 3){
                        throw OperationCancelledException();
                    }
                };
                DsEmulator ds(logger, std::move(options));
                game_saves(3);
                ds.wait(5);
                failures.check(false, "Not stopped" + way);
            }catch (OperationCancelledException&){}
            failures.check(byte_at(load(setup.sav), 5) == 3, "Written when it is stopped" + way);
            failures.check(byte_at(load(setup.sav + ".bak"), 5) == 2 && byte_at(load(setup.sav + ".bak2"), 5) == 1, "The older ones" + way);

            //  Wiped.
            {
                DsEmulator ds(logger, setup.options());
                core.on_run = [&]{
                    core.save.assign(core.save.size(), 0xff);
                    core.save_changed = true;
                };
                ds.frame();
            }
            failures.check(byte_at(load(setup.sav), 5) == 3, "Not written over by an empty chip" + way);
        }
        return failures.result();
    }
};


class Test_StartSave : public UnitTest{
public:
    Test_StartSave() : UnitTest("AIPlaysAll::DsStory::Emulator - the player's own save"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        Bytes theirs(0x1000, 0xff);
        theirs[5] = 9;
        Bytes with_footer = theirs;
        const std::string footer = std::string("|<--Snip above here, and so on:") + std::string(24, '\1') + "|-DESMUME SAVE-|";
        with_footer.insert(with_footer.end(), footer.begin(), footer.end());

        failures.check(CartridgeSave::without_footer(with_footer) == theirs, "DeSmuME's footer");
        failures.check(CartridgeSave::without_footer(theirs) == theirs, "No footer");
        failures.check(CartridgeSave::without_footer({}).empty(), "Nothing at all");

        for (const auto& [name, file] : {std::pair<std::string, Bytes>{"game.sav", theirs}, {"game.dsv", with_footer}}){
            Setup setup;
            store(setup.folder + name, file);
            {
                CartridgeSave save(logger, setup.rom, "", StartSave::KEEP);
                failures.check(save.on_disk() == theirs && load(setup.sav) == theirs, "A copy of " + name);
                Bytes now = theirs;
                now[5] = 10;
                save.look(now, true);
            }
            failures.check(load(setup.folder + name) == file, "Never written: " + name);
            {
                CartridgeSave save(logger, setup.rom, "", StartSave::KEEP);
                failures.check(byte_at(save.on_disk(), 5) == 10, "From then on ours counts: " + name);
            }
            {
                CartridgeSave save(logger, setup.rom, "", StartSave::BLANK);
                failures.check(save.on_disk().empty(), "A new cartridge");
                failures.check(Filesystem::exists(setup.sav), "The old save stays until the core took the game");
                save.game_started();
                failures.check(!Filesystem::exists(setup.sav), "And makes room then");
            }
            bool found = false;
            for (const Filesystem::Path& path : Filesystem::list_directory(setup.folder + "AIPlaysAll")){
                found |= path.filename().string().starts_with("game 2") && byte_at(load(path.string()), 5) == 10;
            }
            failures.check(found, "The save is put away for a new cartridge");
            failures.check(load(setup.folder + name) == file, "And theirs is still there: " + name);
        }

        //  A save is only written when it stood still, or when it goes on for long.
        {
            Setup setup;
            CartridgeSave save(logger, setup.rom, setup.folder + "other", StartSave::KEEP);
            failures.check(
                Filesystem::Path(save.file()).parent_path() == Filesystem::Path(save.core_folder()).parent_path() &&
                Filesystem::is_directory(setup.folder + "other/core"),
                "Another folder"
            );
            Bytes now = theirs;
            save.look(now, false);
            failures.check(!Filesystem::exists(save.file()), "Seen once");
            now[7] = 1;
            save.look(now, false);
            failures.check(!Filesystem::exists(save.file()), "Changed since");
            save.look(now, false);
            failures.check(load(save.file()) == now, "Stood still");
            for (uint8_t c = 0; c < 30; c++){
                now[8] = c;
                save.look(now, false);
            }
            failures.check(byte_at(load(save.file()), 8) >= 10, "Goes on for long");
        }
        return failures.result();
    }
};


class Test_Errors : public UnitTest{
public:
    Test_Errors() : UnitTest("AIPlaysAll::DsStory::Emulator - errors"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Failures failures;
        Setup setup;
        FakeCore& core = setup.core;
        auto start = [&]{ DsEmulator ds(logger, setup.options()); };

        //  The file of the core.
        const std::string file = setup.folder + "core.bin";
        auto library = [&](const std::string& path){ return [&logger, path]{ load_library(logger, path); }; };
        failures.refused("Choose the file", library(""));
        failures.refused("is not there", library(file));
        store(file, {'P', 'K', 3, 4, 0, 0});
        failures.refused("still packed", library(file));
        store(file, Bytes(500, 'x'));
        failures.refused("cannot be loaded", library(file));
        Bytes head(500, 0);
        memcpy(head.data(), "MZ", 2);
        head[0x3c] = 0x80;
        memcpy(head.data() + 0x80, "PE\0\0\x4c\x01", 6);
        store(file, head);
        failures.refused("It is for Windows (x86, 32-bit)", library(file));
        head.assign(500, 0);
        memcpy(head.data(), "\x7f" "ELF\x01", 5);
        head[18] = 0x28;
        store(file, head);
        failures.refused("It is for Linux (ARM, 32-bit)", library(file));

        //  The core itself.
        core.version = 2;
        failures.refused("another version of the libretro interface (2)", start);
        core.version = 1;
        core.extensions = "gba|gbnds|nds2";
        failures.refused("is not for the DS", start);
        core.extensions = "nds";
        failures.check(core.inits == 0, "Not started for that");

        //  The game.
        core.takes_game = false;
        core.message = "The made-up reason.";
        failures.refused("It says: The made-up reason.", start);
        failures.check(core.inits == 1 && core.deinits == 1 && core.unloads == 0, "Closed after a game that it does not take");
        core.takes_game = true;
        core.message = nullptr;
        auto with_game = [&](Bytes game){
            store(setup.rom, game);
            return start;
        };
        Bytes game = setup.game;
        game.resize(0x380);
        failures.refused("a part of the file is missing", with_game(game));
        failures.refused("is not a game of the DS", with_game(Bytes(0x1000, 0xff)));
        failures.refused("is not a game of the DS", with_game({}));
        game = setup.game;
        game[0x12] = 3;
        failures.refused("only for the DSi", with_game(game));
        memcpy(game.data(), "PK\3\4", 4);
        failures.refused("still packed", with_game(game));
        Filesystem::remove(setup.rom);
        failures.refused("is not there", start);
        with_game(setup.game);
        failures.check(core.loads == 1, "The core did not see any of those");

        //  And after all that it works.
        {
            DsEmulator ds(logger, setup.options());
            failures.check(ds.game_code() == "TEST" && ds.core_name() == "Fake 1.0" && ds.audio_rate() == 32768, "The names");
            failures.check(core.game_bytes == setup.game.size(), "The game in memory");
            failures.refused("already running", start);
            ds.frame();

            //  The core wants to stop.
            core.on_run = [&]{ core.environment(ENV_SHUTDOWN, nullptr); };
            ds.frame();
            failures.refused("stopped by itself", [&]{ ds.frame(); });
        }
        failures.check(core.inits == core.deinits && core.loads - 1 == core.unloads, "Closed as often as opened");

        core.need_fullpath = true;
        core.on_run = nullptr;
        {
            DsEmulator ds(logger, setup.options());
            failures.check(core.game_bytes == 0 && load(core.game_path) == setup.game, "The game as a file");
        }

        //  Thrown by our own function while the core calls us.
        {
            auto options = setup.options();
            size_t pairs = 0;
            options.on_audio = [&](const int16_t*, size_t count){
                pairs += count;
                if (pairs >= 6){
                    throw OperationCancelledException();
                }
            };
            DsEmulator ds(logger, std::move(options));
            ds.wait(2);
            bool thrown = false;
            try{
                ds.frame();
            }catch (OperationCancelledException&){
                thrown = true;
            }
            failures.check(thrown && pairs == 6, "Thrown on after the core is back");
        }
        return failures.result();
    }
};


}

void add_tests_DsStoryEmulator(UnitTestDatabase& database){
    database.add<Test_Options>();
    database.add<Test_Picture>();
    database.add<Test_Input>();
    database.add<Test_MemoryAndStates>();
    database.add<Test_Save>();
    database.add<Test_StartSave>();
    database.add<Test_Errors>();
}


}
}
}
