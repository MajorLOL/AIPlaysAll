/*  AIPlaysAll: a small FTP client
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Just what the copies of the saves of a modded Switch need
 *  (AIPlaysAll_SwitchSaves.h): log in, list a folder, get a file into memory,
 *  and put one there. Plain FTP with PASV, for a console on the home network.
 *  (Qt has no FTP since version 5.)
 *
 *  Everything waits on the thread that calls it: one thread at a time, and
 *  always the same one.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Ftp_H
#define PokemonAutomation_AIPlaysAll_Ftp_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  What went wrong, in words for the log. "code" is the answer of the server
//  (530: wrong password, 550: no such file), 0 when the connection itself
//  failed, and GAVE_UP when it was told to stop; it is closed in both cases.
//  Who uses it can have codes of its own, below GAVE_UP.
struct FtpError : public std::runtime_error{
    FtpError(int p_code, const std::string& message)
        : std::runtime_error(message)
        , code(p_code)
    {}
    static constexpr int GAVE_UP = -1;
    const int code;
};


class FtpClient{
public:
    //  "give_up" is asked again and again while it waits: when it says true, an
    //  FtpError is thrown and the connection is closed.
    explicit FtpClient(std::function<bool()> give_up);
    ~FtpClient();
    FtpClient(const FtpClient&) = delete;
    void operator=(const FtpClient&) = delete;

    //  Without a user it logs in as "anonymous".
    void connect(const std::string& host, uint16_t port, const std::string& user, const std::string& password);
    void close();
    bool connected() const;

    struct Reply{
        int code = 0;
        std::string text;       //  without the code; the lines with "\n" in between
    };
    //  Any answer is an answer, also an error: only a lost connection throws.
    Reply command(const std::string& line);

    //  The names in a folder, without the folder in front.
    std::vector<std::string> names(const std::string& folder);
    //  Not more than "most" bytes: a larger file throws.
    std::vector<uint8_t> get(const std::string& path, size_t most);
    void put(const std::string& path, const std::vector<uint8_t>& bytes);

private:
    struct Data;

    [[noreturn]] void fail(const std::string& message);
    void wait_a_bit(int64_t started, int timeout_ms, const char* what);
    Reply read_reply();
    void send(const std::string& line);
    void open_passive();
    std::vector<uint8_t> transfer_in(const std::string& line, size_t most);

    const std::function<bool()> m_give_up;
    std::unique_ptr<Data> m_data;
};


}
}
#endif
