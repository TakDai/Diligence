#include "ObsMegaDock.h"
#include <juce_events/juce_events.h>

namespace diligence
{

ObsMegaDockServer::ObsMegaDockServer (AudioEngine& e, RoutingMatrix& m)
    : juce::Thread ("DiligenceMegaDock"), engine (e), matrix (m)
{
}

ObsMegaDockServer::~ObsMegaDockServer() { stop(); }

bool ObsMegaDockServer::start()
{
    stop();
    server = std::make_unique<juce::StreamingSocket>();
    if (! server->createListener (defaultPort, "127.0.0.1"))
    {
        server.reset();
        listening = false;
        return false;
    }
    listening = true;
    startThread (juce::Thread::Priority::low);
    return true;
}

void ObsMegaDockServer::stop()
{
    listening = false;
    signalThreadShouldExit();
    if (server != nullptr)
        server->close();
    stopThread (1500);
    server.reset();
}

juce::String ObsMegaDockServer::buildStateJson() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("sampleRate", juce::roundToInt (engine.getSampleRate()));
    root->setProperty ("running", engine.isRunning());

    auto* master = new juce::DynamicObject();
    master->setProperty ("name", "MASTER");
    master->setProperty ("db", (double) engine.masterFader.get());
    master->setProperty ("muted", engine.masterMute.isOn());
    master->setProperty ("peakL", (double) engine.getMasterPeak (0));
    master->setProperty ("peakR", (double) engine.getMasterPeak (1));
    root->setProperty ("master", juce::var (master));

    juce::Array<juce::var> buses;
    for (int b = 0; b < AudioEngine::numBuses; ++b)
    {
        bool used = engine.getBusName (b) != "Bus " + juce::String (b + 1);
        for (int s = 0; s < engine.getNumSources() && ! used; ++s)
            used = matrix.isConnected (s, engine.destForBus (b, 0)) || matrix.isConnected (s, engine.destForBus (b, 1));
        for (int d = 0; d < engine.getNumDestinations() && ! used; ++d)
            used = matrix.isConnected (engine.sourceForBus (b, 0), d) || matrix.isConnected (engine.sourceForBus (b, 1), d);

        if (! used && b >= 4)
            continue;

        auto* o = new juce::DynamicObject();
        o->setProperty ("id", b);
        o->setProperty ("name", engine.getBusName (b));
        o->setProperty ("db", (double) engine.getBusFader (b).get());
        o->setProperty ("muted", engine.getBusMute (b).isOn());
        o->setProperty ("peakL", (double) engine.getBusPeak (b, 0));
        o->setProperty ("peakR", (double) engine.getBusPeak (b, 1));
        o->setProperty ("used", used);
        buses.add (juce::var (o));
    }
    root->setProperty ("buses", buses);
    return juce::JSON::toString (juce::var (root), true);
}

void ObsMegaDockServer::run()
{
    while (! threadShouldExit() && server != nullptr)
    {
        if (server->waitUntilReady (true, 200) != 1)
            continue;
        std::unique_ptr<juce::StreamingSocket> client (server->waitForNextConnection());
        if (client != nullptr)
            handleClient (std::move (client));
    }
}

void ObsMegaDockServer::handleClient (std::unique_ptr<juce::StreamingSocket> client)
{
    if (client->waitUntilReady (true, 500) != 1)
        return;

    char buf[4096] {};
    const int n = client->read (buf, sizeof (buf) - 1, false);
    if (n <= 0)
        return;

    const auto req = juce::String::fromUTF8 (buf, n);
    const auto firstLine = req.upToFirstOccurrenceOf ("\r\n", false, false);
    const auto method = firstLine.upToFirstOccurrenceOf (" ", false, false);
    const auto fullPath = firstLine.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    const auto path = fullPath.upToFirstOccurrenceOf ("?", false, false);
    const auto query = fullPath.fromFirstOccurrenceOf ("?", false, false);

    auto sendResp = [&] (const char* status, const char* contentType, const juce::String& body)
    {
        const auto utf8 = body.toUTF8();
        const auto len = (int) body.getNumBytesAsUTF8();
        juce::String hdr;
        hdr << "HTTP/1.1 " << status << "\r\n"
            << "Content-Type: " << contentType << "\r\n"
            << "Content-Length: " << len << "\r\n"
            << "Access-Control-Allow-Origin: *\r\n"
            << "Cache-Control: no-store\r\n"
            << "Connection: close\r\n\r\n";
        const auto hUtf8 = hdr.toUTF8();
        client->write (hUtf8.getAddress(), (int) hdr.getNumBytesAsUTF8());
        if (len > 0)
            client->write (utf8.getAddress(), len);
    };

    if (path == "/" || path == "/megadock")
    {
        sendResp ("200 OK", "text/html; charset=utf-8", buildMegaDockHtml());
        return;
    }
    if (path == "/api/state")
    {
        sendResp ("200 OK", "application/json; charset=utf-8", buildStateJson());
        return;
    }
    if (method == "POST" && path == "/api/master/mute")
    {
        const bool on = query.contains ("on=1");
        engine.masterMute.set (on ? 1.0f : 0.0f);
        sendResp ("200 OK", "application/json", "{\"ok\":true}");
        return;
    }
    if (method == "POST" && path == "/api/master/gain")
    {
        const float db = query.fromFirstOccurrenceOf ("db=", false, false).getFloatValue();
        engine.masterFader.set (juce::jlimit (-96.0f, 12.0f, db));
        sendResp ("200 OK", "application/json", "{\"ok\":true}");
        return;
    }
    if (method == "POST" && path.startsWith ("/api/bus/"))
    {
        const auto rest = path.substring (9);
        const int b = rest.upToFirstOccurrenceOf ("/", false, false).getIntValue();
        const auto action = rest.fromFirstOccurrenceOf ("/", false, false);
        if (juce::isPositiveAndBelow (b, AudioEngine::numBuses))
        {
            if (action == "mute")
            {
                engine.getBusMute (b).set (query.contains ("on=1") ? 1.0f : 0.0f);
                sendResp ("200 OK", "application/json", "{\"ok\":true}");
                return;
            }
            if (action == "gain")
            {
                const float db = query.fromFirstOccurrenceOf ("db=", false, false).getFloatValue();
                engine.getBusFader (b).set (juce::jlimit (-96.0f, 12.0f, db));
                sendResp ("200 OK", "application/json", "{\"ok\":true}");
                return;
            }
        }
    }
    sendResp ("404 Not Found", "text/plain", "Not Found");
}

juce::String ObsMegaDockServer::buildMegaDockHtml()
{
    return R"HTML(<!DOCTYPE html>
<html lang="fr">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>Diligence — OBS MegaDock</title>
<style>
:root{--bg:#181a1f;--panel:#22262e;--card:#292e38;--border:#353b47;--text:#eef1f5;--dim:#8c96a6;--accent:#e89b3c;--bus:#4a9eff;--on:#3cd070;--mute:#e04b4b;}
*{box-sizing:border-box;margin:0;padding:0;font-family:Segoe UI,Inter,system-ui,sans-serif;}
body{background:var(--bg);color:var(--text);padding:10px;user-select:none;}
.top{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:10px;padding:6px 10px;background:var(--panel);border:1px solid var(--border);border-radius:7px;}
.brand{display:flex;align-items:center;gap:8px;font-weight:700;font-size:13px;letter-spacing:.5px;}
.dot{width:9px;height:9px;border-radius:50%;background:var(--mute);}
.dot.ok{background:var(--on);box-shadow:0 0 8px var(--on);}
.btn{background:var(--card);color:var(--text);border:1px solid var(--border);border-radius:5px;padding:4px 9px;font-size:11px;cursor:pointer;}
.btn.on{background:var(--accent);color:#111;font-weight:700;border-color:var(--accent);}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(160px,1fr));gap:8px;}
.strip{background:var(--panel);border:1px solid var(--border);border-radius:7px;padding:8px;display:flex;flex-direction:column;gap:6px;}
.strip.master{border-top:3px solid var(--accent);}
.strip.bus{border-top:3px solid var(--bus);}
.hdr{display:flex;align-items:center;justify-content:space-between;gap:6px;}
.name{font-size:12px;font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;}
.db{font-size:11px;color:var(--accent);font-family:Consolas,monospace;font-weight:700;}
.meters{display:flex;flex-direction:column;gap:2px;background:#0d0f12;padding:3px;border-radius:4px;}
.bar{height:5px;background:#1c2026;border-radius:2px;overflow:hidden;}
.fill{height:100%;width:0%;background:linear-gradient(90deg,#3cd070 0%,#3cd070 65%,#f0c040 85%,#e04b4b 100%);transition:width 50ms linear;}
.strip.muted .fill{background:#666;}
input[type=range]{width:100%;accent-color:var(--accent);cursor:pointer;}
.mute{width:100%;padding:4px;border-radius:4px;border:1px solid var(--border);background:var(--card);color:var(--text);font-size:11px;font-weight:700;cursor:pointer;}
.mute.on{background:var(--mute);border-color:var(--mute);color:#fff;}
</style>
</head>
<body>
<div class="top">
  <div class="brand"><span id="dot" class="dot"></span>DILIGENCE MEGADOCK <span id="rate" style="color:var(--dim);font-weight:400;font-size:11px"></span></div>
  <button id="showAll" class="btn">Afficher tous (16)</button>
</div>
<div id="grid" class="grid"></div>
<script>
let showAll=false, dragging=null;
const grid=document.getElementById('grid'), dot=document.getElementById('dot'), rateEl=document.getElementById('rate');
const showAllBtn=document.getElementById('showAll');
showAllBtn.onclick=()=>{showAll=!showAll;showAllBtn.classList.toggle('on',showAll);};
function pkPct(p){if(p<=0.0001)return 0;const db=20*Math.log10(p);return Math.max(0,Math.min(100,(db+60)/66*100));}
function fmtDb(d){return d<=-95?'-inf':(d>0?'+':'')+d.toFixed(1)+' dB';}
function post(u){fetch(u,{method:'POST'}).catch(()=>{});}
function ensureCard(key,cls,title,onGain,onMute){
  let el=document.getElementById('c_'+key);
  if(el) return el;
  el=document.createElement('div');
  el.id='c_'+key; el.className='strip '+cls;
  el.innerHTML=`<div class="hdr"><span class="name"></span><span class="db"></span></div>
    <div class="meters"><div class="bar"><div class="fill l"></div></div><div class="bar"><div class="fill r"></div></div></div>
    <input type="range" min="-60" max="12" step="0.5" value="0"/>
    <button class="mute">MUTE</button>`;
  const rng=el.querySelector('input'), btn=el.querySelector('.mute');
  rng.onpointerdown=()=>{dragging=key;};
  rng.onpointerup=()=>{dragging=null;};
  rng.oninput=()=>{el.querySelector('.db').textContent=fmtDb(parseFloat(rng.value));onGain(parseFloat(rng.value));};
  btn.onclick=()=>{const next=!btn.classList.contains('on');btn.classList.toggle('on',next);onMute(next);};
  grid.appendChild(el);
  return el;
}
function updateCard(el,key,name,db,muted,pL,pR){
  el.classList.toggle('muted',muted);
  el.querySelector('.name').textContent=name;
  if(dragging!==key){el.querySelector('.db').textContent=fmtDb(db);el.querySelector('input').value=Math.max(-60,Math.min(12,db));}
  el.querySelector('.mute').classList.toggle('on',muted);
  el.querySelector('.fill.l').style.width=pkPct(pL)+'%';
  el.querySelector('.fill.r').style.width=pkPct(pR)+'%';
}
async function poll(){
  try{
    const r=await fetch('/api/state'); const st=await r.json();
    dot.classList.add('ok');
    rateEl.textContent=st.sampleRate?(st.sampleRate/1000).toFixed(1)+' kHz':'';
    const m=st.master;
    const mc=ensureCard('master','master','MASTER',v=>post('/api/master/gain?db='+v),on=>post('/api/master/mute?on='+(on?1:0)));
    updateCard(mc,'master','MASTER',m.db,m.muted,m.peakL,m.peakR);
    const keep=new Set(['c_master']);
    for(const b of st.buses){
      if(!showAll && !b.used) continue;
      const k='b'+b.id; keep.add('c_'+k);
      const bc=ensureCard(k,'bus',b.name,v=>post('/api/bus/'+b.id+'/gain?db='+v),on=>post('/api/bus/'+b.id+'/mute?on='+(on?1:0)));
      updateCard(bc,k,(b.id+1)+'. '+b.name,b.db,b.muted,b.peakL,b.peakR);
    }
    [...grid.children].forEach(ch=>{if(!keep.has(ch.id))ch.remove();});
  }catch(e){dot.classList.remove('ok');}
}
setInterval(poll,75); poll();
</script>
</body>
</html>)HTML";
}

} // namespace diligence
