/*  AIPlaysAll Pokemon Ruby and Sapphire: the Jirachi of the bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "AIPlaysAll_PokemonWishmaker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint16_t WISHMKR_ID = 20043;

uint32_t next_random(uint32_t state){
    return state * 0x41C64E6D + 0x6073;
}

//  Where things are in the first part of the save.
constexpr size_t AT_GENDER = 0x08;
constexpr size_t AT_TRAINER_ID = 0x0A;
constexpr size_t AT_SECRET_ID = 0x0C;
constexpr size_t AT_HOURS = 0x0E;
constexpr size_t AT_MINUTES = 0x10;
constexpr size_t AT_SECONDS = 0x11;
constexpr size_t AT_FRAMES = 0x12;
constexpr size_t AT_BUTTONS = 0x13;
constexpr size_t AT_OPTIONS = 0x14;
constexpr size_t AT_OWNED = 0x28;
constexpr size_t AT_SEEN = 0x5C;
constexpr size_t AT_CLOCK_OFFSET = 0x98;
constexpr size_t AT_BERRY_TIME = 0xA0;

constexpr uint16_t OPTION_STEREO = 1 << 8;
constexpr uint16_t OPTION_SET = 1 << 9;
constexpr uint16_t OPTION_NO_SCENE = 1 << 10;
constexpr int WINDOW_FRAMES = 20;

uint16_t get16(const uint8_t* data){
    return (uint16_t)(data[0] | data[1] << 8);
}
uint32_t get32(const uint8_t* data){
    return (uint32_t)get16(data) | (uint32_t)get16(data + 2) << 16;
}
void set16(uint8_t* data, uint16_t value){
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

uint32_t sum_of(const uint8_t* data, size_t size){
    uint32_t sum = 0;
    for (size_t c = 0; c + 4 <= size; c += 4){
        sum += get32(data + c);
    }
    return sum;
}
uint16_t fold(uint32_t sum){
    return (uint16_t)((sum >> 16) + sum);
}

//  What a play time adds to the sum.
uint32_t sum_of_play_time(int64_t frames){
    const uint32_t hours = (uint32_t)(frames / PLAY_FRAMES_PER_HOUR);
    const uint32_t minutes = (uint32_t)(frames / PLAY_FRAMES_PER_MINUTE % 60);
    const uint32_t seconds = (uint32_t)(frames / 60 % 60);
    const uint32_t rest = (uint32_t)(frames % 60);
    return (hours << 16) + minutes + (seconds << 8) + (rest << 16);
}

//  The letters of the game. -1: it does not have this one.
int letter(char c){
    if (c >= 'A' && c <= 'Z') return 0xBB + (c - 'A');
    if (c >= 'a' && c <= 'z') return 0xD5 + (c - 'a');
    if (c >= '0' && c <= '9') return 0xA1 + (c - '0');
    switch (c){
    case ' ':   return 0x00;
    case '!':   return 0xAB;
    case '?':   return 0xAC;
    case '.':   return 0xAD;
    case '-':   return 0xAE;
    case '\'':  return 0xB4;
    case ',':   return 0xB8;
    case '/':   return 0xBA;
    default:    return -1;
    }
}

void set_bit(uint8_t* bits, int number){
    bits[(number - 1) / 8] |= (uint8_t)(1 << ((number - 1) % 8));
}

std::string iv_text(const XdStats& stats){
    std::string ret;
    for (size_t c = 0; c < stats.size(); c++){
        ret += (c == 0 ? "" : "/") + std::to_string(stats[c]);
    }
    return ret;
}

}



//
//  The Jirachi
//

WishmakerJirachi wishmaker_jirachi(uint16_t checksum){
    std::array<uint16_t, 5> numbers;
    uint32_t state = checksum;
    for (uint16_t& number : numbers){
        state = next_random(state);
        number = (uint16_t)(state >> 16);
    }

    WishmakerJirachi ret;
    ret.checksum = checksum;
    ret.pid = (uint32_t)numbers[0] << 16 | numbers[1];
    ret.nature = (int)(ret.pid % 25);
    ret.shiny = (WISHMKR_ID ^ numbers[0] ^ numbers[1]) < 8;
    //  Two numbers with three IVs each: HP, Attack, Defense, and Speed, Sp. Atk,
    //  Sp. Def.
    ret.ivs = {
        numbers[2] & 31, numbers[2] >> 5 & 31, numbers[2] >> 10 & 31,
        numbers[3] >> 5 & 31, numbers[3] >> 10 & 31, numbers[3] & 31
    };
    ret.ganlon = (numbers[4] / 3 & 1) != 0;

    //  Level 5, and 100 for each of the base stats. The natures count Speed
    //  before Sp. Atk.
    const int up = ret.nature / 5;
    const int down = ret.nature % 5;
    static const int ORDER[6] = {-1, 0, 1, 3, 4, 2};
    for (size_t c = 0; c < 6; c++){
        const int value = (200 + ret.ivs[c]) * 5 / 100;
        if (c == 0){
            ret.stats[c] = value + 5 + 10;
            continue;
        }
        int percent = 100;
        if (up != down){
            percent += ORDER[c] == up ? 10 : ORDER[c] == down ? -10 : 0;
        }
        ret.stats[c] = (value + 5) * percent / 100;
    }
    return ret;
}
std::string WishmakerJirachi::to_str() const{
    return xd_nature_names()[(size_t)nature] + ", IVs " + iv_text(ivs) + (ganlon ? ", Ganlon Berry" : ", Salac Berry");
}

const std::array<uint16_t, 9>& wishmaker_shiny_checksums(){
    static const std::array<uint16_t, 9> checksums{
        0x353D, 0x3D60, 0x7236, 0x7360, 0x9359, 0xA030, 0xCF37, 0xECDD, 0xF500
    };
    return checksums;
}



//
//  The save
//

std::string play_time_text(int64_t frames){
    char text[64];
    std::snprintf(
        text, sizeof(text), "%d:%02d:%02d and %d frames",
        (int)(frames / PLAY_FRAMES_PER_HOUR), (int)(frames / PLAY_FRAMES_PER_MINUTE % 60),
        (int)(frames / 60 % 60), (int)(frames % 60)
    );
    return text;
}
int64_t read_play_time(const std::string& text){
    int64_t parts[4] = {0, 0, 0, 0};
    size_t count = 0;
    bool digit = false;
    for (char c : text){
        if (c >= '0' && c <= '9'){
            if (!digit && ++count > 4){
                return -1;
            }
            digit = true;
            int64_t& part = parts[count - 1];
            part = part * 10 + (c - '0');
            if (part > 999){
                return -1;
            }
        }else if (c == ':' || c == '.' || c == ' ' || c == ','){
            digit = false;
        }else{
            return -1;
        }
    }
    if (count < 2 || parts[1] > 59 || parts[2] > 59 || parts[3] > 59){
        return -1;
    }
    return parts[0] * PLAY_FRAMES_PER_HOUR + parts[1] * PLAY_FRAMES_PER_MINUTE + parts[2] * 60 + parts[3];
}

bool wishmaker_block(const WishmakerSave& save, WishmakerBlock& block){
    block.fill(0);

    if (save.name.empty() || save.name.size() > 7){
        return false;
    }
    std::fill(block.begin(), block.begin() + 8, (uint8_t)0xFF);
    for (size_t c = 0; c < save.name.size(); c++){
        const int value = letter(save.name[c]);
        if (value < 0){
            return false;
        }
        block[c] = (uint8_t)value;
    }
    block[AT_GENDER] = save.girl ? 1 : 0;
    set16(&block[AT_TRAINER_ID], save.trainer_id);
    set16(&block[AT_SECRET_ID], save.secret_id);

    block[AT_BUTTONS] = (uint8_t)save.buttons;
    set16(&block[AT_OPTIONS], (uint16_t)(
        save.text_speed | (save.frame - 1) << 3
        | (save.stereo ? OPTION_STEREO : 0) | (save.set_style ? OPTION_SET : 0) | (save.scene ? 0 : OPTION_NO_SCENE)
    ));

    //  Treecko, Torchic, Mudkip, and the one that the rival takes: the one that is
    //  strong against it.
    const int starters[3] = {252, 255, 258};
    set_bit(&block[AT_OWNED], starters[save.starter]);
    set_bit(&block[AT_SEEN], starters[save.starter]);
    set_bit(&block[AT_SEEN], starters[(save.starter + 1) % 3]);
    set_bit(&block[AT_SEEN], 261);
    for (int number : save.also_seen){
        if (number >= 1 && number <= 386){
            set_bit(&block[AT_SEEN], number);
        }
    }

    //  An empty battery: the clock in the cartridge stays on 0:00 of day 1. The
    //  save has the difference with the time that was chosen, and that time.
    int minutes = 24 * 60 - (save.clock_hour * 60 + save.clock_minute);
    set16(&block[AT_CLOCK_OFFSET], (uint16_t)(minutes / (24 * 60)));
    minutes %= 24 * 60;
    block[AT_CLOCK_OFFSET + 2] = (uint8_t)(minutes / 60);
    block[AT_CLOCK_OFFSET + 3] = (uint8_t)(minutes % 60);
    block[AT_BERRY_TIME + 2] = (uint8_t)save.clock_hour;
    block[AT_BERRY_TIME + 3] = (uint8_t)save.clock_minute;
    return true;
}
void set_play_time(WishmakerBlock& block, int64_t frames){
    set16(&block[AT_HOURS], (uint16_t)(frames / PLAY_FRAMES_PER_HOUR));
    block[AT_MINUTES] = (uint8_t)(frames / PLAY_FRAMES_PER_MINUTE % 60);
    block[AT_SECONDS] = (uint8_t)(frames / 60 % 60);
    block[AT_FRAMES] = (uint8_t)(frames % 60);
}
int64_t get_play_time(const WishmakerBlock& block){
    return get16(&block[AT_HOURS]) * PLAY_FRAMES_PER_HOUR + block[AT_MINUTES] * PLAY_FRAMES_PER_MINUTE
        + block[AT_SECONDS] * 60 + block[AT_FRAMES];
}
uint16_t wishmaker_checksum(const WishmakerBlock& block){
    return fold(sum_of(block.data(), block.size()));
}

bool read_wishmaker_block(const std::vector<uint8_t>& file, WishmakerBlock& block, std::string& error){
    //  Two saves of 14 parts, one after the other; the part that is written first
    //  is another one each time.
    constexpr size_t PART = 0x1000;
    constexpr size_t PARTS = 14;
    constexpr uint32_t MARK = 0x08012025;
    if (file.size() < 2 * PARTS * PART){
        error = "the file is too small: a save of these games is 128 KB";
        return false;
    }
    bool found = false;
    uint32_t newest = 0;
    for (size_t part = 0; part < 2 * PARTS; part++){
        const uint8_t* data = file.data() + part * PART;
        if (get16(data + 0xFF4) != 0 || get32(data + 0xFF8) != MARK){
            continue;
        }
        if (get16(data + 0xFF6) != fold(sum_of(data, WISHMAKER_BLOCK_SIZE))){
            continue;
        }
        const uint32_t count = get32(data + 0xFFC);
        if (!found || (int32_t)(count - newest) > 0){
            found = true;
            newest = count;
            std::copy(data, data + WISHMAKER_BLOCK_SIZE, block.begin());
        }
    }
    if (!found){
        error = "there is no save of Pokemon Ruby or Sapphire in the file";
    }
    return found;
}

std::vector<uint16_t> wishmaker_secret_ids(uint16_t trainer_id){
    //  One number every frame. It takes at least a minute to get through the words
    //  of the professor and the name; nobody needs ten.
    constexpr uint32_t EMPTY_BATTERY = 0x5A0;
    constexpr int FIRST = 1500;
    constexpr int USUAL_FIRST = 3000;
    constexpr int USUAL_LAST = 15000;
    constexpr int LAST = 40000;
    std::vector<uint16_t> ret;
    size_t usual = 0;
    uint32_t state = EMPTY_BATTERY;
    for (int c = 1; c <= LAST; c++){
        const uint16_t before = (uint16_t)(state >> 16);
        state = next_random(state);
        if (c < FIRST || (uint16_t)(state >> 16) != trainer_id){
            continue;
        }
        if (c >= USUAL_FIRST && c <= USUAL_LAST){
            ret.insert(ret.begin() + (std::ptrdiff_t)usual++, before);
        }else{
            ret.emplace_back(before);
        }
    }
    return ret;
}



//
//  When to save
//

namespace{

//  The sum without the play time.
uint32_t sum_without_play_time(WishmakerBlock block){
    set_play_time(block, 0);
    return sum_of(block.data(), block.size());
}

bool is_wanted(uint16_t checksum, int nature){
    for (uint16_t shiny : wishmaker_shiny_checksums()){
        if (shiny == checksum){
            return nature < 0 || wishmaker_jirachi(checksum).nature == nature;
        }
    }
    return false;
}

//  The first one, or -1.
int64_t first_moment(uint32_t sum, int nature, int64_t from, int64_t to){
    for (int64_t frames = from; frames <= to; frames++){
        if (is_wanted(fold(sum + sum_of_play_time(frames)), nature)){
            return frames;
        }
    }
    return -1;
}

}

std::vector<WishmakerMoment> wishmaker_moments(
    const WishmakerBlock& block, int nature, int64_t from, int64_t to
){
    std::vector<WishmakerMoment> ret;
    const uint32_t sum = sum_without_play_time(block);
    for (int64_t frames = from;; frames++){
        frames = first_moment(sum, nature, frames, to);
        if (frames < 0){
            return ret;
        }
        ret.push_back({frames, wishmaker_jirachi(fold(sum + sum_of_play_time(frames)))});
    }
}

std::string WishmakerOptions::to_str() const{
    return std::string("BATTLE SCENE ") + (scene ? "ON" : "OFF") + ", BATTLE STYLE " + (set_style ? "SET" : "SHIFT")
        + ", SOUND " + (stereo ? "STEREO" : "MONO") + ", FRAME TYPE " + std::to_string(frame);
}

std::vector<WishmakerOptions> wishmaker_other_options(
    const WishmakerBlock& block, int nature, int64_t from, int64_t to
){
    const uint16_t now = get16(&block[AT_OPTIONS]);
    const int64_t best = first_moment(sum_without_play_time(block), nature, from, to);
    if (best >= 0){
        to = best - 1;
    }

    std::vector<WishmakerOptions> ret;
    for (int c = 0; c < 8 * WINDOW_FRAMES; c++){
        WishmakerOptions options;
        options.frame = c / 8 + 1;
        options.scene = (c & 1) == 0;
        options.set_style = (c & 2) != 0;
        options.stereo = (c & 4) != 0;
        const uint16_t value = (uint16_t)(
            (now & 7) | (options.frame - 1) << 3
            | (options.stereo ? OPTION_STEREO : 0) | (options.set_style ? OPTION_SET : 0)
            | (options.scene ? 0 : OPTION_NO_SCENE)
        );
        if (value == now){
            continue;
        }
        WishmakerBlock other = block;
        set16(&other[AT_OPTIONS], value);
        const uint32_t sum = sum_without_play_time(other);
        const int64_t frames = first_moment(sum, nature, from, to);
        if (frames >= 0){
            options.moment = {frames, wishmaker_jirachi(fold(sum + sum_of_play_time(frames)))};
            ret.push_back(options);
        }
    }
    std::stable_sort(ret.begin(), ret.end(), [](const WishmakerOptions& a, const WishmakerOptions& b){
        return a.moment.frames < b.moment.frames;
    });
    return ret;
}

std::vector<int64_t> wishmaker_frames_off(
    const WishmakerBlock& block, int64_t planned, const WishmakerSeen& seen, int64_t most
){
    const uint32_t sum = sum_without_play_time(block);
    std::vector<int64_t> ret;
    for (int64_t c = 0; c <= 2 * most; c++){
        //  0, 1, -1, 2, -2, ...
        const int64_t off = (c + 1) / 2 * (c % 2 == 0 ? -1 : 1);
        if (planned + off < 0){
            continue;
        }
        const WishmakerJirachi jirachi = wishmaker_jirachi(fold(sum + sum_of_play_time(planned + off)));
        bool fits =
            (seen.nature < 0 || seen.nature == jirachi.nature)
            && (!seen.ganlon || *seen.ganlon == jirachi.ganlon);
        for (size_t s = 0; s < 6; s++){
            fits &= seen.stats[s] < 0 || seen.stats[s] == jirachi.stats[s];
        }
        if (fits){
            ret.emplace_back(off);
        }
    }
    return ret;
}



//
//  The play time, to the frame
//

namespace{

//  Four cells for a frame.
constexpr double CELL = 0.25 / GBA_FPS;
constexpr double MINUTE = (double)PLAY_FRAMES_PER_MINUTE / GBA_FPS;
//  So much of the presses is a frame or more away from where it should be. The
//  rest of the chance is for a press that went completely wrong.
constexpr double JITTER_FRAMES = 0.6;
constexpr double WRONG = 0.001;
//  How far a clock can run off in a second, in seconds.
constexpr double DRIFT = 20e-6;

}

PlayClock::PlayClock(){}

double PlayClock::quantile(double part) const{
    double sum = 0;
    for (size_t c = 0; c < m_cells.size(); c++){
        const double before = sum;
        sum += m_cells[c];
        if (sum >= part){
            return m_first + ((double)c + (part - before) / std::max(m_cells[c], 1e-12)) * CELL;
        }
    }
    return m_first + (double)m_cells.size() * CELL;
}

bool PlayClock::add(double when, int64_t minutes){
    if (m_looks == 0){
        //  It showed 0:00 for the first time between "minutes" and "minutes + 1"
        //  minutes ago.
        m_first = when - (double)(minutes + 1) * MINUTE;
        m_cells.assign((size_t)std::ceil(MINUTE / CELL), 1. / std::ceil(MINUTE / CELL));
        m_looks = 1;
        m_last_look = when;
        return true;
    }

    std::vector<double> cells = m_cells;

    //  Both clocks run a little differently.
    const double spread = DRIFT * std::max(0., when - m_last_look) / CELL;
    if (spread > 0 && cells.size() > 2){
        const double side = std::min(0.25, spread * spread / 2);
        for (size_t c = 0; c < cells.size(); c++){
            const double left = c == 0 ? 0 : m_cells[c - 1];
            const double right = c + 1 == cells.size() ? 0 : m_cells[c + 1];
            cells[c] = m_cells[c] * (1 - 2 * side) + (left + right) * side;
        }
    }

    double sum = 0;
    for (size_t c = 0; c < cells.size(); c++){
        const double zero = m_first + ((double)c + 0.5) * CELL;
        //  Frames after the start of the minute that was shown, and before its end.
        const double after = (when - zero - (double)minutes * MINUTE) * GBA_FPS;
        const double before = (double)PLAY_FRAMES_PER_MINUTE - after;
        const double likely = 1. / (1. + std::exp(-std::min(after, before) / (JITTER_FRAMES / 2)));
        cells[c] *= WRONG + (1 - WRONG) * likely;
        sum += cells[c];
    }
    //  Nearly impossible: it was read wrong.
    if (sum < 5 * WRONG){
        return false;
    }
    for (double& cell : cells){
        cell /= sum;
    }
    m_cells = std::move(cells);
    m_looks++;
    m_last_look = when;
    return true;
}

double PlayClock::next(double earliest) const{
    if (m_looks == 0){
        return earliest;
    }
    //  A change of the minute, if the middle of what it still can be is right.
    const double zero = middle();
    return zero + std::ceil((earliest - zero) / MINUTE) * MINUTE;
}
double PlayClock::error_frames() const{
    return m_looks == 0 ? 1e9 : (quantile(0.75) - quantile(0.25)) / 2 * GBA_FPS;
}
bool PlayClock::ready() const{
    return m_looks > 0 && (quantile(0.97) - quantile(0.03)) / 2 * GBA_FPS < 1.0;
}

double PlayClock::press_for(int64_t frames) const{
    //  A press of A on SAVE at "zero + n frames" makes the window read play time n,
    //  SAVE_WINDOW_FRAMES later. The last A is SAVE_FRAMES before the save. In the
    //  middle of the frame, so that it can be half a frame early or late.
    return middle() + ((double)(frames - SAVE_FRAMES + SAVE_WINDOW_FRAMES) + 0.5) / GBA_FPS;
}
int64_t PlayClock::play_time(double when) const{
    return (int64_t)std::floor((when - middle()) * GBA_FPS);
}



//
//  Tests
//

namespace{

class Test_PokemonWishmaker_Save : public UnitTest{
public:
    Test_PokemonWishmaker_Save()
        : UnitTest("AIPlaysAll::PokemonWishmaker - the save and its Jirachi")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  A save that a player made for this, and the Jirachi that came.
        WishmakerSave save;
        save.name = "LABS";
        save.trainer_id = 6019;
        save.secret_id = 19853;
        save.clock_hour = 0;
        save.starter = 1;
        save.stereo = true;
        WishmakerBlock block;
        check(wishmaker_block(save, block), "the save");
        const int64_t time = read_play_time("0:10:38.24");
        check(time == 10 * 3600 + 38 * 60 + 24, "a play time");
        set_play_time(block, time);
        check(get_play_time(block) == time, "the play time in the save");
        check(wishmaker_checksum(block) == 0x95C9, "the checksum: " + std::to_string(wishmaker_checksum(block)));
        const WishmakerJirachi jirachi = wishmaker_jirachi(0x95C9);
        check(jirachi.pid == 0x10595F08 && jirachi.ivs == XdStats{31, 31, 24, 5, 23, 31}, "the Jirachi: " + jirachi.to_str());
        check(xd_nature_names()[(size_t)jirachi.nature] == "Jolly" && !jirachi.shiny, "its nature");

        //  All shiny ones.
        size_t shiny = 0;
        for (uint32_t c = 0; c < 65536; c++){
            if (wishmaker_jirachi((uint16_t)c).shiny){
                check(shiny < 9 && wishmaker_shiny_checksums()[shiny] == c, "a shiny one: " + std::to_string(c));
                shiny++;
            }
        }
        check(shiny == 9, "nine shiny ones: " + std::to_string(shiny));

        //  The Secret ID of three games that began with an empty battery.
        for (const auto& [trainer, secret] : {std::pair<uint16_t, uint16_t>{18360, 1935}, {31371, 5086}, {6019, 19853}}){
            const std::vector<uint16_t> ids = wishmaker_secret_ids(trainer);
            check(!ids.empty() && ids[0] == secret, "the Secret ID of " + std::to_string(trainer));
        }

        //  When a shiny one comes, and that the save then gives it.
        const int64_t hour = PLAY_FRAMES_PER_HOUR;
        const std::vector<WishmakerMoment> moments = wishmaker_moments(block, -1, time, time + 3 * hour);
        for (const WishmakerMoment& moment : moments){
            WishmakerBlock then = block;
            set_play_time(then, moment.frames);
            check(wishmaker_checksum(then) == moment.jirachi.checksum && moment.jirachi.shiny, "a moment: " + play_time_text(moment.frames));
        }
        const std::vector<WishmakerOptions> others = wishmaker_other_options(block, -1, time, time + hour);
        check(!others.empty(), "other options");
        for (const WishmakerOptions& other : others){
            WishmakerSave changed = save;
            changed.scene = other.scene;
            changed.set_style = other.set_style;
            changed.stereo = other.stereo;
            changed.frame = other.frame;
            WishmakerBlock then;
            check(wishmaker_block(changed, then), "a save with other options");
            set_play_time(then, other.moment.frames);
            check(wishmaker_jirachi(wishmaker_checksum(then)).shiny, "other options: " + other.to_str());
        }

        //  What came tells how far the save was off.
        WishmakerSeen seen;
        const WishmakerJirachi late = [&]{
            WishmakerBlock then = block;
            set_play_time(then, time + 3);
            return wishmaker_jirachi(wishmaker_checksum(then));
        }();
        seen.nature = late.nature;
        seen.stats = late.stats;
        seen.ganlon = late.ganlon;
        const std::vector<int64_t> off = wishmaker_frames_off(block, time, seen, 120);
        check(!off.empty() && off[0] == 3, "how far it was off");

        //  A whole save: two times 14 parts, the second one newer.
        std::vector<uint8_t> file(0x20000, 0xFF);
        for (int number = 0; number < 2; number++){
            WishmakerBlock part = block;
            set_play_time(part, time + number * 1000);
            uint8_t* data = file.data() + (number * 14 + 5) * 0x1000;
            std::fill(data, data + 0x1000, (uint8_t)0);
            std::copy(part.begin(), part.end(), data);
            set16(data + 0xFF6, wishmaker_checksum(part));
            set16(data + 0xFF8, 0x2025);
            set16(data + 0xFFA, 0x0801);
            data[0xFFC] = (uint8_t)(7 + number);
        }
        WishmakerBlock read;
        std::string error;
        check(read_wishmaker_block(file, read, error) && get_play_time(read) == time + 1000, "the newest save of a file");
        file[19 * 0x1000] ^= 1;
        check(read_wishmaker_block(file, read, error) && get_play_time(read) == time, "a broken save is left out");
        file[5 * 0x1000] ^= 1;
        check(!read_wishmaker_block(file, read, error) && !error.empty(), "no save");

        save.name = "TOO LONG";
        check(!wishmaker_block(save, block), "a name that is too long");
        for (const char* wrong : {"", "12", "0:60:00", "0:10:61", "1:2:3:4:5", "ten"}){
            check(read_play_time(wrong) < 0, std::string("not a play time: ") + wrong);
        }
        check(read_play_time("12:34") == 12 * hour + 34 * 3600, "hours and minutes");
        check(play_time_text(time) == "0:10:38 and 24 frames", "a play time as text");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  A game: every press comes on a frame of its own, a little early or late.
class Test_PokemonWishmaker_Clock : public UnitTest{
public:
    Test_PokemonWishmaker_Clock()
        : UnitTest("AIPlaysAll::PokemonWishmaker - the play time to the frame")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        for (const auto& [name, jitter_ms, drift, wrong_reads, least] : {
            std::tuple<const char*, double, double, int, int>
            {"a steady board",              1,  0,      0,  95},
            {"a board on Bluetooth",        6,  0,      0,  60},
            {"a clock that runs off",       1,  1e-5,   0,  90},
            {"the window is read wrong",    1,  0,      9,  95},
        }){
            constexpr int GAMES = 200;
            int right = 0;
            int near_by = 0;
            size_t most_looks = 0;
            double most_time = 0;
            for (int game = 0; game < GAMES; game++){
                std::mt19937 random((uint32_t)game + 1);
                std::normal_distribution<double> jitter(0, jitter_ms / 1000);
                const double fps = GBA_FPS * (1 + drift);
                const double zero = std::uniform_real_distribution<double>(-4000, -600)(random);
                //  The frame on which a press is seen, counted from the first one
                //  of the game.
                auto frame_of = [&](double when){
                    return (int64_t)std::floor((when + jitter(random) - zero) * fps);
                };

                PlayClock clock;
                double now = 5;
                while (!clock.ready() && clock.looks() < 60 && now < 7200){
                    const double when = clock.next(now + 1);
                    int64_t minutes = (frame_of(when) + SAVE_WINDOW_FRAMES) / PLAY_FRAMES_PER_MINUTE;
                    if (wrong_reads != 0 && random() % (uint32_t)wrong_reads == 0 && clock.looks() > 0){
                        minutes += 7;
                    }
                    clock.add(when, minutes);
                    now = when + 6;
                }
                const int64_t wanted = clock.play_time(now) + 7 * 60 + game;
                const int64_t saved = frame_of(clock.press_for(wanted)) + SAVE_FRAMES;
                right += saved == wanted;
                near_by += std::abs(saved - wanted) <= 1;
                most_looks = std::max(most_looks, clock.looks());
                most_time = std::max(most_time, now);
            }
            const std::string text = std::string(name) + ": " + std::to_string(right * 100 / GAMES) + "% on the frame, "
                + std::to_string(near_by * 100 / GAMES) + "% at most one off, at most " + std::to_string(most_looks)
                + " looks and " + std::to_string((int)(most_time / 60)) + " minutes";
            logger.log(text);
            if (right * 100 < least * GAMES || near_by * 100 < 99 * GAMES || most_looks > 40){
                failures += text + "\n";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PokemonWishmaker(UnitTestDatabase& database){
    database.add<Test_PokemonWishmaker_Save>();
    database.add<Test_PokemonWishmaker_Clock>();
}



}
}
