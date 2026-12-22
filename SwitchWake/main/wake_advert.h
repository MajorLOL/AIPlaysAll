/*  AIPlaysAll Switch Wake: what a controller sends to wake a Switch 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A controller of the Switch 2 that has been paired sends a small Bluetooth
 *  LE advertisement when a button is pressed. It has the maker's number of
 *  Nintendo, the USB numbers of the controller, a byte that says what it
 *  wants, and the address of the console it was paired with. With 0x81 in
 *  that byte the console wakes up.
 *
 *  Used by the firmware (C) and by the tests of the program (C++).
 *
 */

#ifndef AIPLAYSALL_WAKE_ADVERT_H
#define AIPLAYSALL_WAKE_ADVERT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WAKE_ADVERT_MAX 31

enum wake_advert_kind{
    WAKE_ADVERT_OTHER = 0,      /*  not of a Switch 2 controller  */
    WAKE_ADVERT_CONTROLLER,     /*  of one, but it does not ask to wake a console  */
    WAKE_ADVERT_WAKE,           /*  this wakes the console it was paired with  */
};

static inline enum wake_advert_kind read_wake_advert(const uint8_t* data, size_t length){
    size_t at = 0;
    while (at + 1 < length && data[at] != 0){
        const size_t size = data[at];               /*  of the type and what follows  */
        const uint8_t* part = data + at + 1;
        if (at + 1 + size > length){
            break;
        }
        /*  0xff: of the maker 0x0553, Nintendo. Then the maker of the USB
            device, 0x057e, also Nintendo.  */
        if (size >= 19 && part[0] == 0xff && part[1] == 0x53 && part[2] == 0x05
            && part[6] == 0x7e && part[7] == 0x05
        ){
            bool paired = false;
            for (size_t c = 13; c < 19; c++){
                paired = paired || part[c] != 0;
            }
            return part[12] == 0x81 && paired ? WAKE_ADVERT_WAKE : WAKE_ADVERT_CONTROLLER;
        }
        at += 1 + size;
    }
    return WAKE_ADVERT_OTHER;
}

#endif
