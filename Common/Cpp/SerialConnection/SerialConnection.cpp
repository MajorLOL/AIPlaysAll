/*  Serial Connection
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <errno.h>
#include <stdint.h>
#include <iostream>
#include <string>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Concurrency/Mutex.h"

namespace PokemonAutomation{


Mutex serial_logging_lock;


void serial_debug_log(const std::string& msg){
    std::lock_guard<Mutex> lg(serial_logging_lock);
    std::cout << current_time_to_str() << " - " << msg << std::endl;
}


//  AIPlaysAll: see SerialConnection.h.
namespace{

std::string port_in_use(const std::string& port, const std::string& number, const std::string& programs){
    //  "Most likely": this program can have it open too (the board of
    //  another player).
    return
        port + " is in use, most likely by another program. " + number + "\n"
        "Close it (for example " + programs + "),\n"
        "or unplug the board and plug it in again.";
}
std::string no_board_on_port(const std::string& port, const std::string& number){
    return
        "There is no board on " + port + " now. " + number + "\n"
        "Check its USB cable and plug it in again. It can get another port then: choose that one.";
}
std::string cannot_open_port(const std::string& port, const std::string& number){
    return "Unable to open serial connection (" + port + "). " + number;
}

}

std::string serial_open_error_windows(const std::string& port, uint32_t error){
    const std::string number = "Error = " + std::to_string(error);
    //  By number: windows.h is not there on the other systems.
    switch (error){
    case 2:     //  ERROR_FILE_NOT_FOUND
        return no_board_on_port(port, "(" + number + ")");
    case 5:     //  ERROR_ACCESS_DENIED: a port is given to one program at a time.
        return port_in_use(
            port, "(" + number + ")",
            "the Arduino IDE, a 3D printer slicer, NZXT CAM, a serial monitor, SerialPrograms"
        );
    default:
        return cannot_open_port(port, number);
    }
}
std::string serial_open_error_posix(const std::string& port, int error, const std::string& group){
    const std::string number = "Error = " + std::to_string(error);
    switch (error){
    case ENOENT:
        return no_board_on_port(port, "(" + number + ")");
    case EBUSY:
        return port_in_use(
            port, "(" + number + ")",
            "the Arduino IDE, a 3D printer slicer, a serial monitor, SerialPrograms"
        );
    case EACCES:{
        //  Not "run as sudo" (the whole program as root), but the group that
        //  may use the port: dialout on Ubuntu and Debian, uucp on Arch.
        std::string str = "Your user may not use " + port + ": permission denied. (" + number + ")";
        if (!group.empty()){
            str +=
                "\nAdd it to the group " + group + " once: sudo usermod -aG " + group + " $USER\n"
                "Then log out and in again (or restart the computer).";
        }
        return str;
    }
    default:
        return cannot_open_port(port, number);
    }
}


}
