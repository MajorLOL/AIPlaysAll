/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: a made-up game, for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A memory with the same objects at the same places as in the game, and a flat world
 *  that the circle pad walks in (the camera stands askew). Only the tests use it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_PretendGame_H
#define PokemonAutomation_AIPlaysAll_UsumStory_PretendGame_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "../AIPlaysAll_UsumGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


class MadeUpWorld : public UsumRng::Console{
public:
    static constexpr uint32_t SCENES = 0x34021048;
    static constexpr uint32_t GAME = 0x33f67fe0;
    static constexpr uint32_t EVENTS = 0x33f60000;
    static constexpr uint32_t DATA = 0x33f00000;
    static constexpr uint32_t HERE = 0x33f10000;
    static constexpr uint32_t NOW = 0x33f11000;
    static constexpr uint32_t SAVE = 0x33011928;
    static constexpr uint32_t MODELS_AT = 0x33f8142c;
    static constexpr uint32_t PLAYER = 0x33f81e20;
    static constexpr uint32_t FIELD = 0x30400000;
    static constexpr uint32_t BATTLE = 0x30900000;
    static constexpr uint32_t MAP_ENTRY = 0x30410000;
    static constexpr uint32_t VIEW = 0x30420000;
    static constexpr uint32_t SHARED = 0x10002000;
    static constexpr uint32_t FIELD_RO = 0x6df000;
    static constexpr uint32_t BATTLE_RO = 0x6df000;
    static constexpr uint32_t FIELD_MENU = 0x7e0000;
    static constexpr uint32_t KEYBOARD = 0x9e0000;

    MadeUpWorld(){
        text(0x3e5884, "fnCAH3KrGIl9dgSd");
        word(0x6a599c, SCENES);
        word(0x6a59c4, GAME);
        word(GAME + 0x1c, SCENES);
        word(GAME + 0x20, EVENTS);
        word(GAME + 0x24, DATA);
        word(GAME + 0x2c, HERE);
        word(DATA + 0x04, SAVE);
        word(DATA + 0x54, 0x33fa0000);
        word(0x33fa0000, 0x64bdd0);
        word(DATA + 0xcc, MODELS_AT);
        word(MODELS_AT, 0x64c628);
        word(MODELS_AT + 0x0c, PLAYER);
        word(PLAYER, 0x64c538);
        word(SAVE, 0x64f4a0);
        word(SAVE + 0x15d8, 0x64c1cc);
        word(SAVE + 0x38e0, 0x64f384);
        word(HERE + 0x88, NOW);
        word(NOW + 0x18, PLAYER);
        word(0x6bb2e4, SHARED);
        for (uint32_t c = 0; c < 3; c++){
            //  Somebody near, somebody farther, and a place that is empty.
            const uint32_t model = 0x33f90000 + 0x1000 * c;
            word(MODELS_AT + 0x10 + 4 * c, model);
            word(model, 0x64c1e8);
            word(model + 0xbc, c == 2 ? 0 : 1);
            word(model + 0xc0, c == 2 ? 0 : 1);
        }
        person(0, 130, 1250);
        person(1, 900, 900);
        work(68, 310);
        flag(4073, true);
        field(7, 100, 1200);
        goal(true, 1100, 1700);
    }

    //  ---- The game

    void field(uint32_t zone, double x, double z){
        modules({{FIELD_RO, "FieldRo"}, {FIELD_MENU, "FieldMenu"}});
        word(SCENES, FIELD);
        word(SCENES + 4, MAP_ENTRY);
        word(SCENES + 8, 0);
        word(FIELD, FIELD_RO + 0xd5f44);
        word(FIELD + 0x3dc, FIELD_RO + 0xd735c);
        word(MAP_ENTRY, FIELD_MENU + 0x183a0);
        word(MAP_ENTRY + 0xd0, VIEW);
        word(VIEW, 0x64786c);
        state(0);
        word(NOW + 0x1c, zone);
        m_zone = zone;
        m_x = x;
        m_z = z;
        show_the_player();
    }
    void state(uint32_t value){ word(FIELD + 0x3e0, value); }
    void event(uint32_t vtable){
        word(EVENTS, vtable == 0 ? 0 : 0x33f61000);
        word(0x33f61000, vtable);
    }
    void loading(){ word(SCENES, 0); }
    void another_version(){ word(SAVE, 0x64f4b0); }
    void battle(int mine, int my_level, int other, int other_level){
        modules({{BATTLE_RO, "Battle"}});
        word(SCENES, BATTLE);
        word(SCENES + 4, 0);
        word(NOW + 0x1c, 0);
        word(BATTLE, BATTLE_RO + 0x10b278);
        word(BATTLE + 0x94, 0x30910000);
        word(0x30910000, BATTLE_RO + 0x10a528);
        word(0x30910000 + 0xd0, 0x30920000);
        fighter(0, mine, my_level);
        fighter(1, other, other_level);
    }
    void fighter(uint32_t side, int species, int level){
        const uint32_t record = 0x30002768 + 0x330 * side;
        word(0x30920004 + 0x1c * side, record);
        word(0x30920004 + 0x1c * side + 0x18, 1);
        word(record + 0x0c, (uint32_t)species | (uint32_t)(3 * level) << 16);
        word(record + 0x10, (uint32_t)(2 * level));
        word(record + 0x18, (uint32_t)level);
    }
    void goal(bool shown, float x, float z){
        word(VIEW + 0x170, 0);
        real(VIEW + 0x19c, x);
        real(VIEW + 0x1a0, z);
        word(VIEW + 0x1a4, shown);
    }
    void work(uint32_t number, uint32_t value){
        const uint32_t at = SAVE + 0x15dc + 2 * number;
        const uint32_t old = word(at & ~3u);
        word(at & ~3u, at % 4 == 0 ? (old & 0xffff0000) | value : (old & 0xffff) | value << 16);
    }
    void flag(uint32_t number, bool on){
        const uint32_t at = SAVE + 0x15dc + 2000 + number / 32 * 4;
        const uint32_t bit = 1u << (number % 32);
        word(at, on ? word(at) | bit : word(at) & ~bit);
    }
    void person(uint32_t which, float x, float z){
        real(0x33f90000 + 0x1000 * which + 0x3b0, x);
        real(0x33f90000 + 0x1000 * which + 0x3b8, z);
    }
    void keyboard(bool open){
        std::vector<std::pair<uint32_t, std::string>> all{{FIELD_RO, "FieldRo"}, {FIELD_MENU, "FieldMenu"}};
        if (open){
            all.emplace_back(KEYBOARD, "StrInput");
        }
        modules(all);
    }
    void modules(const std::vector<std::pair<uint32_t, std::string>>& all){
        for (size_t c = 0; c < all.size(); c++){
            word(all[c].first + 0x80, 0x44584946);
            word(all[c].first + 0x84, all[c].first + 0x100);
            word(all[c].first + 0x88, c + 1 < all.size() ? all[c + 1].first : 0);
            text(all[c].first + 0x100, all[c].second);
        }
    }
    //  What the player does with the real buttons, from "ms" on.
    void hold(double ms, double x, double y, uint32_t buttons = 0, int touch_x = -1, int touch_y = -1){
        m_plan.push_back({ms, [=, this]{
            m_pad_x = x;
            m_pad_y = y;
            m_buttons = buttons;
            m_touch_x = touch_x;
            m_touch_y = touch_y;
        }});
    }
    void at(double ms, std::function<void()> what){
        m_plan.push_back({ms, std::move(what)});
    }

    //  ---- The console

    virtual double now() override{ return m_now; }
    virtual void wait(double ms) override{ run_to(m_now + std::max(ms, 0.0)); }
    virtual void press(const UsumRng::Press& what, int hold_ms) override{
        m_pad_x = what.pad_x;
        m_pad_y = what.up ? 1 : what.pad_y;
        if (pressed_now){
            pressed_now(what, hold_ms);
        }
        run_to(m_now + hold_ms);
        m_pad_x = m_pad_y = 0;
        show_the_buttons();
    }
    virtual bool find_game() override{ return !gone; }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        run_to(m_now + read_ms);
        readings++;
        if (gone || (address < 0x100000 || address >= 0x34184000)){
            return false;
        }
        bytes = memory(address, size);
        ms = m_now - read_ms / 2;
        return true;
    }
    virtual bool search(uint32_t address, uint32_t length, const std::vector<uint8_t>& what, uint32_t& found) override{
        run_to(m_now + 100);
        for (auto iter = m_words.lower_bound(address); searches && iter != m_words.end() && iter->first < address + length; ++iter){
            if (memory(iter->first, 4) == what){
                found = iter->first;
                run_to(m_now + (found - address) / 1048576. * search_mb_ms);
                return true;
            }
        }
        run_to(m_now + length / 1048576. * search_mb_ms);
        return false;
    }
    virtual void log(const std::string& text, Say) override{ said += text + "\n"; }
    virtual void count(Count) override{}

    std::vector<uint8_t> memory(uint32_t address, size_t size) const{
        std::vector<uint8_t> ret(size);
        for (size_t c = 0; c < size; c++){
            const uint32_t at = address + (uint32_t)c;
            const auto iter = m_words.find(at & ~3u);
            ret[c] = iter == m_words.end() ? (uint8_t)0 : (uint8_t)(iter->second >> (8 * (at & 3)));
        }
        return ret;
    }

    void run_to(double ms){
        while (m_now < ms){
            const double next = std::min(ms, m_now + 4);
            std::stable_sort(m_plan.begin(), m_plan.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
            while (!m_plan.empty() && m_plan.front().first <= next){
                const std::function<void()> what = std::move(m_plan.front().second);
                m_plan.erase(m_plan.begin());
                what();
            }
            //  600 a second. The camera is turned by 30 degrees: "up" goes to the northeast.
            const double size = std::hypot(m_pad_x, m_pad_y);
            if (size > 0.2){
                const double yaw = std::atan2(m_pad_x, -m_pad_y) - 30 * 3.14159265358979 / 180;
                m_yaw = yaw;
                const double x = m_x + std::sin(yaw) * 0.6 * (next - m_now) * std::min(size, 1.0);
                const double z = m_z + std::cos(yaw) * 0.6 * (next - m_now) * std::min(size, 1.0);
                //  (Along a wall the player slides.)
                if (!can_stand || can_stand(x, z)){
                    m_x = x;
                    m_z = z;
                }else if (can_stand(x, m_z)){
                    m_x = x;
                }else if (can_stand(m_x, z)){
                    m_z = z;
                }
                show_the_player();
                if (walked){
                    walked(m_x, m_z);
                }
            }
            m_now = next;
            show_the_buttons();
        }
    }

    std::string said;
    int readings = 0;
    //  How long one reading takes. (Over Wi-Fi from a real 2DS: almost 100.)
    double read_ms = 6;
    //  And to search one MB. (On that 2DS: 230.) False: it cannot search.
    double search_mb_ms = 0;
    bool searches = true;
    bool gone = false;

    //  What a test adds to the game: what the buttons of the program do, where the walls
    //  are, and what happens where the player comes (a door, somebody who starts to talk).
    std::function<void(const UsumRng::Press&, int hold_ms)> pressed_now;
    std::function<bool(double x, double z)> can_stand;
    std::function<void(double x, double z)> walked;

    uint32_t word(uint32_t address) const{
        const auto iter = m_words.find(address);
        return iter == m_words.end() ? 0 : iter->second;
    }
    void word(uint32_t address, uint32_t value){ m_words[address] = value; }
    void real(uint32_t address, float value){
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        word(address, bits);
    }
    void text(uint32_t address, const std::string& value){
        for (size_t c = 0; c <= value.size(); c += 4){
            uint32_t letters = 0;
            for (size_t i = 0; i < 4 && c + i < value.size(); i++){
                letters |= (uint32_t)(uint8_t)value[c + i] << (8 * i);
            }
            word(address + (uint32_t)c, letters);
        }
    }
    void show_the_player(){
        real(PLAYER + 0x3b0, (float)m_x);
        real(PLAYER + 0x3b4, 290.5f);
        real(PLAYER + 0x3b8, (float)m_z);
        real(PLAYER + 0x428, (float)std::sin(m_yaw / 2));
        real(PLAYER + 0x430, (float)std::cos(m_yaw / 2));
    }
    void show_the_buttons(){
        m_index = (m_index + 1) % 8;
        word(SHARED + 0x10, m_index);
        word(SHARED + 0x28 + 16 * m_index, m_buttons);
        const auto side = [](double value){ return (uint32_t)(uint16_t)(int16_t)std::lround(value * 156); };
        word(SHARED + 0x28 + 16 * m_index + 12, side(m_pad_x) | side(m_pad_y) << 16);
        word(SHARED + 0xb8, m_index);
        word(SHARED + 0xc8 + 8 * m_index, m_touch_x < 0 ? 0 : (uint32_t)m_touch_x | (uint32_t)m_touch_y << 16);
        word(SHARED + 0xcc + 8 * m_index, m_touch_x >= 0);
    }

protected:
    std::map<uint32_t, uint32_t> m_words;
    std::vector<std::pair<double, std::function<void()>>> m_plan;
    double m_now = 0;
    uint32_t m_zone = 0;
    double m_x = 0;
    double m_z = 0;
    double m_yaw = 0;
    double m_pad_x = 0;
    double m_pad_y = 0;
    uint32_t m_buttons = 0;
    int m_touch_x = -1;
    int m_touch_y = -1;
    uint32_t m_index = 0;
};


struct Checks{
    std::string failures;
    void operator()(bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};
inline bool near_to(double a, double b, double most = 1){
    return std::abs(a - b) <= most;
}


}
}
}
#endif
