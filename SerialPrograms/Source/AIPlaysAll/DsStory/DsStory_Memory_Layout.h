/*  AIPlaysAll Auto Story of the DS games: where the games keep their things
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  One table per game and revision: addresses in the DS's main memory and the
 *  places of the fields in the game's structures, in bytes. Only numbers, so
 *  that the reader (DsStory_Memory) and the made-up memory of the tests
 *  (DsStory_PretendMemory) mean the same thing, and so that a next game of the
 *  same generation is a next table. The numbers that are filled in here are
 *  those of Pokemon Platinum; a table of another game names what differs.
 *
 *  Addresses of functions are the even ones; in the game's memory a pointer to
 *  such a function is one higher (Thumb code).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Memory_Layout_H
#define PokemonAutomation_AIPlaysAll_DsStory_Memory_Layout_H

#include <stdint.h>
#include <span>
#include "DsStory_Memory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//  The cartridge's header, which the DS keeps at 0x027FFE00. That is a mirror
//  of the main memory, so here it is counted from the start of the memory.
struct HeaderAt{
    static constexpr uint32_t ADDRESS = 0x023FFE00;
    static constexpr uint32_t GAME_CODE = 0x0C;
    static constexpr uint32_t MAKER_CODE = 0x10;
    static constexpr uint32_t REVISION = 0x1E;
};

//  An application is known by its first function. Overlays share addresses, so
//  the number of the overlay belongs to it.
struct ApplicationEntry{
    static constexpr uint32_t NO_OVERLAY = 0xffffffff;
    static constexpr uint32_t ANY_OVERLAY = 0xfffffffe;

    uint32_t function;
    uint32_t overlay;
    Scene scene;
};
struct FieldTaskEntry{
    uint32_t function;
    FieldTask task;
};
struct ScriptWaitEntry{
    uint32_t function;
    ScriptWait wait;
};
struct BagActionEntry{
    uint32_t function;
    BagAction action;
};
struct PartyActionEntry{
    uint32_t function;
    PartyAction action;
};
//  What the party menu waits for in one of its steps, by number. The steps that
//  are not in the table don't wait for the player.
struct PartyStepEntry{
    uint32_t step;
    PartyPhase phase;
};
//  A block of the save: its number in the list of blocks and its bytes.
struct SaveBlock{
    uint32_t id;
    uint32_t bytes;
};


struct Gen4Layout{
    //  For a place or a function that a game does not have. No function is ever
    //  this one: their addresses are even.
    static constexpr uint32_t NOT_THERE = 0xffffffff;

    const char* name = "";
    const char* game_code = "";
    //  The revisions that these numbers are right for, from this one to that one.
    uint8_t first_revision = 0;
    uint8_t last_revision = 0;

    //
    //  Fixed addresses
    //

    struct{
        uint32_t application        = 0x02101D28;   //  the application that runs
        uint32_t text_flags         = 0x02101D44;   //  how texts go on (one byte)
        uint32_t fade               = 0x021BF474;
        uint32_t system             = 0x021BF67C;
        uint32_t text_paused        = 0x021C04D8;
        uint32_t text_printers      = 0x021C04E0;   //  8 tasks
        uint32_t save               = 0x021C0794;
        uint32_t field_system       = 0x021C07DC;
        uint32_t temporary_flags    = 0x021C07F4;
    } statics;

    //  Functions that tell what is going on, and that only one place needs.
    struct{
        uint32_t new_game_field     = 0x0203CCB4;   //  the two ways into the field
        uint32_t continue_field     = 0x0203CC84;
        uint32_t field_map          = 0x021D0DA4;
        uint32_t naming_screen      = 0x0208694C;
        uint32_t summary_screen     = 0x0208C330;
        uint32_t run_script         = 0x0203E950;
        uint32_t start_menu         = 0x0203AC44;
        uint32_t shop               = 0x0224CEAC;
        uint32_t evolution          = 0x0207B0A0;
        uint32_t script_menu        = 0x021DC3B0;   //  the tasks of the menus of scripts
        uint32_t script_list        = 0x021DC95C;
        uint32_t tutor_list         = 0x021F81A8;
        uint32_t tutor_wait         = 0x021F7DE8;   //  the script that waits for it
        uint32_t party_message      = 0x02085348;   //  what the party screen does with an item
        uint32_t party_level_up     = 0x02085C50;
        uint32_t party_forget[2]    = {0x02085FB4, 0x02086438}; //  what "yes" does in its questions
        uint32_t party_give_up[2]   = {0x02086060, 0x020864E4};
        uint32_t battle_command     = 0x022604C8;   //  the tasks that ask the player in battle
        uint32_t battle_moves       = 0x02260C00;
        uint32_t battle_target      = 0x02260F14;
        uint32_t battle_bag_choice  = 0x022611DC;
        uint32_t battle_party_choice= 0x02261E8C;
        uint32_t battle_yes_no      = 0x022623F0;
        uint32_t battle_experience  = 0x02248E74;
        uint32_t battle_catch       = 0x02249B80;
        uint32_t battle_bag         = 0x02226590;
        uint32_t battle_party       = 0x0221FCAC;
    } functions;

    //
    //  Tables (in DsStory_Memory.cpp, and in a file for each other game)
    //

    std::span<const ApplicationEntry> applications;
    std::span<const FieldTaskEntry> field_tasks;
    std::span<const ScriptWaitEntry> script_waits;
    std::span<const BagActionEntry> bag_actions;
    std::span<const PartyActionEntry> party_actions;
    std::span<const PartyStepEntry> party_steps;
    //  Where the player wakes up after losing, by number, the first one is 1.
    std::span<const HealSpot> heal_spots;

    //
    //  The system
    //

    struct{
        uint32_t overlay            = 0x00;
        uint32_t current            = 0x04;
        uint32_t save               = 0x18;
    } application;

    struct{
        uint32_t init               = 0x00;
        uint32_t overlay            = 0x0C;
        uint32_t phase              = 0x10;         //  0 load, 1 init, 2 main, 3 exit
        uint32_t state              = 0x14;
        uint32_t arguments          = 0x18;
        uint32_t data               = 0x1C;
        uint32_t bytes              = 0x28;
    } manager;

    struct{
        uint32_t tasks              = 0x18;
        uint32_t loops              = 0x2C;     //  0x30 counts too, but starts again in every loop
        uint32_t held               = 0x44;
        uint32_t pressed            = 0x48;
        uint32_t touch_x            = 0x5C;
        uint32_t touch_y            = 0x5E;
        uint32_t touch_held         = 0x62;
        uint32_t bytes              = 0x74;
    } system;

    struct{
        uint32_t first              = 0x04;         //  the task that the ring starts at
        uint32_t bytes              = 0x34;
    } task_list;

    struct{
        uint32_t list               = 0x00;
        uint32_t next               = 0x08;
        uint32_t data               = 0x10;
        uint32_t function           = 0x14;
        uint32_t bytes              = 0x1C;
    } system_task;

    struct{
        uint32_t active             = 0x14C;
    } fade;

    //
    //  Menus and texts
    //

    struct{
        uint32_t choices            = 0x00;         //  8 bytes each: text, value
        uint32_t columns            = 0x09;
        uint32_t rows               = 0x0A;
        uint32_t bits               = 0x0B;         //  6-7 goes round
        uint32_t cancel_keys        = 0x10;
        uint32_t cursor             = 0x15;
        uint32_t bytes              = 0x20;
    } menu;

    struct{
        uint32_t choices            = 0x00;
        uint32_t count              = 0x10;
        uint32_t rows               = 0x12;
        uint32_t bits               = 0x1A;         //  of the two bytes, 7-8: what turns the page
        uint32_t scroll             = 0x2C;
        uint32_t cursor             = 0x2E;
        uint32_t bytes              = 0x38;
    } list_menu;

    struct{
        uint32_t delay              = 0x94;
        uint32_t bits               = 0x97;         //  0 B leaves
        uint32_t count              = 0x9B;
        uint32_t menu               = 0xB8;
        uint32_t choices            = 0xBC;
        uint32_t list               = 0x1BC;
        uint32_t list_choices       = 0x1C4;
        uint32_t max_choices        = 28;
        uint32_t bytes              = 0x2E0;
    } script_menu;

    //  The list of the people who teach moves for shards.
    struct{
        uint32_t delay              = 0xC0;
        uint32_t bits               = 0xC3;         //  0 B leaves
        uint32_t list               = 0xF0;
        uint32_t bytes              = 0x280;
    } tutor_list;

    struct{
        uint32_t active             = 0x27;
        uint32_t state              = 0x28;         //  1, 2 and 3 wait for a button
        uint32_t bytes              = 0x34;
    } text_printer;

    //
    //  The save
    //

    struct{
        uint32_t exists             = 0x04;
        uint32_t new_game           = 0x08;
        uint32_t body               = 0x14;
        uint32_t count              = 0x20014;
        uint32_t pages              = 0x20024;      //  16 bytes each: id, bytes, place, ...
        uint32_t page_count         = 38;
        uint32_t bytes              = 0x202CC;

        SaveBlock player            { 1, 0x2C };
        SaveBlock party             { 2, 0x590 };
        SaveBlock bag               { 3, 0x774 };
        SaveBlock flags             { 4, 0x3AC };
        SaveBlock poketch           { 5, 0x118 };
        SaveBlock field             { 6, 0xA0 };
        SaveBlock misc              { 10, 0x78C };
        SaveBlock boxes             { 37, 0x121C8 };
    } save;

    struct{
        uint32_t options            = 0x00;
        uint32_t name               = 0x04;
        uint32_t id                 = 0x14;
        uint32_t money              = 0x18;
        uint32_t gender             = 0x1C;
        uint32_t language           = 0x1D;
        uint32_t badges             = 0x1E;
        uint32_t bits               = 0x21;         //  0 game completed, 1 national Pokedex
        uint32_t coins              = 0x24;
        uint32_t hours              = 0x26;
        uint32_t minutes            = 0x28;
        uint32_t seconds            = 0x29;
    } profile;

    struct{
        uint32_t location           = 0x00;
        uint32_t heal_spot          = 0x68;
        uint32_t cycling_gear       = 0x8C;
        uint32_t running_shoes      = 0x8E;
        uint32_t avatar             = 0x90;
        uint32_t safari_steps       = 0x96;
        uint32_t safari_balls       = 0x98;
    } field_save;

    //  What a map with a puzzle keeps: which map it belongs to, then its data.
    //  Here the dark rooms of the Gym of Hearthome City. "dark_rooms" NOT_THERE:
    //  that Gym is another one.
    struct{
        uint32_t id                 = 0x700;
        uint32_t dark_rooms         = 2;
        uint32_t drawn              = 0x704;        //  16 bits each
        uint32_t door               = 0x706;
        uint32_t mark_x             = 0x708;
        uint32_t mark_z             = 0x70A;
    } map_puzzle;

    struct{
        uint32_t vars               = 0x00;
        uint32_t var_count          = 288;
        uint32_t flags              = 0x240;
        uint32_t flag_count         = 2912;
        uint32_t trainers           = 1360;         //  the flag of trainer 0
        uint32_t bag_flag           = 2400;
        uint32_t starter_var        = 0x4030;
        uint32_t temporary_flags    = 64;
    } flags;

    struct{
        uint32_t capacity           = 0x00;
        uint32_t count              = 0x04;
        uint32_t pokemon            = 0x08;
        uint32_t pokemon_bytes      = 0xEC;
        uint32_t boxed_bytes        = 0x88;
    } party;

    struct{
        //  In the order of the enum "Pocket": place and room.
        uint32_t place[8]           = {0x000, 0x51C, 0x6BC, 0x35C, 0x5BC, 0x4EC, 0x6F8, 0x294};
        uint32_t room[8]            = {165, 40, 15, 100, 64, 12, 30, 50};
        uint32_t registered         = 0x770;
    } bag;

    struct{
        uint32_t boxes              = 18;
        uint32_t pokemon            = 0x04;
    } boxes;

    //
    //  The field
    //

    struct{
        uint32_t processes          = 0x00;
        uint32_t save               = 0x0C;
        uint32_t task               = 0x10;
        uint32_t location           = 0x1C;
        uint32_t land               = 0x28;
        uint32_t matrix             = 0x2C;
        uint32_t objects            = 0x38;
        uint32_t avatar             = 0x3C;
        uint32_t terrain            = 0x58;
        uint32_t running            = 0x68;
        uint32_t map_type           = 0x70;
        uint32_t bytes              = 0xCC;
    } field;

    struct{
        uint32_t map                = 0x00;         //  the field's own application
        uint32_t child              = 0x04;         //  the application on top
        uint32_t pause              = 0x08;
        uint32_t bytes              = 0x10;
    } processes;

    struct{
        uint32_t map                = 0x00;
        uint32_t warp               = 0x04;
        uint32_t x                  = 0x08;
        uint32_t z                  = 0x0C;
        uint32_t facing             = 0x10;
        uint32_t bytes              = 0x14;
    } location;

    struct{
        uint32_t outer              = 0x00;
        uint32_t function           = 0x04;
        uint32_t state              = 0x08;
        uint32_t data               = 0x0C;
        uint32_t bytes              = 0x20;
    } field_task;

    struct{
        uint32_t motion             = 0x14;         //  0 none, 1 moving, 2 turning
        uint32_t avatar             = 0x1C;
        uint32_t gender             = 0x20;
        uint32_t object             = 0x30;
        uint32_t bytes              = 0x40;
    } avatar;

    struct{
        uint32_t room               = 0x04;
        uint32_t list               = 0x124;
        uint32_t bytes              = 0x12C;
    } objects;

    struct{
        uint32_t status             = 0x00;
        uint32_t id                 = 0x08;
        uint32_t map                = 0x0C;
        uint32_t graphics           = 0x10;
        uint32_t movement           = 0x14;
        uint32_t trainer_type       = 0x18;
        uint32_t flag               = 0x1C;
        uint32_t script             = 0x20;
        uint32_t facing             = 0x28;
        uint32_t data               = 0x38;         //  the first one: how far a trainer looks
        uint32_t x                  = 0x64;
        uint32_t y                  = 0x68;
        uint32_t z                  = 0x6C;
        uint32_t height             = 0x74;         //  fixed point, 16 a tile
        uint32_t tile               = 0xAC;
        uint32_t bytes              = 0x128;
    } object;

    struct{
        uint32_t maps               = 0x90;         //  4 pointers
        uint32_t width              = 0xC0;
        uint32_t height             = 0xC4;
        //  How far the land lies from where the map says. All three NOT_THERE: in
        //  that game it never does.
        uint32_t offset_x           = 0x10C;
        uint32_t offset_z           = 0x114;
        uint32_t offset_height      = 0x11C;        //  fixed point
        uint32_t bytes              = 0x124;
    } land;

    struct{
        uint32_t tiles              = 0x000;
        uint32_t heights            = 0x85C;
        uint32_t index              = 0x860;
        uint32_t valid              = 0x864;
        uint32_t bytes              = 0x86C;
    } loaded_map;

    struct{
        uint32_t blocks             = 0x00;
        uint32_t block_count        = 225;
        uint32_t tiles              = 0xE2;
        uint32_t tile_blocks        = 16;
        uint32_t bytes              = 0x80E2;
    } terrain;

    struct{
        uint32_t plates             = 0x00;
        uint32_t constants          = 0x04;
        uint32_t strips             = 0x08;
        uint32_t access             = 0x0C;
        uint32_t points             = 0x10;
        uint32_t normals            = 0x14;
        uint32_t loaded             = 0x18;
        uint32_t strip_count        = 0x1C;
        uint32_t bytes              = 0x20;
    } heights;

    //  The same in Diamond and Pearl, where a plate is a triangle and where the
    //  strips belong to the cells of a grid. Only when "used".
    struct{
        bool used                   = false;
        uint32_t grid               = 0x00;
        uint32_t plates             = 0x04;         //  three points, a normal, a constant
        uint32_t cells              = 0x08;
        uint32_t strips             = 0x0C;
        uint32_t points             = 0x10;
        uint32_t normals            = 0x14;
        uint32_t access             = 0x18;
        uint32_t loaded             = 0x1C;
        uint32_t bytes              = 0x20;
        //  In the grid.
        uint32_t columns            = 0x00;
        uint32_t rows               = 0x02;
        uint32_t min_x              = 0x04;
        uint32_t min_z              = 0x08;
        uint32_t cell_x             = 0x14;
        uint32_t cell_z             = 0x18;
        uint32_t grid_bytes         = 0x1C;
    } triangles;

    struct{
        uint32_t width              = 0x00;
        uint32_t height             = 0x01;
        uint32_t id                 = 0x02;
        uint32_t headers            = 0x006;
        uint32_t altitudes          = 0x70E;
        uint32_t room               = 900;
        uint32_t bytes              = 0x11AA;
    } matrix;

    //
    //  Scripts
    //

    struct{
        uint32_t magic              = 0x00;
        uint32_t magic_number       = 0x3643F;
        uint32_t printer            = 0x05;
        uint32_t sub_context        = 0x07;
        uint32_t message_open       = 0x08;
        uint32_t script             = 0x0A;
        uint32_t yes_no             = 0x24;
        uint32_t target             = 0x2C;
        uint32_t contexts           = 0x38;
        uint32_t trainers           = 0x50;
        uint32_t trainer_bytes      = 0x1C;
        uint32_t trainer_id         = 0x0C;         //  in one of these
        uint32_t vars               = 0x88;         //  0x8000 and up
        uint32_t var_count          = 14;
        uint32_t result             = 0x800C;
        uint32_t last_talked        = 0x800D;
        uint32_t bytes              = 0xDC;
    } script;

    struct{
        uint32_t state              = 0x01;         //  0 stopped, 1 running, 2 waiting
        uint32_t wait               = 0x04;
        uint32_t position           = 0x08;
        uint32_t data               = 0x64;
        uint32_t texts              = 0x78;
        uint32_t texts_bank         = 0x06;         //  in what it leads to
        uint32_t scripts            = 0x7C;
        uint32_t bytes              = 0x84;
        //  The numbers of its commands that matter here.
        uint16_t show_text          = 0x2C;         //  then one byte: the text
        uint16_t show_text_var      = 0x2D;         //  then a number or a variable
        uint16_t show_text_slow     = 0x2E;         //  the same
        uint16_t ask_yes_no         = 0x3E;         //  then a variable
    } context;

    //
    //  The screens
    //

    struct{
        uint32_t menu               = 0x20;
        uint32_t cursor             = 0x28;
        uint32_t state              = 0x2A;
        uint32_t entries            = 0x30;
        uint32_t max_entries        = 7;
        uint32_t bytes              = 0x200;
    } start_menu;

    struct{
        uint32_t context            = 0xC4;
        uint32_t menu               = 0x158;
        uint32_t list               = 0x15C;
        uint32_t count              = 0x488;
        uint32_t limit              = 0x48A;
        uint32_t bytes              = 0x4A4;
        //  In the context, which outlives the screen.
        uint32_t pockets            = 0x04;
        uint32_t pocket_bytes       = 0x0C;
        uint32_t pocket_cursor      = 0x04;
        uint32_t pocket_scroll      = 0x06;
        uint32_t pocket_type        = 0x08;
        uint32_t pocket_entries     = 0x09;
        uint32_t pocket             = 0x64;
        uint32_t mode               = 0x65;
        uint32_t selected           = 0x66;
        uint32_t context_bytes      = 0x78;
    } bag_menu;

    struct{
        uint32_t arguments          = 0x5A4;
        uint32_t menu               = 0x700;
        uint32_t callback           = 0xB18;
        uint32_t if_yes             = 0xB1C;
        uint32_t target             = 0xB27;        //  bits 0-5 target, 7 no cancel
        uint32_t cursor             = 0xB29;
        uint32_t bytes              = 0xB44;
        //  In the arguments.
        uint32_t mode               = 0x20;
        uint32_t item               = 0x24;
        uint32_t move               = 0x26;
        uint32_t arguments_bytes    = 0x40;
        //  Steps that need a look at more than their number.
        uint32_t step_item          = 5;            //  what "callback" does
        uint32_t step_swap_items    = 10;
        uint32_t step_question      = 27;           //  for "if_yes"
    } party_menu;

    struct{
        uint32_t arguments          = 0x24C;
        uint32_t page               = 0x6A4;
        uint32_t cursor             = 0x6A5;        //  bits 0-3
        uint32_t bytes              = 0x6B4;
        //  In the arguments.
        uint32_t mode               = 0x12;
        uint32_t pokemon            = 0x14;
        uint32_t selected           = 0x16;
        uint32_t cancelled          = 0x17;
        uint32_t move               = 0x18;
        uint32_t arguments_bytes    = 0x30;
    } summary;

    struct{
        uint32_t state              = 0x04;
        uint32_t cursor             = 0x10;         //  bits 2-4
        uint32_t saved              = 0x18;
        uint32_t entries            = 0x5C;         //  by row
        uint32_t entry_bytes        = 0x54;
        uint8_t rows[6]             = {0, 1, 2, 3, 4, 5};   //  in the order of OptionsState::values
        uint32_t yes_no             = 0x2A8;
        uint32_t bytes              = 0x2BC;
        //  B asks whether to keep the changes. False: it forgets them, and only A
        //  on the last row keeps them.
        bool asks_to_save           = true;
    } options;

    struct{
        uint32_t type               = 0x00;
        uint32_t max_length         = 0x0C;
        uint32_t cursor_x           = 0x1C;
        uint32_t cursor_y           = 0x20;
        uint32_t keys               = 0x3A;
        uint32_t text               = 0xD8;
        uint32_t length             = 0x158;
        uint32_t state              = 0x45C;
        uint32_t page               = 0x460;
        uint32_t bytes              = 0x5D0;
    } naming;

    struct{
        uint32_t phase              = 0x00;
        uint32_t step               = 0x04;
        uint32_t cursor             = 0x54;
        uint32_t yes_no             = 0xB8;
        uint32_t bytes              = 0x6B4;
    } starter;

    struct{
        uint32_t cursor             = 0x54;
        uint32_t options            = 0xDC;
        uint32_t option_count       = 8;
        uint32_t alert              = 0x12C;
        uint32_t bytes              = 0x174;
    } main_menu;

    struct{
        uint32_t state              = 0x0C;
        uint32_t naming             = 0x14;
        uint32_t list               = 0x40;
        uint32_t list_state         = 0x2C;
        uint32_t gender             = 0x84;
        uint32_t bytes              = 0xC0;
    } rowan;

    struct{
        uint32_t list               = 0x78;
        uint32_t menu               = 0x80;
        uint32_t items              = 0x22C;
        uint32_t item_count         = 0x230;
        uint32_t state              = 0x233;
        uint32_t kind               = 0x245;
        uint32_t item               = 0x246;
        uint32_t amount             = 0x248;
        uint32_t amount_max         = 0x24A;
        uint32_t price              = 0x24C;
        uint32_t bytes              = 0x254;
    } shop;

    struct{
        uint32_t summary            = 0x38;
        uint32_t menu               = 0x40;
        uint32_t from               = 0x60;
        uint32_t into               = 0x62;
        uint32_t state              = 0x64;
        uint32_t move               = 0x6C;
        uint32_t bits               = 0x7C;         //  0 B stops it
        uint32_t bytes              = 0x88;
    } evolution;

    struct{
        uint32_t data               = 0x000;
        uint32_t list               = 0x104;
        uint32_t yes_no             = 0x10C;
        uint32_t summary            = 0x17C;
        uint32_t move_count         = 0x184;
        uint32_t bytes              = 0x188;
        //  In the data.
        uint32_t moves              = 0x0C;
        uint32_t data_bytes         = 0x18;
    } move_tutor;

    struct{
        uint32_t mode               = 0x00;
        uint32_t context            = 0x2C;
        uint32_t graphics           = 0x34;
        uint32_t map                = 0x90;
        uint32_t bytes              = 0xE4;
        //  In the graphics.
        uint32_t zoom               = 0x14;
        uint32_t cursor_x           = 0x18;
        uint32_t cursor_z           = 0x1C;
        uint32_t graphics_bytes     = 0x110;
    } town_map;

    //
    //  Battle
    //

    struct{
        uint32_t parties            = 0x04;
        uint32_t evolution          = 0x198;
        uint32_t type               = 0x000;
        uint32_t result             = 0x014;
        uint32_t trainers           = 0x018;
        uint32_t status             = 0x18C;
        uint32_t bytes              = 0x1C8;
    } battle_setup;

    struct{
        uint32_t type               = 0x2C;
        uint32_t context            = 0x30;
        uint32_t battlers           = 0x34;
        uint32_t battler_count      = 0x44;
        uint32_t parties            = 0x68;
        uint32_t trainer_ids        = 0xA0;
        uint32_t subscreen          = 0x19C;
        uint32_t status             = 0x240C;
        uint32_t safari_balls       = 0x2414;
        uint32_t result             = 0x2420;
        uint32_t bytes              = 0x2484;
    } battle;

    struct{
        uint32_t turns              = 0x150;
        uint32_t field_conditions   = 0x180;
        uint32_t weather_turns      = 0x184;
        uint32_t side_mask          = 0x1BC;
        uint32_t side               = 0x1C4;        //  8 bytes each
        uint32_t party_slot         = 0x219C;
        uint32_t pokemon            = 0x2D40;
        uint32_t pokemon_bytes      = 0xC0;
        uint32_t last_move          = 0x307C;
        uint32_t order              = 0x312C;       //  4 x 6 bytes
        uint32_t bytes              = 0x3158;
    } battle_context;

    struct{
        uint32_t species            = 0x00;
        uint32_t stats              = 0x02;
        uint32_t moves              = 0x0C;
        uint32_t stages             = 0x18;
        uint32_t types              = 0x24;
        uint32_t form               = 0x26;         //  bits 0-4 form, 5 shiny
        uint32_t ability            = 0x27;
        uint32_t pp                 = 0x2C;
        uint32_t pp_ups             = 0x30;
        uint32_t level              = 0x34;
        uint32_t hp                 = 0x4C;
        uint32_t max_hp             = 0x50;
        uint32_t status             = 0x6C;
        uint32_t conditions         = 0x70;
        uint32_t item               = 0x78;
        uint32_t gender             = 0x7E;
        uint32_t effects            = 0x80;
        uint32_t turns              = 0x88;         //  the counters of Disable, Encore, ...
        uint32_t substitute         = 0xA0;
        uint32_t disabled_move      = 0xA8;
        uint32_t encored_move       = 0xAC;
        uint32_t choice_move        = 0xB8;
    } battler;

    struct{
        uint32_t menu               = 0x68B;
        uint32_t sliding            = 0x68E;
        uint32_t has_cancel         = 0x68F;
        uint32_t cursor_visible     = 0x6DC;
        uint32_t bytes              = 0x6EC;
    } subscreen;

    //  The data of the tasks that ask the player.
    struct{
        uint32_t command_battler    = 0x09;
        uint32_t command_state      = 0x0A;
        uint32_t command_open       = 5;
        uint32_t moves              = 0x0C;
        uint32_t moves_pp           = 0x14;
        uint32_t moves_max_pp       = 0x18;
        uint32_t moves_battler      = 0x1D;
        uint32_t moves_state        = 0x20;
        uint32_t moves_open         = 1;
        uint32_t target_battler     = 0x0D;
        uint32_t target_state       = 0x0F;
        uint32_t target_list        = 0x10;         //  8 bytes each, byte 1 bit 2: there
        uint32_t target_open        = 1;
        uint32_t bag_battler        = 0x0D;
        uint32_t bag_state          = 0x0E;
        uint32_t party_battler      = 0x09;
        uint32_t party_state        = 0x0A;
        uint32_t yes_no_battler     = 0x0D;
        uint32_t yes_no_state       = 0x0E;
        uint32_t yes_no_kind        = 0x0F;
        uint32_t yes_no_move        = 0x18;
        uint32_t yes_no_open        = 2;
        uint32_t script_state       = 0x28;         //  experience and catching
        uint32_t script_pointer     = 0x50;
        uint32_t level_up_1         = 11;
        uint32_t level_up_2         = 13;
        uint32_t dex_page           = 13;
        uint32_t naming             = 21;
        uint32_t bytes              = 0x34;         //  all of them are at least so long
        uint32_t script_bytes       = 0x58;
    } ask;

    struct{
        uint32_t context            = 0x00;
        uint32_t cursor             = 0x34;
        uint32_t items              = 0x3C;         //  5 x 36 of {item, count}
        uint32_t state              = 0x114A;
        uint32_t pocket             = 0x114D;
        uint32_t counts             = 0x114F;
        uint32_t last_pages         = 0x1154;
        uint32_t bytes              = 0x115C;
        //  In the context.
        uint32_t battler            = 0x10;
        uint32_t selected           = 0x1C;
        uint32_t last_item          = 0x20;
        uint32_t pages              = 0x2C;
        uint32_t context_bytes      = 0x34;
    } battle_bag;

    struct{
        uint32_t context            = 0x00;
        uint32_t state              = 0x2078;
        uint32_t cursor             = 0x2088;
        uint32_t bytes              = 0x2090;
        //  In the context.
        uint32_t selected           = 0x11;
        uint32_t item               = 0x22;
        uint32_t move               = 0x24;
        uint32_t battler            = 0x28;
        uint32_t order              = 0x2C;
        uint32_t move_slot          = 0x34;
        uint32_t mode               = 0x35;
        uint32_t context_bytes      = 0x38;
    } battle_party;

    struct{
        uint32_t visible            = 0x08;
        uint32_t position           = 0x09;
        uint32_t bytes              = 0x10;
    } battle_cursor;
};

//  The games that have a file of their own (DsStory_Memory_Diamond.cpp).
Gen4Layout diamond_us();
Gen4Layout pearl_us();

//  All the games that are known.
std::span<const Gen4Layout> gen4_layouts();
//  For a code and revision of a cartridge. Null: not known.
const Gen4Layout* find_layout(const char* game_code, uint8_t revision);


}
}
}
#endif
