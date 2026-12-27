/*  AIPlaysAll AI Plays: a console that is an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdint>
#include <filesystem>
#include <format>
#include <random>
#include <system_error>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Controllers/MgbaLink/MgbaLink_Protocol.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "ClaudePlays_Emulator.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using NintendoSwitch::ProController_MgbaLink;


namespace{

//  The video asks for the emulator's picture every 16 ms, and a large picture
//  takes a moment to be made.
const std::chrono::milliseconds PICTURE_COMES_IN(60);

std::filesystem::path path_of(const std::string& utf8){
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}
std::string utf8_of(const std::filesystem::path& path){
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

}   //  namespace


class EmulatorSide::Bus : public GameBus{
public:
    explicit Bus(ProController_MgbaLink& controller) : m_controller(controller){}

    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override{
        return bytes == 0 ? std::vector<uint8_t>() : m_controller.read_memory(address, bytes);
    }
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override{
        if (bytes == 0 || !m_controller.reads_banks()){
            return {};
        }
        return m_controller.read_memory(MgbaLink::banked_address(bank, address), bytes);
    }

private:
    ProController_MgbaLink& m_controller;
};


std::unique_ptr<EmulatorSide> EmulatorSide::of(NintendoSwitch::ProController& controller){
    ProController_MgbaLink* const emulator = dynamic_cast<ProController_MgbaLink*>(&controller);
    return emulator == nullptr ? nullptr : std::make_unique<EmulatorSide>(*emulator);
}

EmulatorSide::EmulatorSide(ProController_MgbaLink& controller)
    : m_controller(controller)
    , m_bus(std::make_unique<Bus>(controller))
    , m_still_since(WallClock::min())
{}
EmulatorSide::~EmulatorSide(){
    if (!m_folder.empty()){
        std::error_code ec;
        std::filesystem::remove_all(path_of(m_folder), ec);
    }
}


bool EmulatorSide::stand_still(){
    if (m_controller.is_standing_still()){
        return true;
    }
    if (!m_controller.stand_still()){
        return false;
    }
    m_still_since = current_time();
    return true;
}
void EmulatorSide::run_on(){
    m_controller.run_on();
}
bool EmulatorSide::is_standing_still() const{
    return m_controller.is_standing_still();
}
std::chrono::milliseconds EmulatorSide::picture_in() const{
    if (m_still_since == WallClock::min() || !m_controller.is_standing_still()){
        return std::chrono::milliseconds(0);
    }
    const WallClock there = m_still_since + PICTURE_COMES_IN;
    const WallClock now = current_time();
    return now >= there
        ? std::chrono::milliseconds(0)
        : std::chrono::duration_cast<std::chrono::milliseconds>(there - now) + std::chrono::milliseconds(1);
}


std::string EmulatorSide::file_of(size_t slot){
    if (m_folder.empty()){
        std::error_code ec;
        const std::filesystem::path temporary = std::filesystem::temp_directory_path(ec);
        if (ec){
            return "";
        }
        std::random_device random;
        const std::filesystem::path folder = temporary / std::format("aiplaysall-places-{:08x}{:08x}", random(), random());
        if (!std::filesystem::create_directory(folder, ec) || ec){
            return "";
        }
        m_folder = utf8_of(folder);
    }
    return utf8_of(path_of(m_folder) / std::format("place-{}.ss0", slot));
}

bool EmulatorSide::can_go_back(){
    if (m_places == Places::NOT_TRIED){
        //  (keep_place() says what came of it.)
        m_places = Places::WORK;
        m_places = keep_place(0) ? Places::WORK : Places::DO_NOT_WORK;
    }
    return m_places == Places::WORK;
}
bool EmulatorSide::keep_place(size_t slot){
    if (slot >= m_kept.size() || m_places == Places::DO_NOT_WORK){
        return false;
    }
    m_kept[slot] = false;
    const std::string file = file_of(slot);
    if (file.empty()){
        return false;
    }
    try{
        m_controller.save_state(file);
    }catch (ConnectionException&){
        return false;
    }
    //  An mGBA on another computer wrote it there.
    std::error_code ec;
    m_kept[slot] = std::filesystem::file_size(path_of(file), ec) > 0 && !ec;
    return m_kept[slot];
}
bool EmulatorSide::go_back(size_t slot, const std::function<void()>& run_a_moment){
    if (slot >= m_kept.size() || !m_kept[slot]){
        return false;
    }
    const std::string file = file_of(slot);
    const bool still = m_controller.is_standing_still();
    try{
        m_controller.load_state(file);
        run_a_moment();
        if (still && !stand_still()){
            return false;
        }
        m_controller.load_state(file);
    }catch (ConnectionException&){
        return false;
    }
    if (still){
        //  (The picture of a moment ago is the one to wait for.)
        m_still_since = current_time();
    }
    return true;
}


}
}
}
