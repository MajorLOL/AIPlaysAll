/*  AIPlaysAll Auto Story of the DS games: what we need of the libretro interface
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The emulators of the DS come as a "libretro core": a library with some
 *  twenty functions of C (https://docs.libretro.com/). These are the ones that
 *  DsStory_Emulator uses, with our own names and comments. The numbers and the
 *  order in the structs are those of libretro.h, which is under this license:
 *
 *  Copyright (C) 2010-2020 The RetroArch team
 *
 *  Permission is hereby granted, free of charge, to any person obtaining a copy
 *  of this software and associated documentation files (the "Software"), to deal
 *  in the Software without restriction, including without limitation the rights
 *  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *  copies of the Software, and to permit persons to whom the Software is
 *  furnished to do so, subject to the following conditions:
 *
 *  The above copyright notice and this permission notice shall be included in
 *  all copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *  SOFTWARE.
 *
 *  Only this header, not the cores: those are GPL, are not part of AIPlaysAll,
 *  and the player gives the file.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Libretro_H
#define PokemonAutomation_AIPlaysAll_DsStory_Libretro_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{
namespace Libretro{


constexpr unsigned API_VERSION = 1;


//
//  What a core asks its host (the "environment"). A number that is not here is
//  answered with "not supported".
//

constexpr unsigned ENV_EXPERIMENTAL = 0x10000;

enum Environment : unsigned{
    ENV_GET_CAN_DUPE                = 3,
    ENV_SET_MESSAGE                 = 6,
    ENV_SHUTDOWN                    = 7,
    ENV_SET_PERFORMANCE_LEVEL       = 8,
    ENV_GET_SYSTEM_DIRECTORY        = 9,
    ENV_SET_PIXEL_FORMAT            = 10,
    ENV_SET_INPUT_DESCRIPTORS       = 11,
    ENV_SET_HW_RENDER               = 14,
    ENV_GET_VARIABLE                = 15,
    ENV_SET_VARIABLES               = 16,
    ENV_GET_VARIABLE_UPDATE         = 17,
    ENV_SET_SUPPORT_NO_GAME         = 18,
    ENV_GET_LOG_INTERFACE           = 27,
    ENV_GET_SAVE_DIRECTORY          = 31,
    ENV_SET_SYSTEM_AV_INFO          = 32,
    ENV_SET_SUBSYSTEM_INFO          = 34,
    ENV_SET_CONTROLLER_INFO         = 35,
    ENV_SET_MEMORY_MAPS             = 36 | ENV_EXPERIMENTAL,
    ENV_SET_GEOMETRY                = 37,
    ENV_GET_USERNAME                = 38,
    ENV_GET_LANGUAGE                = 39,
    ENV_SET_SERIALIZATION_QUIRKS    = 44,
    ENV_GET_INPUT_BITMASKS          = 51 | ENV_EXPERIMENTAL,
    ENV_GET_CORE_OPTIONS_VERSION    = 52,
    ENV_SET_CORE_OPTIONS            = 53,
    ENV_SET_CORE_OPTIONS_INTL       = 54,
    ENV_SET_CORE_OPTIONS_DISPLAY    = 55,
    ENV_GET_MESSAGE_INTERFACE_VERSION = 59,
    ENV_SET_MESSAGE_EXT             = 60,
    ENV_SET_CORE_OPTIONS_V2         = 67,
    ENV_SET_CORE_OPTIONS_V2_INTL    = 68,
};

enum class PixelFormat : int{
    XRGB1555    = 0,
    XRGB8888    = 1,
    RGB565      = 2,
};

enum class LogLevelOfCore : int{
    DEBUG_LINE  = 0,
    INFO        = 1,
    WARNING     = 2,
    PROBLEM     = 3,
};

constexpr unsigned LANGUAGE_ENGLISH = 0;


//
//  The input
//

constexpr unsigned DEVICE_JOYPAD    = 1;
constexpr unsigned DEVICE_POINTER   = 6;

//  Buttons of the "RetroPad". The DS has all of the first twelve at the same
//  place, with the same name.
enum Joypad : unsigned{
    JOYPAD_B        = 0,
    JOYPAD_Y        = 1,
    JOYPAD_SELECT   = 2,
    JOYPAD_START    = 3,
    JOYPAD_UP       = 4,
    JOYPAD_DOWN     = 5,
    JOYPAD_LEFT     = 6,
    JOYPAD_RIGHT    = 7,
    JOYPAD_A        = 8,
    JOYPAD_X        = 9,
    JOYPAD_L        = 10,
    JOYPAD_R        = 11,

    JOYPAD_MASK     = 256,      //  all of them at once, one bit each
};

//  -0x7fff to 0x7fff, over the whole picture.
enum Pointer : unsigned{
    POINTER_X       = 0,
    POINTER_Y       = 1,
    POINTER_PRESSED = 2,
    POINTER_COUNT   = 3,
};


//
//  The memory
//

constexpr unsigned MEMORY_SAVE_RAM      = 0;
constexpr unsigned MEMORY_SYSTEM_RAM    = 2;


//
//  The structs
//

struct SystemInfo{
    const char* library_name;
    const char* library_version;
    const char* valid_extensions;       //  "nds|ids|dsi"
    bool need_fullpath;                 //  true: reads the game's file itself
    bool block_extract;
};
struct Geometry{
    unsigned base_width;
    unsigned base_height;
    unsigned max_width;
    unsigned max_height;
    float aspect_ratio;
};
struct Timing{
    double fps;
    double sample_rate;
};
struct SystemAvInfo{
    Geometry geometry;
    Timing timing;
};
struct GameInfo{
    const char* path;
    const void* data;
    size_t size;
    const char* meta;
};

using LogFunction = void (*)(int level, const char* format, ...);
struct LogInterface{
    LogFunction log;
};
struct Message{
    const char* text;
    unsigned frames;
};
struct MessageExt{
    const char* text;
    unsigned milliseconds;
    unsigned priority;
    int level;
    int target;
    int type;
    int8_t progress;
};

//  An option of the core, asked for: "key" is the core's, "value" our answer.
//  With SET_VARIABLES the value is "What it is; first|second|third".
struct Variable{
    const char* key;
    const char* value;
};
struct OptionValue{
    const char* value;
    const char* label;
};
constexpr size_t MOST_OPTION_VALUES = 128;

//  The end of a list is an option without a key.
struct OptionV1{
    const char* key;
    const char* title;
    const char* info;
    OptionValue values[MOST_OPTION_VALUES];
    const char* default_value;
};
struct OptionsV1Intl{
    const OptionV1* us;
    const OptionV1* local;
};
struct OptionV2{
    const char* key;
    const char* title;
    const char* title_in_category;
    const char* info;
    const char* info_in_category;
    const char* category;
    OptionValue values[MOST_OPTION_VALUES];
    const char* default_value;
};
struct OptionsV2{
    const void* categories;
    const OptionV2* definitions;
};
struct OptionsV2Intl{
    const OptionsV2* us;
    const OptionsV2* local;
};


//
//  The functions that the core calls
//

using EnvironmentCallback       = bool (*)(unsigned command, void* data);
using VideoCallback             = void (*)(const void* data, unsigned width, unsigned height, size_t pitch);
using AudioSampleCallback       = void (*)(int16_t left, int16_t right);
using AudioBatchCallback        = size_t (*)(const int16_t* data, size_t frames);
using InputPollCallback         = void (*)();
using InputStateCallback        = int16_t (*)(unsigned port, unsigned device, unsigned index, unsigned id);


}
}
}
}
#endif
