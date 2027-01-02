/*  PokemonSwSh AutoStory: a made-up game for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <numbers>
#include <utility>
#include "CommonFramework/GlobalAutoPaths.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace StoryTests{

using namespace std::chrono_literals;


void MadeUpGame::start(const Trigger& trigger){
    showing = trigger.what;
    boxes = trigger.boxes;
    turns = trigger.turns;
    slot = BATTLE_SLOT_FIGHT;
    m_shown_at = m_now;
    if (free_camera && showing == Showing::BATTLE){
        camera = facing;
    }
}
void MadeUpGame::start_text(size_t text_boxes){
    start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = text_boxes});
}
void MadeUpGame::start_battle(size_t battle_turns){
    start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::BATTLE, .turns = battle_turns});
}

void MadeUpGame::press(Button button, Milliseconds hold, Milliseconds release){
    m_scope.throw_if_cancelled();
    on_button(button);
    pass(hold + release);
}
void MadeUpGame::dpad(DpadPosition direction, Milliseconds hold, Milliseconds release){
    const int down = direction == DPAD_DOWN ? 1 : direction == DPAD_UP ? -1 : 0;
    const int right = direction == DPAD_RIGHT ? 1 : direction == DPAD_LEFT ? -1 : 0;
    switch (showing){
    case Showing::BATTLE:
        slot = (slot + 4 + (size_t)down) % 4;
        break;
    case Showing::MOVES:
        move = (move + 4 + (size_t)down) % 4;
        break;
    case Showing::X_MENU:
        tile = (tile + X_MENU_TILES + (size_t)right + (size_t)down * X_MENU_COLUMNS) % X_MENU_TILES;
        break;
    case Showing::OPTIONS:
        option_row += (size_t)down;
        if (right != 0){
            options[option_row] = right > 0 ? StoryOptionsColumn::RIGHT : StoryOptionsColumn::LEFT;
        }
        break;
    default:
        break;
    }
    pass(hold + release);
}
void MadeUpGame::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace){
    if (duration <= 150ms){
        if (showing == Showing::WORLD){
            facing = std::fmod(camera + degrees + 720, 360);
        }
        pass(duration);
    }else{
        hold_stick(degrees, duration, [](const StoryWalkFrame&){ return false; });
    }
    pass(release);
}
void MadeUpGame::wait(Milliseconds duration){
    m_scope.throw_if_cancelled();
    pass(duration);
}

StoryScreen MadeUpGame::read_screen(){
    StoryScreen ret;
    switch (showing){
    case Showing::WORLD:
        ret.y_comm = true;
        break;
    case Showing::X_MENU:
        ret.main_menu = true;
        ret.menu_tile = tile;
        break;
    case Showing::OPTIONS:
        ret.options = true;
        ret.options_row = std::min<size_t>(option_row, 6);
        ret.options_column = options.contains(option_row) ? options[option_row] : StoryOptionsColumn::MIDDLE;
        break;
    case Showing::SAVE_PROMPT:
        ret.save = StorySaveScreen::PROMPT;
        break;
    case Showing::SAVING:
        ret.save = StorySaveScreen::SAVING_OR_DONE;
        break;
    case Showing::TEXT:
        ret.dialog = m_battle_ends ? StoryDialog::BLACK : StoryDialog::WHITE;
        break;
    case Showing::FADE:
        ret.fade = StoryFade::BLACK;
        break;
    case Showing::WHITE_FADE:
        ret.fade = StoryFade::WHITE;
        break;
    case Showing::BATTLE:
        ret.battle_slot = slot;
        break;
    case Showing::TITLE:
    case Showing::PAGE:
    case Showing::MOVES:
    case Showing::UNKNOWN:
        break;
    }
    return ret;
}
std::optional<size_t> MadeUpGame::read_move_slot(){
    return reads_moves && showing == Showing::MOVES ? std::optional<size_t>(move) : std::nullopt;
}
BattleView MadeUpGame::read_battle(){
    BattleView ret;
    switch (showing){
    case Showing::BATTLE:
        ret.scene = BattleScene::MENU;
        ret.row = slot;
        ret.rows = 4;
        break;
    case Showing::MOVES:
        ret.scene = BattleScene::MOVES;
        ret.row = move;
        ret.rows = 4;
        break;
    case Showing::TEXT:
        ret.scene = BattleScene::TEXT;
        break;
    case Showing::PAGE:
        if (tile == X_MENU_POKEMON){
            ret.scene = BattleScene::PARTY;
            ret.party_hp[0] = lead_hp;
        }
        return ret;
    default:
        return ret;
    }
    if (shows_bars && (showing != Showing::TEXT || m_battle_ends)){
        ret.own_hp = m_battle_ends && loses ? 0 : 0.6;
        ret.opponent_hp = m_battle_ends && !loses ? 0 : 0.4;
    }
    return ret;
}
std::string MadeUpGame::read_text_box(){
    if (!m_battle_ends || !shows_texts){
        return "";
    }
    return loses ? "You gave 1,200 to the winner..." : "You got 9,600 for winning!";
}
StoryGoal MadeUpGame::read_goal(){
    StoryGoal ret;
    if (showing != Showing::X_MENU || goal.empty()){
        return ret;
    }
    ret.text = goal;
    for (size_t c = 0; c < 200; c++){
        const char letter = goal[c % goal.size()];
        ret.ink.emplace_back((float)(((size_t)letter * (c + 7) * 31) % 101) / 100);
    }
    return ret;
}
std::optional<size_t> MadeUpGame::read_lead_level(){
    return showing == Showing::PAGE && tile == X_MENU_POKEMON && lead_level > 0
        ? std::optional<size_t>(lead_level)
        : std::nullopt;
}
std::optional<StoryAreaBanner> MadeUpGame::read_area_banner(){
    const Milliseconds since = m_now - m_area_since;
    if (m_area.empty() || showing != Showing::WORLD || since < 500ms || since > 4500ms){
        return std::nullopt;
    }
    if (std::optional<StoryAreaBanner> known = banner_of_area(m_area)){
        return known;
    }
    //  Of an area whose banner the program does not know.
    StoryAreaBanner ret{.width = 0.02 * (double)m_area.size(), .profile = {}};
    for (size_t c = 0; c < ret.profile.size(); c++){
        ret.profile[c] = 0.4 + (double)((size_t)m_area[c % m_area.size()] * (c + 3) % 13) / 10;
    }
    return ret;
}
std::string MadeUpGame::read_area_name(){
    return is_english() && read_area_banner() ? m_area : "";
}

double MadeUpGame::random(){
    seed = seed * 1664525 + 1013904223;
    return (double)(seed >> 8) / (1 << 24);
}

bool MadeUpGame::hold_stick(
    double degrees, Milliseconds duration,
    const std::function<bool(const StoryWalkFrame& frame)>& stop
){
    const int64_t gap = frame_gap.count();
    std::vector<GroundMotion> motions;
    //  A walk starts a bit late, and is not always as fast.
    double late_start = noise == 0 ? 0 : noise * 80 * random();
    const double pace = noise == 0 ? 1 : 1 + noise * 0.05 * (2 * random() - 1);
    for (int64_t ms = 0; ms < duration.count(); ms += gap){
        m_scope.throw_if_cancelled();
        const int64_t step_ms = std::min(gap, duration.count() - ms);
        const double old_x = x;
        const double old_y = y;
        const double lost = std::min(late_start, (double)step_ms);
        late_start -= lost;
        step(degrees, ((double)step_ms - lost) * pace);
        m_now += Milliseconds(step_ms);

        GroundMotion motion{.response = 0.9, .speed = std::hypot(x - old_x, y - old_y) / (double)step_ms * 0.2};
        if (motion.speed > 0){
            const double heading = std::atan2(x - old_x, y - old_y) * 180 / std::numbers::pi;
            motion.heading = std::fmod(heading - camera + 1080, 360);
        }
        if (noise > 0){
            motion.speed *= 1 + noise * 0.4 * (2 * random() - 1);
            if (motion.heading){
                motion.heading = std::fmod(*motion.heading + noise * 12 * (2 * random() - 1) + 360, 360);
            }
            motion.response = random() < 0.05 * noise ? 0.1 : motion.response;
        }
        motions.push_back(motion);
        if (ms + step_ms > duration.count() - unseen_end.count()){
            continue;
        }
        const size_t late = (size_t)((frame_delay.count() + gap - 1) / gap);
        const StoryScreen screen = read_screen();
        if (stop(StoryWalkFrame{
            .at_ms = (double)m_now.count(),
            .motion = motions.size() > late ? motions[motions.size() - 1 - late] : GroundMotion{.response = 0.9},
            .left_overworld = screen.dialog_or_fade() || screen.battle_slot,
            .area = read_area_banner(),
        })){
            return true;
        }
    }
    return false;
}
bool MadeUpGame::watch(Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>& stop){
    for (Milliseconds passed = 0ms; passed < duration; passed += frame_gap){
        m_scope.throw_if_cancelled();
        pass(frame_gap);
        GroundMotion motion{.response = 0.9, .speed = 0};
        if (m_now < climbs_until){
            motion.speed = 0.2;
            motion.heading = 0;
        }
        const StoryScreen screen = read_screen();
        if (stop(StoryWalkFrame{
            .at_ms = (double)m_now.count(),
            .motion = motion,
            .left_overworld = screen.dialog_or_fade() || screen.battle_slot,
            .area = read_area_banner(),
        })){
            return true;
        }
    }
    return false;
}
void MadeUpGame::turn_camera(double stick_x, Milliseconds hold, Milliseconds release){
    m_scope.throw_if_cancelled();
    if (showing == Showing::WORLD){
        //  A full turn takes 3.9 seconds.
        camera = std::fmod(camera + stick_x * (double)hold.count() / 10.8 + 3600, 360);
    }
    pass(hold + release);
}


void MadeUpGame::pass(Milliseconds duration){
    m_now += duration;
    if ((showing == Showing::FADE || showing == Showing::WHITE_FADE) && m_now - m_shown_at > 1500ms){
        showing = Showing::WORLD;
    }
    if (showing == Showing::SAVING && m_now - m_shown_at > 3000ms){
        showing = Showing::WORLD;
        saves++;
        m_deaf_until = m_shown_at + 3000ms + deaf_after_save;
    }
}

bool MadeUpGame::blocked(double at_x, double at_y) const{
    return std::any_of(walls.begin(), walls.end(), [&](const Wall& wall){
        return wall.x0 <= at_x && at_x <= wall.x1 && wall.y0 <= at_y && at_y <= wall.y1;
    });
}
void MadeUpGame::step(double degrees, double ms){
    if (showing != Showing::WORLD || m_now < climbs_until){
        return;
    }
    facing = std::fmod(camera + degrees + 720, 360);
    const double radians = facing * std::numbers::pi / 180;
    const double distance = on_bike ? ms * bike_speed : ms;
    walk(std::sin(radians) * distance, std::cos(radians) * distance);
}
void MadeUpGame::load(){
    m_area.clear();
    walk(0, 0);
}
void MadeUpGame::walk(double dx, double dy){
    if (!blocked(x + dx, y + dy)){
        x += dx;
        y += dy;
    }else if (std::abs(dx) > 1e-6 && !blocked(x + dx, y)){
        x += dx;
    }else if (std::abs(dy) > 1e-6 && !blocked(x, y + dy)){
        y += dy;
    }

    std::string area;
    for (const Area& candidate : areas){
        if (candidate.x0 <= x && x <= candidate.x1 && candidate.y0 <= y && y <= candidate.y1){
            area = candidate.name;
        }
    }
    if (area != m_area){
        m_area = std::move(area);
        m_area_since = m_now;
    }

    for (Trigger& trigger : triggers){
        if (!trigger.used && trigger.x0 <= x && x <= trigger.x1 && trigger.y0 <= y && y <= trigger.y1){
            trigger.used = true;
            start(trigger);
            return;
        }
    }
    if (on_step){
        on_step();
    }
}

void MadeUpGame::on_button(Button button){
    if (m_now < m_deaf_until){
        return;
    }
    switch (showing){
    case Showing::TITLE:
        //  It takes a button from its fourth press on.
        if (button == BUTTON_A && m_now >= 12000ms){
            start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
        }
        break;
    case Showing::WORLD:
        if (button == BUTTON_X){
            showing = Showing::X_MENU;
        }else if (button == BUTTON_PLUS){
            on_bike = !on_bike;
        }else if (button == BUTTON_A && talk){
            talk();
        }
        break;
    case Showing::X_MENU:
        if (button == BUTTON_B){
            showing = Showing::WORLD;
        }else if (button == BUTTON_R){
            showing = Showing::SAVE_PROMPT;
        }else if (button == BUTTON_A){
            showing = tile == options_tile ? Showing::OPTIONS : Showing::PAGE;
            option_row = 0;
        }
        break;
    case Showing::OPTIONS:
    case Showing::PAGE:
        if (button == BUTTON_B){
            showing = Showing::X_MENU;
        }
        break;
    case Showing::SAVE_PROMPT:
        if (button == BUTTON_A){
            showing = Showing::SAVING;
            m_shown_at = m_now;
        }else if (button == BUTTON_B){
            showing = Showing::X_MENU;
        }
        break;
    case Showing::TEXT:
        if (button == BUTTON_A || button == BUTTON_B){
            if (--boxes == 0){
                showing = m_back_to_moves ? Showing::MOVES : Showing::WORLD;
                m_back_to_moves = false;
                if (std::exchange(m_battle_ends, false) && battle_over){
                    battle_over(loses);
                }
            }
        }
        break;
    case Showing::BATTLE:
        if (button == BUTTON_A && slot == BATTLE_SLOT_FIGHT){
            showing = Showing::MOVES;
        }else if (button == BUTTON_A && slot == BATTLE_SLOT_RUN && turns == 0){
            fled++;
            showing = Showing::TEXT;
            boxes = 1;
        }
        break;
    case Showing::MOVES:
        if (button == BUTTON_B){
            showing = Showing::BATTLE;
        }else if (button == BUTTON_A){
            if (move == empty_move){
                showing = Showing::TEXT;
                boxes = 1;
                m_back_to_moves = true;
                break;
            }
            moves_used.push_back(move);
            showing = Showing::BATTLE;
            if (turns <= 1){
                showing = Showing::TEXT;
                boxes = end_boxes;
                m_battle_ends = true;
            }
            turns -= turns > 0;
        }
        break;
    case Showing::SAVING:
    case Showing::FADE:
    case Showing::WHITE_FADE:
    case Showing::UNKNOWN:
        break;
    }
}


std::string text_of(const StoryResult& result){
    return result ? std::format("{}", *result) : "done";
}
std::string code_of(const StoryResult& result){
    return result ? result->code : "done";
}

std::optional<std::string> frames_folder(const std::string& name){
    std::string folder = "PokemonSwSh/AutoStoryScreens/" + name + "/";
    return std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + folder)
        ? std::optional<std::string>(std::move(folder))
        : std::nullopt;
}
std::vector<std::string> files_in(const std::string& folder){
    std::vector<std::string> ret;
    for (const auto& entry : std::filesystem::directory_iterator(UNIT_TEST_RESOURCE_PATH() + folder)){
        ret.push_back(entry.path().filename().string());
    }
    std::sort(ret.begin(), ret.end());
    return ret;
}



}
}
}
}
