import base64, pathlib, sys
import json

RES = pathlib.Path(__file__).resolve().parents[2] / 'SerialPrograms/Source/AIPlaysAll/Resources'
OUT = pathlib.Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)

def font(name, path):
    b = base64.b64encode((RES / path).read_bytes()).decode()
    return f"@font-face{{font-family:'{name}';src:url(data:font/ttf;base64,{b});}}"

CSS = font('Jersey', 'Jersey20-Regular.ttf') + font('Fredoka', 'setup/Fredoka-SemiBold.ttf') + font('FredokaB', 'setup/Fredoka-Bold.ttf') + """
:root{--bg:#1e2027;--bg2:#282b34;--shell:#1c2f63;--acc:#4c8dff;--acc2:#8fb6ff;--text:#eceef3;--muted:#a9aebe;}
*{margin:0;padding:0;box-sizing:border-box}
body{background:var(--bg);color:var(--text);font-family:'Fredoka';overflow:hidden}
.bg{position:absolute;inset:0;
 background:
  radial-gradient(ellipse at 75% 40%, rgba(76,141,255,.28), transparent 55%),
  radial-gradient(ellipse at 10% 100%, rgba(28,47,99,.9), transparent 60%),
  linear-gradient(160deg,#23252e,#16171c);}
.grid{position:absolute;inset:0;opacity:.22;
 background-image:linear-gradient(rgba(76,141,255,.35) 1px,transparent 1px),linear-gradient(90deg,rgba(76,141,255,.35) 1px,transparent 1px);
 background-size:40px 40px;mask-image:linear-gradient(180deg,transparent,black 60%);}
.scan{position:absolute;inset:0;background:repeating-linear-gradient(0deg,rgba(0,0,0,.18) 0 2px,transparent 2px 4px);}
.word{font-family:'Jersey';letter-spacing:.02em;line-height:.9}
.gg{color:var(--acc)}
.pill{display:inline-block;background:var(--acc);color:#0b0f1a;font-family:'FredokaB';border-radius:999px}
.bubble{position:absolute;background:#fff;color:#0b0f1a;font-family:'FredokaB';border-radius:18px;box-shadow:0 6px 0 rgba(0,0,0,.35)}
.bubble:after{content:'';position:absolute;left:24px;bottom:-14px;border:14px solid transparent;border-top-color:#fff;border-bottom:0}
"""

def pad(size, stroke=None):
    """The AIPlaysAll mark (design 3, cross with play, blue)."""
    rects=''.join(f'<rect x="38" y="6" width="24" height="30" rx="5" fill="#4C8DFF" transform="rotate({a} 50 50)"/>' for a in (0,90,180,270))
    return f"""<svg width="{size*0.8:.0f}" height="{size*0.8:.0f}" viewBox="0 0 100 100" xmlns="http://www.w3.org/2000/svg">{rects}<circle cx="50" cy="50" r="12.5" fill="#0b0b0c"/><polygon points="46,43.5 57,50 46,56.5" fill="#f2f2f2" stroke="#f2f2f2" stroke-width="2.5" stroke-linejoin="round"/></svg>"""

def spark(size, color='#ffffff'):
    return f"""<svg width="{size}" height="{size}" viewBox="0 0 100 100"><path d="M50 0 C55 35 65 45 100 50 C65 55 55 65 50 100 C45 65 35 55 0 50 C35 45 45 35 50 0Z" fill="{color}"/></svg>"""

def page(w, h, body):
    return f"<!DOCTYPE html><html><head><meta charset='utf-8'><style>{CSS}</style></head><body style='width:{w}px;height:{h}px;position:relative'>{body}</body></html>"

ITEMS = {}

ITEMS['profile.png'] = (800, 800, f"""
<div class=bg></div><div class=grid></div>
<div style="position:absolute;inset:0;display:flex;align-items:center;justify-content:center">
  <div style="position:relative">{pad(700)}
    <div style="position:absolute;right:20px;top:10px">{spark(90,'#fff')}</div></div>
</div><div class=scan></div>""")

ITEMS['banner.png'] = (1200, 480, f"""
<div class=bg></div><div class=grid></div>
<div style="position:absolute;left:70px;top:70px">
  <div class=word style="font-size:150px"><span class=gg>AI</span>PlaysAll</div>
  <div style="font-size:38px;margin-top:14px">The game plays itself.<br><span style="color:var(--acc)">Chat takes over.</span></div>
  <div style="margin-top:26px;display:flex;gap:14px">
    <span class=pill style="font-size:26px;padding:8px 22px">!detour</span>
    <span class=pill style="font-size:26px;padding:8px 22px;background:#fff">vote</span>
    <span class=pill style="font-size:26px;padding:8px 22px;background:#3a3e4b;color:#fff">AI plays 10 min</span>
  </div>
</div>
<div style="position:absolute;right:60px;top:150px;transform:rotate(0deg)">{pad(420)}</div>
<div class=bubble style="right:110px;top:70px;font-size:30px;padding:12px 22px">!detour catch that shiny</div>
<div style="position:absolute;right:40px;top:30px">{spark(50)}</div>
<div class=scan></div>""")

ITEMS['offline.png'] = (1920, 1080, f"""
<div class=bg></div><div class=grid></div>
<div style="position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center">
  <div style="position:relative;transform:rotate(0deg)">{pad(620)}
    <div style="position:absolute;right:-40px;top:-60px">{spark(120)}</div></div>
  <div class=word style="font-size:220px;margin-top:40px"><span class=gg>AI</span>PlaysAll</div>
  <div style="font-size:64px;margin-top:10px">Offline. <span style="color:var(--acc)">The controller is resting.</span></div>
  <div style="font-size:40px;color:var(--muted);margin-top:30px">Follow to know when chat can take over again</div>
</div><div class=scan></div>""")

def panel(title, sub, fs=84):
    return (640, 200, f"""
<div class=bg></div>
<div style="position:absolute;inset:0;display:flex;align-items:center;padding:0 34px;gap:26px">
  <div style="flex:none">{pad(150)}</div>
  <div><div class=word style="font-size:{fs}px;white-space:nowrap">{title}</div>
  <div style="font-size:26px;color:var(--acc);margin-top:6px">{sub}</div></div>
</div>
<div style="position:absolute;left:0;right:0;bottom:0;height:8px;background:var(--acc)"></div>
<div class=scan></div>""")

ITEMS['panel-how-it-works.png'] = panel('How it works', 'the game plays, chat steers', 72)
ITEMS['panel-commands.png'] = panel('Commands', '!detour  !1 !2 !3  !coins  !bet')
ITEMS['panel-rules.png'] = panel('Rules', 'be kind, keep it fun')
ITEMS['panel-privacy.png'] = panel('Privacy', '!privacy   !forgetme')

jobs=[]
for name,(w,h,body) in ITEMS.items():
    f=OUT/(name+'.html'); f.write_text(page(w,h,body)); jobs.append({'html':str(f),'png':str(OUT/name),'w':w,'h':h})
(OUT/'jobs.json').write_text(json.dumps(jobs))
print('ok')

# GitHub social preview (1280x640, Twitch-free)
ITEMS2 = {'github-social.png': (1280, 640, f"""
<div class=bg></div><div class=grid></div>
<div style="position:absolute;left:80px;top:150px">
  <div class=word style="font-size:150px"><span class=gg>AI</span>PlaysAll</div>
  <div style="font-size:40px;margin-top:18px">Automatic controller input<br><span style="color:var(--acc)">for every console, and a phone.</span></div>
  <div style="font-size:26px;color:var(--muted);margin-top:26px">Programs, macros, AI Plays &middot; github.com/MajorLOL/AIPlaysAll</div>
</div>
<div style="position:absolute;right:70px;top:140px">{pad(450)}</div>
<div class=scan></div>""")}
jobs=[]
for name,(w,h,body) in ITEMS2.items():
    f=OUT/(name+'.html'); f.write_text(page(w,h,body)); jobs.append({'html':str(f),'png':str(OUT/name),'w':w,'h':h})
(OUT/'jobs2.json').write_text(json.dumps(jobs))
