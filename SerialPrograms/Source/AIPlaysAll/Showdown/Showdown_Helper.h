/*  AIPlaysAll Pokemon Showdown: an AI that helps to choose
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The player calculates what its options are worth (Showdown_Player.h). When several
 *  are about as good, the AI that the user chose for AIPlaysAll picks one of them and
 *  says why. It gets the state of the battle as text and the options with their numbers,
 *  and can only name one of those. No answer, a wrong one or a late one: the best of the
 *  calculation is played.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Helper_H
#define PokemonAutomation_AIPlaysAll_Showdown_Helper_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Showdown_Player.h"

namespace PokemonAutomation{
    class CancellableScope;
namespace AIPlaysAll{
namespace Showdown{


//  Which options go to the AI: the best few, and none that is clearly worse. (The indices
//  in the decision.) With one left there is nothing to ask.
std::vector<size_t> options_to_ask(const Decision& decision);

//  What the AI is asked.
std::string helper_question(const std::string& battle, const Decision& decision, const std::vector<size_t>& options);

//  What it answered: the index in the decision.
struct HelperPick{
    size_t option = 0;
    std::string reason;
};
//  "input": the JSON of the call. Nothing: it is not one of the options.
std::optional<HelperPick> read_pick(const std::string& input, const std::vector<size_t>& options);


struct HelperSettings{
    //  As the API names it: "claude-haiku-5-5".
    std::string model;
    //  In US dollars, for the whole run. 0: no limit.
    double max_cost = 0;
    //  How long one answer may take.
    int64_t limit_ms = 25000;
};

class Helper{
public:
    using Log = std::function<void(const std::string&, Color)>;

    //  Why the AI cannot be asked now, for the user. Empty: it can.
    static std::string why_unavailable(CancellableScope& scope);

    Helper(CancellableScope& scope, HelperSettings settings, Log log);
    ~Helper();
    Helper(const Helper&) = delete;
    void operator=(const Helper&) = delete;

    //  The index of the option to play. Throws only when the scope is cancelled.
    size_t pick(const BattlePlayer& player, const Decision& decision);

    //  "14 answers, about $0.03"
    std::string used() const;

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
}
#endif
