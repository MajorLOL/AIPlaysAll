/*  AIPlaysAll Pi TLS: the connection to an agent or a bridge on the network, encrypted, with its certificate pinned
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Wii U bridge on its Raspberry Pi (WiiU/vanilla-bridge) and the test agent of Mobile/agent (0.7.0)
 *  make a key and a self-signed certificate of their own the first time they start, and serve the same
 *  endpoints over TLS on a port of their own. AIPlaysAll does not trust that certificate: it pins it, with
 *  the token it already shares with them:
 *
 *  -   "GET /v1/pin?nonce=<random>" on the plain port, without the token. The answer has the TLS port, the
 *      SHA-256 of the certificate and HMAC-SHA256(token, "aiplaysall-pin:" + nonce + ":" + fingerprint).
 *      Only who knows the token can make that, and the token never goes over the line for it.
 *  -   That fingerprint is kept (AIPlaysAll-Pi-Pins.json, per address and port), and from then on every
 *      connection goes to the TLS port and is dropped unless the certificate is exactly that one.
 *  -   A Pi that was set up again has a new certificate: it is pinned again when the new one is proved
 *      with the token. A pinned Pi never falls back to plain HTTP (a fake "no TLS here" could ask for
 *      that); an agent older than 0.7.0 that was never pinned is reached as before, over plain HTTP.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PiTls_H
#define PokemonAutomation_AIPlaysAll_PiTls_H

#include <functional>
#include <QByteArray>
#include <QString>

class QSslSocket;
class QTcpSocket;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PiTls{


//  What /v1/pin proves: HMAC-SHA256(token, "aiplaysall-pin:" + nonce + ":" + fingerprint), as hex.
QString proof(const QString& token, const QString& nonce, const QString& fingerprint);

struct Pin{
    int port = 0;           //  the TLS port of the agent
    QString fingerprint;    //  SHA-256 of its certificate (DER), 64 lower-case hex digits
};
//  An answer of /v1/pin (its JSON body) checked against the token and the nonce. False: "error" says why.
bool check_answer(const QByteArray& body, const QString& token, const QString& nonce, Pin& pin, QString& error);

//  The SHA-256 of a certificate in DER form, as /v1/pin gives it.
QString fingerprint_of(const QByteArray& der);

//  Connects "socket" to the agent at "host":"port" (its plain port). "connect_plain" connects a socket to a
//  port of that host without TLS (with the program's own address lookup) and says whether it worked.
//  Pinned (or pinned now): the socket goes to the TLS port and is encrypted, with exactly the pinned
//  certificate. Never pinned, and the agent has no TLS (older than 0.7.0, or "tls_off"): plain, as before.
//  False: no connection; "error" says why (the certificate, the TLS port, a proof that does not match).
bool connect(
    QSslSocket& socket, const QString& host, int port, const QString& token, int timeout_msec,
    const std::function<bool(QTcpSocket& socket, int port, int timeout_msec)>& connect_plain,
    QString& error
);

//  Whether the connection to "host":"port" is encrypted now (pinned), for the setup and the self-test.
bool pinned(const QString& host, int port);
//  Forgets the pin of "host":"port" (all of the host's ports when port is 0): a new SD card.
void forget(const QString& host, int port = 0);

//  The checks of --mobile-test.
int run_self_check(QString& log);



}
}
}
#endif
