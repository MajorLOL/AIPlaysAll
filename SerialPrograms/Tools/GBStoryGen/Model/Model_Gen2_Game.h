/*  Game Boy Story Generator: the model of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written after pret/pokegold and pret/pokecrystal. What the game keeps in its
 *  memory, the model keeps there too, at the addresses of the symbol file; what
 *  it needs besides is in Kept. Its parts:
 *      _Game.cpp       buttons, frames, memory, keeping a state, trying out
 *      _Screen.cpp     boxes, texts, menus, letters
 *      _World.cpp      people and steps
 *      _Map.cpp        maps, warps, what happens on a step
 *      _Script.cpp     the scripts of the maps
 *      _Specials.cpp   what the scripts call that is machine code
 *      _Team.cpp       Pokemon, items, evolutions, catching
 *      _Menus.cpp      START menu, bag, team, shops, field moves
 *      _Start.cpp      title screen, new game, saving
 *      _Battle.cpp     battles
 *      _Moves.cpp      what the moves do in them
 *
 */

#ifndef GBStoryGen_Model_Gen2_Game_H
#define GBStoryGen_Model_Gen2_Game_H

#include <stdint.h>
#include <array>
#include <functional>
#include <iosfwd>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "Model.h"
#include "Model_Gen2_Data.h"
#include "Model_Gen2_Task.h"

namespace GBStoryGen{
namespace Gen2{


//  Names of the symbol file that the model uses. (0 where a game has none.)
#define GEN2_ADDRESSES(X) \
    X(hLastTalked) X(hWY) X(hMapEntryMethod) X(hInMenu) X(hHours) X(hMinutes) X(hSeconds) X(hMenuReturn) \
    X(wTilemap) X(wScriptVar) X(wScriptRunning) X(wScriptMode) X(wMapStatus) X(wMapEventStatus) \
    X(wPlayerStepFlags) X(wPlayerStepDirection) X(wPlayerNextMovement) X(wPlayerTurningDirection) X(wPlayerState) \
    X(wPlayerTileCollision) X(wTilePermissions) X(wObjectStructs) X(wMapObjects) X(wObjectMasks) \
    X(wObjectFollow_Leader) X(wObjectFollow_Follower) X(wFollowMovementQueue) X(wFollowerMovementQueueLength) \
    X(wVariableSprites) X(wWildEncounterCooldown) X(wEnabledPlayerEvents) X(wPoisonStepCount) X(wStepCount) \
    X(wRepelEffect) X(wBikeStep) X(wBikeFlags) X(wStatusFlags) X(wStatusFlags2) X(wCurMapSceneScriptPointer) \
    X(wCurMapSceneScriptCount) X(wMapTimeOfDay) X(wDigWarpNumber) X(wDigMapGroup) X(wDigMapNumber) \
    X(wNextWarp) X(wNextMapGroup) X(wNextMapNumber) X(wPrevWarp) X(wPrevMapGroup) X(wPrevMapNumber) \
    X(wBackupWarpNumber) X(wBackupMapGroup) X(wBackupMapNumber) X(wLastSpawnMapGroup) X(wLastSpawnMapNumber) \
    X(wDefaultSpawnpoint) X(wSpawnAfterChampion) X(wVisitedSpawns) \
    X(wWarpNumber) X(wMapGroup) X(wMapNumber) X(wXCoord) X(wYCoord) X(wMapWidth) X(wMapHeight) X(wMapBorderBlock) \
    X(wMapTileset) X(wEnvironment) X(wTilesetCollisionBank) X(wTilesetCollisionAddress) X(wOverworldMapBlocks) \
    X(wSeenTrainerDistance) X(wSeenTrainerDirection) X(wTempTrainer) \
    X(wRoamMon1) X(wCurFruit) X(wCurItem) X(wCurPartyMon) X(wCurPartySpecies) X(wCurPartyLevel) X(wTempWildMonSpecies) \
    X(wStringBuffer1) X(wStringBuffer2) X(wStringBuffer3) X(wStringBuffer4) X(wStringBuffer5) \
    X(wPlayerID) X(wPlayerName) X(wRivalName) X(wMomsName) X(wRedsName) X(wPlayerGender) X(wMoney) X(wMomsMoney) \
    X(wMomSavingMoney) X(wCoins) X(wNumItems) X(wNumKeyItems) X(wNumBalls) X(wTMsHMs) X(wNumPCItems) \
    X(wJohtoBadges) X(wKantoBadges) X(wPokedexCaught) X(wPokedexSeen) X(wEventFlags) X(wOptions) X(wPokegearFlags) \
    X(wHallOfFameCount) X(wPhoneList) X(wSpecialPhoneCallID) X(wCurCaller) X(wBattleResult) X(wBattleMode) X(wBattleType) \
    X(wPartyCount) X(wPartySpecies) X(wPartyMons) X(wPartyMonOTs) X(wPartyMonNicknames) X(wCurBattleMon) \
    X(wBattleMon) X(wBattleMonNickname) X(wEnemyMon) X(wEnemyMonNickname) X(wOtherTrainerClass) X(wOtherTrainerID) \
    X(wOTPartyCount) X(wOTPartySpecies) X(wOTPartyMons) X(wCurOTMon) X(wPlayerStatLevels) X(wEnemyStatLevels) \
    X(wPlayerSubStatus1) X(wPlayerSubStatus2) X(wPlayerSubStatus3) X(wPlayerSubStatus4) X(wPlayerSubStatus5) \
    X(wEnemySubStatus1) X(wEnemySubStatus2) X(wEnemySubStatus3) X(wEnemySubStatus4) X(wEnemySubStatus5) \
    X(wPlayerScreens) X(wEnemyScreens) X(wPlayerDisableCount) X(wEnemyDisableCount) X(wBattleWeather) \
    X(wPlayerRolloutCount) X(wEnemyRolloutCount) X(wPlayerFuryCutterCount) X(wEnemyFuryCutterCount) \
    X(wTimeOfDay) X(wCurDay) X(wStartDay) X(wStartHour) X(wStartMinute) X(wStartSecond) X(wDST) X(wCurBox) \
    X(wCurPocket) X(wCmdQueue) X(wWhichRegisteredItem) X(wRegisteredItem) X(wStateFlags) X(wParkBallsRemaining) \
    X(w2DMenuCursorInitY) X(w2DMenuCursorInitX) X(w2DMenuNumRows) X(w2DMenuNumCols) X(w2DMenuFlags1) X(w2DMenuFlags2) \
    X(w2DMenuCursorOffsets) X(wMenuJoypadFilter) X(wMenuCursorY) X(wMenuCursorX) X(wMenuScrollPosition) \
    X(wScrollingMenuListSize) X(wMenuData_ScrollingMenuItemFormat) X(wMenuData_ItemsPointerAddr) X(wMenuBorderTopCoord) \
    X(wTMHMPocketCursor) X(wTMHMPocketScrollPosition) X(wItemQuantity) X(wItemQuantityChange) X(wCurMartCount) \
    X(wNamingScreenMaxNameLength) X(wNamingScreenCurNameLength) X(wNamingScreenCursorObjectPointer) \
    X(wNamingScreenLetterCase) X(wTownMapPlayerIconLandmark) X(wJumptableIndex) X(wPokegearCard) X(wRadioTuningKnob) \
    X(wCurElevatorCount) X(wDailyFlags1) X(wDailyFlags2) X(wDailyResetTimer) X(wGameTimeHours) X(wGameTimeMinutes) X(wGameTimeSeconds) \
    X(wUndergroundSwitchPositions) X(wFarfetchdPosition) X(wMooMooBerries) X(wKurtApricornQuantity) \
    X(wLuckyNumberShowFlag) X(wMapRadio) \
    X(sBoxCount) X(sBoxSpecies) X(sBoxMons) X(sOptions) X(sGameData) X(sCheckValue1) X(sCheckValue2) \
    X(wGameData) X(wGameDataEnd) X(wOptionsEnd)

struct Addresses{
#define GEN2_ONE(name) uint16_t name = 0;
    GEN2_ADDRESSES(GEN2_ONE)
#undef GEN2_ONE
};

//  Fields of a person on the map (constants/map_object_constants.asm).
namespace Body{
enum Field{
    SPRITE = 0, INDEX = 1, MOVEMENT = 3, FLAGS1 = 4, FLAGS2 = 5, PALETTE = 6, WALKING = 7, DIRECTION = 8,
    STEP_TYPE = 9, DURATION = 10, ACTION = 11, TILE = 14, LAST_TILE = 15, X = 16, Y = 17, LAST_X = 18, LAST_Y = 19,
    INIT_X = 20, INIT_Y = 21, RADIUS = 22, MOVE_INDEX = 27, STEP_INDEX = 28, TURN_TO = 29, RANGE = 32, LENGTH = 40,
};
enum Flag1{ INVISIBLE = 1, WONT_DELETE = 2, FIXED_FACING = 4, SLIDING = 8, NOCLIP_TILES = 16, MOVE_ANYWHERE = 32, NOCLIP_OBJECTS = 64, EMOTE = 128 };
enum Flag2{ BOULDER_MOVING = 4, FROZEN = 32, OFF_SCREEN = 64 };
enum Palette{ SWIMMING = 32, STRENGTH_BOULDER = 64, BIG = 128 };
}
//  Of the list of a map's people.
namespace Listed{
enum Field{ BODY = 0, SPRITE = 1, Y = 2, X = 3, MOVEMENT = 4, RADIUS = 5, HOUR1 = 6, HOUR2 = 7, TYPE = 8, SIGHT = 9, SCRIPT = 10, FLAG = 12, LENGTH = 16 };
}
//  Of a Pokemon of the team (constants/pokemon_data_constants.asm).
namespace Mon{
enum Field{
    SPECIES = 0, ITEM = 1, MOVES = 2, ID = 6, EXP = 8, STAT_EXP = 11, DVS = 21, PP = 23, HAPPINESS = 27, POKERUS = 28,
    LEVEL = 31, STATUS = 32, HP = 34, MAX_HP = 36, STATS = 38, LENGTH = 48, BOX_LENGTH = 32,
};
}

enum Button : uint8_t{ A = 1, B = 2, SELECT = 4, START = 8, PAD_RIGHT = 16, PAD_LEFT = 32, PAD_UP = 64, PAD_DOWN = 128 };

//  What the model keeps besides the game's own memory. Plain numbers only: it
//  is kept and brought back as it lies there.
struct Kept{
    uint64_t frames = 0;
    uint64_t clock = 0;             //  The cartridge's own clock: seconds
    uint32_t clock_frames = 0;
    uint64_t random = 1;
    int32_t on_map = 0;             //  0: the title screen
    int32_t resume = 0;             //  A saved game goes on
    int32_t down = 0;               //  The buttons when the game looked last
    int32_t pressed = 0;
    int32_t repeat = 0;             //  Frames until a held button counts again
    int32_t map = -1;
    int32_t queue_line[4] = {};     //  Tables of the stones that can fall
    int32_t mem_script = -1;        //  Runs once the map is there
    int32_t facing_wait = 0;
    int32_t enemy_seed = 0;
};

using Cells = std::array<int16_t, 360>;     //  -1: the map shows

struct Cursor{
    int x = 0;
    int y = 0;
    int rows = 1;
    int cols = 1;
    int down = 2;
    int across = 0;
    int flags = 0;                  //  w2DMenuFlags1
    int filter = A | B;
    int row = 1;
    int col = 1;
};
const int MENU_WRAP = 0x20;
const int MENU_WRAP_ACROSS = 0x10;
const int MENU_EXIT_UP = 0x04;
const int MENU_EXIT_DOWN = 0x08;
const int MENU_LEFT_RIGHT = 0x03;

struct Fighter;
struct Fight;
struct State;

class Game : public Model{
public:
    Game(std::shared_ptr<const Data> data, uint32_t seed);
    ~Game();

    //  Commands, specials and machine code in the scripts that the model does
    //  not know, a line each.
    static std::vector<std::string> unknown(const Data& data);
    //  Group and number in one, as the program numbers the maps; -1: unknown.
    int map_number(const std::string& name) const;
    //  Which of its scenes a map is in; -1: it has none.
    int scene_at(const std::string& map) const;
    //  An event or a flag of the engine by its name; -1: no such name.
    int event_at(const std::string& name) const;
    //  So much later at once.
    void turn_clock(int minutes);
    //  The map as it can be walked now, in letters, for who looks for a fault.
    std::string plan() const;
    //  Said with trace() when a script met one of them.
    void note(const std::string& text);

//
//  Model, StoryConsole, GameBus (_Game.cpp)
//
public:
    virtual std::string describe() override;
    virtual void trace(std::ostream* stream) override{ m_trace = stream; }
    virtual std::string keep() const override;
    virtual bool go_on_from(const std::string& state) override;
    virtual bool set_event(const std::string& name, bool on) override;
    virtual bool set_badge(int number, bool on) override;
    virtual bool give_item(const std::string& name, int count) override;
    virtual bool give_pokemon(const std::string& species, int level) override;
    virtual void give_money(int amount) override;
    virtual bool put_player(const std::string& map, int x, int y) override;
    virtual void heal_team() override;

    virtual void reset() override;
    virtual uint64_t frames() const override{ return m_kept.frames; }

    virtual const PokemonAutomation::AIPlaysAll::ClaudePlays::PadLayout& layout() const override;
    virtual void hold(const PokemonAutomation::AIPlaysAll::ClaudePlays::PadInput& input, std::chrono::milliseconds duration) override;
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override;
    virtual void wait(std::chrono::milliseconds duration) override;
    virtual bool screen(const std::function<void(const PokemonAutomation::ImageViewRGB32&)>& use) override;
    virtual std::string read_text(const PokemonAutomation::ImageViewRGB32& picture) override;
    virtual void settle() override{}
    virtual bool stand_still() override{ return true; }
    virtual PokemonAutomation::AIPlaysAll::ClaudePlays::GameBus* bus() override{ return this; }

    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override;
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override;

private:
    struct Input{ uint8_t keys = 0; uint32_t count = 0; std::string change; };
    void run(uint8_t keys, int64_t frames);
    void run_frame(uint8_t keys);
    void remember();
    void change(const std::string& what);
    bool apply(const std::string& what);
    void start_again();
    Task<void> base();

//
//  Memory and small things (_Game.cpp)
//
private:
    int get(int address) const{ return m_ram[(size_t)(address & 0xffff)]; }
    void set(int address, int64_t value){ m_ram[(size_t)(address & 0xffff)] = (uint8_t)(value & 0xff); }
    int get16(int address) const{ return get(address) | get(address + 1) << 8; }
    void set16(int address, int value){ set(address, value); set(address + 1, value >> 8); }
    //  The high byte first, as the numbers of a Pokemon and money are.
    int big(int address, int bytes) const;
    void set_big(int address, int bytes, int64_t value);
    int sram(int address) const{ return m_sram[(size_t)((address - 0xa000) & 0x1fff)]; }
    void set_sram(int address, int64_t value){ m_sram[(size_t)((address - 0xa000) & 0x1fff)] = (uint8_t)(value & 0xff); }
    int number(const char* constant) const;     //  Of a constant, kept
    std::string word(int address, int most = 24) const;
    void set_word(int address, const std::string& text, int length);
    std::string player_name() const{ return word(m_at.wPlayerName, 8); }
    int random(int below);
    bool chance(int of_256){ return random(256) < of_256; }
    bool event(int flag) const;
    void set_event(int flag, bool on);
    bool engine_flag(int flag) const;
    void set_engine_flag(int flag, bool on);
    bool badge(const char* name) const;
    void tell(const std::string& text);
    void update_time();
    int time_of_day() const{ return get(m_at.wTimeOfDay); }
    const Asm& text() const{ return m_data->text(); }
    const Map& map() const{ return m_data->maps[(size_t)m_kept.map]; }
    bool crystal() const{ return m_data->crystal(); }

    //  Buttons as the game reads them.
    void poll();
    void poll_repeating();
    bool pressed(int buttons) const{ return (m_kept.pressed & buttons) != 0; }

//
//  The screen (_Screen.cpp)
//
private:
    void compose();
    void put(int x, int y, int tile);
    void clear_area(int x, int y, int width, int height, int tile = 0x7f);
    void clear_screen(){ clear_area(0, 0, 20, 18); }
    void box(int left, int top, int right, int bottom);
    int write(int x, int y, const std::string& text);
    void write_number(int x, int y, int64_t value, int digits, bool zeros = false);
    void window_on(){ set(m_at.hWY, 0); }
    void window_off(){ set(m_at.hWY, 0x90); }
    void open_text();
    void close_text();
    void text_box(){ box(0, 12, 19, 17); }

    //  A text of the game's files, by its line; or of the model itself, with
    //  \n for the second line, \v for one more, \f for a new box, and \r at the
    //  end where the arrow waits.
    std::string words_of(int line, int depth = 0) const;
    std::string words_of(const std::string& label) const;
    std::string filled(const std::string& text) const;
    Task<void> print(std::string words, bool new_box = true);
    Task<void> print_label(std::string label);
    Task<void> say(std::string words);                      //  In a box of its own, waits at the end
    Task<void> letters(std::string words);
    Task<void> wait_button(bool arrow);

    void place_cursor(const Cursor& cursor, int tile);
    void set_cursor(const Cursor& cursor);
    Task<int> choose(Cursor& cursor);                       //  The button that ended it; 0: over the edge
    //  Entries below each other in a box. 1...; 0: B.
    Task<int> column(int left, int top, int right, int bottom, std::vector<std::string> entries, int first = 1, bool back = true, bool wrap = false, int step = 2);
    //  The same in a box that is there: the place of its cursor.
    Task<int> column_in(int x, int y, std::vector<std::string> entries, int first = 1, bool back = true, bool wrap = false, int step = 2);
    Task<bool> yes_no(int left = 14, int top = 7);
    Task<bool> ask(std::string words);                      //  print() and yes_no()
    struct List{
        int x = 1;                  //  Of the cursor
        int y = 4;
        int rows = 4;
        int count = 0;
        int format = 1;
        int pointer = 0;
        std::function<void(int entry, int x, int y)> draw;
        std::function<void(int entry)> under;
        std::function<bool()> left_right;
        int filter = A | B;
        int right = 19;             //  Where the box ends
        int offset = 0;
        int row = 1;
        bool machines = false;
    };
    Task<int> scroll(List& list, int& button);              //  The entry; count: CANCEL; -1: B
    Task<int> quantity(int left, int top, int most, int price, int box_right = 19);     //  0: B
    Task<std::string> naming_screen(std::string question, int most);

//
//  The world: people and steps (_World.cpp)
//
private:
    uint8_t& body(int number, int field){ return m_ram[(size_t)(m_at.wObjectStructs + number * Body::LENGTH + field)]; }
    int body(int number, int field) const{ return get(m_at.wObjectStructs + number * Body::LENGTH + field); }
    uint8_t& listed(int number, int field){ return m_ram[(size_t)(m_at.wMapObjects + number * Listed::LENGTH + field)]; }
    int listed(int number, int field) const{ return get(m_at.wMapObjects + number * Listed::LENGTH + field); }
    int body_of(int object) const;                          //  -1: not there
    int facing() const{ return body(0, Body::DIRECTION) >> 2 & 3; }
    void face(int number, int way){ body(number, Body::DIRECTION) = (uint8_t)(way << 2); }
    int player_x() const{ return body(0, Body::X) - 4; }
    int player_y() const{ return body(0, Body::Y) - 4; }

    int block_place(int x, int y) const;                    //  Of a place counted from the map's corner
    int collision(int x, int y) const;                      //  0xff where nothing is
    int permission(int tile) const;                         //  0 land, 1 water, 15 wall
    int facing_tile() const;                                //  In front of the player
    int wall_mask(int tile) const;                          //  Which ways a tile is closed: 1 << way
    bool may_leave(int way) const;                          //  The player, past walls between two places

    bool events_on() const{ return get(m_at.wMapEventStatus) == 0; }
    void check_player_state();
    void overworld_step();                                  //  People and player, one round
    Task<void> pass(int rounds);
    int player_movement();                                  //  PLAYERMOVEMENT_
    void do_player_step(int kind, int way);
    void stop_player();

    int movement_data(int movement, int column) const;
    void step_body(int number);
    void from_movement(int number);
    void run_step(int number);
    bool do_code(int number, int code, const std::vector<uint8_t>* codes);  //  True: the next one at once
    void start_step(int number, int speed_way);
    void next_tile(int number);
    void finish_tile(int number);
    void last_tile(int number);
    void end_walk(int number);
    void sleep(int number, int rounds);
    void delete_body(int number);
    bool can_move(int number) const;
    int body_at(int x, int y, int except) const;            //  -1: nobody. With the 4 added
    void reset_step(int number);
    void add_body(int object);
    void place_body(int number, int object);
    void show_objects();
    void enter_range();
    void load_masks();
    bool hour_shows(int from, int to) const;
    void freeze_all(bool on);
    void freeze(int number, bool on);
    void follow(int leader, int follower);
    void stop_follow();
    void reset_object(int number);

    std::vector<uint8_t> movement_codes(int line) const;
    std::vector<uint8_t> m_moves;                           //  Of the script that moves somebody
    std::vector<uint8_t> m_moves_made;                      //  wMovementBuffer

//
//  The world: maps, what happens on a step (_Map.cpp)
//
private:
    Task<void> overworld();
    int tile_events();                                      //  A script's line; -1: nothing
    int player_input();
    int press_a();
    int tile_script(int tile);
    int check_trainers();
    int load_trainer(int object);
    int count_step();
    int wild_encounter();
    bool meet_wild();
    bool can_meet() const;
    void poison_step(bool& fainted);
    int script(const char* label) const;                    //  Its line

    void write_blocks();
    void change_block(int x, int y, int block);
    void load_map_data(bool skip_objects);
    int scene_of(int map_index) const;                      //  -1: it has none
    void set_scene(int map_index, int scene);
    Task<void> callback(int type);
    Task<void> enter_map();
    void enter_warp();
    void warp_place();
    void enter_connection();
    void enter_spawn();
    void spawn_player();
    void refresh_player();
    void check_player_sprite();
    int warp_here() const;                                  //  1...; 0: none
    bool use_warp(int warp);
    void move_roamers(bool jump);
    int spawn_of(int group, int number) const;
    bool outdoors(int environment) const;
    bool indoors(int environment) const;
    int handle_queue();                                     //  A script's line; -1: nothing
    Task<void> fade(int frames);

//
//  Scripts (_Script.cpp)
//
private:
    Task<void> run_script(int line);
    Task<void> run_label(std::string label);
    //  A command that takes no time. "next": where it goes on.
    enum class Simple{ DONE, NOT_ONE, JUMP, CALL };
    Simple simple_command(int line, const std::string_view& word, const std::vector<std::string>& arguments, int& next);
    static const std::set<std::string_view>& slow_commands();
    static const std::set<std::string_view>& simple_commands();
    Task<void> apply_movement(int object, std::vector<uint8_t> moves);
    int object_number(const std::string& name) const;       //  "PLAYER", "LAST_TALKED": as in the script
    int way_to(int from, int to) const;                     //  From one body to the other; -1
    void turn(int object, int way);
    void appear(int object, bool there);
    int variable(const std::string& name, int* place = nullptr);
    void set_buffer(int number, const std::string& words);
    Task<bool> floor_menu(int line);
    Task<void> shop(int kind, int mart);
    Task<void> give_pokemon_script(int species, int level, int item, std::string name);
    bool receive_item(int item, int count);
    void name_item(int item);
    int compare(int64_t have, int64_t want) const;
    int phone_entry(int contact) const;                     //  Its address in the list; 0
    int item_of(const std::string& name) const;
    int64_t value(const std::string& expression) const{ return text().value(expression); }

    struct MenuShape{
        int left = 0; int top = 0; int right = 19; int bottom = 17;
        std::vector<std::string> entries;
        int flags = 0;
        int rows = 0; int cols = 0; int spacing = 0;
        int first = 1;
    };
    MenuShape menu_shape(int line) const;
    Task<int> script_menu(MenuShape shape);
    MenuShape m_menu;                                       //  "loadmenu"
    std::vector<Cells> m_windows;
    int m_phone_script = -1;
    int m_repeat_text = -1;
    bool m_warp_check = false;                              //  The place under the player counts once more
    bool m_scripted_battle = false;
    bool m_trainer_battle = false;
    int m_win_text = -1;
    int m_loss_text = -1;

//
//  Machine code (_Specials.cpp)
//
private:
    using Special = Task<void> (Game::*)();
    static const std::unordered_map<std::string, Special>& specials();
    static const std::unordered_map<std::string, Special>& routines();
    static bool harmless(const std::string& special);
    Task<bool> run_special(std::string name);
    Task<bool> run_routine(std::string name);

#define GEN2_SPECIALS(X) \
    X(HealParty) X(HealMachineAnim) X(BillsGrandfather) X(OlderHaircutBrother) X(YoungerHaircutBrother) X(DaisysGrooming) \
    X(GetFirstPokemonHappiness) X(CheckFirstMonIsEgg) X(WarpToSpawnPoint) X(MapRadio) X(FindPartyMonThatSpecies) \
    X(FindPartyMonThatSpeciesYourTrainerID) X(FindPartyMonAboveLevel) X(FindPartyMonAtLeastThatHappy) X(BeastsCheck) X(MonCheck) \
    X(PokemonCenterPC) X(PlayersHousePC) X(ProfOaksPCBoot) X(NameRater) X(MoveDeletion) X(MagnetTrain) X(NameRival) X(InitRoamMons) \
    X(SnorlaxAwake) X(SurfStartStep) X(GiveShuckle) X(ReturnShuckie) X(BankOfMom) X(CelebiShrineEvent) X(GiveDratini) X(GiveOddEgg) \
    X(PlaceMoneyTopRight) X(SelectApricornForKurt) X(HallOfFame) X(Credits) X(SetDayOfWeek) X(InitialSetDSTFlag) X(InitialClearDSTFlag)
#define GEN2_ONE(name) Task<void> special_##name();
    GEN2_SPECIALS(GEN2_ONE)
#undef GEN2_ONE
    Task<void> special_Fade();
    Task<void> special_NothingToday();
    Task<void> special_LookAtScreen();
#define GEN2_ROUTINES(X) \
    X(Nothing) X(ShortWait) X(StartMenu) X(SelectMenu) X(EnableWildEncounters) X(OverworldHatchEgg) X(TrainerWalkToPlayer) X(ItemBall) \
    X(SetMemEvent) X(GetPartyNickname) X(CutDownTree) X(DisappearWhirlpool) X(CheckCutMap) X(BlindingFlash) X(CheckContinueWaterfall) \
    X(SetStrengthFlag) X(TryStrength) X(HasRockSmash) X(CheckFacingUp) X(GetCurTreeFruit) X(TryResetFruitTrees) X(CheckFruitTree) \
    X(PickedFruitTree) X(TreeMonEncounter) X(RockMonEncounter) X(SweetScentEncounter) X(GetWhiteoutSpawn) X(HalveMoney) X(CheckWhitedOut) \
    X(RingTwice) X(HangUp) X(LoadElmScript) X(LoadBillScript) X(CheckCanUseSquirtbottle)
#define GEN2_ONE(name) Task<void> routine_##name();
    GEN2_ROUTINES(GEN2_ONE)
#undef GEN2_ONE
    Task<void> groom(std::string table);
    bool owns(int kind) const;
    void switch_off();
    void put_block_in_front(int block);
    bool pick_tree_mon(const std::vector<TreeMon>& mons);

//
//  Pokemon and items (_Team.cpp)
//
private:
    int mon(int member) const{ return m_at.wPartyMons + member * Mon::LENGTH; }
    int team_size() const{ return get(m_at.wPartyCount); }
    int species_of(int member) const{ return get(m_at.wPartySpecies + member); }    //  0xfd: an egg
    bool is_egg(int member) const{ return species_of(member) == 0xfd; }
    int hp_of(int member) const{ return big(mon(member) + Mon::HP, 2); }
    std::string nickname(int member) const{ return word(m_at.wPartyMonNicknames + 11 * member, 11); }
    int nickname_place(int member) const{ return m_at.wPartyMonNicknames + 11 * member; }
    bool able(int member) const{ return !is_egg(member) && hp_of(member) > 0; }
    int able_members() const;
    int experience_for(int species, int level) const;
    int level_for(int species, int experience) const;
    //  HP, attack, defense, speed, special attack, special defense.
    int stat(int species, int which, int dvs, int stat_exp, int level) const;
    void write_stats(int place, bool keep_damage);
    void make_mon(int place, int species, int level, int dvs, int item);
    void level_moves(int place, int species, int level);
    int add_to_team(int species, int level, int item, const std::string& name, int dvs = -1);     //  -1: no room
    bool send_to_box(int place, const std::string& name);
    void remove_member(int member);
    int full_pp(int place, int slot) const;
    void restore(int member);
    void restore_all();
    void see(int species, bool caught);
    bool caught(int species) const;
    int item_count(int item) const;
    int pocket_of(int item) const;                          //  Address of its list
    bool add_item(int item, int count);
    bool take_item(int item, int count);
    int machine_move(int item) const;                       //  0: none
    bool can_learn(int species, int move) const;
    bool is_hm_move(int move) const;
    int money() const{ return big(m_at.wMoney, 3); }
    void set_money(int amount){ set_big(m_at.wMoney, 3, amount < 0 ? 0 : amount > 999999 ? 999999 : amount); }
    void add_happiness(int member, int change);
    const Species& species(int number) const{ return m_data->species[(size_t)number]; }
    const Move& move(int number) const{ return m_data->moves[(size_t)number]; }
    std::string item_name(int item) const{ return m_data->items[(size_t)item].name; }
    int gender_of(int species, int dvs) const;              //  0 male, 1 female, 2 none

    Task<bool> learn_move(int member, int move);            //  Asks which to forget
    Task<void> learn_by_level(int member, int species, int level);
    Task<bool> evolve(int member, int item);                //  By level (item 0) or a stone
    int evolution_of(int member, int item, bool trade) const;
    Task<void> hatch();
    Task<bool> wants_a_name(std::string name);
    Task<void> name_new(int place, std::string name);

//
//  Menus (_Menus.cpp)
//
private:
    Task<void> start_menu();
    Task<int> team_menu(std::string question, std::vector<std::string> beside = {}, bool back = true, int first = 0);     //  -1: B
    void draw_team(const std::vector<std::string>& beside);
    Task<int> member_menu(int member);                      //  1: back to the map
    Task<int> bag(bool in_battle);                          //  1: back to the map. In battle: an item, 0, -1 for one that did its work
    Task<int> pocket_list(int& pocket, int& button);        //  An item, 0
    Task<void> hold_item(int member, int item);
    Task<void> say_label(std::string label);                //  Waits for a button at the end
    Task<int> use_item(int item);                           //  0: nothing, 1: used, 2: back to the map
    Task<int> heal_with(int item, bool in_battle);          //  0: no effect, 1: used, -1: B
    Task<int> teach(int item);
    Task<void> toss(int item);
    Task<void> stats_screen(int member);
    Task<int> fly_map();                                    //  A spawn; -1
    Task<void> pokegear();
    Task<void> options();
    Task<bool> save_menu();
    Task<void> trainer_card();
    Task<void> pokedex();
    Task<int> field_move(int member, int move);             //  2: back to the map
    int field_move_member(const char* move) const;          //  -1: nobody knows it
    int replaced_block(const char* table) const;            //  What the block in front becomes; -1
    bool cuts(int tile) const;
    bool dark() const;
    bool can_escape() const;
    int facing_movement() const;                            //  Of the thing in front; -1
    const char* go_fishing(int rod);                        //  The script that tells what happened
    Task<void> buy(int kind, std::vector<std::pair<int, int>> goods);
    Task<void> sell();
    void draw_money(int left, int top);
    int m_queued_script = -1;                               //  hMenuReturn: a script goes on
    int m_revived = 0;

//
//  Beginning, saving (_Start.cpp)
//
private:
    Task<void> title();
    Task<bool> new_game();
    Task<void> set_clock();
    Task<int> dial(int count, int first, std::function<void(int value)> draw);
    std::string hour_words(int hour) const;
    void start_clock(int day, int hour, int minute);
    Task<int> name_menu(std::string label);
    void begin_memory();
    void write_save();
    bool saved_game() const;
    void read_save();

//
//  Battles (_Battle.cpp, _Moves.cpp, _Opponent.cpp)
//
private:
    //  Against wTempWildMonSpecies, or the trainer that a script loaded.
    Task<void> battle();
    const std::vector<int64_t>& table(const char* label) const;     //  A list of numbers, and -1 after it
    bool is_in(const char* label, int wanted) const;
    bool has(const Fighter& fighter, State state) const;
    void put(Fighter& fighter, State state, bool on);
    int held_effect(const Fighter& fighter) const;
    int held_number(const Fighter& fighter) const;
    bool is_type(const Fighter& fighter, int type) const;
    int hp(const Fighter& fighter) const;
    int full_hp(const Fighter& fighter) const;
    int part_of_hp(const Fighter& fighter, int part) const;
    int party_place(const Fighter& fighter) const;          //  0: a wild one
    void write_back(const Fighter& fighter);
    void work_out_stats(Fighter& fighter);
    void new_states(Fight& fight, Fighter& fighter);
    void hand_turn(Fight& fight, int to);
    void draw_battle(const Fight& fight);
    Task<void> hurt(Fight& fight, bool enemy, int damage);  //  Below 0: heals
    Task<void> battle_text(std::string label);
    void load_battle_mon(Fight& fight, bool enemy, int place, const std::string& name);
    Task<void> spikes(Fight& fight, bool enemy);
    Task<void> send_out(Fight& fight, int member);
    Task<void> send_out_enemy(Fight& fight, int entry);
    int next_enemy() const;                                 //  -1: nobody is left
    int pick_enemy(const Fight& fight) const;
    void make_enemy_team(Fight& fight);
    void make_wild(Fight& fight);
    bool locked_in(const Fighter& fighter) const;
    Task<int> battle_menu(Fight& fight);
    Task<int> move_menu(Fight& fight);
    Task<int> pick_member(Fight& fight, bool must);
    Task<bool> run_away(Fight& fight, int own_speed);
    Task<bool> battle_item(Fight& fight, int item);
    Task<bool> throw_ball(Fight& fight, int ball);
    Task<void> choose_action(Fight& fight);
    bool player_goes_first(Fight& fight);
    Task<void> take_turn(Fight& fight, int who);
    Task<void> after_turn(Fight& fight, int who);
    Task<bool> check_faints(Fight& fight);                  //  True: the turn is over
    Task<bool> round_end(Fight& fight);
    Task<void> held_berry(Fight& fight, int who);
    Task<void> gain_experience(Fight& fight);
    Task<void> win_trainer(Fight& fight);

    int effectiveness(int type, const int* types, bool identified) const;   //  In tenths
    int effectiveness_on(const Fighter& target, int type) const;
    void load_move(Fighter& fighter, int chosen);
    void ready_fighter(Fight& fight, int who);
    void end_move(Fight& fight);
    void skip_to(Fight& fight, const std::vector<std::string>& commands, const char* command);
    bool opponent_went_first(const Fight& fight) const;
    bool hidden(const Fighter& fighter) const;
    bool computer_misses(const Fight& fight);
    void damage_numbers(Fight& fight);
    void damage_calculation(Fight& fight);
    void own_type_and_weakness(Fight& fight);
    void vary_damage(Fight& fight);
    void roll_critical(Fight& fight);
    void raise_stat(Fight& fight, int which, bool by_two);
    void lower_stat(Fight& fight, int which, bool by_two);
    std::string stat_name(int which) const;
    Task<void> stat_up_message(Fight& fight);
    Task<void> stat_down_message(Fight& fight);
    Task<void> did_not_work(Fight& fight, std::string label);
    Task<bool> can_act(Fight& fight);
    Task<bool> obeys(Fight& fight);
    Task<void> use_move(Fight& fight);
    Task<void> do_move(Fight& fight, int depth);
    bool quick_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command);
    void constant_damage(Fight& fight);
    Task<void> check_hit(Fight& fight);
    Task<void> do_damage(Fight& fight);
    Task<bool> hit_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command);
    Task<void> give_status(Fight& fight, int status, bool own);
    Task<void> confuse(Fight& fight, bool own);
    Task<bool> status_command(Fight& fight, const std::string& command);
    Task<void> heal_self(Fight& fight, int part);
    Task<bool> rare_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command, int depth);
    bool has_move(const Fighter& fighter, int wanted) const;
    bool flees(Fight& fight);
    int likely_damage(Fight& fight, int one);
    void choose_enemy_move(Fight& fight);
    Task<bool> enemy_uses_item(Fight& fight);

    mutable std::unordered_map<std::string, std::vector<int64_t>> m_tables;
    std::vector<std::vector<std::string>> m_move_scripts;   //  By the effect
    bool m_enemy_turn = false;                              //  Who is <USER> in a text
    std::string m_foe_name = "Enemy";

private:
    std::shared_ptr<const Data> m_data;
    Addresses m_at;
    mutable std::unordered_map<std::string, int> m_numbers;
    std::vector<uint8_t> m_ram;
    std::vector<uint8_t> m_sram;
    Kept m_kept;
    uint8_t m_keys = 0;
    std::ostream* m_trace = nullptr;
    bool m_replays = false;

    std::unique_ptr<Task<void>> m_base;
    TaskStack m_stack;

    //  The last state that a new start of the base can go on from, and what was
    //  pressed since.
    struct Snapshot{ std::vector<uint8_t> ram; std::vector<uint8_t> sram; Kept kept; };
    Snapshot m_snapshot;
    std::vector<Input> m_log;

    //  What lies over the map: boxes, menus, whole screens.
    Cells m_cells;
    bool m_dirty = true;
    int m_text_x = 1;
    int m_text_y = 14;
    bool m_text_open = false;
    int m_text_lines = 0;

    int m_script_line = -1;
    std::string m_doing;
    int m_deferred = -1;
    std::set<std::string> m_noted;
    bool m_ended = false;
    std::vector<uint8_t> m_no_scene;                        //  A map's scenes that do nothing
    std::array<uint8_t, 256> m_permissions{};
    std::vector<int> m_movement_data;
    int m_call_script = -1;                                 //  What the caller says
    int m_call_contact = 0;
    int m_trainer_line = -1;                                //  The "trainer" line of the one who fights
};


}
}
#endif
