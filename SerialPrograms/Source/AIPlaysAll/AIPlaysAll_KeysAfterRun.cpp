/*  AIPlaysAll Keys After Run
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include "AIPlaysAll_KeysAfterRun.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{
//  Set on the thread of the program, taken on that of the interface.
std::atomic<bool> g_asked(false);
}


void ask_keys_after_run(){
    g_asked.store(true, std::memory_order_release);
}
bool take_keys_after_run(){
    return g_asked.exchange(false, std::memory_order_acq_rel);
}


}
}
