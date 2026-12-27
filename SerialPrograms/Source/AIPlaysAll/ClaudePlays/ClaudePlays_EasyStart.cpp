/*  AIPlaysAll AI Plays: one button to start a Game Boy game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSize>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.h"
#include "Controllers/MgbaLink/MgbaLink_SharedLink.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_Descriptor.h"
#include "AIPlaysAll/AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_MgbaCore.h"
#include "ClaudePlays_KnownGames.h"
#include "ClaudePlays_EasyStart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using NintendoSwitch::ControllerDescriptor_MgbaLink;


namespace{

//  The games that the program knows by name: what the cartridge calls itself, or
//  (Game Boy Advance) the first three letters of its code, the same in every
//  language. FireRed and LeafGreen have a tile of their own that is not one of
//  AI Plays (GameId::OTHER_GAMES here).
struct NamedGame{
    const char* mark;
    const char* name;
    GameId tile;
};
const NamedGame GAME_BOY_NAMES[] = {
    {"POKEMON RED",         "Pok\xc3\xa9mon Red",       GameId::RED_BLUE_YELLOW},
    {"POKEMON BLUE",        "Pok\xc3\xa9mon Blue",      GameId::RED_BLUE_YELLOW},
    {"POKEMON GREEN",       "Pok\xc3\xa9mon Green",     GameId::RED_BLUE_YELLOW},
    {"POKEMON YELLOW",      "Pok\xc3\xa9mon Yellow",    GameId::RED_BLUE_YELLOW},
    {"POKEMON_GLD",         "Pok\xc3\xa9mon Gold",      GameId::GOLD_SILVER_CRYSTAL},
    {"POKEMON_SLV",         "Pok\xc3\xa9mon Silver",    GameId::GOLD_SILVER_CRYSTAL},
    {"PM_CRYSTAL",          "Pok\xc3\xa9mon Crystal",   GameId::GOLD_SILVER_CRYSTAL},
    {"POKECARD",            "Pok\xc3\xa9mon Trading Card Game", GameId::GAME_BOY},
    {"SUPER MARIOLAND",     "Super Mario Land",         GameId::GAME_BOY},
    {"MARIOLAND2",          "Super Mario Land 2: 6 Golden Coins", GameId::GAME_BOY},
    {"ZELDA",               "The Legend of Zelda: Link's Awakening", GameId::GAME_BOY},
    {"METROID2",            "Metroid II: Return of Samus", GameId::GAME_BOY},
    {"TETRIS",              "Tetris",                   GameId::GAME_BOY},
};
const NamedGame GAME_BOY_ADVANCE_NAMES[] = {
    {"BPR", "Pok\xc3\xa9mon FireRed",   GameId::OTHER_GAMES},
    {"BPG", "Pok\xc3\xa9mon LeafGreen", GameId::OTHER_GAMES},
    {"AXV", "Pok\xc3\xa9mon Ruby",      GameId::RUBY_SAPPHIRE_EMERALD},
    {"AXP", "Pok\xc3\xa9mon Sapphire",  GameId::RUBY_SAPPHIRE_EMERALD},
    {"BPE", "Pok\xc3\xa9mon Emerald",   GameId::RUBY_SAPPHIRE_EMERALD},
};

bool is_code_letter(uint8_t ch){
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}
std::string text_at(const std::vector<uint8_t>& bytes, size_t at, size_t size){
    std::string text;
    for (size_t c = at; c < at + size && c < bytes.size(); c++){
        const uint8_t ch = bytes[c];
        if (ch < 0x20 || ch > 0x7e){
            break;
        }
        text += (char)ch;
    }
    while (!text.empty() && text.back() == ' '){
        text.pop_back();
    }
    return text;
}

//  Two names are the same game: only the letters and the digits count.
std::string bare_name(const std::string& name){
    std::string bare;
    for (size_t c = 0; c < name.size(); c++){
        const unsigned char ch = (unsigned char)name[c];
        if (ch == 0xc3 && c + 1 < name.size() && (unsigned char)name[c + 1] == 0xa9){
            bare += 'e';
            c++;
        }else if (ch >= 'A' && ch <= 'Z'){
            bare += (char)(ch - 'A' + 'a');
        }else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            bare += (char)ch;
        }
    }
    return bare;
}

std::vector<uint8_t> start_of_file(const std::string& path){
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)){
        return {};
    }
    const QByteArray bytes = file.read((qint64)GAME_FILE_START);
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
}
bool file_is_there(const std::string& path){
    return QFileInfo(QString::fromStdString(path)).isFile();
}
QString file_name(const std::string& path){
    return QFileInfo(QString::fromStdString(path)).fileName();
}
//  The name of a game for the user: its own, or else what its file is called.
QString game_name(const GameFile& game, const std::string& path){
    return game.name.empty()
        ? QFileInfo(QString::fromStdString(path)).completeBaseName()
        : QString::fromStdString(game.name);
}

}   //  namespace


GameFile read_game_file(const std::vector<uint8_t>& start){
    GameFile game;
    //  The Game Boy Advance: a fixed byte in the header, and its checksum (or,
    //  for a game that somebody made and that has none, the jump it begins with).
    if (start.size() >= 0xC0 && start[0xB2] == 0x96){
        uint8_t check = 0;
        for (size_t c = 0xA0; c < 0xBD; c++){
            check = (uint8_t)(check - start[c]);
        }
        check = (uint8_t)(check - 0x19);
        if (check == start[0xBD] || start[3] == 0xEA){
            game.kind = GameFile::Kind::GAME_BOY_ADVANCE;
            game.title = text_at(start, 0xA0, 12);
            game.code = text_at(start, 0xAC, 4);
            for (const NamedGame& named : GAME_BOY_ADVANCE_NAMES){
                if (game.code.size() == 4 && game.code.compare(0, 3, named.mark) == 0){
                    game.name = named.name;
                    game.tile = named.tile;
                }
            }
            return game;
        }
    }
    //  The Game Boy: the first bytes of the picture that every cartridge has, or
    //  the checksum of the header.
    if (start.size() < 0x150){
        return game;
    }
    uint8_t check = 0;
    for (size_t c = 0x134; c < 0x14D; c++){
        check = (uint8_t)(check - start[c] - 1);
    }
    const bool logo = start[0x104] == 0xCE && start[0x105] == 0xED && start[0x106] == 0x66 && start[0x107] == 0x66;
    if (!logo && check != start[0x14D]){
        return game;
    }
    const bool color = (start[0x143] & 0x80) != 0;
    game.kind = color ? GameFile::Kind::GAME_BOY_COLOR : GameFile::Kind::GAME_BOY;
    //  A later game has a code of four letters at the end of its title.
    bool code = color;
    for (size_t c = 0x13F; c < 0x143; c++){
        code = code && is_code_letter(start[c]);
    }
    if (code){
        game.title = text_at(start, 0x134, 11);
        game.code = text_at(start, 0x13F, 4);
    }else{
        game.title = text_at(start, 0x134, color ? 15 : 16);
    }
    for (const NamedGame& named : GAME_BOY_NAMES){
        if (game.title == named.mark){
            game.name = named.name;
            game.tile = named.tile;
        }
    }
    return game;
}


bool has_built_in_emulator(){
    return !MgbaCore::library_version().empty();
}

PadKind pad_that_runs(const GameProfile& profile){
    if (!profile.built_in_mgba){
        return profile.pad;
    }
    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    if (emulator == nullptr){
        return profile.pad;
    }
    switch (emulator->latest_frame().width){
    case MgbaCore::GB_WIDTH:
        return PadKind::GAME_BOY;
    case MgbaCore::GBA_WIDTH:
        return PadKind::GAME_BOY_ADVANCE;
    default:
        return profile.pad;
    }
}

void wait_for_the_game(
    CancellableScope& scope, GameConsole::ConsoleSystemSession& console, int64_t timeout_ms
){
    if (console.controllers() == 0){
        return;
    }
    const std::shared_ptr<ControllerDescriptor> controller = console.controller(0).descriptor();
    if (controller == nullptr || controller->interface_type != ControllerInterface::MgbaLink){
        return;
    }
    const std::string address = static_cast<const ControllerDescriptor_MgbaLink&>(*controller).address();
    const WallClock until = current_time() + std::chrono::milliseconds(timeout_ms);
    while (current_time() < until){
        scope.throw_if_cancelled();
        if (MgbaLink::link_registry().find(address) &&
            console.video().snapshot_recent_nonblocking(current_time() - std::chrono::seconds(2))
        ){
            return;
        }
        scope.wait_for(std::chrono::milliseconds(50));
    }
}




EasyStartOption::EasyStartOption(
    GameId game, GameConsole::ConsoleSystemSession& console,
    IntegerEnumDropdownCell* known_game
)
    : UiState<EasyStartOption, ConfigOption>(LockMode::LOCK_WHILE_RUNNING)
    , m_game(game)
    , m_console(console)
    , m_known_game(known_game)
    , m_only_options(setup_choices_off())
    , m_running(false)
{}
EasyStartOption::~EasyStartOption() = default;

GameFile EasyStartOption::look_at(const std::string& path) const{
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_seen_path == path){
            return m_seen;
        }
    }
    const GameFile game = read_game_file(start_of_file(path));
    std::lock_guard<Mutex> lg(m_lock);
    m_seen_path = path;
    m_seen = game;
    return game;
}

std::string EasyStartOption::file() const{
    if (m_only_options){
        std::lock_guard<Mutex> lg(m_lock);
        return m_file;
    }
    const std::shared_ptr<const VideoSourceDescriptor> video = m_console.video().descriptor();
    if (video == nullptr || video->type != VideoSourceType::MgbaBuiltIn){
        return std::string();
    }
    return static_cast<const VideoSourceDescriptor_MgbaBuiltIn&>(*video).rom_path();
}
GameFile EasyStartOption::game_file() const{
    const std::string path = file();
    return path.empty() ? GameFile() : look_at(path);
}

bool EasyStartOption::fail(const std::string& path, const std::string& text){
    global_logger_tagged().log("The game file " + path + " cannot be used: " + text, COLOR_RED);
    const std::string before = file();
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_failure = text;
        m_failure_file = before;
    }
    report_value_changed(this);
    return false;
}

void EasyStartOption::pick_known_game(const GameFile& game){
    if (m_known_game == nullptr){
        return;
    }
    size_t index = 0;
    if (!game.name.empty()){
        const std::string wanted = bare_name(game.name);
        const std::vector<const KnownGame*> games = known_games(m_game);
        for (size_t c = 0; c < games.size(); c++){
            if (bare_name(games[c]->name) == wanted){
                index = c + 1;
                break;
            }
        }
    }
    m_known_game->set_value(index);
}

void EasyStartOption::set_console(const std::string& path){
    m_console.video().choose_source(std::make_shared<const VideoSourceDescriptor_MgbaBuiltIn>(path));
    if (m_console.controllers() > 0){
        m_console.controller(0).set_device(std::make_shared<ControllerDescriptor_MgbaLink>());
    }
    m_console.logger().log("Easy start: the video is the built-in emulator with " + path + ", the controller is the emulator's.", COLOR_BLUE);
}

bool EasyStartOption::choose(const std::string& path){
    if (running()){
        return false;
    }
    const QString name = file_name(path);
    if (!has_built_in_emulator()){
        return fail(path, tr_ui("This version of the program was built without the emulator, so it cannot play Game Boy games.").toStdString());
    }
    const std::vector<uint8_t> start = start_of_file(path);
    if (start.empty()){
        return fail(path, tr_ui("%1 cannot be opened.").arg(name).toStdString());
    }
    const GameFile game = read_game_file(start);
    if (game.kind == GameFile::Kind::NOT_A_GAME){
        //  The download of a game is often a zip.
        const bool zip = start.size() > 4 && start[0] == 'P' && start[1] == 'K' && start[2] == 3 && start[3] == 4;
        return fail(path, (zip
            ? tr_ui("%1 is a zip file. Unpack it first, then choose the .gb, .gbc or .gba file that was in it.").arg(name)
            : tr_ui("%1 is not a Game Boy game. Choose a .gb, .gbc or .gba file.").arg(name)
        ).toStdString());
    }
    //  It starts here, so that what goes wrong is said here. The video takes the
    //  same one.
    const std::shared_ptr<MgbaBuiltIn> before = running_builtin_mgba();
    const std::shared_ptr<MgbaBuiltIn> emulator = builtin_mgba(path);
    if (!emulator->ok()){
        return fail(path, tr_ui("%1 does not start in the emulator: %2").arg(name, QString::fromStdString(emulator->error())).toStdString());
    }

    if (path != file()){
        pick_known_game(game);
    }
    if (!m_only_options){
        set_console(path);
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_failure.clear();
        m_failure_file.clear();
        m_does_not_start.clear();
        m_seen_path = path;
        m_seen = game;
        if (m_only_options){
            m_file = path;
            m_to_set = true;
            if (emulator != before){
                m_started = path;
            }
        }
    }
    report_value_changed(this);
    return true;
}

EasyStartOption::Status EasyStartOption::status() const{
    using Kind = Status::Kind;
    if (!has_built_in_emulator()){
        return {Kind::FAILED, tr_ui("This version of the program was built without the emulator, so it cannot play Game Boy games.").toStdString()};
    }
    const std::string path = file();
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_failure.empty() && m_failure_file == path){
            return {Kind::FAILED, m_failure};
        }
    }
    if (path.empty()){
        return {Kind::NOTHING, tr_ui(
            "Begin here: choose the file of your own game (.gb, .gbc or .gba). It then runs in the emulator that is "
            "built into this program. No console, capture card or board is needed."
        ).toStdString()};
    }
    if (!file_is_there(path)){
        return {Kind::FAILED, tr_ui("%1 is not there any more. Choose your game file again.").arg(file_name(path)).toStdString()};
    }
    const GameFile game = look_at(path);
    const QString name = game_name(game, path);
    if (!m_only_options && m_console.controllers() > 0){
        const std::shared_ptr<ControllerDescriptor> controller = m_console.controller(0).descriptor();
        if (controller == nullptr || !(*controller == ControllerDescriptor_MgbaLink())){
            return {Kind::WARNING, tr_ui(
                "%1 runs in the built-in emulator, but the controller below is not the emulator's: the game gets no "
                "buttons. Choose the game file again."
            ).arg(name).toStdString()};
        }
    }
    if (running()){
        return {Kind::READY, tr_ui("%1 runs in the built-in emulator.").arg(name).toStdString()};
    }
    if (game.tile == m_game && (m_game != GameId::GAME_BOY || game.kind != GameFile::Kind::NOT_A_GAME)){
        return {Kind::READY, tr_ui("%1 runs in the built-in emulator. Press Start.").arg(name).toStdString()};
    }
    const QString any_game = tr_ui(QString::fromStdString(game_profile(GameId::GAME_BOY).title));
    if (game.name.empty()){
        return {Kind::WARNING, tr_ui(

            "%1 runs in the built-in emulator, but it does not look like a game of this page. For a hack that is fine: "
            "press Start. For another game, use the page \"%2\"."
        ).arg(name, any_game).toStdString()};
    }
    if (game.tile == GameId::GAME_BOY){
        return {Kind::WARNING, tr_ui(
            "%1 runs in the built-in emulator, but it is not a game of this page: the page \"%2\" is for it. You "
            "can press Start all the same."
        ).arg(name, any_game).toStdString()};
    }
    return {Kind::WARNING, tr_ui(
        "%1 runs in the built-in emulator. The page \"%2\" is made for this game. You can press Start here all the same."
    ).arg(
        name,
        game.tile == GameId::OTHER_GAMES
            ? tr_ui("Pok\xc3\xa9mon FireRed and LeafGreen")
            : tr_ui(QString::fromStdString(game_profile(game.tile).title))
    ).toStdString()};
}

std::shared_ptr<MgbaBuiltIn> EasyStartOption::emulator(bool& started){
    started = false;
    const std::string path = file();
    if (path.empty()){
        return nullptr;
    }
    const std::shared_ptr<MgbaBuiltIn> running = running_builtin_mgba();
    if (running != nullptr){
        if (running->rom_path() != path){
            return nullptr;
        }
        std::lock_guard<Mutex> lg(m_lock);
        started = m_started == path;
        m_started.clear();
        return running;
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_started.clear();
        if (m_does_not_start == path){
            return nullptr;
        }
    }
    if (!file_is_there(path)){
        return nullptr;
    }
    std::shared_ptr<MgbaBuiltIn> emulator = builtin_mgba(path);
    if (emulator->ok()){
        started = true;
        return emulator;
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_does_not_start = path;
    }
    fail(path, tr_ui("%1 does not start in the emulator: %2").arg(file_name(path), QString::fromStdString(emulator->error())).toStdString());
    return nullptr;
}

std::string EasyStartOption::check_validity() const{
    if (m_only_options){
        return std::string();
    }
    if (!file().empty()){
        const Status now = status();
        return now.kind == Status::Kind::FAILED ? now.text : std::string();
    }
    //  Another way to play it (an mGBA of its own, a console with a board) has a
    //  video and a controller that somebody chose.
    const std::shared_ptr<const VideoSourceDescriptor> video = m_console.video().descriptor();
    const bool no_board = m_console.controllers() > 0 &&
        m_console.controller(0).why_no_controller().rfind("No board is chosen", 0) == 0;
    if (video == nullptr || video->type == VideoSourceType::None || no_board){
        return tr_ui("Choose your game file first: the button at the top of this page.").toStdString();
    }
    return std::string();
}

JsonValue EasyStartOption::to_json() const{
    JsonObject json;
    json["File"] = file();
    std::lock_guard<Mutex> lg(m_lock);
    json["ToSet"] = m_only_options && m_to_set;
    return JsonValue(std::move(json));
}
void EasyStartOption::load_json(const JsonValue& json){
    const JsonObject* object = json.to_object();
    if (object == nullptr){
        return;
    }
    std::string path;
    bool to_set = false;
    object->read_string(path, "File");
    object->read_boolean(to_set, "ToSet");
    if (m_only_options){
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_file = path;
            m_to_set = to_set;
        }
        report_value_changed(this);
        return;
    }
    //  Chosen next to the list of programs, without this console.
    if (to_set && !path.empty()){
        set_console(path);
        report_value_changed(this);
    }
}

void EasyStartOption::report_program_state(bool program_is_running){
    m_running.store(program_is_running, std::memory_order_relaxed);
    ConfigOption::report_program_state(program_is_running);
}




namespace{

EasyStartOption* find_easy_start(ConfigOption& options){
    if (EasyStartOption* found = dynamic_cast<EasyStartOption*>(&options)){
        return found;
    }
    if (const BatchOption* batch = dynamic_cast<const BatchOption*>(&options)){
        for (ConfigOption* option : batch->options()){
            if (EasyStartOption* found = find_easy_start(*option)){
                return found;
            }
        }
    }
    return nullptr;
}

//  The emulator while a page shows its picture. One that was started for that
//  picture, and that no program has taken since, ends with it.
class ShownGame{
public:
    ShownGame(std::shared_ptr<MgbaBuiltIn> emulator, bool started)
        : m_emulator(std::move(emulator))
        , m_started(started)
        , m_since(current_time())
        , m_since_frame(m_emulator->latest_frame().number)
    {}
    ~ShownGame(){
        const std::shared_ptr<MgbaBuiltIn> running = running_builtin_mgba();
        //  (Three: this one, the one just asked for, and the one that keeps it
        //  running. A program that has it as its video is a fourth.)
        if (m_started && running == m_emulator && m_emulator.use_count() <= 3){
            stop_builtin_mgba();
        }
    }
    ShownGame(const ShownGame&) = delete;
    ShownGame& operator=(const ShownGame&) = delete;

    bool shows(const std::shared_ptr<MgbaBuiltIn>& emulator) const{
        return m_emulator == emulator;
    }
    QImage picture(double& fps, int width, QSize& full){
        fps = m_fps;
        full = QSize(1920, 1080);
        const WallClock now = current_time();
        const MgbaBuiltIn::Frame frame = m_emulator->latest_frame();
        const double seconds = std::chrono::duration<double>(now - m_since).count();
        if (seconds >= 1.0){
            m_fps = (double)(frame.number - m_since_frame) / seconds;
            m_since = now;
            m_since_frame = frame.number;
        }
        if (!frame.pixels || frame.pixels->empty() || frame.number == m_shown){
            return QImage();
        }
        m_shown = frame.number;
        //  Composed as the video has it, but no larger than it is drawn.
        const int wide = std::clamp(width, 320, 1920);
        const int high = wide * 9 / 16;
        QImage canvas(wide, high, QImage::Format_ARGB32);
        canvas.fill(Qt::black);
        const MgbaComposeGeometry place = mgba_compose_geometry(frame.width, frame.height);
        const int left = (int)place.box_x * wide / (int)place.canvas_width;
        const int top = (int)place.box_y * high / (int)place.canvas_height;
        const int box_width = (int)place.box_width * wide / (int)place.canvas_width;
        const int box_height = (int)place.box_height * high / (int)place.canvas_height;
        for (int y = 0; y < box_height && top + y < high; y++){
            const size_t from = (size_t)y * frame.height / (size_t)box_height * frame.width;
            QRgb* line = reinterpret_cast<QRgb*>(canvas.scanLine(top + y));
            for (int x = 0; x < box_width && left + x < wide; x++){
                line[left + x] = (*frame.pixels)[from + (size_t)x * frame.width / (size_t)box_width];
            }
        }
        return canvas;
    }

private:
    const std::shared_ptr<MgbaBuiltIn> m_emulator;
    const bool m_started;
    WallClock m_since;
    uint64_t m_since_frame = 0;
    uint64_t m_shown = 0;
    double m_fps = 0;
};

}   //  namespace

std::function<QImage(double& fps, int width, QSize& full)> easy_start_picture(ConfigOption& options){
    EasyStartOption* option = find_easy_start(options);
    if (option == nullptr){
        return nullptr;
    }
    bool started = false;
    std::shared_ptr<MgbaBuiltIn> emulator = option->emulator(started);
    if (emulator == nullptr){
        return nullptr;
    }
    //  Asked for again while it is shown: the same one (it knows whether the
    //  emulator was started for it). On the main thread only.
    static std::weak_ptr<ShownGame> shown;
    std::shared_ptr<ShownGame> game = shown.lock();
    if (game == nullptr || !game->shows(emulator)){
        game = std::make_shared<ShownGame>(std::move(emulator), started);
        shown = game;
    }
    return [game](double& fps, int width, QSize& full){
        return game->picture(fps, width, full);
    };
}



}
}
}
