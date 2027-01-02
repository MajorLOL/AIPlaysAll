/*  AIPlaysAll Remote Play: a second player over the internet
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <thread>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QAbstractItemView>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSerialPortInfo>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>
#include <QVideoFrame>
#include "Common/Cpp/Color.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h"
#include "ControllerInput/Gamepad/GamepadInput_State.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController_from_Gamepad.h"
#include "Controllers/Controller.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Descriptor.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_RemotePlay.h"
#include "AIPlaysAll_RemotePlayAudio.h"
#include "AIPlaysAll_RemotePlayChat.h"
#include "AIPlaysAll_RemotePlayH264.h"
#include "AIPlaysAll_RemotePlayLocalPads.h"
#include "AIPlaysAll_SwitchInputState.h"

#ifdef AIPLAYSALL_DATACHANNEL
#include <rtc/rtc.hpp>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{

using namespace NintendoSwitch;


namespace{

int64_t now_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}

void log(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Remote play: " + text, color);
}

const char CODE_LETTERS[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
constexpr size_t CODE_LENGTH = 10;

}


//  ---- the controller over the wire

bool decode_pad(const uint8_t* data, size_t size, PadPacket& packet){
    if (data == nullptr || size != PAD_MESSAGE_SIZE || data[0] != PAD_STATE || data[1] != 1){
        return false;
    }
    if (data[8] > 8 || data[13] != 0 || data[14] != 0 || data[15] != 0){
        return false;
    }
    packet.sequence = (uint16_t)(data[2] | (data[3] << 8));
    packet.buttons = (uint32_t)data[4] | ((uint32_t)data[5] << 8) | ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);
    packet.dpad = data[8];
    packet.left_x = (int8_t)data[9];
    packet.left_y = (int8_t)data[10];
    packet.right_x = (int8_t)data[11];
    packet.right_y = (int8_t)data[12];
    return true;
}
std::vector<uint8_t> encode_pad(const PadPacket& packet){
    std::vector<uint8_t> out(PAD_MESSAGE_SIZE, 0);
    out[0] = PAD_STATE;
    out[1] = 1;
    out[2] = (uint8_t)(packet.sequence & 0xff);
    out[3] = (uint8_t)(packet.sequence >> 8);
    out[4] = (uint8_t)(packet.buttons & 0xff);
    out[5] = (uint8_t)((packet.buttons >> 8) & 0xff);
    out[6] = (uint8_t)((packet.buttons >> 16) & 0xff);
    out[7] = (uint8_t)((packet.buttons >> 24) & 0xff);
    out[8] = packet.dpad;
    out[9] = (uint8_t)packet.left_x;
    out[10] = (uint8_t)packet.left_y;
    out[11] = (uint8_t)packet.right_x;
    out[12] = (uint8_t)packet.right_y;
    return out;
}
bool is_newer(uint16_t sequence, uint16_t last){
    const uint16_t ahead = (uint16_t)(sequence - last);
    return ahead != 0 && ahead < 0x8000;
}
uint32_t allowed_buttons(bool allow_home){
    uint32_t allowed =
        BUTTON_Y | BUTTON_B | BUTTON_A | BUTTON_X | BUTTON_L | BUTTON_R | BUTTON_ZL | BUTTON_ZR |
        BUTTON_MINUS | BUTTON_PLUS | BUTTON_LCLICK | BUTTON_RCLICK;
    if (allow_home){
        allowed |= BUTTON_HOME | BUTTON_CAPTURE;
    }
    return allowed;
}
namespace{
double stick(int8_t value){
    if (value == -128){
        value = -127;
    }
    return (double)value / 127.0;
}
}
ProControllerState pad_state(const PadPacket& packet, bool allow_home){
    ProControllerState state;
    state.buttons = (Button)(packet.buttons & allowed_buttons(allow_home));
    state.dpad = packet.dpad <= 8 ? (DpadPosition)packet.dpad : DPAD_NONE;
    state.left_joystick = JoystickPosition(stick(packet.left_x), stick(packet.left_y));
    state.right_joystick = JoystickPosition(stick(packet.right_x), stick(packet.right_y));
    return state;
}


//  ---- the code

std::string make_code(){
    const size_t letters = sizeof(CODE_LETTERS) - 1;
    std::string code;
    for (size_t c = 0; c < CODE_LENGTH; c++){
        if (c == CODE_LENGTH / 2){
            code += '-';
        }
        code += CODE_LETTERS[QRandomGenerator::system()->bounded((quint32)letters)];
    }
    return code;
}
std::string clean_code(const std::string& code){
    std::string out;
    for (char ch : code){
        if (ch == ' ' || ch == '-'){
            continue;
        }
        if (ch >= 'a' && ch <= 'z'){
            ch = (char)(ch - 'a' + 'A');
        }
        out += ch;
        if (out.size() > 64){
            break;
        }
    }
    return out;
}
bool same_code(const std::string& a, const std::string& b){
    const std::string x = clean_code(a);
    const std::string y = clean_code(b);
    if (x.empty() || y.empty()){
        return false;
    }
    //  Every character is looked at, whatever differs first.
    unsigned diff = (unsigned)(x.size() ^ y.size());
    const size_t n = std::max(x.size(), y.size());
    for (size_t c = 0; c < n; c++){
        const unsigned cx = c < x.size() ? (unsigned char)x[c] : 0u;
        const unsigned cy = c < y.size() ? (unsigned char)y[c] : 0u;
        diff |= cx ^ cy;
    }
    return diff == 0;
}

void Invite::open(const std::string& code, int64_t now_ms_, bool once){
    m_code = code;
    m_opened_ms = now_ms_;
    m_wrong = 0;
    m_withdrawn = false;
    m_used = false;
    m_once = once;
}
void Invite::close(){
    m_code.clear();
    m_wrong = 0;
    m_withdrawn = false;
    m_used = false;
    m_once = false;
}
CodeCheck Invite::check(const std::string& code, int64_t now_ms_){
    if (m_code.empty()){
        return CodeCheck::NONE;
    }
    if (m_withdrawn){
        return CodeCheck::WITHDRAWN;
    }
    if (!m_used && now_ms_ - m_opened_ms > UNUSED_MS){
        return CodeCheck::EXPIRED;
    }
    if (same_code(code, m_code)){
        return m_once && m_used ? CodeCheck::USED : CodeCheck::OK;
    }
    m_wrong++;
    if (m_wrong >= MAX_WRONG){
        m_withdrawn = true;
        return CodeCheck::WITHDRAWN;
    }
    return CodeCheck::WRONG;
}


//  ---- the answer that goes out

bool is_private_address(const std::string& address){
    QHostAddress host;
    if (!host.setAddress(QString::fromStdString(address))){
        //  A name (".local" of mDNS) is of the home network too.
        return true;
    }
    if (host.isLoopback() || host.isLinkLocal() || host.isUniqueLocalUnicast()){
        return true;
    }
    bool v4 = false;
    const quint32 ip = host.toIPv4Address(&v4);
    if (v4){
        const quint32 a = ip >> 24;
        const quint32 b = (ip >> 16) & 0xff;
        return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254) || a == 127 ||
            (a == 100 && b >= 64 && b <= 127);  //  the carrier's own network (CGNAT)
    }
    return false;
}
std::string without_local_candidates(const std::string& sdp){
    std::string out;
    size_t start = 0;
    while (start < sdp.size()){
        size_t end = sdp.find('\n', start);
        const size_t next = end == std::string::npos ? sdp.size() : end + 1;
        const std::string line = sdp.substr(start, next - start);
        start = next;
        if (line.rfind("a=candidate:", 0) == 0){
            //  a=candidate:<foundation> <component> <transport> <priority> <address> <port> typ <type> ...
            std::vector<std::string> parts;
            size_t p = 0;
            std::string trimmed = line;
            while (!trimmed.empty() && (trimmed.back() == '\r' || trimmed.back() == '\n')){
                trimmed.pop_back();
            }
            while (p < trimmed.size()){
                const size_t space = trimmed.find(' ', p);
                parts.push_back(trimmed.substr(p, space == std::string::npos ? std::string::npos : space - p));
                if (space == std::string::npos){
                    break;
                }
                p = space + 1;
            }
            if (parts.size() >= 8 && parts[6] == "typ" && parts[7] == "host" && is_private_address(parts[4])){
                continue;
            }
        }
        out += line;
    }
    return out;
}


//  ---- the web server

namespace{

std::string lower(std::string text){
    for (char& ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ch = (char)(ch - 'A' + 'a');
        }
    }
    return text;
}
std::string trim(const std::string& text){
    size_t a = 0;
    size_t b = text.size();
    while (a < b && (text[a] == ' ' || text[a] == '\t')){
        a++;
    }
    while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r')){
        b--;
    }
    return text.substr(a, b - a);
}

constexpr size_t MAX_HEAD = 8192;
constexpr size_t MAX_BODY = 32 * 1024;

}

int parse_request(const std::string& bytes, HttpRequest& request){
    const size_t head_end = bytes.find("\r\n\r\n");
    if (head_end == std::string::npos){
        return bytes.size() > MAX_HEAD ? -1 : 0;
    }
    if (head_end > MAX_HEAD){
        return -1;
    }
    HttpRequest out;
    const std::string head = bytes.substr(0, head_end);
    size_t line_end = head.find("\r\n");
    const std::string first = head.substr(0, line_end);
    const size_t s1 = first.find(' ');
    const size_t s2 = s1 == std::string::npos ? std::string::npos : first.find(' ', s1 + 1);
    if (s1 == std::string::npos || s2 == std::string::npos || first.compare(s2 + 1, 5, "HTTP/") != 0){
        return -1;
    }
    out.method = first.substr(0, s1);
    out.path = first.substr(s1 + 1, s2 - s1 - 1);
    const size_t query = out.path.find('?');
    if (query != std::string::npos){
        out.path.resize(query);
    }
    size_t at = line_end == std::string::npos ? head.size() : line_end + 2;
    while (at < head.size()){
        const size_t end = head.find("\r\n", at);
        const std::string line = head.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? head.size() : end + 2;
        const size_t colon = line.find(':');
        if (colon == std::string::npos){
            return -1;
        }
        out.headers[lower(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
    }
    size_t length = 0;
    auto it = out.headers.find("content-length");
    if (it != out.headers.end()){
        const std::string& text = it->second;
        if (text.empty() || text.size() > 7 || text.find_first_not_of("0123456789") != std::string::npos){
            return -1;
        }
        length = (size_t)std::stoul(text);
    }
    if (out.headers.count("transfer-encoding")){
        return -1;
    }
    if (length > MAX_BODY){
        return -1;
    }
    if (bytes.size() < head_end + 4 + length){
        return 0;
    }
    out.body = bytes.substr(head_end + 4, length);
    request = std::move(out);
    return 1;
}

std::string http_bytes(const HttpResponse& response){
    const char* reason = "OK";
    switch (response.status){
    case 200: reason = "OK"; break;
    case 400: reason = "Bad Request"; break;
    case 403: reason = "Forbidden"; break;
    case 404: reason = "Not Found"; break;
    case 405: reason = "Method Not Allowed"; break;
    case 410: reason = "Gone"; break;
    case 413: reason = "Payload Too Large"; break;
    case 503: reason = "Service Unavailable"; break;
    default: reason = "Error";
    }
    std::string out = "HTTP/1.1 " + std::to_string(response.status) + " " + reason + "\r\n";
    out += "Content-Type: " + (response.content_type.empty() ? std::string("text/plain; charset=utf-8") : response.content_type) + "\r\n";
    out += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
    out +=
        "Cache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "X-Frame-Options: DENY\r\n"
        "Referrer-Policy: no-referrer\r\n"
        "Cross-Origin-Opener-Policy: same-origin\r\n"
        "Permissions-Policy: camera=(), microphone=(), geolocation=(), gamepad=(self)\r\n"
        "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'unsafe-inline'; img-src blob:; "
            "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n"
        "Connection: close\r\n\r\n";
    out += response.body;
    return out;
}

bool same_origin(const HttpRequest& request){
    auto origin = request.headers.find("origin");
    auto host = request.headers.find("host");
    if (origin == request.headers.end() || host == request.headers.end() || host->second.empty()){
        return false;
    }
    return origin->second == "https://" + host->second || origin->second == "http://" + host->second;
}

namespace{

const char PAGE_HTML[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="referrer" content="no-referrer">
<title>AIPlaysAll - Play along</title>
<style>
html,body{margin:0;height:100%;background:#101114;color:#e8e8ea;font:16px system-ui,sans-serif}
#join{max-width:520px;margin:12vh auto;padding:24px;background:#1b1d22;border-radius:14px}
h1{font-size:22px;margin:0 0 12px}
input{font:22px monospace;letter-spacing:2px;width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #555;background:#0c0d10;color:#fff;text-transform:uppercase}
button{font:16px system-ui;padding:10px 18px;margin-top:12px;border-radius:8px;border:0;background:#3a7bd5;color:#fff;cursor:pointer}
#play{display:none;position:fixed;inset:0}
canvas{width:100%;height:100%;object-fit:contain;display:block;background:#000}
#bar{position:fixed;left:0;right:0;bottom:0;padding:6px 10px;background:rgba(0,0,0,.6);font:13px system-ui;display:flex;flex-wrap:wrap;gap:6px 14px;align-items:center}
#bar button{margin:0;padding:4px 10px;font-size:13px}
.small{font-size:13px;color:#aab}
.err{color:#ff8080}
ol{padding-left:20px;margin:8px 0}
li{margin:4px 0}
table{border-collapse:collapse;font-size:13px;color:#ccd;margin-top:6px}
td{padding:2px 10px 2px 0;vertical-align:top}
#help{display:none;z-index:10;position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);max-width:560px;width:92%;max-height:80vh;overflow:auto;background:#1b1d22;border-radius:14px;padding:18px;box-shadow:0 8px 40px #000}
</style></head><body>
<div id="join">
<h1>Play along</h1>
<p class="small">The person who sent you this link plays player 1 on their own console. You play another controller of it (player 2, 3 or 4: your code says which), from here, over the internet.</p>
<input id="code" autocomplete="off" spellcheck="false" maxlength="16" placeholder="ABCDE-FGHJK">
<button id="go">Join</button>
<p id="msg" class="small"></p>
<div class="small" id="howto">
<b>How to play along</b>
<ol>
<li>Use Chrome, Edge or Firefox. On a computer you can play with the keyboard; on a phone or tablet connect a controller first (Bluetooth or USB): there are no buttons on the screen.</li>
<li>Type the code they gave you (it is often in the link already) and press Join.</li>
<li>Press any button on your controller once: browsers only see a controller after a press. The bar at the bottom then shows its name.</li>
<li>No sound? Press "Sound" in the bar. Keep this page in front (on a phone: screen on, no other app), or the connection stops.</li>
<li>When the connection drops, the page connects again by itself; if it cannot, press Leave and Join again with the same code.</li>
<li>Player 1 can set the order on the Switch: Controllers &gt; Change Grip/Order, then press L and R together on your controller.</li>
</ol>
<b>Buttons</b>
<table>
<tr><td>Controller</td><td>As on a Switch: the bottom button is B, the right one A, the left one Y, the top one X; sticks, D-pad, L, R, ZL, ZR, + and - as they are.</td></tr>
<tr><td>Keyboard</td><td>Arrows = D-pad, W A S D = left stick, K = A, J = B, I = X, U = Y, Q = L, E = R, 1 = ZL, 3 = ZR, Enter = +, Backspace = -.</td></tr>
</table>
</div>
</div>
<div id="help"></div>
<div id="play"><canvas id="screen" width="1280" height="720"></canvas>
<div id="bar"><span id="state">Connecting...</span><span id="rtt"></span><span id="fps"></span><span id="pad"></span>
<span id="snd"></span>
<span style="flex:1"></span><button id="sound">Sound: on</button><button id="helpb">Help</button><button id="full">Full screen</button><button id="leave">Leave</button></div></div>
<script src="p2.js"></script>
</body></html>
)HTML";

const char PAGE_JS[] = R"JS('use strict';
const $ = (id) => document.getElementById(id);
const ICE = [{urls: 'stun:stun.l.google.com:19302'}, {urls: 'stun:stun.cloudflare.com:3478'}];
let pc = null, pad = null, video = null, seq = 0, last = '', lastSend = 0, frames = 0, drawing = false, pending = null;
//  H.264 (WebCodecs): the decoder, the parts of the picture under way, and what the bar shows.
let h264 = null, decoder = null, needKey = true, parts = [], partsOf = -1, h264Faults = 0, lastAsk = 0, source = '';
let makeMs = 0, unpackMs = 0;
//  Sound: played about 40 ms after it comes. Each gap (a piece came too late) adds 20 ms, up to
//  160 ms; 10 seconds without a gap takes 10 ms off again. 110 ms later than that and it starts
//  over (the line caught up).
let audio = null, actx = null, adec = null, playAt = 0, soundOn = true, soundHow = '', needPcm = false;
let soundAhead = 0.04, soundCalmSince = 0;
//  A connection that drops is made again with the same code, up to 3 times in a row.
let joinedCode = '', rejoins = 0, rejoinTimer = null, timersOn = false;
const SOUND_MIN = 0.04, SOUND_MAX = 0.16, SOUND_LATE = 0.11;
const sentAt = new Map();
const keys = new Set();
$('code').value = decodeURIComponent((location.hash || '').slice(1));
history.replaceState(null, '', location.pathname);
$('go').onclick = join;
$('code').addEventListener('keydown', (e) => { if (e.key === 'Enter') join(); });
$('leave').onclick = () => location.reload();
$('sound').onclick = () => {
  soundOn = !soundOn; $('sound').textContent = soundOn ? 'Sound: on' : 'Sound: off';
  if (actx) { if (soundOn) actx.resume(); else actx.suspend(); }
};
$('helpb').onclick = () => {
  const h = $('help');
  if (h.style.display === 'block') { h.style.display = 'none'; return; }
  h.innerHTML = $('howto').innerHTML + '<button id="helpclose">Close</button>';
  h.style.display = 'block';
  $('helpclose').onclick = () => { h.style.display = 'none'; };
};
$('full').onclick = () => document.documentElement.requestFullscreen && document.documentElement.requestFullscreen();
addEventListener('keydown', (e) => { if (pad && !e.repeat) { keys.add(e.code); if (e.code.startsWith('Arrow') || e.code === 'Space') e.preventDefault(); } });
addEventListener('keyup', (e) => keys.delete(e.code));
addEventListener('blur', () => keys.clear());

function msg(text, bad) { $('msg').textContent = text; $('msg').className = bad ? 'small err' : 'small'; }

function teardown() {
  const old = pc;
  pc = pad = video = h264 = audio = null;
  try { if (decoder && decoder.state !== 'closed') decoder.close(); } catch (e) {}
  try { if (adec && adec.state !== 'closed') adec.close(); } catch (e) {}
  decoder = null; adec = null; needKey = true; parts = []; partsOf = -1; h264Faults = 0; playAt = 0;
  if (old) { try { old.close(); } catch (e) {} }
}

function rejoin() {
  clearTimeout(rejoinTimer); rejoinTimer = null;
  if (++rejoins > 3) { teardown(); $('state').textContent = 'The connection failed. Press Leave and join again.'; return; }
  $('state').textContent = 'Connecting again (' + rejoins + ' of 3)...';
  teardown();
  join(true);
}

async function join(again) {
  const code = again === true ? joinedCode : $('code').value.trim();
  if (!code) { msg('Type the code first.', true); return; }
  $('go').disabled = true; msg('Connecting...');
  try {
    pc = new RTCPeerConnection({iceServers: ICE});
    const me = pc;
    pad = pc.createDataChannel('pad', {ordered: false, maxRetransmits: 0});
    pad.binaryType = 'arraybuffer';
    video = pc.createDataChannel('video', {ordered: false, maxRetransmits: 0});
    video.binaryType = 'arraybuffer';
    //  The sound: made now, while the click on Join still counts (browsers start sound only after one).
    if (!actx) { try { actx = new AudioContext({latencyHint: 'interactive', sampleRate: 48000}); } catch (e) { actx = null; } }
    if (actx) {
      audio = pc.createDataChannel('audio', {ordered: false, maxRetransmits: 0});
      audio.binaryType = 'arraybuffer';
      audio.onmessage = (e) => onSound(e.data);
      needPcm = !(await canOpus());
    }
    if (await canH264()) {
      //  In order and resent: a lost picture would spoil the ones after it. The program leaves
      //  pictures out (not half pictures) while the line is behind.
      h264 = pc.createDataChannel('h264', {ordered: true});
      h264.binaryType = 'arraybuffer';
      h264.onmessage = (e) => onH264(e.data);
    }
    pad.onmessage = (e) => {
      const b = new DataView(e.data);
      if (b.byteLength === 9 && b.getUint8(0) === 3) {
        const ms = Math.round(performance.now() - b.getFloat64(1, true));
        $('rtt').textContent = 'Delay: ' + ms + ' ms';
        //  The program keeps it for its run health.
        const r = new DataView(new ArrayBuffer(3)); r.setUint8(0, 7); r.setUint16(1, Math.min(ms, 60000), true);
        if (pad.readyState === 'open') pad.send(r.buffer);
      }
    };
    video.onmessage = (e) => { source = 'JPEG'; pending = e.data; frames++; if (!drawing) draw(); };
    pc.onconnectionstatechange = () => {
      if (pc !== me) return;
      const s = me.connectionState;
      if (s === 'connected') {
        rejoins = 0; clearTimeout(rejoinTimer); rejoinTimer = null;
        $('state').textContent = 'Connected (peer to peer)';
      } else if (s === 'disconnected') {
        //  Often back by itself within a few seconds; else made again.
        $('state').textContent = 'Connection lost, waiting...';
        if (!rejoinTimer) rejoinTimer = setTimeout(rejoin, 4000);
      } else if (s === 'failed') {
        rejoin();
      } else {
        $('state').textContent = s;
      }
    };
    await pc.setLocalDescription(await pc.createOffer());
    await new Promise((done) => {
      if (pc.iceGatheringState === 'complete') return done();
      pc.addEventListener('icegatheringstatechange', () => { if (pc.iceGatheringState === 'complete') done(); });
      setTimeout(done, 2500);
    });
    const r = await fetch('offer', {method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify({code, sdp: pc.localDescription.sdp})});
    const j = await r.json().catch(() => ({}));
    if (!r.ok) throw new Error(j.error || ('The host said ' + r.status));
    await pc.setRemoteDescription({type: 'answer', sdp: j.sdp});
    joinedCode = code;
    $('join').style.display = 'none'; $('play').style.display = 'block';
    if (timersOn) return;
    timersOn = true;
    setInterval(tick, 4);
    setInterval(ping, 1000);
    setInterval(() => {
      let text = frames + ' pictures/s' + (source ? ' (' + source + ')' : '');
      if (source === 'H.264') text += ', made in ' + makeMs + ' ms, unpacked in ' + unpackMs + ' ms';
      $('fps').textContent = text; frames = 0;
      $('snd').textContent = soundHow ? 'Sound: ' + soundHow + ', ' + Math.round(soundAhead * 1000) + ' ms buffer' : '';
    }, 1000);
  } catch (e) {
    if (again === true) {
      //  Connecting again failed: once more in a few seconds (rejoin() counts).
      $('state').textContent = 'Could not connect again: ' + String(e.message || e);
      teardown();
      rejoinTimer = setTimeout(rejoin, 3000);
      return;
    }
    msg(String(e.message || e), true); $('go').disabled = false;
    teardown();
    if (actx) { actx.close(); actx = null; }
  }
}

async function canH264() {
  if (!('VideoDecoder' in window) || !('EncodedVideoChunk' in window)) return false;
  try { return (await VideoDecoder.isConfigSupported({codec: 'avc1.42E01F', optimizeForLatency: true})).supported; } catch (e) { return false; }
}

async function canOpus() {
  if (!('AudioDecoder' in window)) return false;
  try { return (await AudioDecoder.isConfigSupported({codec: 'opus', sampleRate: 48000, numberOfChannels: 2})).supported; } catch (e) { return false; }
}

function play(left, right) {
  if (!actx || !soundOn) return;
  const buffer = actx.createBuffer(2, left.length, 48000);
  buffer.copyToChannel(left, 0); buffer.copyToChannel(right, 1);
  const now = actx.currentTime;
  if (playAt > 0 && playAt < now + 0.005) {
    soundAhead = Math.min(SOUND_MAX, soundAhead + 0.02); soundCalmSince = now;
  } else if (now - soundCalmSince > 10 && soundAhead > SOUND_MIN) {
    soundAhead = Math.max(SOUND_MIN, soundAhead - 0.01); soundCalmSince = now;
  }
  if (playAt < now + 0.005 || playAt > now + soundAhead + SOUND_LATE) playAt = now + soundAhead;
  const node = actx.createBufferSource(); node.buffer = buffer; node.connect(actx.destination); node.start(playAt);
  playAt += buffer.duration;
}

function onSound(data) {
  const v = new DataView(data);
  if (v.byteLength < 6 || v.getUint8(0) !== 65) return;
  const format = v.getUint8(1), number = v.getUint32(2, true);
  if (format === 2) {
    const pcm = new Int16Array(data.slice(6)), n = pcm.length >> 1;
    const left = new Float32Array(n), right = new Float32Array(n);
    for (let i = 0; i < n; i++) { left[i] = pcm[2 * i] / 32768; right[i] = pcm[2 * i + 1] / 32768; }
    soundHow = 'PCM'; play(left, right); return;
  }
  if (format !== 1) return;
  if (!adec) {
    adec = new AudioDecoder({
      output: (a) => {
        const n = a.numberOfFrames, left = new Float32Array(n), right = new Float32Array(n);
        try {
          a.copyTo(left, {planeIndex: 0, format: 'f32-planar'});
          a.copyTo(right, {planeIndex: a.numberOfChannels > 1 ? 1 : 0, format: 'f32-planar'});
          soundHow = 'Opus'; play(left, right);
        } catch (e) {}
        a.close();
      },
      error: () => { adec = null; ask(6); },
    });
    try { adec.configure({codec: 'opus', sampleRate: 48000, numberOfChannels: 2}); } catch (e) { adec = null; ask(6); return; }
  }
  try { adec.decode(new EncodedAudioChunk({type: 'key', timestamp: number * 20000, data: new Uint8Array(data, 6)})); } catch (e) {}
}

function ask(what) {
  //  4 = a key frame please, 5 = JPEG please, 6 = the sound as PCM please.
  if (!pad || pad.readyState !== 'open') return;
  const now = performance.now();
  if (what === 4) { if (now - lastAsk < 500) return; lastAsk = now; }
  pad.send(new Uint8Array([what]).buffer);
}

function h264Fault() {
  try { if (decoder && decoder.state !== 'closed') decoder.close(); } catch (e) {}
  decoder = null; needKey = true;
  if (++h264Faults > 5) { ask(5); h264 = null; return; }
  ask(4);
}

function codecOf(bytes) {
  for (let i = 0; i + 6 < bytes.length; i++) {
    if (bytes[i] === 0 && bytes[i + 1] === 0 && bytes[i + 2] === 1 && (bytes[i + 3] & 0x1f) === 7) {
      return 'avc1.' + [bytes[i + 4], bytes[i + 5], bytes[i + 6]].map((b) => b.toString(16).padStart(2, '0')).join('').toUpperCase();
    }
  }
  return '';
}

function onH264(data) {
  if (!h264) return;
  const v = new DataView(data);
  if (v.byteLength < 10 || v.getUint8(0) !== 72) return;
  const key = (v.getUint8(1) & 1) === 1, ms = v.getUint16(2, true), number = v.getUint32(4, true);
  const part = v.getUint8(8), count = v.getUint8(9);
  if (part === 0) { parts = []; partsOf = number; }
  if (number !== partsOf || part !== parts.length) { parts = []; partsOf = -1; return; }
  parts.push(new Uint8Array(data, 10));
  if (parts.length < count) return;
  let size = 0; for (const p of parts) size += p.length;
  const bytes = new Uint8Array(size); let at = 0; for (const p of parts) { bytes.set(p, at); at += p.length; }
  parts = []; partsOf = -1;
  makeMs = ms;
  if (needKey && !key) { ask(4); return; }
  if (!decoder) {
    const codec = codecOf(bytes);
    if (!codec) { h264Fault(); return; }
    decoder = new VideoDecoder({
      output: (frame) => {
        const t = sentAt.get(frame.timestamp); sentAt.delete(frame.timestamp);
        if (t !== undefined) unpackMs = Math.round(performance.now() - t);
        const c = $('screen');
        if (c.width !== frame.displayWidth || c.height !== frame.displayHeight) { c.width = frame.displayWidth; c.height = frame.displayHeight; }
        c.getContext('2d').drawImage(frame, 0, 0); frame.close();
        source = 'H.264'; frames++; h264Faults = 0;
      },
      error: () => h264Fault(),
    });
    try { decoder.configure({codec, optimizeForLatency: true}); } catch (e) { h264Fault(); return; }
  }
  needKey = false;
  if (decoder.decodeQueueSize > 3) { needKey = true; ask(4); return; }
  const timestamp = number * 16667;
  sentAt.set(timestamp, performance.now());
  if (sentAt.size > 60) sentAt.delete(sentAt.keys().next().value);
  try { decoder.decode(new EncodedVideoChunk({type: key ? 'key' : 'delta', timestamp, data: bytes})); } catch (e) { h264Fault(); }
}

async function draw() {
  drawing = true;
  while (pending) {
    const data = pending; pending = null;
    try {
      const bmp = await createImageBitmap(new Blob([data], {type: 'image/jpeg'}));
      const c = $('screen');
      if (c.width !== bmp.width || c.height !== bmp.height) { c.width = bmp.width; c.height = bmp.height; }
      c.getContext('2d').drawImage(bmp, 0, 0); bmp.close();
    } catch (e) {}
  }
  drawing = false;
}

function ping() {
  if (!pad || pad.readyState !== 'open') return;
  const b = new DataView(new ArrayBuffer(9)); b.setUint8(0, 2); b.setFloat64(1, performance.now(), true); pad.send(b.buffer);
}

const BIT = {Y: 1, B: 2, A: 4, X: 8, L: 16, R: 32, ZL: 64, ZR: 128, MINUS: 256, PLUS: 512, LCLICK: 1024, RCLICK: 2048, HOME: 4096, CAPTURE: 8192};
//  The standard mapping of the Gamepad API by position: the bottom button is B, the right one A (as on a Switch).
const PADMAP = [BIT.B, BIT.A, BIT.Y, BIT.X, BIT.L, BIT.R, BIT.ZL, BIT.ZR, BIT.MINUS, BIT.PLUS, BIT.LCLICK, BIT.RCLICK, 0, 0, 0, 0, BIT.HOME, BIT.CAPTURE];
const KEYMAP = {KeyK: BIT.A, KeyJ: BIT.B, KeyI: BIT.X, KeyU: BIT.Y, KeyQ: BIT.L, KeyE: BIT.R, Digit1: BIT.ZL, Digit3: BIT.ZR, Enter: BIT.PLUS, Backspace: BIT.MINUS};
function axis(v) { v = Math.max(-1, Math.min(1, v || 0)); return Math.abs(v) < 0.12 ? 0 : Math.round(v * 127); }

function tick() {
  if (!pad || pad.readyState !== 'open') return;
  if (needPcm) { needPcm = false; ask(6); }
  let buttons = 0, up = 0, down = 0, left = 0, right = 0, lx = 0, ly = 0, rx = 0, ry = 0, name = '';
  for (const g of (navigator.getGamepads ? navigator.getGamepads() : [])) {
    if (!g || !g.connected) continue;
    name = g.id;
    g.buttons.forEach((b, i) => { if ((b.pressed || b.value > 0.5) && PADMAP[i]) buttons |= PADMAP[i]; });
    if (g.buttons[12] && g.buttons[12].pressed) up = 1;
    if (g.buttons[13] && g.buttons[13].pressed) down = 1;
    if (g.buttons[14] && g.buttons[14].pressed) left = 1;
    if (g.buttons[15] && g.buttons[15].pressed) right = 1;
    lx = axis(g.axes[0]); ly = -axis(g.axes[1]); rx = axis(g.axes[2]); ry = -axis(g.axes[3]);
    break;
  }
  for (const k of keys) { if (KEYMAP[k]) buttons |= KEYMAP[k]; }
  if (keys.has('ArrowUp')) up = 1; if (keys.has('ArrowDown')) down = 1; if (keys.has('ArrowLeft')) left = 1; if (keys.has('ArrowRight')) right = 1;
  if (keys.has('KeyW')) ly = 127; if (keys.has('KeyS')) ly = -127; if (keys.has('KeyA')) lx = -127; if (keys.has('KeyD')) lx = 127;
  const dx = right - left, dy = down - up;
  const dpad = [[7, 0, 1], [6, 8, 2], [5, 4, 3]][dy + 1][dx + 1];
  const key = buttons + ',' + dpad + ',' + lx + ',' + ly + ',' + rx + ',' + ry;
  const now = performance.now();
  if (key === last && now - lastSend < 50) return;
  if (pad.bufferedAmount > 64) return;
  last = key; lastSend = now; seq = (seq + 1) & 0xffff;
  const b = new DataView(new ArrayBuffer(16));
  b.setUint8(0, 1); b.setUint8(1, 1); b.setUint16(2, seq, true); b.setUint32(4, buttons, true); b.setUint8(8, dpad);
  b.setInt8(9, lx); b.setInt8(10, ly); b.setInt8(11, rx); b.setInt8(12, ry);
  pad.send(b.buffer);
  $('pad').textContent = name ? 'Controller: ' + name.slice(0, 40) : 'No controller seen yet (press a button on it), keyboard works';
}
)JS";

}

bool static_response(const HttpRequest& request, HttpResponse& response){
    if (request.method == "POST" && request.path == "/offer"){
        return false;
    }
    if (request.method != "GET" && request.method != "HEAD"){
        response.status = 405;
        response.body = "Only the page and its offer are here.";
        return true;
    }
    if (request.path == "/" || request.path == "/index.html"){
        response.status = 200;
        response.content_type = "text/html; charset=utf-8";
        response.body = PAGE_HTML;
        return true;
    }
    if (request.path == "/p2.js"){
        response.status = 200;
        response.content_type = "text/javascript; charset=utf-8";
        response.body = PAGE_JS;
        return true;
    }
    response.status = 404;
    response.body = "Not here.";
    return true;
}


//  ---- the boards

namespace{

//  One board for each seat: player 2 plays the board of the program that is
//  open (set_target()), players 3 and 4 a board of their own (ExtraBoard).
struct Board{
    std::mutex lock;
    Target target;
    std::atomic<uint64_t> sent{0};
    std::atomic<uint64_t> refused{0};
    std::string last_refusal;   //  under lock
    bool holding = false;       //  under lock: the last state it got was not "everything let go"
};
Board g_boards[SEATS];
//  For the run health (coop_delays()): whether a friend is connected on a seat
//  and the delay their page told last; for a gamepad here, the time its states
//  took to reach the board since the last look.
std::atomic<bool> g_line_up[SEATS];
std::atomic<int> g_line_ms[SEATS] = {-1, -1, -1};
std::atomic<uint64_t> g_pad_us_sum[SEATS];
std::atomic<uint64_t> g_pad_us_count[SEATS];
std::atomic<int> g_pad_ms_last[SEATS] = {-1, -1, -1};
std::atomic<bool> g_busy(false);        //  a program runs on player 2's board
//  Player 2 plays the board of the program that is open (set_target()), else
//  the board of this installation (the one the setup page shows), once player 2
//  is invited or has a gamepad here (MajorLOL, 15 December 2026).
std::atomic<bool> g_program_target(false);
//  Until then (ms) the board of this installation stays let go: a program opens.
std::atomic<int64_t> g_own_pause_until(0);
std::atomic<bool> g_allow_home(false);
//  While the board makes itself player 2 on the Switch (BoardSwap), only the
//  swap may press on player 2's board.
std::atomic<bool> g_swapping(false);
thread_local bool t_swap_sender = false;

//  Sends a state to the board of a seat. Any thread.
bool send_to_board(int seat, const ProControllerState& state){
    Board& board = g_boards[seat];
    std::lock_guard<std::mutex> lg(board.lock);
    if (seat == 0 && g_swapping.load() && !t_swap_sender){
        board.refused++;
        board.last_refusal = "the board makes itself player 2 on the Switch";
        return false;
    }
    if (!board.target){
        board.refused++;
        board.last_refusal = seat == 0 ? "no program of this console is open and no board is on the setup page" : "no board is chosen for this player";
        return false;
    }
    if (seat == 0 && g_busy.load()){
        if (!state.is_neutral()){
            board.refused++;
            board.last_refusal = "a program runs on the console";
            return false;
        }
        //  Letting go cancels everything the controller still has to do, the
        //  presses of the program too: only for what player 2 still held when
        //  the program started, never for a press that was refused.
        if (!board.holding){
            return true;
        }
    }
    //  Switch presses already: they go to the board as they are, not through
    //  the gamepad mapping of the settings (AIPlaysAll_SwitchInputState.h).
    const SwitchInputState input(state);
    const std::string error = board.target(input);
    board.holding = error.empty() && !state.is_neutral();
    if (!error.empty()){
        board.refused++;
        board.last_refusal = error;
        return false;
    }
    board.sent++;
    return true;
}
//  The Switch numbers the controllers in the order they connect, so the board
//  is often player 1. In Controllers > Change Grip/Order the order is who
//  presses L and R first: the player presses on their own controller, then the
//  board presses here and becomes the next player (MajorLOL, 15 December 2026).
bool press_order_buttons(int seat){
    ProControllerState state;
    state.buttons = (Button)(BUTTON_L | BUTTON_R);
    if (!send_to_board(seat, state)){
        return false;
    }
    QTimer::singleShot(300, [seat]{ send_to_board(seat, ProControllerState()); });
    return true;
}
bool has_target(int seat){
    Board& board = g_boards[seat];
    std::lock_guard<std::mutex> lg(board.lock);
    return (bool)board.target;
}

//  ---- the board becomes player 2 on the Switch
//
//  Without co-op the board is player 1 (the program plays it). When player 2
//  comes, the user takes player 1 over with their own controller and the board
//  has to be player 2 (MajorLOL, 16 December 2026). The Switch only changes the
//  numbers in Controllers > Change Grip/Order, where the order is who presses
//  L and R first. So the board goes there itself (HOME, the bottom row to its
//  end, two to the left: Controllers, then Change Grip/Order), waits until the
//  picture of the capture card changes (the user pressed L and R: player 1),
//  presses L and R itself (player 2), A for Done, and goes back to the game.
//  Experimental: the place of Controllers on HOME is that of the Switch 1 and 2
//  menus of December 2026, not seen on a console yet.
enum class SwapStage{
    NONE, WAITING_BOARD, TO_MENU, YOUR_TURN, NO_PICTURE, BOARD_TURN, DONE, NOT_SEEN, NO_BOARD, CANCELLED
};
std::atomic<int> g_swap_stage((int)SwapStage::NONE);
std::atomic<int> g_swap_countdown(0);
std::atomic<bool> g_swap_cancel(false);
std::atomic<bool> g_swap_done_once(false);
std::atomic<bool> g_swap_watch(false);
std::mutex g_swap_frame_lock;
QVideoFrame g_swap_frame;           //  under g_swap_frame_lock
int64_t g_swap_frame_ms = 0;        //  under g_swap_frame_lock
std::mutex g_swap_thread_lock;
//  (Joined when the program ends, so a swap never outlives it.)
struct SwapThread{
    PoolThread thread;
    ~SwapThread(){
        g_swap_cancel.store(true);
        if (thread.joinable()){
            thread.join();
        }
    }
};
SwapThread g_swap_thread;           //  under g_swap_thread_lock

//  How much the left half of the picture differs, 0-255 (grey, 64 x 36).
double picture_change(const QImage& a, const QImage& b){
    if (a.isNull() || b.isNull() || a.size() != b.size()){
        return 0;
    }
    double sum = 0;
    int count = 0;
    for (int y = 0; y < a.height(); y++){
        const uchar* ra = a.constScanLine(y);
        const uchar* rb = b.constScanLine(y);
        for (int x = 0; x < a.width() / 2; x++){
            sum += std::abs((int)ra[x] - (int)rb[x]);
            count++;
        }
    }
    return count == 0 ? 0 : sum / count;
}
//  The picture changes when someone pressed: more than the screen moves by
//  itself (its own small animations), and at least a clear change.
bool pressed_by_picture(double change, double calm){
    return change > std::max(8.0, calm * 3 + 3);
}

void run_board_swap(){
    //  (The thread is used again after this: PoolThread.)
    struct Sender{
        Sender(){ t_swap_sender = true; }
        ~Sender(){ t_swap_sender = false; }
    } sender;
    auto stage = [](SwapStage value){ g_swap_stage.store((int)value); };
    auto wait = [](int ms){
        for (int waited = 0; waited < ms; waited += 20){
            if (g_swap_cancel.load()){
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return !g_swap_cancel.load();
    };
    auto hold = [&](const ProControllerState& state, int ms){
        send_to_board(0, state);
        const bool ok = wait(ms);
        send_to_board(0, ProControllerState());
        return ok && wait(160);
    };
    auto button = [&](Button which, int ms = 100){
        ProControllerState state;
        state.buttons = which;
        return hold(state, ms);
    };
    auto dpad = [&](DpadPosition position){
        ProControllerState state;
        state.dpad = position;
        return hold(state, 90);
    };
    VideoFrameConverter converter(global_logger_tagged());
    auto picture = [&](int64_t newer_than){
        QVideoFrame frame;
        {
            std::lock_guard<std::mutex> lg(g_swap_frame_lock);
            if (g_swap_frame_ms <= newer_than){
                return QImage();
            }
            frame = g_swap_frame;
        }
        const ImageRGB32 converted = converter.convert(frame);
        if (!converted){
            return QImage();
        }
        return to_QImage_ref(converted).scaled(64, 36, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .convertToFormat(QImage::Format_Grayscale8);
    };
    auto finish = [&](SwapStage value){
        g_swap_watch.store(false);
        send_to_board(0, ProControllerState());
        stage(value);
        g_swapping.store(false);
    };

    //  The board: player 2's (of the setup page, or of the program that is open).
    stage(SwapStage::WAITING_BOARD);
    g_swapping.store(true);
    bool ready = false;
    for (int waited = 0; waited < 20000 && !ready; waited += 250){
        ready = has_target(0) && send_to_board(0, ProControllerState());
        if (!ready && !wait(250)){
            finish(SwapStage::CANCELLED);
            return;
        }
    }
    if (!ready){
        log("the board could not make itself player 2: no board answers.", COLOR_RED);
        finish(SwapStage::NO_BOARD);
        return;
    }

    //  HOME, the bottom row, to its end (Sleep), two to the left: Controllers;
    //  in it the first line, Change Grip/Order.
    log("the board makes itself player 2: to Controllers > Change Grip/Order.");
    stage(SwapStage::TO_MENU);
    g_swap_watch.store(true);
    bool ok = button(BUTTON_HOME) && wait(1600) && dpad(DPAD_DOWN) && dpad(DPAD_DOWN);
    for (int c = 0; c < 12 && ok; c++){
        ok = dpad(DPAD_RIGHT);
    }
    ok = ok && dpad(DPAD_LEFT) && dpad(DPAD_LEFT) && wait(300) &&
        button(BUTTON_A) && wait(1800) && button(BUTTON_A) && wait(2000);
    if (!ok){
        finish(SwapStage::CANCELLED);
        return;
    }

    //  The user presses L and R on their own controller: the picture changes.
    stage(SwapStage::YOUR_TURN);
    const int64_t start = now_ms();
    QImage first = picture(start - 1000);
    bool seen = false;
    if (first.isNull()){
        //  No picture of the capture card: a count down instead.
        stage(SwapStage::NO_PICTURE);
        for (int left = 12; left > 0; left--){
            g_swap_countdown.store(left);
            if (!wait(1000)){
                finish(SwapStage::CANCELLED);
                return;
            }
        }
        seen = true;
    }else{
        double calm = 0;
        int64_t last = start;
        //  1.5 s: how much the screen moves by itself.
        while (now_ms() - start < 1500){
            if (!wait(150)){
                finish(SwapStage::CANCELLED);
                return;
            }
            const QImage next = picture(last);
            if (!next.isNull()){
                last = now_ms();
                calm = std::max(calm, picture_change(first, next));
            }
        }
        while (!seen && now_ms() - start < 45000){
            g_swap_countdown.store((int)((45000 - (now_ms() - start)) / 1000));
            if (!wait(150)){
                finish(SwapStage::CANCELLED);
                return;
            }
            const QImage next = picture(last);
            if (next.isNull()){
                continue;
            }
            last = now_ms();
            seen = pressed_by_picture(picture_change(first, next), calm);
        }
    }
    g_swap_watch.store(false);

    //  The board: L and R (the next player, 2), A for Done, back to the game.
    stage(SwapStage::BOARD_TURN);
    ProControllerState lr;
    lr.buttons = (Button)(BUTTON_L | BUTTON_R);
    ok = wait(seen ? 1000 : 0) && hold(lr, 250) && wait(1500) &&
        button(BUTTON_A) && wait(1600) && button(BUTTON_HOME) && wait(1600) && button(BUTTON_HOME) && wait(800);
    if (!ok){
        finish(SwapStage::CANCELLED);
        return;
    }
    log(seen
        ? "the board pressed L and R after player 1: it is player 2 on the Switch."
        : "no press of player 1 was seen in 45 s: the board pressed L and R, and is player 1 again.",
        seen ? COLOR_DARKGREEN : COLOR_ORANGE
    );
    g_swap_done_once.store(seen);
    finish(seen ? SwapStage::DONE : SwapStage::NOT_SEEN);
}

//  Starts the swap, once at a time; not while a program runs on the board.
bool start_board_swap(){
    if (g_swapping.load() || g_busy.load()){
        return false;
    }
    std::lock_guard<std::mutex> lg(g_swap_thread_lock);
    if (g_swap_thread.thread.joinable()){
        g_swap_thread.thread.join();
    }
    g_swap_cancel.store(false);
    g_swapping.store(true);
    g_swap_thread.thread = PoolThread(run_board_swap);
    return true;
}
void stop_board_swap(){
    g_swap_cancel.store(true);
    std::lock_guard<std::mutex> lg(g_swap_thread_lock);
    if (g_swap_thread.thread.joinable()){
        g_swap_thread.thread.join();
    }
    g_swapping.store(false);
}

//  What a player holds, and what was sent of it: a change goes at once, a held
//  state again every 500 ms (the controller holds a state for 2 s), and when
//  nothing came for 300 ms, everything is let go.
class PadApplier{
public:
    static constexpr int64_t SILENT_MS = 300;
    static constexpr int64_t REPEAT_MS = 500;

    explicit PadApplier(int seat) : m_seat(seat) {}

    void reset(){
        std::lock_guard<std::mutex> lg(m_lock);
        m_has_sequence = false;
        m_last_packet_ms = 0;
        if (!m_state.is_neutral()){
            m_state = ProControllerState();
            send_to_board(m_seat, m_state);
        }
    }
    void packet(const PadPacket& packet, int64_t now){
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_has_sequence && !is_newer(packet.sequence, m_sequence)){
            return;
        }
        m_has_sequence = true;
        m_sequence = packet.sequence;
        m_last_packet_ms = now;
        const ProControllerState state = pad_state(packet, g_allow_home.load());
        //  The same as before: again only a held state, every 500 ms.
        if (state == m_state && (state.is_neutral() || now - m_last_send_ms < REPEAT_MS)){
            return;
        }
        m_state = state;
        m_last_send_ms = now;
        send_to_board(m_seat, m_state);
    }
    void tick(int64_t now){
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_state.is_neutral()){
            return;
        }
        if (now - m_last_packet_ms > SILENT_MS){
            m_state = ProControllerState();
            m_last_send_ms = now;
            send_to_board(m_seat, m_state);
            return;
        }
        if (now - m_last_send_ms >= REPEAT_MS){
            m_last_send_ms = now;
            send_to_board(m_seat, m_state);
        }
    }

private:
    const int m_seat;
    std::mutex m_lock;
    bool m_has_sequence = false;
    uint16_t m_sequence = 0;
    int64_t m_last_packet_ms = 0;
    int64_t m_last_send_ms = 0;
    ProControllerState m_state;
};
PadApplier& applier(int seat = 0){
    static PadApplier instances[SEATS] = {PadApplier(0), PadApplier(1), PadApplier(2)};
    return instances[std::clamp(seat, 0, SEATS - 1)];
}
void reset_appliers(){
    for (int seat = 0; seat < SEATS; seat++){
        applier(seat).reset();
    }
}

//  The watch over the pads: lets go when nothing comes.
class Watchdog{
public:
    ~Watchdog(){ stop(); }
    void start(){
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_thread.joinable()){
            return;
        }
        m_stop = false;
        m_thread = PoolThread([this]{
            std::unique_lock<std::mutex> lock(m_lock);
            while (!m_stop){
                m_cv.wait_for(lock, std::chrono::milliseconds(20));
                if (m_stop){
                    break;
                }
                lock.unlock();
                const int64_t now = now_ms();
                for (int seat = 0; seat < SEATS; seat++){
                    applier(seat).tick(now);
                }
                lock.lock();
            }
        });
    }
    void stop(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_stop = true;
        }
        m_cv.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }
private:
    std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_stop = false;
    PoolThread m_thread;
};
Watchdog& watchdog(){
    static Watchdog instance;
    return instance;
}

void set_seat_target(int seat, Target target){
    if (!target){
        applier(seat).reset();
    }
    Board& board = g_boards[seat];
    std::lock_guard<std::mutex> lg(board.lock);
    board.target = std::move(target);
    board.holding = false;
}


//  The board of player 3 or 4: a board of its own on a serial port, with a
//  connection of Pokemon Automation's (as a program opens it), not tied to a
//  program. Made and dropped in the thread of the window.
//  "installation_board": it is the board of the installation, for player 2
//  without a program. The others are not remembered as that board.
class ExtraBoard{
public:
    ExtraBoard(const std::string& port, bool installation_board)
        : m_port(port)
        , m_option(true)
    {
        m_option.m_first_console = installation_board;
        m_option.set_descriptor(std::make_shared<SerialPABotBase::SerialPABotBase2_Descriptor>(port));
        m_session.reset(new ControllerSession(global_logger_tagged(), m_option, std::nullopt));
    }
    const std::string& port() const{
        return m_port;
    }
    bool ready() const{
        return m_session && m_session->ready();
    }
    std::string status() const{
        return m_session ? m_session->status_text() : std::string();
    }
    //  From the thread of the window, now and then: once the board is ready,
    //  it is made the controller a Switch sees as a Pro Controller.
    void poll(){
        if (m_type_set.load() || !ready()){
            return;
        }
        const std::vector<ControllerType> types = m_session->available_controllers();
        if (types.empty()){
            return;
        }
        //  A board that cannot be that one stays what it is: that of "Wireless
        //  Switch 2 Board" is always the Pro Controller of a Switch 2.
        if (m_session->controller_type() != ControllerType::NintendoSwitch_WiredProController &&
            std::find(types.begin(), types.end(), ControllerType::NintendoSwitch_WiredProController) != types.end()
        ){
            m_session->set_controller(ControllerType::NintendoSwitch_WiredProController);
        }
        m_type_set.store(true);
    }
    std::string send(const ControllerInputState& state){
        if (!ready() || !m_type_set.load()){
            return "the board of this player is not ready";
        }
        return m_session->try_run<AbstractController>([&](AbstractController& controller){
            controller.run_controller_input(state);
        });
    }
private:
    std::string m_port;
    ControllerOption m_option;
    std::unique_ptr<ControllerSession> m_session;
    std::atomic<bool> m_type_set{false};
};

}

void set_target(Target target){
    g_program_target.store((bool)target);
    set_seat_target(0, std::move(target));
}
void clear_target(){
    g_program_target.store(false);
    set_seat_target(0, nullptr);
}
void set_busy(bool busy){
    g_busy.store(busy);
    if (busy){
        applier(0).reset();
        //  A gamepad of this computer and the L and R of "press L and R" do
        //  not go through the applier: what they still hold is let go now, not
        //  once the program has its presses waiting.
        if (has_target(0)){
            send_to_board(0, ProControllerState());
        }
    }
}


//  ---- the connection

#ifdef AIPLAYSALL_DATACHANNEL
namespace{

//  Pictures larger than this wait in the channel: the next one is left out.
constexpr size_t VIDEO_BUFFER_LIMIT = 96 * 1024;
//  H.264 goes in order and is resent (a lost picture would spoil the ones
//  after it); while this much still waits, the next picture is not even made,
//  so the stream stays whole and the delay does not grow.
constexpr size_t H264_BUFFER_LIMIT = 256 * 1024;
//  Sound: more than this waiting (about 100 ms of PCM) and a piece is left
//  out, so the sound never falls behind.
constexpr size_t SOUND_BUFFER_LIMIT = 20 * 1024;

//  One player 2: its connection and channels. Callbacks hold it weakly, so
//  that nothing of it runs once it is gone.
class Peer : public std::enable_shared_from_this<Peer>{
public:
    using Done = std::function<void(const std::string& answer, const std::string& error)>;

    explicit Peer(int seat) : m_seat(std::clamp(seat, 0, SEATS - 1)) {}
    ~Peer(){ close(); }

    int seat() const{
        return m_seat;
    }

    void start(const std::string& offer, bool keep_local, Done done){
        m_keep_local = keep_local;
        m_done = std::move(done);
        rtc::Configuration config;
        config.iceServers.emplace_back("stun:stun.l.google.com:19302");
        config.iceServers.emplace_back("stun:stun.cloudflare.com:3478");
        //  The largest picture that goes in one message.
        config.maxMessageSize = 256 * 1024;
        m_pc = std::make_shared<rtc::PeerConnection>(config);
        std::weak_ptr<Peer> weak = weak_from_this();
        m_pc->onStateChange([weak](rtc::PeerConnection::State state){
            if (std::shared_ptr<Peer> self = weak.lock()){
                self->m_state.store((int)state);
                g_line_up[self->m_seat].store(state == rtc::PeerConnection::State::Connected);
                if (state != rtc::PeerConnection::State::Connected){
                    g_line_ms[self->m_seat].store(-1);
                }
                if (state == rtc::PeerConnection::State::Connected){
                    log("connected, peer to peer.", COLOR_DARKGREEN);
                }else if (state == rtc::PeerConnection::State::Failed){
                    log("the connection failed (no way through the routers; a relay is not in this build).", COLOR_RED);
                    applier(self->m_seat).reset();
                }else if (state == rtc::PeerConnection::State::Disconnected || state == rtc::PeerConnection::State::Closed){
                    applier(self->m_seat).reset();
                }
            }
        });
        m_pc->onGatheringStateChange([weak](rtc::PeerConnection::GatheringState state){
            if (state != rtc::PeerConnection::GatheringState::Complete){
                return;
            }
            if (std::shared_ptr<Peer> self = weak.lock()){
                self->answer_now();
            }
        });
        m_pc->onDataChannel([weak](std::shared_ptr<rtc::DataChannel> channel){
            std::shared_ptr<Peer> self = weak.lock();
            if (!self){
                return;
            }
            self->take_channel(std::move(channel));
        });
        try{
            m_pc->setRemoteDescription(rtc::Description(offer, rtc::Description::Type::Offer));
        }catch (const std::exception& e){
            finish(std::string(), std::string("the offer was not understood: ") + e.what());
        }
    }
    //  The answer as it is now (after a while, when not all candidates came).
    void answer_now(){
        if (!m_pc){
            return;
        }
        std::optional<rtc::Description> local = m_pc->localDescription();
        if (!local){
            finish(std::string(), "no answer was made");
            return;
        }
        std::string sdp = std::string(*local);
        if (!m_keep_local){
            sdp = without_local_candidates(sdp);
        }
        finish(sdp, std::string());
    }
    void close(){
        std::shared_ptr<rtc::PeerConnection> pc;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_pad.reset();
            m_video.reset();
            m_h264.reset();
            m_audio.reset();
            pc = std::move(m_pc);
        }
        if (pc){
            try{
                pc->close();
            }catch (...){}
        }
    }
    bool connected() const{
        return m_state.load() == (int)rtc::PeerConnection::State::Connected;
    }
    //  The round trip that the connection measured (SCTP), -1 until it has.
    int delay_ms() const{
        std::shared_ptr<rtc::PeerConnection> pc;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            pc = m_pc;
        }
        if (!pc || !connected()){
            return -1;
        }
        try{
            const std::optional<std::chrono::milliseconds> rtt = pc->rtt();
            return rtt ? (int)std::min<int64_t>(rtt->count(), 99999) : -1;
        }catch (...){
            return -1;
        }
    }
    std::string state_text() const{
        switch ((rtc::PeerConnection::State)m_state.load()){
        case rtc::PeerConnection::State::New: return "new";
        case rtc::PeerConnection::State::Connecting: return "connecting";
        case rtc::PeerConnection::State::Connected: return "connected";
        case rtc::PeerConnection::State::Disconnected: return "disconnected";
        case rtc::PeerConnection::State::Failed: return "failed";
        case rtc::PeerConnection::State::Closed: return "closed";
        }
        return "?";
    }
    //  A picture, unless the one before is still under way.
    bool send_video(const QByteArray& jpeg){
        std::shared_ptr<rtc::DataChannel> video;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            video = m_video;
        }
        if (!video || !video->isOpen() || video->bufferedAmount() > VIDEO_BUFFER_LIMIT){
            return false;
        }
        try{
            return video->send(reinterpret_cast<const std::byte*>(jpeg.constData()), (size_t)jpeg.size());
        }catch (...){
            return false;
        }
    }
    bool video_open() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_video && m_video->isOpen();
    }

    //  How the picture goes now: 2 = H.264 (the browser has WebCodecs and
    //  has not asked for JPEG), 1 = JPEG, 0 = not at all.
    int video_mode() const{
        std::lock_guard<std::mutex> lg(m_lock);
        if (m_h264 && m_h264->isOpen() && !m_h264_refused.load()){
            return 2;
        }
        return m_video && m_video->isOpen() ? 1 : 0;
    }
    //  Room for the next H.264 picture.
    bool h264_room() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_h264 && m_h264->isOpen() && m_h264->bufferedAmount() <= H264_BUFFER_LIMIT;
    }
    //  The browser asked for a key frame (at the start, or after a fault).
    bool take_key(){
        return m_key_wanted.exchange(false);
    }
    void refuse_h264(){
        m_h264_refused.store(true);
    }
    bool audio_open() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_audio && m_audio->isOpen();
    }
    bool wants_pcm() const{
        return m_wants_pcm.load();
    }
    void send_audio(const std::vector<QByteArray>& messages){
        std::shared_ptr<rtc::DataChannel> audio;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            audio = m_audio;
        }
        if (!audio || !audio->isOpen()){
            return;
        }
        try{
            for (const QByteArray& message : messages){
                if (audio->bufferedAmount() > SOUND_BUFFER_LIMIT){
                    return;
                }
                audio->send(reinterpret_cast<const std::byte*>(message.constData()), (size_t)message.size());
            }
        }catch (...){}
    }
    //  One picture. With several players, one whose line is behind misses
    //  pictures: it then gets none until the next key frame, which it asks for,
    //  so its picture stays whole.
    bool send_h264(const std::vector<QByteArray>& messages, bool key){
        std::shared_ptr<rtc::DataChannel> h264;
        {
            std::lock_guard<std::mutex> lg(m_lock);
            h264 = m_h264;
        }
        if (!h264 || !h264->isOpen() || messages.empty()){
            return false;
        }
        if (!key && m_skip_until_key.load()){
            return false;
        }
        if (h264->bufferedAmount() > H264_BUFFER_LIMIT){
            m_skip_until_key.store(true);
            m_key_wanted.store(true);
            return false;
        }
        m_skip_until_key.store(false);
        try{
            for (const QByteArray& message : messages){
                if (!h264->send(reinterpret_cast<const std::byte*>(message.constData()), (size_t)message.size())){
                    return false;
                }
            }
            return true;
        }catch (...){
            return false;
        }
    }

private:
    void finish(const std::string& answer, const std::string& error){
        if (m_answered.exchange(true)){
            return;
        }
        if (m_done){
            m_done(answer, error);
        }
    }
    void take_channel(std::shared_ptr<rtc::DataChannel> channel){
        const std::string label = channel->label();
        std::weak_ptr<Peer> weak = weak_from_this();
        std::weak_ptr<rtc::DataChannel> weak_channel = channel;
        if (label == "pad"){
            const int seat = m_seat;
            channel->onMessage([weak, weak_channel, seat](rtc::message_variant message){
                const rtc::binary* bytes = std::get_if<rtc::binary>(&message);
                if (bytes == nullptr){
                    return;
                }
                const uint8_t* data = reinterpret_cast<const uint8_t*>(bytes->data());
                if (bytes->size() == 1 && (data[0] == PAD_KEY || data[0] == PAD_JPEG || data[0] == PAD_PCM)){
                    if (std::shared_ptr<Peer> self = weak.lock()){
                        if (data[0] == PAD_KEY){
                            self->m_key_wanted.store(true);
                        }else if (data[0] == PAD_PCM){
                            self->m_wants_pcm.store(true);
                        }else if (!self->m_h264_refused.exchange(true)){
                            log("a browser could not show the H.264 picture: JPEG for it from now on.", COLOR_ORANGE);
                        }
                    }
                    return;
                }
                if (bytes->size() == 3 && data[0] == PAD_DELAY){
                    g_line_ms[seat].store(std::min(60000, (int)(data[1] | (data[2] << 8))));
                    return;
                }
                if (bytes->size() == 9 && data[0] == PAD_PING){
                    if (std::shared_ptr<rtc::DataChannel> self = weak_channel.lock()){
                        rtc::binary pong = *bytes;
                        pong[0] = (std::byte)PAD_PONG;
                        try{
                            self->send(pong);
                        }catch (...){}
                    }
                    return;
                }
                PadPacket packet;
                if (decode_pad(data, bytes->size(), packet)){
                    applier(seat).packet(packet, now_ms());
                }
            });
            channel->onClosed([seat]{
                applier(seat).reset();
                g_line_up[seat].store(false);
                g_line_ms[seat].store(-1);
            });
            std::lock_guard<std::mutex> lg(m_lock);
            m_pad = std::move(channel);
        }else if (label == "video"){
            std::lock_guard<std::mutex> lg(m_lock);
            m_video = std::move(channel);
        }else if (label == "audio"){
            channel->onMessage([](rtc::message_variant){});
            std::lock_guard<std::mutex> lg(m_lock);
            m_audio = std::move(channel);
        }else if (label == "h264"){
            //  Only pictures go this way; what the browser sends here is
            //  ignored.
            channel->onMessage([](rtc::message_variant){});
            m_key_wanted.store(true);
            std::lock_guard<std::mutex> lg(m_lock);
            m_h264 = std::move(channel);
        }else{
            //  Nothing else is taken.
            try{
                channel->close();
            }catch (...){}
        }
    }

    bool m_keep_local = false;
    Done m_done;
    std::atomic<bool> m_answered{false};
    std::atomic<int> m_state{(int)rtc::PeerConnection::State::New};
    mutable std::mutex m_lock;
    std::shared_ptr<rtc::PeerConnection> m_pc;
    std::shared_ptr<rtc::DataChannel> m_pad;
    std::shared_ptr<rtc::DataChannel> m_video;
    std::shared_ptr<rtc::DataChannel> m_h264;
    std::shared_ptr<rtc::DataChannel> m_audio;
    std::atomic<bool> m_wants_pcm{false};
    std::atomic<bool> m_skip_until_key{false};
    const int m_seat;
    std::atomic<bool> m_key_wanted{true};
    std::atomic<bool> m_h264_refused{false};
};

}
#endif


//  ---- the picture

namespace{

//  Pictures for player 2: the newest frame, made H.264 (or JPEG) in a thread
//  of its own; one that comes while the last is still being made is left out.
class VideoSender{
public:
    static constexpr int64_t JPEG_INTERVAL_MS = 30;
    static constexpr int64_t H264_INTERVAL_MS = 15;     //  60 a second
    static constexpr int JPEG_WIDTH = 960;
    static constexpr int QUALITY = 60;
    static constexpr int H264_WIDTH = 1280;
    static constexpr int H264_KBPS = 4000;

    //  Where the pictures go (the connection of player 2).
    struct Sink{
        std::function<int()> mode;              //  bits: 2 = H.264, 1 = JPEG
        std::function<bool()> h264_room;
        std::function<bool()> take_key;
        std::function<void()> refuse_h264;
        std::function<bool(const std::vector<QByteArray>&, bool key)> send_h264;
        std::function<bool(const QByteArray&)> send_jpeg;
    };

    ~VideoSender(){ stop(); }

    void start(Sink sink){
        std::lock_guard<std::mutex> lg(m_lock);
        m_sink = std::move(sink);
        if (m_thread.joinable()){
            return;
        }
        m_stop = false;
        m_thread = PoolThread([this]{ run(); });
    }
    void stop(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_stop = true;
            m_sink = Sink();
            m_has = false;
            m_frame = QVideoFrame();
        }
        m_cv.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }
    void offer(const QVideoFrame& frame){
        const int64_t now = now_ms();
        std::lock_guard<std::mutex> lg(m_lock);
        if (!m_sink.mode || m_stop || m_has || now - m_last_ms < m_interval_ms.load()){
            return;
        }
        m_last_ms = now;
        m_frame = frame;
        m_has = true;
        m_cv.notify_all();
    }
    uint64_t sent() const{ return m_sent.load(); }
    //  "H.264 (h264_mf)", "JPEG" or empty: how the last picture went.
    std::string how() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_how;
    }

private:
    void set_how(const std::string& how){
        std::lock_guard<std::mutex> lg(m_lock);
        if (how != m_how){
            m_how = how;
            log("the picture for the players goes as " + how + ".");
        }
    }
    void run(){
        VideoFrameConverter converter(global_logger_tagged());
        LiveH264 encoder;
        bool encoder_failed = false;
        uint32_t number = 0;
        std::unique_lock<std::mutex> lock(m_lock);
        while (true){
            m_cv.wait(lock, [this]{ return m_stop || m_has; });
            if (m_stop){
                return;
            }
            QVideoFrame frame = m_frame;
            m_frame = QVideoFrame();
            Sink sink = m_sink;
            lock.unlock();
            //  What the players want: H.264 (2), JPEG (1), or both.
            int modes = sink.mode ? sink.mode() : 0;
            if ((modes & 2) && encoder_failed){
                sink.refuse_h264();
                modes = (modes & ~2) | 1;
            }
            m_interval_ms.store((modes & 2) ? H264_INTERVAL_MS : JPEG_INTERVAL_MS);
            bool do_h264 = (modes & 2) != 0;
            bool do_jpeg = (modes & 1) != 0;
            if (do_h264 && !sink.h264_room()){
                //  Every line is behind: this picture is not made at all.
                do_h264 = false;
            }
            if (do_h264 || do_jpeg){
                const auto start = std::chrono::steady_clock::now();
                if (frame.size().isEmpty()){
                    do_h264 = do_jpeg = false;
                }
                //  RGB only when something asks for it: a picture of the card
                //  can go to the encoder as it is.
                ImageRGB32 converted;
                QImage image;
                const auto make_image = [&]{
                    if (image.isNull()){
                        converted = converter.convert(frame);
                        image = converted ? to_QImage_ref(converted) : QImage();
                    }
                    return !image.isNull();
                };
                if (do_h264){
                    const int height = std::max(2, (int)((int64_t)H264_WIDTH * frame.height() / std::max(1, frame.width())));
                    if (!encoder.is_open() || encoder.height() != (height & ~1)){
                        QString error;
                        if (!encoder.open(H264_WIDTH, height, 60, H264_KBPS, error)){
                            log("no H.264 for the players (" + error.toStdString() + "): JPEG instead.", COLOR_ORANGE);
                            encoder_failed = true;
                            sink.refuse_h264();
                            do_h264 = false;
                            do_jpeg = true;
                        }else{
                            sink.take_key();
                            number = 0;
                        }
                    }
                }
                const bool taken = do_h264 && encoder.take(frame);
                if (do_h264 && (taken || make_image())){
                    const bool key = number == 0 || sink.take_key();
                    QByteArray picture;
                    bool is_key = false;
                    QString error;
                    const bool made = taken
                        ? encoder.encode_taken(key, picture, is_key, error)
                        : encoder.encode(image, key, picture, is_key, error);
                    if (!made){
                        log("H.264 for the players stopped (" + error.toStdString() + "): JPEG instead.", COLOR_ORANGE);
                        encoder_failed = true;
                        sink.refuse_h264();
                    }else if (!picture.isEmpty()){
                        const int ms = (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
                        if (sink.send_h264(h264_messages(picture, is_key, number, ms), is_key)){
                            m_sent++;
                        }
                        number++;
                        set_how("H.264 (" + encoder.name() + ")");
                    }
                }
                if (do_jpeg && make_image()){
                    if (image.width() > JPEG_WIDTH){
                        image = shrink_to_width(image, JPEG_WIDTH);
                    }
                    const QByteArray jpeg = jpeg_of(image, QUALITY);
                    if (!jpeg.isEmpty() && sink.send_jpeg && sink.send_jpeg(jpeg)){
                        m_sent++;
                        if (!do_h264){
                            set_how("JPEG");
                        }
                    }
                }
            }
            frame = QVideoFrame();
            lock.lock();
            m_has = false;
        }
    }

    mutable std::mutex m_lock;
    std::condition_variable m_cv;
    PoolThread m_thread;
    bool m_stop = false;
    bool m_has = false;
    int64_t m_last_ms = 0;
    std::atomic<int64_t> m_interval_ms{JPEG_INTERVAL_MS};
    QVideoFrame m_frame;
    Sink m_sink;
    std::string m_how;
    std::atomic<uint64_t> m_sent{0};
};
VideoSender& video_sender(){
    static VideoSender instance;
    return instance;
}

}

void offer(const QVideoFrame& frame){
    video_sender().offer(frame);
    //  The swap of the board to player 2 looks at the picture, 6 times a second.
    if (g_swap_watch.load()){
        const int64_t now = now_ms();
        std::lock_guard<std::mutex> lg(g_swap_frame_lock);
        if (now - g_swap_frame_ms >= 150){
            g_swap_frame = frame;
            g_swap_frame_ms = now;
        }
    }
}


//  ---- cloudflared (the tunnel)

namespace{

//  A pinned release (2026.12.2) of https://github.com/cloudflare/cloudflared
//  (Apache-2.0), downloaded from its releases on GitHub and checked by its
//  SHA-256 before every start.
const char CLOUDFLARED_VERSION[] = "2026.12.2";
#if defined(_WIN32)
const char CLOUDFLARED_FILE[] = "cloudflared-windows-amd64.exe";
const char CLOUDFLARED_SHA256[] = "6957105acaf646bd45a85f651057bde93738a7124dc41d6324f8abfe530a7264";
const char CLOUDFLARED_LOCAL[] = "cloudflared.exe";
constexpr bool CLOUDFLARED_PINNED = true;
#elif defined(__linux__) && defined(__x86_64__)
const char CLOUDFLARED_FILE[] = "cloudflared-linux-amd64";
const char CLOUDFLARED_SHA256[] = "758796d8fdea3c095a6899865e50a7a80b99d12d63a6e0e881ac14dcb1da51c2";
const char CLOUDFLARED_LOCAL[] = "cloudflared";
constexpr bool CLOUDFLARED_PINNED = true;
#else
//  Elsewhere (a Mac, an ARM computer): the cloudflared the user installed
//  (brew install cloudflared), from the PATH.
const char CLOUDFLARED_FILE[] = "";
const char CLOUDFLARED_SHA256[] = "";
const char CLOUDFLARED_LOCAL[] = "cloudflared";
constexpr bool CLOUDFLARED_PINNED = false;
#endif

QString tool_folder(){
    return QString::fromStdString(SETTINGS_PATH()) + "RemotePlay";
}
QString pinned_path(){
    return tool_folder() + "/" + CLOUDFLARED_LOCAL;
}
bool file_is_pinned(const QString& path){
    if constexpr (CLOUDFLARED_PINNED){
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)){
            return false;
        }
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&file)){
            return false;
        }
        return hash.result().toHex() == QByteArray(CLOUDFLARED_SHA256);
    }else{
        (void)path;
        return false;
    }
}

//  The address the quick tunnel was given, from a line of cloudflared's log.
QString tunnel_url_in(const QString& text){
    static const QRegularExpression pattern("https://[a-z0-9-]+\\.trycloudflare\\.com");
    const QRegularExpressionMatch match = pattern.match(text);
    return match.hasMatch() ? match.captured(0) : QString();
}

}


//  ---- the service: the invitation, the server, the tunnel, the player

namespace{

class Service : public QObject{
public:
    enum class Phase{
        OFF,
        DOWNLOADING,
        TUNNEL,         //  waiting for the address of the tunnel
        READY,          //  the link is there; nobody joined yet
        PLAYING,
        FAILED,
    };

    Service() : QObject(QCoreApplication::instance()){
        //  A gamepad of this computer goes straight to the board of its seat.
        set_local_send([](int seat, const ProControllerState& state){
            const auto start = std::chrono::steady_clock::now();
            send_to_board(seat, state);
            const auto took = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
            g_pad_us_sum[seat] += (uint64_t)took.count();
            g_pad_us_count[seat]++;
        });
        //  The board of this installation for player 2 when no program is open.
        QTimer* own = new QTimer(this);
        connect(own, &QTimer::timeout, this, [this]{ check_own_board(); });
        own->start(500);
    }
    ~Service(){
        drop_own_board();
        stop();
        for (int seat = 1; seat < SEATS; seat++){
            set_seat_target(seat, nullptr);
        }
    }

    //  An invitation for a seat (0 = player 2, 1 = player 3, 2 = player 4):
    //  its own code; the link and the tunnel are the same for all.
    //  "once": a code that joins one time (a viewer of the chat); whoever
    //  played the seat before leaves it.
    void start(int seat = 0, bool once = false){
        seat = std::clamp(seat, 0, SEATS - 1);
        if (!local_pad(seat).empty()){
            //  A gamepad of this computer plays this seat.
            return;
        }
        if (m_phase != Phase::OFF && m_phase != Phase::FAILED){
            if (once){
                close_peer(seat);
            }
            open_seat(seat, once);
            return;
        }
        m_error.clear();
        m_url.clear();
#ifndef AIPLAYSALL_DATACHANNEL
        fail(tr_ui("Playing over the internet is not in this build of AIPlaysAll."));
        return;
#else
        open_seat(seat, once);
        m_server = new QTcpServer(this);
        //  Only this computer: the tunnel comes from here.
        if (!m_server->listen(QHostAddress::LocalHost, 0)){
            fail(tr_ui("The small web server for player 2 could not start: %1").arg(m_server->errorString()));
            return;
        }
        connect(m_server, &QTcpServer::newConnection, this, [this]{ accept(); });
        log("the invitation is open; the page listens on 127.0.0.1:" + std::to_string(m_server->serverPort()) + " only.");
        watchdog().start();
        start_video();
        start_tunnel();
#endif
    }

    //  For a test in a browser on this computer: the invitation without the
    //  tunnel. Returns the port of the page (0: it did not start).
    uint16_t start_local(){
        stop();
        open_seat(0);
        m_server = new QTcpServer(this);
        if (!m_server->listen(QHostAddress::LocalHost, 0)){
            return 0;
        }
        connect(m_server, &QTcpServer::newConnection, this, [this]{ accept(); });
        watchdog().start();
        start_video();
        m_phase = Phase::READY;
        m_keep_local = true;
        return m_server->serverPort();
    }

    //  One seat ends; the last one ends it all.
    void stop_seat(int seat){
        seat = std::clamp(seat, 0, SEATS - 1);
        close_peer(seat);
        if (m_invites[seat].is_open()){
            log("the invitation of player " + std::to_string(seat + 2) + " is closed.");
        }
        m_invites[seat].close();
        for (const Invite& invite : m_invites){
            if (invite.is_open()){
                return;
            }
        }
        stop();
    }

    void stop(){
        m_keep_local = false;
        for (int seat = 0; seat < SEATS; seat++){
            close_peer(seat);
        }
        video_sender().stop();
        stop_sound();
        reset_appliers();
        watchdog().stop();
        if (m_download){
            m_download->abort();
        }
        if (m_tunnel){
            m_tunnel->disconnect(this);
            m_tunnel->kill();
            m_tunnel->waitForFinished(2000);
            m_tunnel->deleteLater();
            m_tunnel = nullptr;
        }
        if (m_server){
            m_server->close();
            m_server->deleteLater();
            m_server = nullptr;
        }
        if (m_phase != Phase::OFF && m_phase != Phase::FAILED){
            log("the invitations are closed.");
        }
        for (Invite& invite : m_invites){
            invite.close();
        }
        m_url.clear();
        m_phase = Phase::OFF;
    }

    Phase phase() const{ return m_phase; }
    const QString& url() const{ return m_url; }
    QString code(int seat = 0) const{ return QString::fromStdString(m_invites[std::clamp(seat, 0, SEATS - 1)].code()); }
    bool seat_open(int seat) const{ return m_invites[std::clamp(seat, 0, SEATS - 1)].is_open(); }
    const QString& error() const{ return m_error; }
    const QString& progress() const{ return m_progress; }
    QString peer_state(int seat = 0) const{
#ifdef AIPLAYSALL_DATACHANNEL
        std::lock_guard<std::mutex> lg(m_peer_lock);
        const std::shared_ptr<Peer>& peer = m_peers[std::clamp(seat, 0, SEATS - 1)];
        return peer ? QString::fromStdString(peer->state_text()) : QString();
#else
        (void)seat;
        return QString();
#endif
    }
    int peer_delay_ms(int seat) const{
#ifdef AIPLAYSALL_DATACHANNEL
        std::shared_ptr<Peer> peer;
        {
            std::lock_guard<std::mutex> lg(m_peer_lock);
            peer = m_peers[std::clamp(seat, 0, SEATS - 1)];
        }
        return peer ? peer->delay_ms() : -1;
#else
        (void)seat;
        return -1;
#endif
    }
    bool peer_connected(int seat = 0) const{
#ifdef AIPLAYSALL_DATACHANNEL
        std::lock_guard<std::mutex> lg(m_peer_lock);
        const std::shared_ptr<Peer>& peer = m_peers[std::clamp(seat, 0, SEATS - 1)];
        return peer && peer->connected();
#else
        (void)seat;
        return false;
#endif
    }

    //  Player 2 without a program: the board of this installation (the one the
    //  setup page shows), while player 2 is invited, connected or has a gamepad
    //  here, and it is not the board of player 3 or 4. Let go as soon as a
    //  program opens (release_installation_board()), because Windows gives a
    //  port to one program at a time.
    void check_own_board(){
        const bool wanted = seat_open(0) || peer_connected(0) || !local_pad(0).empty();
        //  Not while a program runs either: player 2's presses are refused
        //  then, and the program may put another firmware on this board.
        if (!wanted || g_program_target.load() || g_busy.load() || now_ms() < g_own_pause_until.load()){
            drop_own_board();
            return;
        }
        if (m_own){
            m_own->poll();
            return;
        }
        //  Looking for the board costs a list of the ports: not every time.
        const int64_t now = now_ms();
        if (now - m_own_looked < 3000){
            return;
        }
        m_own_looked = now;
        const std::string port = setup_board_port().toStdString();
        if (port.empty() || port == board_port(1) || port == board_port(2)){
            return;
        }
        m_own.reset(new ExtraBoard(port, true));
        ExtraBoard* board = m_own.get();
        set_seat_target(0, [board](const ControllerInputState& state){
            return board->send(state);
        });
        log("player 2 plays the board of this installation on " + port + " (no program is open).");
    }
    void drop_own_board(){
        if (!m_own){
            return;
        }
        if (!g_program_target.load()){
            set_seat_target(0, nullptr);
        }
        log("player 2 lets go of the board on " + m_own->port() + ".");
        m_own.reset();
        m_own_looked = 0;
    }
    //  The board player 2 plays without a program, and whether it answers.
    std::string own_port() const{
        return m_own ? m_own->port() : std::string();
    }
    bool own_ready() const{
        return m_own && m_own->ready();
    }
    QString own_status() const{
        return m_own ? QString::fromStdString(m_own->status()) : QString();
    }

    //  The board of player 3 or 4 (seat 1 or 2): a serial port, remembered.
    //  Empty: none.
    void set_board(int seat, const std::string& port){
        if (seat < 1 || seat >= SEATS){
            return;
        }
        if (m_boards[seat] && m_boards[seat]->port() == port){
            return;
        }
        set_seat_target(seat, nullptr);
        m_boards[seat].reset();
        if (!port.empty()){
            m_boards[seat].reset(new ExtraBoard(port, false));
            ExtraBoard* board = m_boards[seat].get();
            set_seat_target(seat, [board](const ControllerInputState& state){
                return board->send(state);
            });
            log("player " + std::to_string(seat + 2) + " plays the board on " + port + ".");
        }
        save_boards();
        if (!m_poll){
            m_poll = new QTimer(this);
            connect(m_poll, &QTimer::timeout, this, [this]{
                for (std::unique_ptr<ExtraBoard>& board : m_boards){
                    if (board){
                        board->poll();
                    }
                }
            });
            m_poll->start(500);
        }
    }
    std::string board_port(int seat) const{
        return seat >= 1 && seat < SEATS && m_boards[seat] ? m_boards[seat]->port() : std::string();
    }
    //  Whether the board of player 3 or 4 answers, and what it says.
    bool board_ready(int seat) const{
        return seat >= 1 && seat < SEATS && m_boards[seat] && m_boards[seat]->ready();
    }
    QString board_status(int seat) const{
        return seat >= 1 && seat < SEATS && m_boards[seat] ? QString::fromStdString(m_boards[seat]->status()) : QString();
    }

    //  The controllers shown in the panel: player 2 always; players 3 and 4
    //  once added (and when a board was chosen for them before).
    bool seat_added(int seat) const{
        return seat == 0 || (seat >= 1 && seat < SEATS && m_added[seat]);
    }
    //  Players 3 and 4 count as added once a board, a gamepad or an
    //  invitation is chosen on their card (the cards are always shown).
    void use_seat(int seat){
        if (seat >= 1 && seat < SEATS && !m_added[seat]){
            m_added[seat] = true;
            log("a controller for player " + std::to_string(seat + 2) + " is added.");
        }
    }
    //  Takes a controller away again: its invitation, its player and its board.
    void remove_seat(int seat){
        if (seat < 1 || seat >= SEATS || !m_added[seat]){
            return;
        }
        if (m_invites[seat].is_open()){
            stop_seat(seat);
        }
        set_local_pad(seat, std::string());
        set_board(seat, std::string());
        m_added[seat] = false;
        log("the controller of player " + std::to_string(seat + 2) + " is removed.");
    }
    //  Who plays a seat: a gamepad of this computer (its key), or "" for a
    //  player over the internet. A gamepad closes the seat's invitation.
    void set_seat_pad(int seat, const std::string& key){
        if (seat < 0 || seat >= SEATS || local_pad(seat) == key){
            return;
        }
        if (!key.empty() && m_invites[seat].is_open()){
            stop_seat(seat);
        }
        //  One gamepad plays one player: it leaves the seat it played before.
        for (int other = 0; other < SEATS && !key.empty(); other++){
            if (other != seat && local_pad(other) == key){
                set_local_pad(other, std::string());
            }
        }
        set_local_pad(seat, key);
        log(key.empty()
            ? "player " + std::to_string(seat + 2) + " plays over the internet."
            : "player " + std::to_string(seat + 2) + " plays with the gamepad " + key + " of this computer.");
        save_boards();
    }

    //  The boards chosen before (players 3 and 4), from the settings.
    void load_boards(){
        if (m_boards_loaded){
            return;
        }
        m_boards_loaded = true;
        QFile file(boards_path());
        if (!file.open(QIODevice::ReadOnly)){
            return;
        }
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        //  The gamepads first: set_board() saves the file again.
        for (int seat = 0; seat < SEATS; seat++){
            const std::string pad = object.value(QString("gamepad_player%1").arg(seat + 2)).toString().toStdString();
            if (!pad.empty()){
                m_added[seat] = true;
                set_local_pad(seat, pad);
            }
        }
        for (int seat = 1; seat < SEATS; seat++){
            const std::string port = object.value(QString("player%1").arg(seat + 2)).toString().toStdString();
            if (!port.empty()){
                m_added[seat] = true;
                set_board(seat, port);
            }
        }
    }
    uint64_t pictures() const{ return video_sender().sent(); }

private:
    static QString boards_path(){
        return tool_folder() + "/boards.json";
    }
    void save_boards() const{
        QJsonObject object;
        for (int seat = 1; seat < SEATS; seat++){
            object.insert(QString("player%1").arg(seat + 2), QString::fromStdString(board_port(seat)));
        }
        for (int seat = 0; seat < SEATS; seat++){
            object.insert(QString("gamepad_player%1").arg(seat + 2), QString::fromStdString(local_pad(seat)));
        }
        QDir().mkpath(tool_folder());
        QFile file(boards_path());
        if (file.open(QIODevice::WriteOnly)){
            file.write(QJsonDocument(object).toJson());
        }
    }
    void open_seat(int seat, bool once = false){
        m_invites[seat].open(make_code(), now_ms(), once);
        log(once
            ? "an invitation for player " + std::to_string(seat + 2) + " is open, with a code of its own that joins once (a viewer of the chat)."
            : "an invitation for player " + std::to_string(seat + 2) + " is open, with a code of its own.");
    }
    void close_peer(int seat){
#ifdef AIPLAYSALL_DATACHANNEL
        std::shared_ptr<Peer> peer;
        {
            std::lock_guard<std::mutex> lg(m_peer_lock);
            peer = std::move(m_peers[seat]);
        }
        if (peer){
            peer->close();
        }
#endif
        applier(seat).reset();
    }

    //  The picture and the sound of the capture card to every player (whoever
    //  they are now: a new one in a seat replaces the old).
    void start_video(){
#ifdef AIPLAYSALL_DATACHANNEL
        auto peers_now = [this]{
            std::vector<std::shared_ptr<Peer>> peers;
            std::lock_guard<std::mutex> lg(m_peer_lock);
            for (const std::shared_ptr<Peer>& peer : m_peers){
                if (peer){
                    peers.push_back(peer);
                }
            }
            return peers;
        };
        VideoSender::Sink sink;
        sink.mode = [peers_now]{
            int modes = 0;
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                modes |= peer->video_mode();
            }
            return modes;
        };
        sink.h264_room = [peers_now]{
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                if (peer->video_mode() == 2 && peer->h264_room()){
                    return true;
                }
            }
            return false;
        };
        sink.take_key = [peers_now]{
            bool key = false;
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                key = peer->take_key() || key;
            }
            return key;
        };
        sink.refuse_h264 = [peers_now]{
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                peer->refuse_h264();
            }
        };
        sink.send_h264 = [peers_now](const std::vector<QByteArray>& messages, bool key){
            bool sent = false;
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                if (peer->video_mode() == 2){
                    sent = peer->send_h264(messages, key) || sent;
                }
            }
            return sent;
        };
        sink.send_jpeg = [peers_now](const QByteArray& jpeg){
            bool sent = false;
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                if (peer->video_mode() == 1){
                    sent = peer->send_video(jpeg) || sent;
                }
            }
            return sent;
        };
        video_sender().start(std::move(sink));

        SoundSink sound;
        sound.wanted = [peers_now]{
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                if (peer->audio_open()){
                    return true;
                }
            }
            return false;
        };
        //  One browser without Opus: all get PCM (the sound is made once).
        sound.wants_pcm = [peers_now]{
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                if (peer->audio_open() && peer->wants_pcm()){
                    return true;
                }
            }
            return false;
        };
        sound.send = [peers_now](const std::vector<QByteArray>& messages){
            for (const std::shared_ptr<Peer>& peer : peers_now()){
                peer->send_audio(messages);
            }
        };
        log(start_sound(std::move(sound)));
#endif
    }
    void fail(const QString& error){
        log(error.toStdString(), COLOR_RED);
        stop();
        m_error = error;
        m_phase = Phase::FAILED;
    }

    //  ---- the tunnel
    void start_tunnel(){
        QString program;
        if constexpr (CLOUDFLARED_PINNED){
            if (!file_is_pinned(pinned_path())){
                download_tunnel();
                return;
            }
            program = pinned_path();
        }else{
            program = QStandardPaths::findExecutable("cloudflared");
            if (program.isEmpty()){
                fail(tr_ui("cloudflared is not on this computer. Install it (on a Mac: brew install cloudflared) and invite again."));
                return;
            }
        }
        m_phase = Phase::TUNNEL;
        m_progress = tr_ui("Making the link...");
        m_tunnel = new QProcess(this);
        m_tunnel->setProcessChannelMode(QProcess::MergedChannels);
        connect(m_tunnel, &QProcess::readyRead, this, [this]{
            if (!m_tunnel){
                return;
            }
            const QString text = QString::fromUtf8(m_tunnel->readAll());
            const QString url = tunnel_url_in(text);
            if (!url.isEmpty() && m_url.isEmpty()){
                m_url = url;
                m_phase = Phase::READY;
                m_progress.clear();
                log("the link is ready (a Cloudflare quick tunnel).", COLOR_DARKGREEN);
            }
        });
        connect(m_tunnel, &QProcess::finished, this, [this](int code, QProcess::ExitStatus){
            if (m_phase == Phase::OFF){
                return;
            }
            fail(tr_ui("The tunnel (cloudflared) stopped (code %1). Invite again.").arg(code));
        });
        connect(m_tunnel, &QProcess::errorOccurred, this, [this](QProcess::ProcessError){
            if (m_phase == Phase::OFF || !m_tunnel){
                return;
            }
            if (m_tunnel->state() == QProcess::NotRunning){
                fail(tr_ui("The tunnel (cloudflared) did not start: %1").arg(m_tunnel->errorString()));
            }
        });
        const QString target = QString("http://127.0.0.1:%1").arg(m_server->serverPort());
        //  A quick tunnel: no account, a new random address each time, only
        //  outgoing connections, no update of itself.
        m_tunnel->start(program, QStringList{"tunnel", "--no-autoupdate", "--url", target});
        QTimer::singleShot(45000, this, [this]{
            if (m_phase == Phase::TUNNEL){
                fail(tr_ui("Cloudflare gave no link within 45 seconds. Is this computer on the internet? Invite again."));
            }
        });
    }
    void download_tunnel(){
        m_phase = Phase::DOWNLOADING;
        m_progress = tr_ui("Downloading cloudflared %1 (once, about 55 MB)...").arg(CLOUDFLARED_VERSION);
        QDir().mkpath(tool_folder());
        if (!m_network){
            m_network = new QNetworkAccessManager(this);
        }
        QNetworkRequest request(QUrl(QString("https://github.com/cloudflare/cloudflared/releases/download/%1/%2")
            .arg(CLOUDFLARED_VERSION, CLOUDFLARED_FILE)));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        //  (Without HTTP/2 Qt tries IPv4 next to IPv6: see FileDownloader.cpp.)
        request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
        request.setTransferTimeout(60000);
        m_download = m_network->get(request);
        log(std::string("downloading cloudflared ") + CLOUDFLARED_VERSION + " from its releases on GitHub.");
        connect(m_download, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 size){
            if (size > 0){
                m_progress = tr_ui("Downloading cloudflared: %1 of %2 MB...")
                    .arg(QString::number((double)got / 1048576.0, 'f', 1), QString::number((double)size / 1048576.0, 'f', 1));
            }
        });
        connect(m_download, &QNetworkReply::finished, this, [this]{
            QNetworkReply* reply = m_download;
            m_download = nullptr;
            reply->deleteLater();
            if (m_phase != Phase::DOWNLOADING){
                return;
            }
            if (reply->error() != QNetworkReply::NoError){
                fail(tr_ui("cloudflared could not be downloaded: %1").arg(reply->errorString()));
                return;
            }
            const QByteArray data = reply->readAll();
            if (QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != QByteArray(CLOUDFLARED_SHA256)){
                fail(tr_ui("The downloaded cloudflared is not the expected file (its SHA-256 differs): it was not used."));
                return;
            }
            const QString path = pinned_path();
            QFile file(path + ".part");
            if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()){
                fail(tr_ui("cloudflared could not be saved in %1.").arg(tool_folder()));
                return;
            }
            file.close();
            file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            QFile::remove(path);
            if (!QFile::rename(path + ".part", path)){
                fail(tr_ui("cloudflared could not be saved in %1.").arg(tool_folder()));
                return;
            }
            log("cloudflared is downloaded and checked.", COLOR_DARKGREEN);
            start_tunnel();
        });
    }

    //  ---- the server
    struct Client{
        std::string bytes;
    };
    void accept(){
        while (m_server && m_server->hasPendingConnections()){
            QTcpSocket* socket = m_server->nextPendingConnection();
            if (m_clients >= 8){
                socket->abort();
                socket->deleteLater();
                continue;
            }
            m_clients++;
            auto client = std::make_shared<Client>();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket, client]{ read(socket, *client); });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]{
                m_clients--;
                socket->deleteLater();
            });
            //  A request that never ends is closed.
            QTimer::singleShot(10000, socket, [socket]{ socket->abort(); });
        }
    }
    void reply(QTcpSocket* socket, const HttpResponse& response){
        const std::string bytes = http_bytes(response);
        socket->write(bytes.data(), (qint64)bytes.size());
        socket->disconnectFromHost();
    }
    void reply_json(QTcpSocket* socket, int status, const QJsonObject& object){
        HttpResponse response;
        response.status = status;
        response.content_type = "application/json";
        response.body = QJsonDocument(object).toJson(QJsonDocument::Compact).toStdString();
        reply(socket, response);
    }
    void read(QTcpSocket* socket, Client& client){
        client.bytes += socket->readAll().toStdString();
        HttpRequest request;
        const int parsed = parse_request(client.bytes, request);
        if (parsed == 0){
            return;
        }
        socket->disconnect(this, nullptr);
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]{
            m_clients--;
            socket->deleteLater();
        });
        if (parsed < 0){
            HttpResponse response;
            response.status = 400;
            response.body = "Not a request this page takes.";
            reply(socket, response);
            return;
        }
        HttpResponse response;
        if (static_response(request, response)){
            if (request.method == "HEAD"){
                response.body.clear();
            }
            reply(socket, response);
            return;
        }
        offer_from(socket, request);
    }
    void offer_from(QTcpSocket* socket, const HttpRequest& request){
        auto type = request.headers.find("content-type");
        if (!same_origin(request) || type == request.headers.end() || type->second.rfind("application/json", 0) != 0){
            reply_json(socket, 403, QJsonObject{{"error", "Only the page of this link may join."}});
            return;
        }
        const QJsonObject body = QJsonDocument::fromJson(QByteArray::fromStdString(request.body)).object();
        const std::string code = body.value("code").toString().toStdString();
        const std::string sdp = body.value("sdp").toString().toStdString();
        //  The seat whose code it is. A code of none counts as wrong for every
        //  open invitation: ten wrong codes in all withdraw them all.
        int seat = -1;
        for (int s = 0; s < SEATS; s++){
            if (m_invites[s].is_open() && same_code(code, m_invites[s].code())){
                seat = s;
                break;
            }
        }
        CodeCheck result = CodeCheck::NONE;
        if (seat >= 0){
            result = m_invites[seat].check(code, now_ms());
        }else{
            int wrong = 0;
            bool any_open = false;
            bool any_wrong = false;
            bool any_withdrawn = false;
            for (Invite& invite : m_invites){
                if (!invite.is_open()){
                    continue;
                }
                any_open = true;
                const CodeCheck one = invite.check(code, now_ms());
                any_wrong = any_wrong || one == CodeCheck::WRONG;
                any_withdrawn = any_withdrawn || one == CodeCheck::WITHDRAWN;
                wrong = std::max(wrong, invite.wrong());
            }
            result = any_withdrawn ? CodeCheck::WITHDRAWN
                : any_wrong ? CodeCheck::WRONG
                : any_open ? CodeCheck::EXPIRED
                : CodeCheck::NONE;
            if (result == CodeCheck::WRONG){
                log("a wrong code was given (" + std::to_string(wrong) + " of " + std::to_string(Invite::MAX_WRONG) + ").", COLOR_ORANGE);
            }
        }
        switch (result){
        case CodeCheck::OK:
            break;
        case CodeCheck::WRONG:
            reply_json(socket, 403, QJsonObject{{"error", "That is not the code."}});
            return;
        case CodeCheck::WITHDRAWN:
            log("ten wrong codes: the invitation is withdrawn. Invite again for a new code.", COLOR_RED);
            reply_json(socket, 410, QJsonObject{{"error", "This invitation was withdrawn. Ask for a new one."}});
            QTimer::singleShot(0, this, [this]{ fail(tr_ui("Ten wrong codes were tried: the invitation was withdrawn. Invite again for a new link and code.")); });
            return;
        case CodeCheck::EXPIRED:
            reply_json(socket, 410, QJsonObject{{"error", "This invitation has ended. Ask for a new one."}});
            return;
        case CodeCheck::USED:
            log("a code for one join was given again: refused.", COLOR_ORANGE);
            reply_json(socket, 410, QJsonObject{{"error", "This code worked once and was used. Ask for a new turn."}});
            return;
        case CodeCheck::NONE:
            reply_json(socket, 410, QJsonObject{{"error", "There is no invitation."}});
            return;
        }
        if (sdp.empty() || sdp.size() > 16 * 1024 || sdp.find("m=application") == std::string::npos){
            reply_json(socket, 400, QJsonObject{{"error", "The offer is not one of this page."}});
            return;
        }
#ifdef AIPLAYSALL_DATACHANNEL
        //  One player a seat: a new join (the page loaded again) takes the place of the last.
        std::shared_ptr<Peer> old;
        auto peer = std::make_shared<Peer>(seat);
        {
            std::lock_guard<std::mutex> lg(m_peer_lock);
            old = std::move(m_peers[seat]);
            m_peers[seat] = peer;
        }
        if (old){
            old->close();
            applier(seat).reset();
        }
        m_invites[seat].used();
        m_phase = Phase::PLAYING;
        log("player " + std::to_string(seat + 2) + " gave the right code and joins.", COLOR_DARKGREEN);
        QPointer<QTcpSocket> target(socket);
        peer->start(sdp, m_keep_local, [this, target](const std::string& answer, const std::string& error){
            const QString a = QString::fromStdString(answer);
            const QString e = QString::fromStdString(error);
            QMetaObject::invokeMethod(this, [this, target, a, e]{
                if (target.isNull()){
                    return;
                }
                if (!e.isEmpty()){
                    log("the answer to player 2 failed: " + e.toStdString(), COLOR_RED);
                    reply_json(target, 503, QJsonObject{{"error", "The host could not answer: " + e}});
                }else{
                    reply_json(target, 200, QJsonObject{{"sdp", a}});
                }
            }, Qt::QueuedConnection);
        });
        //  Not all candidates in 3 s: the answer with those that came.
        std::weak_ptr<Peer> weak = peer;
        QTimer::singleShot(3000, this, [weak]{
            if (std::shared_ptr<Peer> p = weak.lock()){
                p->answer_now();
            }
        });
#else
        reply_json(socket, 503, QJsonObject{{"error", "Playing over the internet is not in this build."}});
#endif
    }

    Phase m_phase = Phase::OFF;
    bool m_keep_local = false;
    Invite m_invites[SEATS];
    std::unique_ptr<ExtraBoard> m_boards[SEATS];    //  [0] stays empty: player 2 plays the program's board
    std::unique_ptr<ExtraBoard> m_own;              //  or this one, when no program is open
    int64_t m_own_looked = 0;
    bool m_boards_loaded = false;
    bool m_added[SEATS] = {true, false, false};
    QTimer* m_poll = nullptr;
    QString m_url;
    QString m_error;
    QString m_progress;
    QPointer<QTcpServer> m_server;
    QPointer<QProcess> m_tunnel;
    QNetworkAccessManager* m_network = nullptr;
    QPointer<QNetworkReply> m_download;
    int m_clients = 0;
#ifdef AIPLAYSALL_DATACHANNEL
    mutable std::mutex m_peer_lock;
    std::shared_ptr<Peer> m_peers[SEATS];
#else
    mutable std::mutex m_peer_lock;
#endif
};

QPointer<Service>& service_pointer(){
    static QPointer<Service> instance;
    return instance;
}
Service& service(){
    QPointer<Service>& instance = service_pointer();
    if (instance.isNull()){
        instance = new Service();
        //  Who plays, for the stream's co-op card, and the turns of the chat.
        start_chat_turns_timer();
    }
    return *instance;
}

}

uint16_t start_local_for_test(std::string& code){
    const uint16_t port = service().start_local();
    code = service().code().toStdString();
    return port;
}
std::string open_seat_for_test(int seat, Target target){
    seat = std::clamp(seat, 1, SEATS - 1);
    set_seat_target(seat, std::move(target));
    service().start(seat);
    return service().code(seat).toStdString();
}
bool is_active(){
    QPointer<Service>& instance = service_pointer();
    return !instance.isNull() && instance->phase() != Service::Phase::OFF && instance->phase() != Service::Phase::FAILED;
}
void coop_delays(CoopDelay out[SEATS]){
    for (int seat = 0; seat < SEATS; seat++){
        CoopDelay& delay = out[seat];
        delay = CoopDelay();
        if (!local_pad(seat).empty()){
            delay.kind = CoopDelay::Kind::GAMEPAD;
            const uint64_t count = g_pad_us_count[seat].exchange(0);
            const uint64_t sum = g_pad_us_sum[seat].exchange(0);
            if (count > 0){
                //  Half the 8 ms between two readings, and the board.
                g_pad_ms_last[seat].store((int)std::lround(4.0 + (double)sum / (double)count / 1000.0));
            }
            delay.ms = local_pad_connected(seat) ? g_pad_ms_last[seat].load() : -1;
        }else if (g_line_up[seat].load()){
            delay.kind = CoopDelay::Kind::INTERNET;
            delay.ms = g_line_ms[seat].load();
        }
    }
}

void release_installation_board(){
    g_own_pause_until.store(now_ms() + 5000);
    QPointer<Service>& instance = service_pointer();
    if (!instance.isNull()){
        instance->drop_own_board();
    }
}
std::vector<int> coop_lights(){
    std::vector<int> out(SEATS, -1);
    QPointer<Service>& instance = service_pointer();
    if (instance.isNull()){
        return out;
    }
    const Service& s = *instance;
    for (int seat = 0; seat < SEATS; seat++){
        if (!s.seat_added(seat)){
            continue;
        }
        const bool local = !local_pad(seat).empty();
        const bool connected = local ? local_pad_connected(seat) : s.peer_connected(seat);
        if (!local && !connected && !s.seat_open(seat)){
            continue;
        }
        const bool board = seat == 0
            ? ((g_program_target.load() && has_target(0)) || s.own_ready())
            : s.board_ready(seat);
        out[seat] = board && connected ? 1 : 0;
    }
    return out;
}
void stop_all(){
    stop_board_swap();
    stop_chat_turns();
    QPointer<Service>& instance = service_pointer();
    if (!instance.isNull()){
        instance->drop_own_board();
        instance->stop();
    }
    stop_local_pads();
}

bool seat_added(int seat){
    return seat >= 0 && seat < SEATS && service().seat_added(seat);
}
bool seat_has_gamepad(int seat){
    return seat >= 0 && seat < SEATS && !local_pad(seat).empty();
}
bool seat_invited(int seat){
    if (seat < 0 || seat >= SEATS){
        return false;
    }
    const Service& s = service();
    return s.phase() != Service::Phase::OFF && s.phase() != Service::Phase::FAILED && s.seat_open(seat);
}
void open_seat_once(int seat){
    if (seat >= 0 && seat < SEATS){
        service().start(seat, true);
    }
}
void close_seat(int seat){
    if (seat >= 0 && seat < SEATS && seat_invited(seat)){
        service().stop_seat(seat);
    }
}
std::string invitation_link(){
    const Service& s = service();
    return s.phase() == Service::Phase::READY || s.phase() == Service::Phase::PLAYING
        ? s.url().toStdString() : std::string();
}
std::string invitation_error(){
    const Service& s = service();
    return s.phase() == Service::Phase::FAILED ? s.error().toStdString() : std::string();
}
std::string seat_code(int seat){
    return seat >= 0 && seat < SEATS && seat_invited(seat) ? service().code(seat).toStdString() : std::string();
}
bool seat_connected(int seat){
    return seat >= 0 && seat < SEATS && service().peer_connected(seat);
}
int seat_delay_ms(int seat){
    return seat >= 0 && seat < SEATS ? service().peer_delay_ms(seat) : -1;
}


//  ---- the panel

namespace{

//  A light in the panel: its colour and what it says.
enum class Light{ GREEN, ORANGE, RED, GREY, BLUE };
struct Lamp{
    Light light;
    QString text;
};
const char* light_color(Light light){
    switch (light){
    case Light::GREEN:  return "#3fb950";
    case Light::ORANGE: return "#d29922";
    case Light::RED:    return "#f85149";
    case Light::BLUE:   return "#3a8eea";
    default:            return "#8b949e";
    }
}

//  The board of a player. Player 2 (seat 0) plays the board of the program
//  that is open ("program"), else the board of this installation once invited;
//  players 3 and 4 a board of their own on a serial port, which can be chosen
//  but not plugged in (red), starting (orange) or answering.
Lamp board_lamp(int seat, bool chosen, bool plugged_in, bool ready, const QString& port, const QString& status, bool program = false){
    if (seat == 0 && program){
        return {Light::GREEN, tr_ui("Board connected (the board of the program that is open)")};
    }
    if (!chosen){
        return seat == 0
            ? Lamp{Light::GREY, tr_ui("Board: the board of the setup page, once player 2 is invited or has a gamepad")}
            : Lamp{Light::GREY, tr_ui("No board chosen")};
    }
    if (!plugged_in){
        return {Light::RED, tr_ui("Board not connected: %1 is not on this computer").arg(port)};
    }
    if (!ready){
        return {Light::ORANGE, status.isEmpty()
            ? tr_ui("The board on %1 is starting").arg(port)
            : tr_ui("The board on %1 is not ready: %2").arg(port, status)};
    }
    return {Light::GREEN, tr_ui("Board connected on %1").arg(port)};
}
//  A gamepad of this computer that plays a seat: plugged in or not.
Lamp pad_lamp(const QString& name, bool connected){
    return connected
        ? Lamp{Light::GREEN, tr_ui("Gamepad connected: %1").arg(name)}
        : Lamp{Light::RED, tr_ui("Gamepad not connected: %1").arg(name)};
}
//  The name of a gamepad to show, from its key ("<name>#<n>").
QString pad_name(const std::string& key){
    const size_t hash = key.rfind('#');
    if (hash == std::string::npos){
        return QString::fromStdString(key);
    }
    const std::string name = key.substr(0, hash);
    const int nth = std::atoi(key.c_str() + hash + 1);
    return QString::fromStdString(local_pad_shown(name, nth));
}

//  The player over the internet: connected, joining, invited or not.
Lamp player_lamp(int seat, bool invited, bool joining, bool connected){
    if (connected){
        return {Light::GREEN, tr_ui("Player %1 is connected").arg(seat + 2)};
    }
    if (joining){
        return {Light::ORANGE, tr_ui("Player %1 is joining").arg(seat + 2)};
    }
    if (invited){
        return {Light::ORANGE, tr_ui("Waiting for player %1").arg(seat + 2)};
    }
    return {Light::GREY, tr_ui("Not invited")};
}

//  At the top of the panel: whether each co-op controller is active (its
//  board answers and its player is there), and how many of them are
//  (MajorLOL, 15 December 2026).
Lamp seat_summary(int seat, bool added, bool board_ok, bool player_ok){
    if (!added){
        return {Light::GREY, tr_ui("Player %1: not added").arg(seat + 2)};
    }
    //  Blue: played through a board; orange is player 1 alone, the user's own
    //  controller in the console (MajorLOL, 16 December 2026).
    if (board_ok && player_ok){
        return {Light::BLUE, tr_ui("Player %1: active").arg(seat + 2)};
    }
    return {Light::GREY, tr_ui("Player %1: not active yet").arg(seat + 2)};
}
//  Player 1: without co-op the board (the program plays it), blue; with co-op
//  the user takes player 1 over with their own controller, orange, and the
//  board becomes player 2 (MajorLOL, 16 December 2026). The program cannot see
//  that controller (it is not on this computer).
Lamp you_summary(bool coop){
    return coop
        ? Lamp{Light::ORANGE, tr_ui("Player 1: you, with your own controller in the console")}
        : Lamp{Light::BLUE, tr_ui("Player 1: the board (the program plays it)")};
}
//  What the swap of the board to player 2 does now (empty: nothing yet).
QString swap_text(SwapStage stage, int seconds){
    switch (stage){
    case SwapStage::WAITING_BOARD:
        return tr_ui("The board makes itself player 2: waiting until the board answers.");
    case SwapStage::TO_MENU:
        return tr_ui("The board makes itself player 2: it goes to Controllers > Change Grip/Order. Do not press yet.");
    case SwapStage::YOUR_TURN:
        return tr_ui("Now press L and R on your own controller (Joy-Cons: on both): you become player 1. %1 s left.").arg(seconds);
    case SwapStage::NO_PICTURE:
        return tr_ui("Now press L and R on your own controller (Joy-Cons: on both): the board presses in %1 s (no picture of the capture card).").arg(seconds);
    case SwapStage::BOARD_TURN:
        return tr_ui("The board presses L and R (player 2), then A for Done, and goes back to the game.");
    case SwapStage::DONE:
        return tr_ui("Done: you are player 1, the board is player 2.");
    case SwapStage::NOT_SEEN:
        return tr_ui("No press of yours was seen: the board is player 1 again. Press \"Make the board player 2\" to try again.");
    case SwapStage::NO_BOARD:
        return tr_ui("The board did not answer: it stays player 1. Is it on the setup page?");
    case SwapStage::CANCELLED:
        return tr_ui("Stopped: the board may still be in the menu of the Switch.");
    default:
        return QString();
    }
}
QString summary_text(int active, int added){
    return active == added
        ? tr_ui("All %1 co-op controllers in use are active").arg(added)
        : tr_ui("%1 of %2 co-op controllers in use are active").arg(active).arg(added);
}

}

QWidget* make_remote_play_panel(QWidget* parent){
    service().load_boards();

    //  The panel scrolls: three cards, the chat and the texts do not fit in a
    //  window of normal height, and squeezed together the buttons and lists
    //  lost half their height (MajorLOL, 15 December 2026).
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget* page = new QWidget(scroll);
    page->setObjectName("ppStreamPanelPage");
    page->setMinimumWidth(760);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);

    auto text = [page](const char* object_name, const QString& value){
        QLabel* label = new QLabel(value, page);
        label->setObjectName(object_name);
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        return label;
    };

    layout->addWidget(text("ppCardText", tr_ui(
        "You play player 1 with your own controller in the console. Players 2, 3 and 4 each play a board: "
        "player 2 the board of this installation (the one the setup page shows, or that of the program that is open), players 3 "
        "and 4 a board of their own (an ESP32-S3 or a Pico with Pokemon Automation's firmware) on this "
        "computer. Boards on a cable (ESP32-S3) are best: with Bluetooth headphones the console takes only two "
        "wireless controllers, and a pair of Joy-Cons counts as two. Players 2, 3 and 4 play with a gamepad of "
        "this computer (USB or Bluetooth), or from a browser anywhere with the link and a code of their own. A "
        "gamepad that plays a player here should not also "
        "play through \"Keyboard plays the console\" (Esc ends that). Experimental: not tried on a console yet."
    )));

    QLabel* link = text("ppCardTitle", QString());
    link->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(link);

    //  A light: a coloured dot and its words.
    struct LampView{
        QLabel* dot;
        QLabel* text;
    };
    auto make_lamp = [page, text](QHBoxLayout* line){
        LampView view;
        view.dot = new QLabel(QString::fromUtf8("\u25CF"), page);
        view.dot->setFixedWidth(18);
        view.text = text("ppCardText", QString());
        line->addWidget(view.dot);
        line->addWidget(view.text, 1);
        return view;
    };
    auto show_lamp = [](LampView& view, const Lamp& lamp){
        view.dot->setStyleSheet(QString("color: %1; font-size: 16px;").arg(light_color(lamp.light)));
        view.text->setText(lamp.text);
    };

    //  Which co-op controllers are active, all in one line.
    QFrame* summary_frame = new QFrame(page);
    summary_frame->setObjectName("ppCard");
    QVBoxLayout* summary_box = new QVBoxLayout(summary_frame);
    summary_box->setContentsMargins(14, 8, 14, 8);
    summary_box->setSpacing(4);
    QLabel* summary_title = text("ppCardTitle", QString());
    summary_box->addWidget(summary_title);
    QHBoxLayout* summary_line = new QHBoxLayout();
    std::shared_ptr<std::vector<LampView>> summary = std::make_shared<std::vector<LampView>>();
    LampView you = make_lamp(summary_line);
    for (int seat = 0; seat < SEATS; seat++){
        summary->push_back(make_lamp(summary_line));
    }
    summary_box->addLayout(summary_line);
    layout->addWidget(summary_frame);

    //  A card for each controller: its board, whether it is connected, and
    //  the invitation of the player who plays it over the internet.
    struct Card{
        QFrame* frame;
        QPushButton* remove = nullptr;
        QComboBox* board = nullptr;
        QComboBox* player = nullptr;
        QWidget* invite_row = nullptr;
        LampView board_lamp;
        LampView player_lamp;
        QLabel* buttons;
        QPushButton* invite;
        QPushButton* stop;
        QPushButton* copy;
        QLabel* code;
        QLabel* state;
        QPushButton* order;
        QLabel* order_note;
        uint64_t presses = 0;
        int64_t pressed_at = 0;
    };
    std::shared_ptr<std::vector<Card>> cards = std::make_shared<std::vector<Card>>();
    for (int seat = 0; seat < SEATS; seat++){
        Card card;
        card.frame = new QFrame(page);
        card.frame->setObjectName("ppCard");
        QVBoxLayout* box = new QVBoxLayout(card.frame);
        box->setContentsMargins(14, 10, 14, 10);
        box->setSpacing(6);

        QHBoxLayout* top = new QHBoxLayout();
        top->addWidget(text("ppCardTitle", tr_ui("Controller of player %1").arg(seat + 2)), 1);
        if (seat > 0){
            card.remove = new QPushButton(tr_ui("Remove"), card.frame);
            card.remove->setObjectName("ppSecondary");
            top->addWidget(card.remove);
        }
        box->addLayout(top);

        QHBoxLayout* board_line = new QHBoxLayout();
        if (seat == 0){
            board_line->addWidget(text("ppCardText", tr_ui("Board: the board of the program that is open, else the board of the setup page")), 1);
        }else{
            board_line->addWidget(text("ppCardText", tr_ui("Board:")));
            card.board = new QComboBox(card.frame);
            card.board->setMinimumWidth(220);
            board_line->addWidget(card.board);
            board_line->addStretch(1);
        }
        box->addLayout(board_line);

        //  Who plays it: a friend over the internet, or a gamepad of this computer.
        QHBoxLayout* player_line = new QHBoxLayout();
        player_line->addWidget(text("ppCardText", tr_ui("Played with:")));
        card.player = new QComboBox(card.frame);
        card.player->setMinimumWidth(320);
        card.player->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        player_line->addWidget(card.player);
        player_line->addStretch(1);
        box->addLayout(player_line);

        QHBoxLayout* board_light = new QHBoxLayout();
        card.board_lamp = make_lamp(board_light);
        box->addLayout(board_light);
        QHBoxLayout* player_light = new QHBoxLayout();
        card.player_lamp = make_lamp(player_light);
        card.buttons = text("ppCardText", QString());
        player_light->addWidget(card.buttons);
        box->addLayout(player_light);

        card.invite_row = new QWidget(card.frame);
        QHBoxLayout* line = new QHBoxLayout(card.invite_row);
        line->setContentsMargins(0, 0, 0, 0);
        card.invite = new QPushButton(tr_ui("Invite player %1").arg(seat + 2), card.frame);
        card.invite->setObjectName("ppPrimary");
        card.stop = new QPushButton(tr_ui("Stop"), card.frame);
        card.stop->setObjectName("ppSecondary");
        card.copy = new QPushButton(tr_ui("Copy the link"), card.frame);
        card.copy->setObjectName("ppSecondary");
        line->addWidget(card.invite);
        line->addWidget(card.stop);
        line->addWidget(card.copy);
        card.code = text("ppCardTitle", QString());
        card.code->setTextInteractionFlags(Qt::TextSelectableByMouse);
        line->addWidget(card.code);
        line->addStretch(1);
        box->addWidget(card.invite_row);
        card.state = text("ppCardText", QString());
        box->addWidget(card.state);

        //  The number on the Switch: the board presses L and R in Change Grip/Order.
        QHBoxLayout* order_line = new QHBoxLayout();
        //  Player 2: the board does it all itself (BoardSwap).
        card.order = new QPushButton(seat == 0 ? tr_ui("Make the board player 2") : tr_ui("Press L and R on this board"), card.frame);
        card.order->setObjectName("ppSecondary");
        order_line->addWidget(card.order);
        card.order_note = text("ppCardText", seat == 0
            ? tr_ui(
                "Without co-op the board is player 1. When you invite player 2 or choose their gamepad, the board goes "
                "to Controllers > Change Grip/Order by itself: you press L and R on your own controller (you are player 1), "
                "then the board presses L and R (player 2) and goes back to the game. Experimental."
            )
            : tr_ui(
                "To make this board player %1 on the Switch: open Controllers > Change Grip/Order, press L and R "
                "on your own controller first (Joy-Cons: on both), then this button, then A on your own controller."
            ).arg(seat + 2));
        order_line->addWidget(card.order_note, 1);
        box->addLayout(order_line);
        layout->addWidget(card.frame);

        QLabel* order_note = card.order_note;
        QObject::connect(card.order, &QPushButton::clicked, page, [seat, order_note]{
            if (seat == 0){
                if (!start_board_swap()){
                    order_note->setText(tr_ui("A program runs on the console: player 2 waits until it stops."));
                }
                return;
            }
            if (press_order_buttons(seat)){
                log("the board of player " + std::to_string(seat + 2) + " pressed L and R (Change Grip/Order).");
                order_note->setText(tr_ui(
                    "The board pressed L and R: on the Change Grip/Order screen it is now the next player. "
                    "Press A on your own controller to finish."
                ));
            }else if (seat == 0 && g_busy.load()){
                order_note->setText(tr_ui("A program runs on the console: player 2 waits until it stops."));
            }else{
                order_note->setText(tr_ui(
                    "No board for player %1 yet: invite the player or choose their gamepad first, then press this again."
                ).arg(seat + 2));
            }
        });

        QObject::connect(card.invite, &QPushButton::clicked, page, [seat]{
            service().use_seat(seat);
            service().start(seat);
            //  Player 2 comes: the board makes itself player 2 (once).
            if (seat == 0 && !g_swap_done_once.load()){
                start_board_swap();
            }
        });
        QObject::connect(card.stop, &QPushButton::clicked, page, [seat]{ service().stop_seat(seat); });
        QObject::connect(card.copy, &QPushButton::clicked, page, [seat]{
            const Service& s = service();
            if (!s.url().isEmpty() && s.seat_open(seat)){
                //  The code goes after "#": the browser keeps it to itself.
                QGuiApplication::clipboard()->setText(s.url() + "/#" + s.code(seat));
            }
        });
        if (card.board != nullptr){
            QComboBox* board = card.board;
            QObject::connect(board, QOverload<int>::of(&QComboBox::activated), page, [seat, board](int index){
                const std::string port = board->itemData(index).toString().toStdString();
                if (!port.empty()){
                    service().use_seat(seat);
                }
                service().set_board(seat, port);
            });
        }
        if (card.remove != nullptr){
            QObject::connect(card.remove, &QPushButton::clicked, page, [seat]{ service().remove_seat(seat); });
        }
        QComboBox* player = card.player;
        QObject::connect(player, QOverload<int>::of(&QComboBox::activated), page, [seat, player](int index){
            const std::string key = player->itemData(index).toString().toStdString();
            if (!key.empty()){
                service().use_seat(seat);
            }
            service().set_seat_pad(seat, key);
            if (seat == 0 && !key.empty() && !g_swap_done_once.load()){
                start_board_swap();
            }
        });
        cards->push_back(card);
    }


    //  Viewers of the Twitch chat take turns (!join).
    layout->addWidget(make_chat_turns_box(page));

    layout->addWidget(text("ppCardText", tr_ui(
        "The order: the Switch numbers the controllers in the order they connect. To change it, open "
        "Controllers > Change Grip/Order on the Switch and press L and R on each controller in turn, first "
        "your own; over the internet that is L and R on the friend's gamepad, or Q and E on their keyboard."
    )));

    QCheckBox* home = new QCheckBox(tr_ui("The players over the internet may press HOME and Capture (the HOME menu has the shop and the console's settings)"), page);
    home->setChecked(g_allow_home.load());
    layout->addWidget(home);
    QObject::connect(home, &QCheckBox::toggled, page, [](bool on){
        g_allow_home.store(on);
        log(on ? "the players over the internet may press HOME and Capture." : "the players over the internet may not press HOME and Capture.");
    });

    layout->addWidget(text("ppCardText", tr_ui(
        "Safe by design: the link is a new Cloudflare quick tunnel each time (no port opened in your router), "
        "each player has a code of their own that is never in the link that goes over the internet, ten wrong "
        "codes withdraw the invitations, and an unused one ends after 30 minutes. A player can only work their "
        "own controller: no settings, logs or other pages. The connection is encrypted and goes directly "
        "between the computers; your friends see your public internet address, as in any game played peer to peer."
    )));
    layout->addStretch(1);

    //  The serial ports, for players 3 and 4 (again when they change).
    std::shared_ptr<QStringList> ports_here = std::make_shared<QStringList>();
    std::shared_ptr<QStringList> ports_shown = std::make_shared<QStringList>();
    auto fill_ports = [cards, ports_here, ports_shown]{
        QStringList ports;
        for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()){
            ports << info.portName();
        }
        ports.sort();
        *ports_here = ports;
        for (int seat = 1; seat < SEATS; seat++){
            const QString chosen = QString::fromStdString(service().board_port(seat));
            if (!chosen.isEmpty() && !ports.contains(chosen)){
                ports << chosen;
            }
        }
        ports.sort();
        for (Card& card : *cards){
            if (card.board == nullptr || card.board->view()->isVisible()){
                continue;
            }
            const int seat = (int)(&card - cards->data());
            const QString chosen = QString::fromStdString(service().board_port(seat));
            if (ports == *ports_shown && card.board->currentData().toString() == chosen){
                continue;
            }
            card.board->clear();
            card.board->addItem(tr_ui("No board"), QString());
            for (const QString& port : ports){
                card.board->addItem(ports_here->contains(port) ? port : tr_ui("%1 (not connected)").arg(port), port);
            }
            card.board->setCurrentIndex(std::max(0, card.board->findData(chosen)));
        }
        *ports_shown = ports;

        //  The gamepads of this computer, for every card.
        std::vector<std::pair<QString, QString>> pads;     //  key, name
        for (const LocalPad& pad : local_pads()){
            pads.emplace_back(QString::fromStdString(pad.key), QString::fromStdString(pad.name));
        }
        //  What cannot be chosen but should be known (no key of a gamepad is like these).
        std::vector<std::pair<QString, QString>> notes;    //  key, text
        if (!local_pads_in_build()){
            notes.emplace_back("-", tr_ui("Gamepads of this computer are not in this build"));
        }
        if (switch2_pad_unread()){
            notes.emplace_back("-switch2", tr_ui("Switch 2 controller: cannot be read yet, use another gamepad"));
        }
        for (Card& card : *cards){
            if (card.player->view()->isVisible()){
                continue;
            }
            const int seat = (int)(&card - cards->data());
            const QString chosen = QString::fromStdString(local_pad(seat));
            bool missing = !chosen.isEmpty();
            QStringList want{QString()};
            for (const auto& pad : pads){
                want << pad.first;
                missing = missing && pad.first != chosen;
            }
            if (missing){
                want << chosen;
            }
            for (const auto& note : notes){
                want << note.first;
            }
            QStringList have;
            for (int c = 0; c < card.player->count(); c++){
                have << card.player->itemData(c).toString();
            }
            if (have == want && card.player->currentData().toString() == chosen){
                continue;
            }
            card.player->clear();
            card.player->addItem(tr_ui("A friend over the internet (link and code)"), QString());
            for (const auto& pad : pads){
                card.player->addItem(tr_ui("Gamepad on this computer: %1").arg(pad.second), pad.first);
            }
            if (missing){
                card.player->addItem(tr_ui("%1 (not connected)").arg(pad_name(chosen.toStdString())), chosen);
            }
            for (const auto& note : notes){
                //  Shown, but not to be chosen.
                card.player->addItem(note.second, note.first);
                card.player->setItemData(card.player->count() - 1, 0, Qt::UserRole - 1);
            }
            card.player->setCurrentIndex(std::max(0, card.player->findData(chosen)));
        }
    };

    QTimer* timer = new QTimer(page);
    int ticks = 0;
    auto refresh = [=]() mutable{
        if (ticks++ % 5 == 0){
            fill_ports();
        }
        const Service& s = service();
        const Service::Phase phase = s.phase();
        const bool on = phase != Service::Phase::OFF && phase != Service::Phase::FAILED;
        const int64_t now = now_ms();
        link->setText(s.url().isEmpty() ? QString() : tr_ui("Link: %1").arg(s.url()));
        int shown = 0;
        int active = 0;
        for (int seat = 0; seat < SEATS; seat++){
            Card& card = (*cards)[seat];
            //  Every card is shown, so players 3 and 4 can be set up right
            //  away (MajorLOL, 15 December 2026); a card counts once it is used.
            const bool added = s.seat_added(seat);
            if (card.remove != nullptr){
                card.remove->setVisible(added);
            }
            if (added){
                shown++;
            }
            const bool open = on && s.seat_open(seat);
            const bool program = seat == 0 && g_program_target.load() && has_target(0);
            const QString port = QString::fromStdString(seat == 0 ? s.own_port() : s.board_port(seat));
            show_lamp(card.board_lamp, board_lamp(
                seat, !port.isEmpty(), seat == 0 || ports_here->contains(port),
                seat == 0 ? s.own_ready() : s.board_ready(seat),
                port, seat == 0 ? s.own_status() : s.board_status(seat), program
            ));
            const std::string pad = local_pad(seat);
            const bool local = !pad.empty();
            const bool connected = local ? local_pad_connected(seat) : s.peer_connected(seat);
            show_lamp(card.player_lamp, local
                ? pad_lamp(pad_name(pad), connected)
                : player_lamp(seat, open, !connected && !s.peer_state(seat).isEmpty(), connected));
            card.invite_row->setVisible(!local);
            const bool board_ok = seat == 0 ? (program || s.own_ready()) : s.board_ready(seat);
            show_lamp((*summary)[seat], seat_summary(seat, added, board_ok, connected));
            if (added && board_ok && connected){
                active++;
            }

            //  The buttons light up while presses reach the board.
            const uint64_t presses = g_boards[seat].sent.load();
            if (presses != card.presses){
                card.presses = presses;
                card.pressed_at = now;
            }
            card.buttons->setText(connected
                ? (now - card.pressed_at < 600 ? tr_ui("Buttons: pressed") : tr_ui("Buttons: quiet"))
                : QString());

            card.invite->setEnabled(!open && phase != Service::Phase::DOWNLOADING && phase != Service::Phase::TUNNEL);
            card.stop->setEnabled(open);
            card.copy->setEnabled(open && !s.url().isEmpty());
            card.code->setText(open ? tr_ui("Code: %1").arg(s.code(seat)) : QString());
            QString line;
            if (phase == Service::Phase::FAILED){
                line = seat == 0 ? s.error() : QString();
            }else if (open && (phase == Service::Phase::DOWNLOADING || phase == Service::Phase::TUNNEL)){
                line = s.progress();
            }else if (open && s.peer_state(seat).isEmpty()){
                line = tr_ui("Copy the link (with the code in it) or read them the code.");
            }else if (open){
                line = tr_ui("Player %1: %2. Presses that reached the board: %3.")
                    .arg(seat + 2).arg(s.peer_state(seat)).arg(presses);
            }
            if (local && seat == 0 && g_busy.load()){
                line = tr_ui("A program runs on the console: player 2 waits until it stops.");
            }
            if (open && seat == 0 && g_busy.load()){
                line += (line.isEmpty() ? "" : " ") + tr_ui("A program runs on the console: player 2 waits until it stops.");
            }
            card.state->setText(line);
            card.state->setVisible(!line.isEmpty());
        }
        summary_title->setText(summary_text(active, shown));
        {
            const bool coop = s.seat_open(0) || s.peer_connected(0) || !local_pad(0).empty();
            show_lamp(you, you_summary(coop));
            const QString swap = swap_text((SwapStage)g_swap_stage.load(), g_swap_countdown.load());
            if (!swap.isEmpty() && (*cards)[0].order_note->text() != swap){
                (*cards)[0].order_note->setText(swap);
            }
        }
        if (phase == Service::Phase::PLAYING){
            QString line = tr_ui("Pictures sent: %1.").arg(s.pictures());
            if (!video_sender().how().empty()){
                line += " " + tr_ui("Picture: %1.").arg(QString::fromStdString(video_sender().how()));
            }
            if (!sound_how().empty()){
                line += " " + tr_ui("Sound: %1.").arg(QString::fromStdString(sound_how()));
            }
            link->setText(link->text() + "\n" + line);
        }
    };
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start(300);
    refresh();
    scroll->setWidget(page);
    return scroll;
}


//  ---- the checks

int run_remote_play_self_check(QString& log_text){
    int failed = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failed++;
        }
        log_text += (ok ? "  passed: " : "  FAILED: ") + what + "\n";
    };

    //  The lights of the controllers in the panel.
    {
        check(board_lamp(0, false, false, false, "", "", true).light == Light::GREEN &&
            board_lamp(0, false, false, false, "", "").light == Light::GREY &&
            board_lamp(0, true, true, false, "COM4", "").light == Light::ORANGE &&
            board_lamp(0, true, true, true, "COM4", "").light == Light::GREEN &&
            board_lamp(0, true, true, true, "COM4", "").text.contains("COM4"),
            "controllers: player 2's board is green with a program's board, else the setup page's board on its port");
        check(seat_summary(0, true, true, true).light == Light::BLUE && seat_summary(1, true, true, false).light == Light::GREY &&
            you_summary(true).light == Light::ORANGE && you_summary(false).light == Light::BLUE &&
            seat_summary(2, false, false, false).light == Light::GREY && seat_summary(2, false, false, false).text.contains("4") &&
            summary_text(2, 2).contains("2") && !summary_text(2, 2).contains("3") &&
            summary_text(2, 2) != tr_ui("%1 of %2 co-op controllers in use are active").arg(2).arg(2) &&
            summary_text(1, 3).contains("1") && summary_text(1, 3).contains("3"),
            "controllers: the line at the top says which co-op controllers are active");
        check(board_lamp(1, false, false, false, "", "").light == Light::GREY &&
            board_lamp(1, true, false, false, "COM7", "").light == Light::RED &&
            board_lamp(1, true, true, false, "COM7", "").light == Light::ORANGE &&
            board_lamp(1, true, true, true, "COM7", "").light == Light::GREEN &&
            board_lamp(1, true, false, false, "COM7", "").text.contains("COM7"),
            "controllers: a board of its own is grey (none), red (not plugged in), orange (starting) or green");
        check(player_lamp(1, false, false, false).light == Light::GREY &&
            player_lamp(1, true, false, false).light == Light::ORANGE &&
            player_lamp(1, true, true, false).light == Light::ORANGE &&
            player_lamp(1, true, false, true).light == Light::GREEN &&
            player_lamp(1, true, false, true).text.contains("3"),
            "controllers: a player is grey (not invited), orange (waiting, joining) or green (connected)");
        check(local_pad_key("Xbox Controller", 2) == "Xbox Controller#2" &&
            pad_name("Xbox Controller#1") == "Xbox Controller" &&
            pad_name("Xbox Controller#2") == "Xbox Controller (2)" &&
            pad_name("Pad #5#3") == "Pad #5 (3)",
            "controllers: two gamepads of one name are told apart, and found again by name");
        check(is_switch2_pad(0x057e, 0x2069) && is_switch2_pad(0x057e, 0x2066) && is_switch2_pad(0x057e, 0x2067) &&
            is_switch2_pad(0x057e, 0x2073) && !is_switch2_pad(0x057e, 0x2009) && !is_switch2_pad(0x045e, 0x2069),
            "controllers: a controller of the Switch 2 is told apart from the Pro Controller of the first Switch");
        check(pad_lamp("Pro Controller", true).light == Light::GREEN &&
            pad_lamp("Pro Controller", false).light == Light::RED &&
            pad_lamp("Pro Controller", false).text.contains("Pro Controller"),
            "controllers: a gamepad of this computer is green when plugged in, red when not");
        const std::string before = local_pad(2);
        set_local_pad(2, "Test pad#1");
        const bool kept = local_pad(2) == "Test pad#1" && local_pad(1) != "Test pad#1";
        set_local_pad(2, before);
        check(kept && local_pad(2) == before, "controllers: each seat keeps its own gamepad");
    }

    //  The wire.
    {
        PadPacket in;
        in.sequence = 65535;
        in.buttons = BUTTON_A | BUTTON_ZR | BUTTON_HOME;
        in.dpad = DPAD_UP_LEFT;
        in.left_x = 127;
        in.left_y = -127;
        in.right_x = -5;
        in.right_y = 64;
        const std::vector<uint8_t> bytes = encode_pad(in);
        PadPacket out;
        check(bytes.size() == PAD_MESSAGE_SIZE && decode_pad(bytes.data(), bytes.size(), out) &&
            out.sequence == 65535 && out.buttons == in.buttons && out.dpad == DPAD_UP_LEFT &&
            out.left_x == 127 && out.left_y == -127 && out.right_x == -5 && out.right_y == 64,
            "player 2: a state of the pad comes through whole");
        std::vector<uint8_t> bad = bytes;
        bad[8] = 9;
        check(!decode_pad(bad.data(), bad.size(), out), "player 2: a d-pad that does not exist is left out");
        bad = bytes;
        bad[1] = 2;
        check(!decode_pad(bad.data(), bad.size(), out), "player 2: another version is left out");
        check(!decode_pad(bytes.data(), 15, out) && !decode_pad(nullptr, 16, out), "player 2: a short message is left out");
        check(is_newer(1, 0) && is_newer(0, 65535) && !is_newer(5, 5) && !is_newer(4, 5) && is_newer(100, 65000),
            "player 2: older states are left out, with the wrap");

        const ProControllerState no_home = pad_state(in, false);
        const ProControllerState with_home = pad_state(in, true);
        check((no_home.buttons & BUTTON_HOME) == 0 && (no_home.buttons & BUTTON_A) && (no_home.buttons & BUTTON_ZR) &&
            (with_home.buttons & BUTTON_HOME), "player 2: HOME only when the host allows it");
        PadPacket odd;
        odd.buttons = 0xffffffffu;
        check((pad_state(odd, true).buttons & ~allowed_buttons(true)) == 0 && (pad_state(odd, false).buttons & BUTTON_CAPTURE) == 0,
            "player 2: only the buttons of a Pro Controller");
        check(no_home.left_joystick.x == 1.0 && no_home.left_joystick.y == -1.0 && no_home.dpad == DPAD_UP_LEFT,
            "player 2: the sticks and the d-pad");
    }
    //  The code.
    {
        const std::string a = make_code();
        const std::string b = make_code();
        bool letters = a.size() == 11 && a[5] == '-';
        for (char ch : clean_code(a)){
            letters = letters && strchr(CODE_LETTERS, ch) != nullptr;
        }
        check(letters && a != b, "player 2: a code is 10 letters and digits that are not mistaken, new each time");
        check(same_code(a, clean_code(a)) && same_code(" " + a + " ", a) && !same_code(a, b) && !same_code("", "") &&
            !same_code(a, a.substr(0, 10)), "player 2: codes are compared without dashes and spaces");
        std::string lower_case = a;
        for (char& ch : lower_case){
            ch = (char)tolower((unsigned char)ch);
        }
        check(same_code(lower_case, a), "player 2: a code typed in lower case");

        Invite invite;
        check(invite.check(a, 0) == CodeCheck::NONE, "player 2: no invitation, no way in");
        invite.open(a, 1000);
        check(invite.check(a, 2000) == CodeCheck::OK, "player 2: the right code");
        for (int c = 1; c < Invite::MAX_WRONG; c++){
            if (invite.check(b, 3000) != CodeCheck::WRONG){
                check(false, "player 2: a wrong code");
            }
        }
        check(invite.check(b, 3000) == CodeCheck::WITHDRAWN && invite.check(a, 3000) == CodeCheck::WITHDRAWN,
            "player 2: ten wrong codes withdraw the invitation, also for the right code");
        invite.open(a, 1000);
        check(invite.check(a, 1000 + Invite::UNUSED_MS + 1) == CodeCheck::EXPIRED, "player 2: an unused invitation ends after 30 minutes");
        invite.open(a, 1000);
        invite.used();
        check(invite.check(a, 1000 + Invite::UNUSED_MS + 1) == CodeCheck::OK, "player 2: once joined, the same code joins again");
        invite.open(a, 1000, true);
        check(invite.check(a, 2000) == CodeCheck::OK, "a viewer's turn: the code joins");
        invite.used();
        check(invite.check(a, 3000) == CodeCheck::USED, "a viewer's turn: the code joins once only");
        invite.close();
        check(invite.check(a, 3000) == CodeCheck::NONE, "a viewer's turn: closed, no way in");
    }
    //  What goes out.
    {
        const std::string sdp =
            "v=0\r\n"
            "a=candidate:1 1 UDP 2122317823 192.168.1.20 50000 typ host\r\n"
            "a=candidate:2 1 UDP 2122317823 10.0.0.5 50001 typ host\r\n"
            "a=candidate:3 1 UDP 2122317823 fe80::1 50002 typ host\r\n"
            "a=candidate:4 1 UDP 1686052607 84.80.12.34 50003 typ srflx raddr 192.168.1.20 rport 50000\r\n"
            "a=candidate:5 1 UDP 2122317823 84.80.12.34 50004 typ host\r\n"
            "a=end-of-candidates\r\n";
        const std::string out = without_local_candidates(sdp);
        check(out.find("192.168.1.20 50000 typ host") == std::string::npos && out.find("10.0.0.5") == std::string::npos &&
            out.find("fe80::1") == std::string::npos && out.find("typ srflx") != std::string::npos &&
            out.find("84.80.12.34 50004 typ host") != std::string::npos && out.find("a=end-of-candidates\r\n") != std::string::npos &&
            out.rfind("v=0\r\n", 0) == 0,
            "player 2: the answer leaves out the addresses of the home network");
        check(is_private_address("172.20.1.1") && !is_private_address("172.32.1.1") && is_private_address("abc.local") &&
            is_private_address("100.64.0.1") && !is_private_address("8.8.8.8"), "player 2: which addresses are of the home network");
    }
    //  The server.
    {
        HttpRequest request;
        check(parse_request("GET / HTTP/1.1\r\nHost: x\r\n", request) == 0, "player 2: a request that is not whole waits");
        check(parse_request("GET /?a=1 HTTP/1.1\r\nHost: x.trycloudflare.com\r\n\r\n", request) == 1 && request.path == "/" &&
            request.headers["host"] == "x.trycloudflare.com", "player 2: a request is read");
        check(parse_request("POST /offer HTTP/1.1\r\nContent-Length: 999999\r\n\r\n", request) == -1,
            "player 2: a body over 32 KB is refused");
        check(parse_request("POST /offer HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n", request) == -1,
            "player 2: chunked bodies are refused");
        check(parse_request(std::string(9000, 'a'), request) == -1, "player 2: a head over 8 KB is refused");
        check(parse_request("POST /offer HTTP/1.1\r\nContent-Length: 4\r\n\r\nab", request) == 0 &&
            parse_request("POST /offer HTTP/1.1\r\nContent-Length: 4\r\n\r\nabcd", request) == 1 && request.body == "abcd",
            "player 2: the body is read to its length");

        HttpResponse response;
        HttpRequest get;
        get.method = "GET";
        get.path = "/";
        check(static_response(get, response) && response.status == 200 && response.body.find("p2.js") != std::string::npos,
            "player 2: the page");
        get.path = "/p2.js";
        check(static_response(get, response) && response.status == 200 && response.content_type.rfind("text/javascript", 0) == 0,
            "player 2: its script");
        for (const char* path : {"/settings", "/api/stop", "/../AIPlaysAll-Settings.json", "/card.jpg", "/v1/video", "/login"}){
            get.path = path;
            if (!static_response(get, response) || response.status != 404){
                check(false, QString("player 2: nothing else is served (%1)").arg(path));
            }
        }
        HttpRequest post;
        post.method = "POST";
        post.path = "/offer";
        check(!static_response(post, response), "player 2: the offer goes to the server");
        post.path = "/stop";
        check(static_response(post, response) && response.status == 405, "player 2: another POST is refused");
        post.method = "DELETE";
        check(static_response(post, response) && response.status == 405, "player 2: another method is refused");

        HttpRequest origin;
        origin.headers["host"] = "abc.trycloudflare.com";
        origin.headers["origin"] = "https://abc.trycloudflare.com";
        check(same_origin(origin), "player 2: the page's own POST");
        origin.headers["origin"] = "https://evil.example";
        check(!same_origin(origin), "player 2: a POST of another site is refused");
        origin.headers.erase("origin");
        check(!same_origin(origin), "player 2: a POST without Origin is refused");

        HttpResponse page;
        page.body = "x";
        const std::string bytes = http_bytes(page);
        check(bytes.find("Content-Security-Policy: default-src 'none'") != std::string::npos &&
            bytes.find("frame-ancestors 'none'") != std::string::npos && bytes.find("X-Frame-Options: DENY") != std::string::npos &&
            bytes.find("Cache-Control: no-store") != std::string::npos && bytes.find("Referrer-Policy: no-referrer") != std::string::npos,
            "player 2: the answers forbid framing, caching and other scripts");
        check(tunnel_url_in("INF |  https://some-words-here.trycloudflare.com  |") == "https://some-words-here.trycloudflare.com" &&
            tunnel_url_in("https://evil.com/x.trycloudflare.com").isEmpty(), "player 2: the address of the tunnel in its log");
    }
    //  A gamepad of this computer: its buttons become Switch presses with the
    //  table of the settings (Pokemon Automation #2097). The table as it comes
    //  gives what the fixed mapping gave before, and a changed row counts.
    {
        ProControllerFromGamepadTable table;
        const PadMapping mapping = pad_mapping(table);
        GamepadInputState pad;
        pad.press(GamepadButton::EAST);
        pad.press(GamepadButton::SOUTH);
        pad.press(GamepadButton::GUIDE);
        pad.press(GamepadButton::LEFT_TRIGGER);
        pad.press(GamepadButton::DPAD_UP);
        pad.press(GamepadButton::DPAD_LEFT);
        pad.left_stick.x = 0.5;
        pad.right_stick.y = -1;
        const ProControllerState state = pad_state(pad, mapping);
        check(state.buttons == (Button)(BUTTON_A | BUTTON_B | BUTTON_HOME | BUTTON_ZL) && state.dpad == DPAD_UP_LEFT &&
            state.left_joystick.x == 0.5 && state.left_joystick.y == 0 && state.right_joystick.y == -1,
            "co-op gamepad: buttons, Dpad and sticks as before the gamepad mapping");
        GamepadInputState none;
        check(pad_state(none, mapping).is_neutral(), "co-op gamepad: nothing held is neutral");

        table.run_on_all_rows([](ProControllerFromGamepadTableRow& row){
            if (row.gamepad_button == GamepadButton::EAST){
                row.gamepad_button.set(GamepadButton::RIGHT_PADDLE1);
            }
            return false;
        });
        const PadMapping changed = pad_mapping(table);
        GamepadInputState paddle;
        paddle.press(GamepadButton::RIGHT_PADDLE1);
        GamepadInputState east;
        east.press(GamepadButton::EAST);
        check(pad_state(paddle, changed).buttons == BUTTON_A && pad_state(east, changed).is_neutral(),
            "co-op gamepad: a button changed in the settings counts");
    }
    //  The board: a state goes to the target, nothing while a program runs,
    //  and everything is let go when nothing comes.
    {
        std::vector<ProControllerState> got;
        std::mutex got_lock;
        set_target([&](const ControllerInputState& state){
            std::lock_guard<std::mutex> lg(got_lock);
            if (state.type() == ControllerInputType::NintendoSwitch_State){
                got.push_back(static_cast<const SwitchInputState&>(state).controller_state);
            }
            return std::string();
        });
        applier().reset();
        PadPacket packet;
        packet.sequence = 10;
        packet.buttons = BUTTON_A;
        applier().packet(packet, 1000);
        packet.sequence = 9;
        packet.buttons = BUTTON_B;
        applier().packet(packet, 1001);
        applier().tick(1100);
        applier().tick(1600);
        applier().tick(1700);
        {
            std::lock_guard<std::mutex> lg(got_lock);
            check(got.size() == 2 && got[0].buttons == BUTTON_A && got[1].is_neutral(),
                "player 2: a press reaches the board, an older one not, and it is let go after 300 ms of silence");
            got.clear();
        }
        set_busy(true);
        packet.sequence = 11;
        packet.buttons = BUTTON_X;
        applier().packet(packet, 2000);
        packet.sequence = 12;
        packet.buttons = 0;
        applier().packet(packet, 2050);
        packet.sequence = 13;
        packet.buttons = BUTTON_X;
        applier().packet(packet, 2100);
        applier().tick(2500);
        set_busy(false);
        {
            std::lock_guard<std::mutex> lg(got_lock);
            check(got.empty(), "player 2: nothing reaches the board while a program runs, letting go of a button neither");
            got.clear();
        }
        packet.sequence = 14;
        applier().packet(packet, 3000);
        set_busy(true);
        packet.sequence = 15;
        packet.buttons = 0;
        applier().packet(packet, 3050);
        set_busy(false);
        {
            std::lock_guard<std::mutex> lg(got_lock);
            check(got.size() == 2 && got[0].buttons == BUTTON_X && got[1].is_neutral(),
                "player 2: what is held when a program starts is let go once, at its start");
            got.clear();
        }
        {
            const bool pressed = press_order_buttons(0);
            std::lock_guard<std::mutex> lg(got_lock);
            check(pressed && got.size() == 1 && got[0].buttons == (Button)(BUTTON_L | BUTTON_R),
                "the order on the Switch: the board presses L and R together");
            got.clear();
        }
        applier().reset();
        clear_target();
        check(!press_order_buttons(2), "the order on the Switch: without a board, L and R are not pressed");
    }
    //  The board makes itself player 2: a press of the user is seen in the
    //  picture, the screen's own small movements are not; only the swap
    //  presses on player 2's board meanwhile.
    {
        QImage calm(64, 36, QImage::Format_Grayscale8);
        calm.fill(40);
        QImage moved = calm.copy();
        for (int y = 30; y < 36; y++){
            for (int x = 0; x < 64; x++){
                moved.setPixel(x, y, qRgb(46, 46, 46));
            }
        }
        QImage pressed = calm.copy();
        for (int y = 6; y < 30; y++){
            for (int x = 2; x < 30; x++){
                pressed.setPixel(x, y, qRgb(220, 220, 220));
            }
        }
        const double noise = picture_change(calm, moved);
        check(!pressed_by_picture(noise, noise) && pressed_by_picture(picture_change(calm, pressed), noise),
            "player 2 swap: a press shows in the picture, the screen's own movement does not");
        check(!swap_text(SwapStage::YOUR_TURN, 30).isEmpty() && swap_text(SwapStage::NONE, 0).isEmpty(),
            "player 2 swap: each step says what happens");
        std::atomic<int> reached{0};
        set_target([&](const ControllerInputState&){ reached++; return std::string(); });
        g_swapping.store(true);
        ProControllerState a;
        a.buttons = BUTTON_A;
        const bool friend_pressed = send_to_board(0, a);
        t_swap_sender = true;
        const bool swap_pressed = send_to_board(0, a);
        t_swap_sender = false;
        g_swapping.store(false);
        clear_target();
        check(!friend_pressed && swap_pressed && reached.load() == 1,
            "player 2 swap: meanwhile only the swap presses on player 2's board");
    }
    //  The pictures for the players: those of the card go out one by one, the
    //  first as a key frame (as JPEG on a computer without an H.264 encoder).
    {
        std::atomic<int> mode{2};
        std::mutex sent_lock;
        int pictures = 0;
        bool key_first = false;
        bool jpeg = false;
        VideoSender::Sink sink;
        sink.mode = [&]{ return mode.load(); };
        sink.h264_room = []{ return true; };
        sink.take_key = []{ return false; };
        sink.refuse_h264 = [&]{ mode.store(1); };
        sink.send_h264 = [&](const std::vector<QByteArray>& messages, bool key){
            std::lock_guard<std::mutex> lg(sent_lock);
            key_first = pictures == 0 ? key && !messages.empty() : key_first;
            pictures++;
            return true;
        };
        sink.send_jpeg = [&](const QByteArray& picture){
            std::lock_guard<std::mutex> lg(sent_lock);
            jpeg = picture.startsWith("\xff\xd8");
            pictures++;
            return true;
        };
        QVideoFrameFormat format(QSize(1920, 1080), QVideoFrameFormat::Format_NV12);
        format.setColorSpace(QVideoFrameFormat::ColorSpace_BT709);
        QVideoFrame frame(format);
        const bool made = frame.map(QVideoFrame::WriteOnly);
        if (made){
            memset(frame.bits(0), 90, (size_t)frame.bytesPerLine(0) * 1080);
            memset(frame.bits(1), 128, (size_t)frame.bytesPerLine(1) * 540);
            frame.unmap();
        }
        VideoSender sender;
        sender.start(sink);
        const auto enough = [&]{
            std::lock_guard<std::mutex> lg(sent_lock);
            return pictures >= 5;
        };
        for (int c = 0; made && c < 1000 && !enough(); c++){
            sender.offer(frame);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        const std::string how = sender.how();
        sender.stop();
        check(pictures >= 5 && (key_first || jpeg), "player 2: the pictures of the card are sent, the first as a key frame (" + QString::fromStdString(how) + ")");
    }
    //  (By hand: AIPLAYSALL_SWAP_TEST=1 runs the whole swap on a board that
    //  only writes down what it gets, without a picture: about 25 s.)
    if (qEnvironmentVariableIsSet("AIPLAYSALL_SWAP_TEST")){
        std::mutex got_lock;
        std::vector<std::string> presses;
        set_target([&](const ControllerInputState& input){
            const ProControllerState& state = static_cast<const SwitchInputState&>(input).controller_state;
            std::lock_guard<std::mutex> lg(got_lock);
            if (!state.is_neutral()){
                std::string line = state.buttons == BUTTON_HOME ? "HOME" : state.buttons == BUTTON_A ? "A"
                    : state.buttons == (Button)(BUTTON_L | BUTTON_R) ? "L+R"
                    : state.dpad == DPAD_DOWN ? "down" : state.dpad == DPAD_RIGHT ? "right" : state.dpad == DPAD_LEFT ? "left" : "?";
                if (presses.empty() || presses.back() != line || line == "right" || line == "down" || line == "left" || line == "A" || line == "HOME"){
                    presses.push_back(line);
                }
            }
            return std::string();
        });
        start_board_swap();
        while (g_swapping.load()){
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        clear_target();
        std::string all;
        for (const std::string& press : presses){
            all += press + " ";
        }
        log_text += "  swap presses: " + QString::fromStdString(all) + "\n";
        check((SwapStage)g_swap_stage.load() == SwapStage::DONE, "player 2 swap: the whole way, without a picture");
    }
    //  Players 3 and 4: each seat reaches its own board only, and a program
    //  that runs on player 2's board does not stop them.
    {
        std::atomic<int> board2{0};
        std::atomic<int> board3{0};
        set_target([&](const ControllerInputState&){ board2++; return std::string(); });
        set_seat_target(1, [&](const ControllerInputState&){ board3++; return std::string(); });
        set_busy(true);
        PadPacket packet;
        packet.sequence = 1;
        packet.buttons = BUTTON_Y;
        applier(1).packet(packet, 5000);
        check(board3.load() == 1 && board2.load() == 0,
            "player 3: a press reaches player 3's board only, also while a program runs on player 2's");
        set_busy(false);
        applier(1).reset();
        set_seat_target(1, nullptr);
        clear_target();
        applier(2).packet(packet, 6000);
        check(g_boards[2].refused.load() >= 1, "player 4: without a board, a press is refused");
        applier(2).reset();
    }
#ifdef AIPLAYSALL_DATACHANNEL
    //  A whole connection on this computer: a second peer as the browser.
    {
        std::atomic<int> presses{0};
        set_target([&](const ControllerInputState& state){
            if (static_cast<const SwitchInputState&>(state).controller_state.buttons & BUTTON_A){
                presses++;
            }
            return std::string();
        });
        applier().reset();
        auto host = std::make_shared<Peer>(0);
        rtc::Configuration config;
        auto browser = std::make_shared<rtc::PeerConnection>(config);
        rtc::DataChannelInit init;
        init.reliability.unordered = true;
        init.reliability.maxRetransmits = 0;
        auto pad = browser->createDataChannel("pad", init);
        auto video = browser->createDataChannel("video", init);
        auto h264 = browser->createDataChannel("h264", rtc::DataChannelInit());
        auto sound = browser->createDataChannel("audio", init);
        std::mutex lock;
        std::condition_variable cv;
        std::string offer;
        std::string answer;
        std::string answer_error;
        bool answered = false;
        std::atomic<int> pongs{0};
        std::atomic<int> pictures{0};
        std::atomic<int> h264_parts{0};
        std::atomic<size_t> h264_bytes{0};
        std::atomic<int> sound_pieces{0};
        browser->onGatheringStateChange([&](rtc::PeerConnection::GatheringState state){
            if (state == rtc::PeerConnection::GatheringState::Complete){
                std::lock_guard<std::mutex> lg(lock);
                offer = std::string(*browser->localDescription());
                cv.notify_all();
            }
        });
        pad->onMessage([&](rtc::message_variant message){
            const rtc::binary* bytes = std::get_if<rtc::binary>(&message);
            if (bytes != nullptr && bytes->size() == 9 && (uint8_t)(*bytes)[0] == PAD_PONG){
                pongs++;
            }
        });
        video->onMessage([&](rtc::message_variant message){
            if (std::get_if<rtc::binary>(&message) != nullptr){
                pictures++;
            }
        });
        sound->onMessage([&](rtc::message_variant message){
            const rtc::binary* bytes = std::get_if<rtc::binary>(&message);
            if (bytes != nullptr && bytes->size() > SOUND_HEADER && (uint8_t)(*bytes)[0] == 'A'){
                sound_pieces++;
            }
        });
        h264->onMessage([&](rtc::message_variant message){
            if (const rtc::binary* bytes = std::get_if<rtc::binary>(&message)){
                h264_parts++;
                h264_bytes += bytes->size();
            }
        });
        browser->setLocalDescription();
        {
            std::unique_lock<std::mutex> lg(lock);
            cv.wait_for(lg, std::chrono::seconds(5), [&]{ return !offer.empty(); });
            //  Not all candidates yet: the offer as it is now, like a browser after a while.
            if (offer.empty()){
                if (std::optional<rtc::Description> local = browser->localDescription()){
                    offer = std::string(*local);
                }
            }
        }
        host->start(offer, true, [&](const std::string& a, const std::string& e){
            std::lock_guard<std::mutex> lg(lock);
            answer = a;
            answer_error = e;
            answered = true;
            cv.notify_all();
        });
        {
            //  As the server does: not all candidates in 3 s (STUN can be slow or
            //  blocked), then the answer with those that came.
            std::unique_lock<std::mutex> lg(lock);
            if (!cv.wait_for(lg, std::chrono::seconds(3), [&]{ return answered; })){
                lg.unlock();
                host->answer_now();
                lg.lock();
                cv.wait_for(lg, std::chrono::seconds(5), [&]{ return answered; });
            }
        }
        check(answered && answer_error.empty() && answer.find("a=fingerprint:") != std::string::npos,
            "player 2: the host answers an offer, with the fingerprint of its encryption");
        if (!answered || !answer_error.empty() || answer.find("a=fingerprint:") == std::string::npos){
            log_text += QString("    offer: %1 bytes, answered: %2, error: %3, answer: %4 bytes\n")
                .arg(offer.size()).arg(answered ? "yes" : "no")
                .arg(QString::fromStdString(answer_error.empty() ? std::string("none") : answer_error))
                .arg(answer.size());
        }
        if (answered && answer_error.empty()){
            browser->setRemoteDescription(rtc::Description(answer, rtc::Description::Type::Answer));
            for (int c = 0; c < 100 && !(pad->isOpen() && host->video_open()); c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            check(pad->isOpen() && host->connected(), "player 2: the two computers are connected");
            PadPacket packet;
            packet.sequence = 1;
            packet.buttons = BUTTON_A;
            const std::vector<uint8_t> bytes = encode_pad(packet);
            pad->send(reinterpret_cast<const std::byte*>(bytes.data()), bytes.size());
            rtc::binary ping(9, std::byte{0});
            ping[0] = (std::byte)PAD_PING;
            pad->send(ping);
            QByteArray jpeg(40000, 'j');
            host->send_video(jpeg);
            for (int c = 0; c < 100 && (presses.load() == 0 || pongs.load() == 0 || pictures.load() == 0); c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(presses.load() >= 1, "player 2: a press over the connection reaches the board");
            check(pongs.load() >= 1, "player 2: a ping comes back (the page shows the delay)");
            //  The page tells the delay it measured (300 ms): the run health has it.
            rtc::binary told{(std::byte)PAD_DELAY, (std::byte)0x2C, (std::byte)0x01};
            pad->send(told);
            CoopDelay delays[SEATS];
            for (int c = 0; c < 50; c++){
                coop_delays(delays);
                if (delays[0].ms == 300){
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(delays[0].kind == CoopDelay::Kind::INTERNET && delays[0].ms == 300 &&
                delays[1].kind == CoopDelay::Kind::NONE,
                "player 2: the delay the page measured goes to the run health");
            check(pictures.load() >= 1, "player 2: a picture of 40 KB goes over the connection");

            //  H.264: the browser's channel is taken, a key frame is asked
            //  for at the start, and a picture of 100 KB arrives in its parts.
            for (int c = 0; c < 100 && host->video_mode() != 2; c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(host->video_mode() == 2, "player 2: a browser with WebCodecs gets the picture as H.264");
            check(host->take_key() && !host->take_key(), "player 2: the first H.264 picture is a key frame, once");
            const std::vector<QByteArray> parts = h264_messages(QByteArray(100 * 1024, 'h'), true, 0, 5);
            check(host->h264_room() && host->send_h264(parts, true), "player 2: an H.264 picture is sent");
            size_t expected = 0;
            for (const QByteArray& part : parts){
                expected += (size_t)part.size();
            }
            for (int c = 0; c < 100 && h264_bytes.load() < expected; c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(h264_parts.load() == (int)parts.size() && h264_bytes.load() == expected,
                QString("player 2: the H.264 picture of 100 KB arrives whole, in %1 parts").arg(parts.size()));
            const uint8_t ask_jpeg = PAD_JPEG;
            pad->send(reinterpret_cast<const std::byte*>(&ask_jpeg), 1);
            for (int c = 0; c < 100 && host->video_mode() != 1; c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(host->video_mode() == 1, "player 2: a browser that cannot show the H.264 gets JPEG after it asks");

            //  The sound: pieces of 20 ms arrive; a browser without Opus
            //  asks for PCM.
            check(host->audio_open() && !host->wants_pcm(), "player 2: the sound channel is open, Opus by default");
            SoundEncoder encoder;
            encoder.open(false);
            std::vector<float> samples(SOUND_PIECE * 2 * 5, 0.25f);
            host->send_audio(encoder.push(samples.data(), SOUND_PIECE * 5));
            for (int c = 0; c < 100 && sound_pieces.load() < 5; c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(sound_pieces.load() == 5, QString("player 2: 100 ms of sound arrive in 5 pieces (%1)").arg(sound_pieces.load()));
            const uint8_t ask_pcm = PAD_PCM;
            pad->send(reinterpret_cast<const std::byte*>(&ask_pcm), 1);
            for (int c = 0; c < 100 && !host->wants_pcm(); c++){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(host->wants_pcm(), "player 2: a browser without Opus gets the sound as PCM after it asks");
        }
        host->close();
        browser->close();
        applier().reset();
        clear_target();
    }
#else
    log_text += "  (not in this build: libdatachannel; the connection was not tried)\n";
#endif
    return failed;
}


}
}
}
