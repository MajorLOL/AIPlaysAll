/*  AIPlaysAll Assistant: Signing In with the Browser
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What signing in at an AI service has in common (OAuth with PKCE for a program
 *  on the user's own computer, RFC 8252): the user signs in and says yes in the
 *  browser, and the browser comes back to an address on this computer, where
 *  this waits for it, with a code. What the code gets is up to the service
 *  (Assistant_OpenRouter.h, Assistant_ChatGpt.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_BrowserLogin_H
#define PokemonAutomation_AIPlaysAll_Assistant_BrowserLogin_H

#include <functional>
#include <memory>
#include <QByteArray>
#include <QString>
#include <QUrlQuery>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


class BrowserLogin{
public:
    BrowserLogin();
    //  Waits no longer, and calls nothing any more.
    ~BrowserLogin();
    BrowserLogin(const BrowserLogin&) = delete;
    void operator=(const BrowserLogin&) = delete;

    //  Waits from now on, at a free port of this computer. "came" gets what the
    //  browser brought along, or null when it did not come in time. What it
    //  returns is what the browser shows then, and that is the end of it. A null
    //  text: that was not the browser that signed in, and this waits on. False:
    //  this computer has no port for it.
    bool wait(const QByteArray& path, int limit_ms, std::function<QString(const QUrlQuery* brought)> came);
    //  Where the browser has to come back to: "http://127.0.0.1:<port><path>".
    QByteArray address() const;

    //  A secret of one time: 32 random bytes as text that fits in an address.
    static QByteArray random_text();
    //  What goes along with the page of a secret: its hash, as PKCE wants it.
    static QByteArray challenge_of(const QByteArray& verifier);
    //  What came along in the first line of what the browser asks ("GET
    //  /<path>?code=... HTTP/1.1"). False: it asks something else.
    static bool read_request(const QByteArray& request, const QByteArray& path, QUrlQuery& brought);

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
};



}
}
}
#endif
