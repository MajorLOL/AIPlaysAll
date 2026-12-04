/*  AIPlaysAll Twitch: the overlay for OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <filesystem>
#include <fstream>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/HttpServer/HttpServer.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_TwitchOverlay.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Twitch{


//  The card. It asks for /status twice a second and counts the timer down
//  by itself in between. Text from the chat goes in with textContent only.
//  At its top: where a story program is (/progress.json, from
//  AIPlaysAll_StoryProgress.h), also without the chat (no /status then:
//  only that part shows). At /progress only that part, for a source of its
//  own.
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
#story{padding-bottom:2px}
#chat:not(.hidden){margin-top:0}#story:not(.hidden)+#chat:not(.hidden){margin-top:10px;padding-top:10px;border-top:1px solid rgba(255,255,255,.15)}
#storytop{display:flex;align-items:center;gap:8px;font-size:13px;font-weight:700;letter-spacing:.05em;text-transform:uppercase;opacity:.9}
#chapter{padding:2px 8px;border-radius:999px;background:#2f6fd6}
#partnum{opacity:.75}
#badges{margin-left:auto;display:flex;align-items:center;gap:4px}
#badges i{display:inline-block;width:12px;height:12px;border-radius:50%;border:2px solid rgba(255,255,255,.45);box-sizing:border-box}
#badges i.had{background:#ffd23f;border-color:#ffd23f;box-shadow:0 0 6px rgba(255,210,63,.7)}
#badgecount{font-variant-numeric:tabular-nums;margin-left:2px}
#storygame{font-size:13px;opacity:.75;margin-top:6px}
#part{font-size:18px;font-weight:600;margin-top:4px;overflow-wrap:anywhere}
#doing,#saved{font-size:14px;opacity:.85;margin-top:3px;overflow-wrap:anywhere}
#storynote{font-size:14px;font-weight:600;margin-top:5px;padding:3px 9px;border-radius:8px;background:rgba(255,120,60,.25)}
#storynote:empty{display:none}
#story.compact #doing,#story.compact #saved,#story.compact #storynote{display:none}
.hidden{display:none}
</style></head><body>
<div id="card" class="hidden"><div id="alarm"><span id="alarmtext"></span><small id="alarmvotes"></small></div>
<div id="story" class="hidden"><div id="storytop"><span id="chapter"></span><span id="partnum"></span><span id="badges"></span></div>
<div id="storygame"></div><div id="part"></div><div id="doing"></div><div id="saved"></div><div id="storynote"></div></div>
<div id="chat" class="hidden"><div id="top"><span id="phase">Auto play</span><span id="timer"></span></div>
<div id="title"></div><div id="by"></div><div id="thought"></div><div id="bets"></div><ul id="choices"></ul><div id="note"></div><div id="hint"></div></div></div>
<script>
var state=null,got=0,story=null,sgot=0,only=location.pathname==="/progress";
function el(id){return document.getElementById(id);}
function clock(ms){var s=Math.max(0,Math.ceil(ms/1000));var r=s%60;return Math.floor(s/60)+(r<10?":0":":")+r;}
function ago(ms){var m=Math.floor(ms/60000);return m<1?"just now":(m<60?m+" min ago":Math.floor(m/60)+" h "+(m%60)+" min ago");}
function showStory(){
  //  While the chat votes or plays a detour: only the part (the card stays
  //  inside the 300 pixels of the source "AIPlaysAll overlay").
  var busy=state&&(state.phase==="voting"||state.phase==="deviation"||state.phase==="returning"||state.alarm);
  var on=!!(story&&story.running);el("story").className=on?(busy?"compact":""):"hidden";
  if(!on){return;}
  el("chapter").textContent=story.chapter>0?"Chapter "+story.chapter:"Story";
  el("partnum").textContent=story.part_count>0?"Part "+story.part_number+"/"+story.part_count:"";
  var b=el("badges");b.textContent="";
  if(story.badges.length>0){
    var had=0;
    story.badges.forEach(function(x){var i=document.createElement("i");i.className=x.had?"had":"";i.title=x.name+" Badge";b.appendChild(i);if(x.had){had++;}});
    var n=document.createElement("span");n.id="badgecount";n.textContent=had+"/"+story.badges.length;b.appendChild(n);
  }
  el("storygame").textContent=state?"":story.game;
  el("part").textContent=story.part;
  el("doing").textContent=story.step_count>0?"Step "+story.step+" of "+story.step_count+(story.doing?" \u00B7 "+story.doing:""):"";
  el("saved").textContent=story.saved_ago_ms>=0?"\uD83D\uDCBE Last save: "+story.saved_at+", "+ago(story.saved_ago_ms+(Date.now()-sgot)):"\uD83D\uDCBE Not saved yet in this run";
  el("storynote").textContent=story.note;
}
function show(){
  showStory();
  el("chat").className=state?"":"hidden";
  el("card").className=(state||(story&&story.running))?"":"hidden";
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
  if(only){return;}
  fetch("/status",{cache:"no-store"}).then(function(r){if(!r.ok){throw 0;}return r.json();}).then(function(s){state=s;got=Date.now();show();})
  .catch(function(){state=null;show();});
}
function pollStory(){
  fetch("/progress.json",{cache:"no-store"}).then(function(r){if(!r.ok){throw 0;}return r.json();}).then(function(s){story=s;sgot=Date.now();show();})
  .catch(function(){story=null;show();});
}
poll();pollStory();setInterval(poll,500);setInterval(pollStory,1000);setInterval(show,200);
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

bool progress_response(const std::string& path, std::string& content_type, std::string& body){
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    if (path == "/progress"){
        content_type = "text/html; charset=utf-8";
        body = overlay_page();
        return true;
    }
    if (path == "/progress.json"){
        content_type = "application/json; charset=utf-8";
        body = story_progress_json(story_progress(), now);
        return true;
    }
    if (path == "/progress.txt"){
        content_type = "text/plain; charset=utf-8";
        body = story_progress_text(story_progress(), now);
        return true;
    }
    return false;
}

bool overlay_response(
    const std::string& path, const StreamStatus& status, const std::function<std::string()>& hall,
    std::string& content_type, std::string& body
){
    if (progress_response(path, content_type, body)){
        return true;
    }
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
                //  Without the chat (only the story's progress): no /status,
                //  and the card shows only the progress.
                bool served = false;
                if (request.method != "GET"){
                }else if (m_status){
                    served = overlay_response(request.path, m_status(), m_hall, type, body);
                }else if (request.path == "/" || request.path == "/overlay"){
                    type = "text/html; charset=utf-8";
                    body = overlay_page();
                    served = true;
                }else{
                    served = progress_response(request.path, type, body);
                }
                if (!served){
                    response.status = 404;
                    response.headers.emplace_back("Content-Type", "text/plain; charset=utf-8");
                    response.body = m_status
                        ? "Not here. The overlay is at /overlay, what the chat can do at /info."
                        : "Not here. The overlay is at /overlay (the chat is off: only where the program is).";
                    return;
                }
                response.headers.emplace_back("Content-Type", type);
                response.body = std::move(body);
            }
        );
        if (m_status){
            m_logger.log(
                "Twitch: the overlay for OBS is at http://127.0.0.1:" + std::to_string(port) + "/overlay "
                "(add it as a Browser source), what the chat can do at /info, the hall of fame at /hall.",
                COLOR_BLUE
            );
        }else{
            m_logger.log(
                "The overlay for OBS shows where the program is: http://127.0.0.1:" + std::to_string(port) +
                "/overlay (the source \"AIPlaysAll overlay\"), or only that at /progress, as text at /progress.txt."
            );
        }
    }catch (const std::exception& e){
        //  Without the chat it is only for a stream: not an error.
        m_logger.log(std::string("Twitch: the overlay could not be served: ") + e.what(), m_status ? COLOR_RED : COLOR_ORANGE);
    }catch (...){
        m_logger.log("Twitch: the overlay could not be served (is the port in use?).", m_status ? COLOR_RED : COLOR_ORANGE);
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
