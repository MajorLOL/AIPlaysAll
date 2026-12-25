/*  AIPlaysAll Switch Wake: firmware for an ESP32 or ESP32-S3
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Wakes a sleeping Switch 2 the way its own controller does: it listens once
 *  to what your controller sends when a button is pressed, keeps that, and
 *  sends what HOME sends from the same Bluetooth address when the program
 *  asks. It never sends by itself: that would wake the console each time it
 *  goes to sleep.
 *
 *  One line of text a command, over the USB cable (115200 baud on a board
 *  with a serial chip):
 *
 *      hello       ->  switch-wake 1 esp32s3 learned AA:BB:CC:DD:EE:FF
 *                      switch-wake 1 esp32s3 empty
 *      learn       ->  listening
 *                      seen AA:BB:CC:DD:EE:FF      (a controller that names
 *                                                   no console)
 *                      learned AA:BB:CC:DD:EE:FF   (then the board restarts)
 *                      nothing                     (after 60 seconds)
 *      wake        ->  sending
 *                      sent
 *                      empty                       (nothing learned yet)
 *      forget      ->  forgotten                   (then the board restarts)
 *
 *  A command that fails answers "error" and what went wrong.
 *
 *  It talks to the Bluetooth controller of the chip directly (HCI), without
 *  a Bluetooth stack.
 *
 */

#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_bt.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "wake_advert.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "driver/usb_serial_jtag.h"
#endif

#define LEARN_SECONDS   60
/*  About as long as a controller sends after a press of HOME. The console can
    miss that, so the program asks three times.  */
#define SEND_MS         2000
/*  The same advertisement this often, from close by.  */
#define LEARN_TIMES     3
#define LEARN_RSSI      -75

struct advert{
    uint8_t address[6];     /*  the first byte first, as it is written  */
    uint8_t type;           /*  of the HCI report: 0 can be connected to  */
    uint8_t random;         /*  the address is a random one  */
    uint8_t length;
    uint8_t data[WAKE_ADVERT_MAX];
};
struct heard{
    struct advert advert;
    int8_t rssi;
};

static struct advert s_saved;
static bool s_has_saved = false;

static QueueHandle_t s_heard;
static SemaphoreHandle_t s_can_send;
static SemaphoreHandle_t s_answered;
static volatile uint16_t s_opcode;
static volatile uint8_t s_status;



/*  The cable.  */

static void write_text(const char* text){
    uart_write_bytes(UART_NUM_0, text, strlen(text));
#if CONFIG_IDF_TARGET_ESP32S3
    usb_serial_jtag_write_bytes(text, strlen(text), pdMS_TO_TICKS(20));
#endif
}
static void write_address(const char* before, const uint8_t* a){
    char line[80];
    snprintf(line, sizeof(line), "%s%02X:%02X:%02X:%02X:%02X:%02X\n", before, a[0], a[1], a[2], a[3], a[4], a[5]);
    write_text(line);
}
static void write_error(const char* what, int code){
    char line[80];
    snprintf(line, sizeof(line), "error %s (%d)\n", what, code);
    write_text(line);
}
static int read_bytes(uint8_t* buffer, size_t size){
    int count = uart_read_bytes(UART_NUM_0, buffer, size, pdMS_TO_TICKS(20));
#if CONFIG_IDF_TARGET_ESP32S3
    if (count <= 0){
        count = usb_serial_jtag_read_bytes(buffer, size, pdMS_TO_TICKS(20));
    }
#endif
    return count;
}
static void open_cable(void){
    const uart_config_t config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &config));
#if CONFIG_IDF_TARGET_ESP32S3
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
#endif
}
_Noreturn static void restart(void){
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_restart();
}



/*  What was learned, kept without power.  */

static void load_saved(void){
    nvs_handle_t store;
    if (nvs_open("wake", NVS_READONLY, &store) != ESP_OK){
        return;
    }
    size_t size = sizeof(s_saved);
    s_has_saved = nvs_get_blob(store, "advert", &s_saved, &size) == ESP_OK
        && size == sizeof(s_saved)
        && s_saved.length <= WAKE_ADVERT_MAX
        && read_wake_advert(s_saved.data, s_saved.length) == WAKE_ADVERT_WAKE;
    nvs_close(store);
}
static esp_err_t save(const struct advert* advert){
    nvs_handle_t store;
    esp_err_t error = nvs_open("wake", NVS_READWRITE, &store);
    if (error != ESP_OK){
        return error;
    }
    error = advert == NULL
        ? nvs_erase_all(store)
        : nvs_set_blob(store, "advert", advert, sizeof(*advert));
    if (error == ESP_OK){
        error = nvs_commit(store);
    }
    nvs_close(store);
    return error;
}



/*  The Bluetooth controller.  */

static void on_can_send(void){
    xSemaphoreGive(s_can_send);
}
/*  Runs on the controller's task: only copies.  */
static int on_receive(uint8_t* data, uint16_t length){
    if (length < 3 || data[0] != 0x04){
        return 0;
    }
    if (data[1] == 0x0e && length >= 7){
        /*  A command is done.  */
        if ((data[4] | data[5] << 8) == s_opcode){
            s_status = data[6];
            xSemaphoreGive(s_answered);
        }
    }else if (data[1] == 0x3e && length >= 5 && data[3] == 0x02){
        /*  Advertisements: each with its type, the kind of address, the
            address, the length, the data and how strong it was.  */
        size_t at = 5;
        for (uint8_t c = 0; c < data[4] && at + 9 <= length; c++){
            struct heard heard;
            memset(&heard, 0, sizeof(heard));
            const uint8_t size = data[at + 8];
            if (at + 9 + size + 1 > length){
                break;
            }
            if (size <= WAKE_ADVERT_MAX){
                heard.advert.type = data[at];
                heard.advert.random = data[at + 1] & 1;
                for (size_t i = 0; i < 6; i++){
                    heard.advert.address[i] = data[at + 7 - i];
                }
                heard.advert.length = size;
                memcpy(heard.advert.data, data + at + 9, size);
                heard.rssi = (int8_t)data[at + 9 + size];
                if (read_wake_advert(heard.advert.data, size) != WAKE_ADVERT_OTHER){
                    xQueueSend(s_heard, &heard, 0);
                }
            }
            at += 9 + size + 1;
        }
    }
    return 0;
}
static const esp_vhci_host_callback_t s_callbacks = {
    .notify_host_send_available = on_can_send,
    .notify_host_recv = on_receive,
};

/*  The status of the command, 0 for done.  */
static int command(uint16_t opcode, const uint8_t* parameters, uint8_t length){
    uint8_t packet[4 + 64];
    if (length > 64){
        return -1;
    }
    packet[0] = 0x01;
    packet[1] = opcode & 0xff;
    packet[2] = opcode >> 8;
    packet[3] = length;
    if (length > 0){
        memcpy(packet + 4, parameters, length);
    }
    xSemaphoreTake(s_answered, 0);
    xSemaphoreTake(s_can_send, 0);
    s_opcode = opcode;
    if (!esp_vhci_host_check_send_available() && xSemaphoreTake(s_can_send, pdMS_TO_TICKS(1000)) != pdTRUE){
        return -2;
    }
    esp_vhci_host_send_packet(packet, 4 + length);
    if (xSemaphoreTake(s_answered, pdMS_TO_TICKS(1000)) != pdTRUE){
        return -3;
    }
    return s_status;
}

#define HCI_RESET               0x0c03
#define HCI_EVENT_MASK          0x0c01
#define HCI_LE_EVENT_MASK       0x2001
#define HCI_LE_RANDOM_ADDRESS   0x2005
#define HCI_LE_ADV_PARAMETERS   0x2006
#define HCI_LE_ADV_DATA         0x2008
#define HCI_LE_ADV_ENABLE       0x200a
#define HCI_LE_SCAN_PARAMETERS  0x200b
#define HCI_LE_SCAN_ENABLE      0x200c

static int reset_bluetooth(void){
    static const uint8_t events[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x3f};
    static const uint8_t le_events[8] = {0x02, 0, 0, 0, 0, 0, 0, 0};
    int status = command(HCI_RESET, NULL, 0);
    status = status != 0 ? status : command(HCI_EVENT_MASK, events, sizeof(events));
    return status != 0 ? status : command(HCI_LE_EVENT_MASK, le_events, sizeof(le_events));
}
static esp_err_t open_bluetooth(void){
    /*  The controller takes its address when it starts, so a new one needs a
        restart of the board.  */
    if (s_has_saved && !s_saved.random){
        const esp_err_t error = esp_iface_mac_addr_set(s_saved.address, ESP_MAC_BT);
        if (error != ESP_OK){
            return error;
        }
    }
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_config_t config = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_err_t error = esp_bt_controller_init(&config);
    if (error == ESP_OK){
        error = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    }
    if (error == ESP_OK){
        error = esp_vhci_host_register_callback(&s_callbacks);
    }
    return error;
}



/*  The commands.  */

static void do_hello(void){
    const char* start = s_has_saved
        ? "switch-wake 1 " CONFIG_IDF_TARGET " learned "
        : "switch-wake 1 " CONFIG_IDF_TARGET " empty\n";
    if (s_has_saved){
        write_address(start, s_saved.address);
    }else{
        write_text(start);
    }
}

static void do_learn(void){
    /*  Only listening, all the time: 30 ms of every 30 ms.  */
    static const uint8_t parameters[7] = {0x00, 0x30, 0x00, 0x30, 0x00, 0x00, 0x00};
    static const uint8_t on[2] = {1, 0};
    static const uint8_t off[2] = {0, 0};
    int status = reset_bluetooth();
    status = status != 0 ? status : command(HCI_LE_SCAN_PARAMETERS, parameters, sizeof(parameters));
    xQueueReset(s_heard);
    status = status != 0 ? status : command(HCI_LE_SCAN_ENABLE, on, sizeof(on));
    if (status != 0){
        write_error("listening", status);
        return;
    }
    write_text("listening\n");

    struct advert last;
    memset(&last, 0, sizeof(last));
    uint8_t seen[6] = {0};
    int times = 0;
    const int64_t end = esp_timer_get_time() + LEARN_SECONDS * 1000000LL;
    while (times < LEARN_TIMES && esp_timer_get_time() < end){
        struct heard heard;
        if (xQueueReceive(s_heard, &heard, pdMS_TO_TICKS(100)) != pdTRUE || heard.rssi < LEARN_RSSI){
            continue;
        }
        /*  Every button will do, not only HOME: the rest is the same.  */
        if (!make_wake_advert(heard.advert.data, heard.advert.length)){
            if (memcmp(seen, heard.advert.address, 6) != 0){
                memcpy(seen, heard.advert.address, 6);
                write_address("seen ", seen);
            }
            continue;
        }
        times = memcmp(&last, &heard.advert, sizeof(last)) == 0 ? times + 1 : 1;
        last = heard.advert;
    }
    command(HCI_LE_SCAN_ENABLE, off, sizeof(off));
    if (times < LEARN_TIMES){
        write_text("nothing\n");
        return;
    }
    const esp_err_t error = save(&last);
    if (error != ESP_OK){
        write_error("saving", error);
        return;
    }
    write_address("learned ", last.address);
    restart();
}

static void do_wake(void){
    if (!s_has_saved){
        write_text("empty\n");
        return;
    }
    /*  Every 20 ms, on all three channels, of the type that was heard. The
        types of a report and of the command have the same numbers, but for
        1, which is not one to send to all.  */
    const uint8_t type = s_saved.type == 2 || s_saved.type == 3 ? s_saved.type : 0;
    const uint8_t parameters[15] = {
        0x20, 0x00, 0x20, 0x00, type, s_saved.random, 0, 0, 0, 0, 0, 0, 0, 0x07, 0x00
    };
    uint8_t data[1 + WAKE_ADVERT_MAX] = {0};
    data[0] = s_saved.length;
    memcpy(data + 1, s_saved.data, s_saved.length);
    static const uint8_t on = 1;

    int status = reset_bluetooth();
    if (s_saved.random){
        uint8_t address[6];
        for (size_t c = 0; c < 6; c++){
            address[c] = s_saved.address[5 - c];
        }
        status = status != 0 ? status : command(HCI_LE_RANDOM_ADDRESS, address, sizeof(address));
    }
    status = status != 0 ? status : command(HCI_LE_ADV_PARAMETERS, parameters, sizeof(parameters));
    status = status != 0 ? status : command(HCI_LE_ADV_DATA, data, sizeof(data));
    status = status != 0 ? status : command(HCI_LE_ADV_ENABLE, &on, 1);
    if (status != 0){
        /*  It can be on all the same, when only the answer got lost.  */
        write_error("sending", status);
        restart();
    }
    write_text("sending\n");
    vTaskDelay(pdMS_TO_TICKS(SEND_MS));
    /*  Also ends a connection, when the console made one: this is not a
        controller.  */
    status = reset_bluetooth();
    if (status != 0){
        /*  Never leave it on.  */
        write_error("stopping", status);
        restart();
    }
    write_text("sent\n");
}

static void run_command(const char* line){
    if (strcmp(line, "hello") == 0){
        do_hello();
    }else if (strcmp(line, "learn") == 0){
        do_learn();
    }else if (strcmp(line, "wake") == 0){
        do_wake();
    }else if (strcmp(line, "forget") == 0){
        const esp_err_t error = save(NULL);
        if (error != ESP_OK){
            write_error("forgetting", error);
            return;
        }
        write_text("forgotten\n");
        restart();
    }else if (line[0] != '\0'){
        write_text("error unknown command\n");
    }
}


void app_main(void){
    s_heard = xQueueCreate(16, sizeof(struct heard));
    s_can_send = xSemaphoreCreateBinary();
    s_answered = xSemaphoreCreateBinary();
    open_cable();

    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND){
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    if (error == ESP_OK){
        load_saved();
        error = open_bluetooth();
    }
    if (error != ESP_OK){
        write_error("starting Bluetooth", error);
    }

    char line[32];
    size_t length = 0;
    while (true){
        uint8_t buffer[32];
        const int count = read_bytes(buffer, sizeof(buffer));
        for (int c = 0; c < count; c++){
            const char byte = (char)buffer[c];
            if (byte == '\n' || byte == '\r'){
                line[length] = '\0';
                length = 0;
                if (error == ESP_OK){
                    run_command(line);
                }else if (line[0] != '\0'){
                    write_error("starting Bluetooth", error);
                }
            }else if (length + 1 < sizeof(line)){
                line[length++] = byte;
            }
        }
    }
}
