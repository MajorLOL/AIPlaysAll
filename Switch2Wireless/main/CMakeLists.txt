# The board side of Pokemon Automation's own protocol, as it is in this
# repository.
set(COMMON "${CMAKE_CURRENT_LIST_DIR}/../../Common")

idf_component_register(
    SRCS
        "main.cpp"
        "${COMMON}/CRC32/pabb_CRC32.c"
        "${COMMON}/CRC32/pabb_CRC32_Basic.c"
        "${COMMON}/PABotBase2/ReliableConnectionLayer/PABotBase2FW_ReliableStreamConnection.cpp"
        "${COMMON}/PABotBase2/ReliableConnectionLayer/PABotBase2_PacketParser.cpp"
        "${COMMON}/PABotBase2/ReliableConnectionLayer/PABotBase2_PacketSender.cpp"
        "${COMMON}/PABotBase2/ReliableConnectionLayer/PABotBase2_StreamCoalescer.cpp"
    INCLUDE_DIRS "." "../.."
    PRIV_REQUIRES switch2_pro nvs esp_driver_uart esp_driver_usb_serial_jtag esp_timer
)

# As the boards of Pokemon Automation: packets of 96 bytes, and buffers that fit
# the memory of a board.
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    PABB2_MAX_INCOMING_PACKET_SIZE=96
    PABB2_PacketSender_SLOT_CAPACITY=32
    PABB2_PacketSender_BUFFER_SIZE=4096
    PABB2_StreamCoalescer_SLOT_CAPACITY=32
    PABB2_StreamCoalescer_BUFFER_SIZE=4096
)
