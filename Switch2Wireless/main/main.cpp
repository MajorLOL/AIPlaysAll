/*  Switch 2 Wireless
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An ESP32-S3 as a wireless Pro Controller of a Switch 2. The computer sends
 *  the buttons over USB, the board plays them over Bluetooth LE.
 *
 *  Three parts:
 *  - The controller itself, Bluetooth and pairing included, is "switch2_pro" of
 *    espp (https://github.com/esp-cpp/espp, MIT). "ConsoleRadio" is a thin
 *    layer on top.
 *  - What the board says to the computer is BoardCore.h.
 *  - The cable: UART0 (the port that is labeled COM or UART) and the own USB
 *    port of the chip. The board listens to both and answers where the last
 *    data came from.
 *
 */

#include <atomic>
#include <bit>
#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>
#include "driver/uart.h"
#include "driver/usb_serial_jtag.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/uart_pins.h"
#include "nvs.h"
#include "nvs.hpp"
#include "switch2_pro.hpp"
//  Of the library itself: the memory of the controller, as the console reads it.
#include "../espp/components/switch2_pro/src/switch2_pro_flash.hpp"
#include "Common/PABotBase2/ReliableConnectionLayer/PABotBase2FW_ReliableStreamConnection.h"
#include "BoardCore.h"

//  The clock of the program can skip waits, for its tools (Common/Cpp/Time.h).
//  Not that of a board.
namespace PokemonAutomation{
std::atomic<bool> virtual_time_in_use{false};
WallClock current_virtual_time() noexcept{
    return std::chrono::system_clock::now();
}
}

using namespace PokemonAutomation;
using namespace PokemonAutomation::AIPlaysAll::Switch2Wireless;


namespace{


//
//  The radio
//

//  What happened on the task of Bluetooth, for the loop below.
class Events{
public:
    struct Event{
        bool paired;
        Goodbye goodbye;
        bool was_streaming;
    };

    void add(const Event& event){
        std::lock_guard<std::mutex> lg(m_lock);
        m_events.emplace_back(event);
    }
    std::vector<Event> take(){
        std::lock_guard<std::mutex> lg(m_lock);
        return std::exchange(m_events, {});
    }

private:
    std::mutex m_lock;
    std::vector<Event> m_events;
};


//  Sees the commands of the console before the library does.
class CommandReader final : public NimBLECharacteristicCallbacks{
public:
    //  Gets a command with something behind its header. True: it is answered,
    //  and not for the library any more.
    using OnCommand = std::function<bool(const uint8_t* command, size_t bytes)>;

    CommandReader(NimBLECharacteristicCallbacks* next, size_t skip, OnCommand on_command)
        : m_next(next)
        , m_skip(skip)
        , m_on_command(std::move(on_command))
    {}

    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override{
        const auto value = characteristic->getValue();
        if (value.size() > m_skip + espp::switch2::COMMAND_HEADER_SIZE &&
            m_on_command(value.data() + m_skip, value.size() - m_skip)
        ){
            return;
        }
        m_next->onWrite(characteristic, info);
    }
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override{
        m_next->onRead(characteristic, info);
    }
    void onStatus(NimBLECharacteristic* characteristic, NimBLEConnInfo& info, int code) override{
        m_next->onStatus(characteristic, info, code);
    }
    void onSubscribe(NimBLECharacteristic* characteristic, NimBLEConnInfo& info, uint16_t value) override{
        m_next->onSubscribe(characteristic, info, value);
    }

private:
    NimBLECharacteristicCallbacks* m_next;
    const size_t m_skip;
    const OnCommand m_on_command;
};


//  The colors in the flash of the board. Nothing there: never changed.
constexpr const char* DESIGN_NAMESPACE = "aiplaysall";
constexpr const char* DESIGN_KEY = "design";

std::optional<Design> load_design(){
    nvs_handle_t handle;
    if (nvs_open(DESIGN_NAMESPACE, NVS_READONLY, &handle) != ESP_OK){
        return {};
    }
    Design design;
    size_t bytes = sizeof(design.bytes);
    const esp_err_t error = nvs_get_blob(handle, DESIGN_KEY, design.bytes, &bytes);
    nvs_close(handle);
    if (error != ESP_OK || bytes != sizeof(design.bytes) || !design.is_pro_controller()){
        return {};
    }
    return design;
}
void save_design(const Design& design){
    nvs_handle_t handle;
    if (nvs_open(DESIGN_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK){
        return;
    }
    if (nvs_set_blob(handle, DESIGN_KEY, design.bytes, sizeof(design.bytes)) == ESP_OK){
        nvs_commit(handle);
    }
    nvs_close(handle);
}


class ConsoleRadio final : public Radio, private espp::Switch2Pro{
public:
    explicit ConsoleRadio(Events& events)
        : espp::Switch2Pro({
            .device_name = "Pro Controller",
            .wake_console_on_boot_enabled = false,  //  BoardCore.h decides when.
            .callbacks = {
                .on_disconnected = [this](espp::BleGattServer::DisconnectReason reason){
                    on_disconnected(reason);
                },
                .on_paired = [this]{
                    m_events.add({true, Goodbye::LINK_LOST, false});
                },
                .on_input_streaming = [this](bool on){
                    if (on){
                        m_streamed = true;
                    }
                },
            },
            .log_level = espp::Logger::Verbosity::NONE,
        })
        , m_events(events)
    {}

    void start(){
        m_design = load_design();
        if (!init()){
            return;
        }
        read_commands_of(command_, false);
        read_commands_of(vibration_command_, true);
    }


public:
    bool is_paired() const override{
        return espp::Switch2Pro::is_paired();
    }
    bool is_connected() const override{
        return espp::Switch2Pro::is_connected();
    }
    bool is_streaming() const override{
        return is_input_streaming();
    }
    uint32_t reports_sent() const override{
        return tx_completions_;
    }
    uint8_t player_lights() const override{
        return m_lights;
    }

    void own_address(uint8_t address[6]) const override{
        if (is_initialized()){
            const std::array<uint8_t, 6> own = local_bt_address();
            std::copy(own.rbegin(), own.rend(), address);
        }
    }
    void console_address(uint8_t address[6]) const override{
        if (const auto console = bonded_console_address()){
            std::reverse_copy(console->getVal(), console->getVal() + 6, address);
        }
    }

    void set_state(const State& state) override{
        using Report = espp::switch2::Pro2InputReport;
        //  The counter (byte 0) and the flags (byte 0x0b) are for the library.
        std::array<uint8_t, Report::SIZE> bytes = {};
        Report empty;
        empty.set_power(9, false, false);
        bytes[1] = empty.data()[1];
        static_assert(2 + sizeof(State) == Report::SIZE);
        memcpy(bytes.data() + 2, &state, sizeof(State));
        set_input_report(std::bit_cast<Report>(bytes));
    }

    void start_calling() override{
        if (is_initialized()){
            wake_console();
        }
    }
    void stop_calling() override{
        if (!is_initialized() || is_connected()){
            return;     //  The library stops by itself once it is connected.
        }
        stop_advertising();
        //  Stay there for a console that looks for the controller itself.
        readvertise_suppressed_ = false;
        if (!is_connected()){
            advertise();
        }
    }

    void forget_console() override{
        if (is_initialized()){
            clear_bond();
            disconnect();
        }
    }

    Design design() const override{
        std::lock_guard<std::mutex> lg(m_design_lock);
        if (m_design){
            return *m_design;
        }
        Design design;
        espp::switch2::simulated_flash_read(DESIGN_ADDRESS, sizeof(design.bytes), design.bytes);
        return design;
    }
    void set_design(const Design& design) override{
        {
            std::lock_guard<std::mutex> lg(m_design_lock);
            m_design = design;
        }
        save_design(design);
        if (is_initialized()){
            disconnect();
        }
    }


private:
    void on_disconnected(espp::BleGattServer::DisconnectReason reason){
        using Reason = espp::BleGattServer::DisconnectReason;
        m_lights = 0;
        Goodbye goodbye = Goodbye::LINK_LOST;
        switch (reason){
        case Reason::REMOTE_DEVICE_TERMINATED:
            goodbye = Goodbye::CONSOLE_OFF;
            break;
        case Reason::REMOTE_USER_TERMINATED:
            goodbye = Goodbye::SENT_AWAY;
            break;
        case Reason::AUTHENTICATION_FAILURE:
            goodbye = Goodbye::REJECTED;
            break;
        default:
            break;
        }
        m_events.add({false, goodbye, m_streamed.exchange(false)});
    }

    void read_commands_of(NimBLECharacteristic* characteristic, bool with_vibration){
        if (characteristic != nullptr && characteristic->getCallbacks() != nullptr){
            m_readers.emplace_back(std::make_unique<CommandReader>(
                characteristic->getCallbacks(),
                with_vibration ? espp::switch2::VIBRATION_COMMAND_PREFIX_SIZE : 0,
                [=, this](const uint8_t* command, size_t bytes){
                    return on_command(with_vibration, command, bytes);
                }
            ));
            characteristic->setCallbacks(m_readers.back().get());
        }
    }

    bool on_command(bool with_vibration, const uint8_t* command, size_t bytes){
        using espp::switch2::Command;
        const uint8_t* body = command + espp::switch2::COMMAND_HEADER_SIZE;
        bytes -= espp::switch2::COMMAND_HEADER_SIZE;

        switch ((Command)command[0]){
        case Command::PLAYER_LEDS:
            //  The player number. The library only says "yes" to this.
            if (command[3] == 0x07){
                m_lights = body[0] & 0x0f;
            }
            return false;

        case Command::FLASH_READ:{
            //  The console reads the memory of the controller. With colors of
            //  our own, this is the answer of the library with those in it.
            //  (The size, three bytes, the address; the answer begins with the
            //  size and the address, 4 bytes each.)
            if (bytes < 8){
                return false;
            }
            std::lock_guard<std::mutex> lg(m_design_lock);
            if (!m_design){
                return false;
            }
            const size_t size = body[0];
            const uint32_t address =
                (uint32_t)body[4] | ((uint32_t)body[5] << 8) | ((uint32_t)body[6] << 16) | ((uint32_t)body[7] << 24);
            std::vector<uint8_t> answer(8 + size);
            answer[0] = body[0];
            memcpy(answer.data() + 4, body + 4, 4);
            espp::switch2::simulated_flash_read(address, size, answer.data() + 8);
            if (!put_design(*m_design, address, answer.data() + 8, size)){
                return false;
            }
            send_response(
                with_vibration, command[0], command[2], command[3],
                espp::switch2::RSP_BYTE4_BT, espp::switch2::RSP_BYTE5_BT,
                answer.data(), answer.size()
            );
            return true;
        }

        default:
            return false;
        }
    }


private:
    Events& m_events;
    std::atomic<bool> m_streamed = false;
    std::atomic<uint8_t> m_lights = 0;
    std::vector<std::unique_ptr<CommandReader>> m_readers;

    mutable std::mutex m_design_lock;
    std::optional<Design> m_design;     //  Nothing: as the library has it.
};



//
//  The cable
//
class Cable final : public UnreliableStreamConnectionPolling{
    static constexpr uart_port_t UART = UART_NUM_0;
    static constexpr int BUFFER = 4096;

public:
    void start(){
        const uart_config_t config = {
            .baud_rate = 921600,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .rx_flow_ctrl_thresh = 0,
            .source_clk = UART_SCLK_DEFAULT,
            .flags = {},
        };
        ESP_ERROR_CHECK(uart_driver_install(UART, BUFFER, BUFFER, 0, nullptr, 0));
        ESP_ERROR_CHECK(uart_param_config(UART, &config));
        ESP_ERROR_CHECK(uart_set_pin(
            UART, U0TXD_GPIO_NUM, U0RXD_GPIO_NUM, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE
        ));
        usb_serial_jtag_driver_config_t usb = {
            .tx_buffer_size = BUFFER,
            .rx_buffer_size = BUFFER,
        };
        ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    }

    size_t unreliable_send(const void* data, size_t bytes) noexcept override{
        //  Never wait here: a lost packet is sent again by itself.
        if (m_usb){
            const int sent = usb_serial_jtag_write_bytes(data, bytes, 0);
            return sent > 0 ? sent : 0;
        }
        size_t room = 0;
        if (uart_get_tx_buffer_free_size(UART, &room) != ESP_OK || room < bytes){
            return 0;
        }
        const int sent = uart_write_bytes(UART, data, bytes);
        return sent > 0 ? sent : 0;
    }

    size_t unreliable_recv(void* data, size_t max_bytes, const WallDuration& timeout) noexcept override{
        //  Take what is there. Only with nothing at all, wait for one byte.
        size_t waiting = 0;
        uart_get_buffered_data_len(UART, &waiting);
        if (waiting > 0){
            m_usb = false;
            return read_uart(data, std::min(waiting, max_bytes), 0);
        }
        const int usb = usb_serial_jtag_read_bytes(data, max_bytes, 0);
        if (usb > 0){
            m_usb = true;
            return usb;
        }
        const TickType_t ticks = pdMS_TO_TICKS(
            std::chrono::duration_cast<std::chrono::milliseconds>(timeout).count()
        );
        if (ticks == 0){
            return 0;
        }
        const size_t bytes = read_uart(data, 1, ticks);
        if (bytes > 0){
            m_usb = false;
        }
        return bytes;
    }

private:
    static size_t read_uart(void* data, size_t bytes, TickType_t ticks){
        const int read = uart_read_bytes(UART, data, bytes, ticks);
        return read > 0 ? read : 0;
    }

    bool m_usb = false;
};



//  The program restarts the board like this to put another firmware on it.
void restart_to_bootloader(){
    REG_WRITE(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT);
    esp_restart();
}


}



extern "C" void app_main(){
    //  The pairing is kept in the flash of the board.
    std::error_code error;
    espp::Nvs nvs;
    nvs.init(error);

    //  These live as long as the board has power.
    static Cable cable;
    cable.start();
    static SessionWatcher session(cable);
    static PABotBase2::ReliableStreamConnectionFW stream(session);
    stream.set_reboot_to_bootloader_callback(restart_to_bootloader);

    static Events events;
    static ConsoleRadio radio(events);
    static Board board(stream, session, radio);
    //  Even without Bluetooth the board answers the computer: the program then
    //  shows that it is there and not connected to a console.
    radio.start();

    while (true){
        stream.run_recv_events(milliseconds_to_duration(1));
        stream.run_send_events(WallDuration::zero());

        const int64_t now_us = esp_timer_get_time();
        for (const Events::Event& event : events.take()){
            if (event.paired){
                board.on_paired();
            }else{
                board.on_goodbye(event.goodbye, event.was_streaming, now_us);
            }
        }
        board.run(now_us);
    }
}
