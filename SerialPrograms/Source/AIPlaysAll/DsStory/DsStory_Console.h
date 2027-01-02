/*  AIPlaysAll Auto Story of the DS games: what the story needs of a DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A DS that runs one picture at a time, with the buttons and the touch of the
 *  program's choice, and whose memory can be read. In the program that is an
 *  emulator (DsStory_Emulator.h); in the tests a made-up one. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Console_H
#define PokemonAutomation_AIPlaysAll_DsStory_Console_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//  In the order of the DS's own KEYINPUT, X and Y after it.
enum Button : uint16_t{
    BUTTON_NONE     = 0,
    BUTTON_A        = 1 << 0,
    BUTTON_B        = 1 << 1,
    BUTTON_SELECT   = 1 << 2,
    BUTTON_START    = 1 << 3,
    BUTTON_RIGHT    = 1 << 4,
    BUTTON_LEFT     = 1 << 5,
    BUTTON_UP       = 1 << 6,
    BUTTON_DOWN     = 1 << 7,
    BUTTON_R        = 1 << 8,
    BUTTON_L        = 1 << 9,
    BUTTON_X        = 1 << 10,
    BUTTON_Y        = 1 << 11,
};

//  On the bottom screen: 0 to 255 and 0 to 191.
struct Touch{
    int x = 0;
    int y = 0;
};


class DsConsole{
public:
    static constexpr uint32_t RAM_ADDRESS = 0x02000000;
    static constexpr size_t RAM_BYTES = 0x400000;

    //  The two screens, the top one above the bottom one.
    static constexpr size_t WIDTH = 256;
    static constexpr size_t HEIGHT = 384;

    virtual ~DsConsole() = default;

    //  Runs one picture (1/60 of a second of the game) with these buttons held
    //  and the stylus here. Throws OperationCancelledException when the player
    //  stops the program.
    virtual void frame(uint16_t buttons = BUTTON_NONE, std::optional<Touch> touch = std::nullopt) = 0;

    //  How many pictures ran since the game was loaded.
    virtual uint64_t frames() const = 0;

    //  The main memory, RAM_BYTES long. Stays where it is while the game runs.
    virtual const uint8_t* ram() const = 0;

    //  The last picture, WIDTH x HEIGHT, 0xffRRGGBB.
    virtual std::vector<uint32_t> picture() const = 0;

    //  The whole DS at this moment, and back to it. Empty or false: not possible.
    virtual std::vector<uint8_t> save_state() = 0;
    virtual bool load_state(const std::vector<uint8_t>& state) = 0;

    //  Turns the DS off and on.
    virtual void reset() = 0;

public:
    void wait(uint32_t count){
        for (uint32_t c = 0; c < count; c++){
            frame();
        }
    }
    //  Presses and lets go. The games look at the buttons once or twice every
    //  four pictures.
    void press(uint16_t buttons, uint32_t hold = 4, uint32_t release = 4){
        for (uint32_t c = 0; c < hold; c++){
            frame(buttons);
        }
        wait(release);
    }
    void tap(Touch where, uint32_t hold = 6, uint32_t release = 6){
        for (uint32_t c = 0; c < hold; c++){
            frame(BUTTON_NONE, where);
        }
        wait(release);
    }
};


}
}
}
#endif
