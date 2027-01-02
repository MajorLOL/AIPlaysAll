/*  Max Lair Dynite Ore
 *
 *  AIPlaysAll: when to stop because of the ore, and when to finish adventures
 *  instead of resetting to earn ore back.
 *
 */

#include <algorithm>
#include "PokemonSwSh_MaxLair_Ore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


std::string OreLimits::check_validity() const{
    if (earn_below == 0){
        return std::string();
    }
    //  The last fee before earning starts can be the highest one, and going into
    //  the adventure that starts to earn costs a fee again.
    uint32_t lowest = (uint32_t)keep + 2 * MAX_ORE_FEE;
    if (earn_below < lowest){
        return "\"Earn Ore Below\" must be zero or at least " + std::to_string(lowest) +
            ". (20 more than \"Ore to Keep\")";
    }
    if (earn_until <= earn_below){
        return "\"Earn Ore Until\" must be more than \"Earn Ore Below\".";
    }
    return std::string();
}


uint16_t minimum_ore_reward(size_t caught){
    caught = std::min<size_t>(caught, 4);
    return (uint16_t)(caught + (caught == 4 ? 2 : 0));
}


OreKeeper::Decision OreKeeper::on_ask_to_pay(int16_t ore){
    m_last_seen.update_with_ocr(ore);
    if (ore >= 0){
        m_known = true;
        m_at_least = ore;
    }
    if (m_limits.pay_always){
        return Decision::PAY;
    }
    if (!m_known){
        return Decision::UNREADABLE;
    }

    update_earning();

    if (m_at_least < m_limits.stop_below()){
        return Decision::STOP;
    }

    //  The fee itself is not read. Count on the highest one.
    m_at_least -= MAX_ORE_FEE;
    return Decision::PAY;
}
void OreKeeper::on_adventure_finished(size_t caught){
    if (!m_known){
        return;
    }
    m_at_least += minimum_ore_reward(caught);
    m_at_least = std::min<int32_t>(m_at_least, 999);
    if (m_earning && m_at_least >= m_limits.earn_until){
        m_earning = false;
    }
}
void OreKeeper::update_earning(){
    if (m_limits.earn_below == 0){
        m_earning = false;
    }else if (m_at_least < m_limits.earn_below){
        m_earning = true;
    }else if (m_at_least >= m_limits.earn_until){
        m_earning = false;
    }
}

std::string OreKeeper::to_str() const{
    std::string str = m_last_seen.to_str();
    if (m_earning){
        str += " (earning ore: at least " + std::to_string(m_at_least) +
            " now, until " + std::to_string(m_limits.earn_until) + ")";
    }
    return str;
}



}
}
}
}
