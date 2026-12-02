/*  AIPlaysAll Twitch: the overlay for OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <filesystem>
#include <fstream>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/HttpServer/HttpServer.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_TwitchOverlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{


//  The card. It asks for /status twice a second and counts the timer down
//  by itself in between. Text from the chat goes in with textContent only.
const std::string& overlay_page(){
    static const std::string PAGE = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>AIPlaysAll: Twitch overlay</title>
<style>
html,body{margin:0;background:transparent;font-family:"Segoe UI",system-ui,sans-serif;color:#fff}
#card{position:fixed;left:24px;bottom:24px;min-width:340px;max-width:560px;padding:14px 18px;border-radius:14px;
background:rgba(20,16,32,.82);box-shadow:0 6px 24px rgba(0,0,0,.35);border-left:6px solid #9146ff}
#card.voting{border-left-color:#f5b400}#card.detour{border-left-color:#00c27a}#card.returning{border-left-color:#5aa9ff}
#top{display:flex;align-items:center;gap:10px}
#phase{font-size:13px;font-weight:700;letter-spacing:.06em;text-transform:uppercase;padding:3px 9px;border-radius:999px;background:#9146ff}
.voting #phase{background:#f5b400;color:#201a00}.detour #phase{background:#00c27a;color:#002515}.returning #phase{background:#5aa9ff;color:#001a33}
#timer{margin-left:auto;font-size:30px;font-weight:800;font-variant-numeric:tabular-nums}
#title{font-size:20px;font-weight:600;margin-top:8px;overflow-wrap:anywhere}
#by{font-size:14px;opacity:.75;margin-top:2px}
#choices{list-style:none;margin:10px 0 0;padding:0}
#choices li{position:relative;margin:5px 0;padding:5px 10px;border-radius:8px;background:rgba(255,255,255,.08);overflow:hidden}
#choices li .bar{position:absolute;left:0;top:0;bottom:0;background:rgba(245,180,0,.35)}
#choices li span{position:relative}
#hint,#note{font-size:14px;opacity:.85;margin-top:8px}
#thought{font-size:16px;font-style:italic;margin-top:8px;padding:6px 10px;border-radius:8px;background:rgba(255,255,255,.08);overflow-wrap:anywhere}
#thought:empty{display:none}
#bets{font-size:15px;font-weight:600;margin-top:8px;padding:5px 10px;border-radius:8px;background:rgba(255,210,63,.18)}
#bets:empty{display:none}
#alarm{display:none;margin:-14px -18px 10px;padding:10px 18px;border-radius:14px 14px 0 0;font-size:20px;font-weight:800;
background:linear-gradient(90deg,#ff3d7f,#ffd23f,#3dd6ff);color:#1a1020;animation:flash .5s steps(2) infinite}
#alarm.on{display:block}#alarm small{display:block;font-size:15px;font-weight:600}
@keyframes flash{50%{filter:brightness(1.6) saturate(1.4)}}
.hidden{display:none}
</style></head><body>
<div id="card"><div id="alarm"><span id="alarmtext"></span><small id="alarmvotes"></small></div><div id="top"><span id="phase">Auto play</span><span id="timer"></span></div>
<div id="title"></div><div id="by"></div><div id="thought"></div><div id="bets"></div><ul id="choices"></ul><div id="note"></div><div id="hint"></div></div>
<script>
var state=null,got=0;
function el(id){return document.getElementById(id);}
function clock(ms){var s=Math.max(0,Math.ceil(ms/1000));var r=s%60;return Math.floor(s/60)+(r<10?":0":":")+r;}
function show(){
  if(!state){return;}
  var left=state.remaining_ms-(Date.now()-got), card=el("card"), p=state.phase;
  card.className=p==="voting"?"voting":(p==="deviation"?"detour":(p==="returning"?"returning":""));
  var names={auto_play:"Auto play",cooldown:"Auto play",voting:"Chat votes",deviation:"Chat detour",returning:"Back to the path"};
  el("phase").textContent=state.rescue&&(p==="voting"||p==="deviation")?"\uD83C\uDD98 Rescue mission":(names[p]||"Auto play");
  el("timer").textContent=(p==="voting"||p==="deviation")?clock(left):"";
  el("title").textContent=(p==="deviation"||p==="returning")?state.deviation:state.game;
  el("by").textContent=(p==="deviation"||p==="returning")&&state.deviation_by?"by "+state.deviation_by:"";
  el("thought").textContent=p==="deviation"&&state.thought?"\uD83D\uDCAD "+state.thought:"";
  el("bets").textContent=p==="deviation"&&state.bets?"\uD83C\uDFB2 Will Claude make it in time? !bet yes 10 or !bet no 10   (yes "+
    state.bets_yes+" \u00B7 no "+state.bets_no+" coins)":"";
  var al=el("alarm");al.className=state.alarm?"on":"";
  if(state.alarm){
    el("alarmtext").textContent="\u2728 SHINY ALARM: "+state.alarm_what+"!  "+clock(state.alarm_ms-(Date.now()-got));
    el("alarmvotes").textContent="!go "+state.alarm_go+"   !ignore "+state.alarm_ignore;
  }
  var list=el("choices");list.textContent="";
  if(p==="voting"){
    var most=1;state.choices.forEach(function(c){most=Math.max(most,c.votes);});
    state.choices.forEach(function(c,i){
      var li=document.createElement("li"),bar=document.createElement("div"),t=document.createElement("span");
      bar.className="bar";bar.style.width=(100*c.votes/most)+"%";
      t.textContent="!"+(i+1)+"  "+c.idea+(c.minutes>0?"  \u00B7 "+c.minutes+" min":"")+"  ("+c.votes+")";
      li.appendChild(bar);li.appendChild(t);list.appendChild(li);
    });
  }
  el("note").textContent=p==="returning"||p==="cooldown"?state.note:"";
  el("hint").textContent=p==="auto_play"?"Spotted something special? Type !detour <idea>":
    (p==="cooldown"?"Next detour in "+clock(state.cooldown_ms-(Date.now()-got)):(p==="voting"?(state.rescue?"The auto play is stuck at "+state.rescue_what+". Give Claude a tip: !tip <idea>":"Vote with !1 !2 !3"):""));
}
function poll(){
  fetch("/status",{cache:"no-store"}).then(function(r){return r.json();}).then(function(s){state=s;got=Date.now();show();})
  .catch(function(){});
}
poll();setInterval(poll,500);setInterval(show,200);
</script></body></html>
)HTML";
    return PAGE;
}

//  What the chat can do: only what works. (Dennis's full text, with what
//  is still to come, is in the project's files; a line comes in here with
//  its feature.)
const std::string& info_page(){
    static const std::string PAGE = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>AIPlaysAll: how the chat plays along</title>
<style>
html,body{margin:0;background:transparent;font-family:"Segoe UI",system-ui,sans-serif;color:#fff}
#card{margin:24px;max-width:620px;padding:16px 20px;border-radius:14px;background:rgba(20,16,32,.82);border-left:6px solid #9146ff}
p{font-size:18px;line-height:1.4;margin:8px 0}code{background:rgba(255,255,255,.12);padding:1px 6px;border-radius:5px}
.hidden{display:none}
</style></head><body><div id="card">
<p>&#x1F3AE; <b>You're in control!</b> This stream plays itself, but you can take over. Spot something special? Type <code>!detour &lt;idea&gt;</code>, for example <code>!detour catch that shiny</code>.</p>
<p>&#x1F5F3; Chat votes, and Claude (AI) plays the winning idea live for up to <b>10 minutes</b> before the game carries on.</p>
<p>&#x2728; <b>Shiny alarm:</b> when something special shows up, you get 30 seconds to vote <code>!go</code> (go for it) or <code>!ignore</code>.</p>
<p>&#x1F4AD; Follow along with Claude's thoughts on screen, and check the <b>Hall of Fame</b> for the best (and worst) detours ever.</p>
<p>&#x1F381; Mods can open a <b>mystery box</b> (<code>!mystery</code>).</p>
<p>&#x1F198; <b>Rescue mission:</b> when the auto play gets stuck, give Claude a tip with <code>!tip &lt;idea&gt;</code> and vote. Claude gets 10 minutes to get past it.</p>
<p id="coins" class="hidden">&#x1FA99; <b>Chaos coins:</b> earn them by watching (<code>!coins</code>). A detour costs coins a minute: <code>!detour 3 &lt;idea&gt;</code> asks for 3 minutes. When a detour starts, bet whether Claude makes it in time: <code>!bet yes 10</code> or <code>!bet no 10</code>. Chaos coins are free and worth nothing: they cannot be bought, sold or paid out.</p>
<p>&#x23F3; Cooldowns apply, mods can veto, and links or inappropriate ideas are ignored. Type <code>!help</code> for this message, <code>!privacy</code> for what the stream keeps of you, and <code>!forgetme</code> to remove your coins and your name.</p>
</div><script>
function look(){
  fetch("/status",{cache:"no-store"}).then(function(r){return r.json();})
  .then(function(s){document.getElementById("coins").className=s.coins?"":"hidden";}).catch(function(){});
}
look();setInterval(look,10000);
</script></body></html>
)HTML";
    return PAGE;
}

//  The hall of fame: the best and the worst detours ever, asked for every
//  ten seconds.
const std::string& hall_page(){
    static const std::string PAGE = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>AIPlaysAll: Hall of Fame</title>
<style>
html,body{margin:0;background:transparent;font-family:"Segoe UI",system-ui,sans-serif;color:#fff}
#card{margin:24px;max-width:620px;padding:14px 20px;border-radius:14px;background:rgba(20,16,32,.82);border-left:6px solid #f5b400}
h1{font-size:22px;margin:4px 0 6px}h2{font-size:16px;margin:12px 0 4px;opacity:.85;text-transform:uppercase;letter-spacing:.05em}
ol{margin:0;padding-left:24px}li{font-size:17px;margin:3px 0;overflow-wrap:anywhere}li small{opacity:.7}
#none{opacity:.8}
</style></head><body><div id="card"><h1>&#x1F3C6; Hall of Fame</h1>
<div id="none">No detours yet. Type !detour &lt;idea&gt;!</div>
<h2 id="hb">Best detours</h2><ol id="best"></ol><h2 id="hw">Worst detours</h2><ol id="worst"></ol></div>
<script>
function el(id){return document.getElementById(id);}
function clock(ms){var s=Math.max(0,Math.round(ms/1000));var r=s%60;return Math.floor(s/60)+(r<10?":0":":")+r;}
function fill(id,list,best){
  var ol=el(id);ol.textContent="";
  list.forEach(function(d){
    var li=document.createElement("li"),t=document.createElement("span"),s=document.createElement("small");
    t.textContent=d.idea+" ";
    s.textContent="by "+d.by+", "+(best?"done in "+clock(d.used_ms):(d.timed_out?"time ran out":(d.stopped?"vetoed by a mod":"not done")))+
      ", "+d.votes+(d.votes===1?" vote":" votes");
    li.appendChild(t);li.appendChild(s);ol.appendChild(li);
  });
  return list.length>0;
}
function poll(){
  fetch("/hall.json",{cache:"no-store"}).then(function(r){return r.json();}).then(function(h){
    var b=fill("best",h.best,true),w=fill("worst",h.worst,false);
    el("hb").style.display=b?"":"none";el("hw").style.display=w?"":"none";el("none").style.display=(b||w)?"none":"";
  }).catch(function(){});
}
poll();setInterval(poll,10000);
</script></body></html>
)HTML";
    return PAGE;
}

bool overlay_response(
    const std::string& path, const StreamStatus& status, const std::function<std::string()>& hall,
    std::string& content_type, std::string& body
){
    if (path == "/hall"){
        content_type = "text/html; charset=utf-8";
        body = hall_page();
        return true;
    }
    if (path == "/hall.json"){
        content_type = "application/json; charset=utf-8";
        body = hall ? hall() : std::string("{\"detours\":0,\"best\":[],\"worst\":[]}");
        return true;
    }
    if (path == "/" || path == "/overlay"){
        content_type = "text/html; charset=utf-8";
        body = overlay_page();
        return true;
    }
    if (path == "/info"){
        content_type = "text/html; charset=utf-8";
        body = info_page();
        return true;
    }
    if (path == "/status"){
        content_type = "application/json; charset=utf-8";
        body = status_json(status);
        return true;
    }
    if (path == "/status.txt"){
        content_type = "text/plain; charset=utf-8";
        body = status_text(status);
        return true;
    }
    return false;
}



OverlayServer::OverlayServer(
    Logger& logger, uint16_t port,
    std::function<StreamStatus()> status, std::function<std::string()> hall
)
    : m_logger(logger)
    , m_status(std::move(status))
    , m_hall(std::move(hall))
    , m_server(std::make_unique<HttpServer>(GlobalThreadPools::unlimited_normal()))
{
    try{
        m_server->start(
            "127.0.0.1", port,
            [this](const HttpServer::Request& request, HttpServer::Response& response, HttpServer::HandlerContext&){
                //  OBS and a browser may both look: one request a connection,
                //  so that neither holds the server.
                response.connection_close = true;
                response.headers.emplace_back("Cache-Control", "no-store");
                std::string type;
                std::string body;
                if (request.method != "GET" || !overlay_response(request.path, m_status(), m_hall, type, body)){
                    response.status = 404;
                    response.headers.emplace_back("Content-Type", "text/plain; charset=utf-8");
                    response.body = "Not here. The overlay is at /overlay, what the chat can do at /info.";
                    return;
                }
                response.headers.emplace_back("Content-Type", type);
                response.body = std::move(body);
            }
        );
        m_logger.log(
            "Twitch: the overlay for OBS is at http://127.0.0.1:" + std::to_string(port) + "/overlay "
            "(add it as a Browser source), what the chat can do at /info, the hall of fame at /hall.",
            COLOR_BLUE
        );
    }catch (const std::exception& e){
        m_logger.log(std::string("Twitch: the overlay could not be served: ") + e.what(), COLOR_RED);
    }catch (...){
        m_logger.log("Twitch: the overlay could not be served (is the port in use?).", COLOR_RED);
    }
}

OverlayServer::~OverlayServer(){
    try{
        m_server->stop();
    }catch (...){}
}



StatusFile::StatusFile(std::string path)
    : m_path(std::move(path))
{}

void StatusFile::write(const StreamStatus& status){
    StreamStatus shown = status;
    //  Whole seconds: the file changes once a second, not at every look.
    shown.remaining_ms = (shown.remaining_ms + 999) / 1000 * 1000;
    shown.cooldown_ms = (shown.cooldown_ms + 999) / 1000 * 1000;
    const std::string text = status_text(shown);
    if (text == m_last){
        return;
    }
    m_last = text;
    std::ofstream file(std::filesystem::path((const char8_t*)m_path.c_str()), std::ios::binary | std::ios::trunc);
    file << text;
}



}
}
}
