"""Run the actual Example entrypoint with VISE UI/storage/input mocks.

Checks the visual consequences of approved preferences without a game,
GPU resources, native calls or additional dependency on MCM.
"""
import pathlib
import subprocess
import sys
import tempfile

package = pathlib.Path(__file__).resolve().parents[1]
script = (package / "leonida_mcm_example.luau").read_text(encoding="utf-8")
harness = r"""
local saved, handlers, emitted, logs, held, pad = {}, {}, {}, {}, {}, {}
local tick, hud, unload
local writes, polls, rects, texts = 0, 0, {}, {}
local width, height, wall = 1920, 1080, 0
-- VISE removes os; use its documented perf clock instead.
local available, has_ui, connected, fail = true, true, true, false

local function host()
    handlers, emitted, logs, held, pad, rects, texts = {}, {}, {}, {}, {}, {}, {}
    tick, hud, unload = nil, nil, nil
    writes, polls = 0, 0
    return {
        -- Flat script: real VISE does not expose vise.mod.
        perf={now_ms=function() return wall * 1000 end},
        storage={
            get=function(k) return saved[k] end,
            set=function(k,v)
                writes += 1
                if fail then return false end
                saved[k]=v
                return true
            end,
        },
        events={
            on=function(topic,fn) handlers[topic]=fn end,
            emit=function(topic,p) table.insert(emitted,{topic,p}) end,
        },
        on_tick=function(fn) tick=fn end,
        on_unload=function(fn) unload=fn end,
        input={
            is_down=function(k) polls += 1; return held[k]==true end,
            pad_connected=function() return connected end,
            pad_is_down=function(k) polls += 1; return pad[k]==true end,
        },
        ui=if has_ui then {
            available=function() return available end,
            viewport_size=function() return width,height end,
            on_hud=function(fn) assert(hud==nil); hud=fn end,
            draw_rect=function(x,y,w,h,r,g,b,a,round)
                assert(x>=0 and y>=0 and w>0 and h>0 and x+w<=width and y+h<=height)
                assert(r>=0 and r<=1 and g>=0 and g<=1 and b>=0 and b<=1 and a>=0 and a<=1 and round==0)
                table.insert(rects,{x=x,y=y,w=w,h=h,r=r,g=g,b=b,a=a})
            end,
            draw_text=function(x,y,str,r,g,b,a)
                assert(x>=0 and y>=0 and x<width and y<height and type(str)=="string" and #str>0)
                assert(r>=0 and r<=1 and g>=0 and g<=1 and b>=0 and b<=1 and a>=0 and a<=1)
                table.insert(texts,str)
            end,
        } else nil,
        log=function(msg) table.insert(logs,msg) end,
    }
end

local function start(vise)
--ENTRYPOINT--
end
local function step(dt)
    local d = dt or 1/60
    wall += d
    tick(d)
end
local function frame()
    rects,texts={},{}
    local before_writes,before_polls,before_events,before_logs=writes,polls,#emitted,#logs
    if hud then hud() end
    -- Rendering is read-only: no input poll, event, writes, or logs per frame.
    assert(writes==before_writes and polls==before_polls and #emitted==before_events and #logs==before_logs)
end
local req=0
local function set(id,value,success)
    req+=1
    handlers["mcm.v1.set"]({mod_id="leonida_mcm_example",id=id,value=value,request_id=req})
    local event=emitted[#emitted]
    assert(event[1]=="mcm.v1.state" and event[2].id==id and event[2].request_id==req and event[2].ok==success)
end
local function has(str)
    return table.find(texts,str)~=nil
end
local function same_color(a,b)
    return a.r==b.r and a.g==b.g and a.b==b.b and a.a==b.a
end
local function lit_tiles()
    local lit,total=0,0
    for _,r in ipairs(rects) do
        if r.y==59 and r.h==13 and r.w==13 then
            total+=1
            if same_color(r,rects[2]) then lit+=1 end
        end
    end
    assert(total==10)
    return lit
end
local function fill_width()
    local width=0
    local seen=0
    for _,r in ipairs(rects) do
        if r.y==85 and r.h==7 then
            seen+=1
            if seen==2 then width=r.w end
        end
    end
    assert(seen==1 or seen==2)
    return width
end
local function pulse_rect()
    for _,r in ipairs(rects) do
        if r.y==141 and r.w==316 and r.h==26 then return r end
    end
    return nil
end

start(host())
assert(tick and hud and unload)
local reg=emitted[#emitted][2]
assert(reg.version=="0.1.7" and #reg.settings==6)
for _,row in ipairs(reg.settings) do
    assert(#row.help<=240 and #row.help_ru<=240)
end
frame(); assert(#rects==0 and #texts==0) -- do not draw before any script tick
step(); frame()
assert(has("COUNT 4/10") and has("FACTOR 50%") and has("DARK") and has("KEY: Unbound") and has("PAD: Disabled"))
assert(lit_tiles()==4 and math.abs(fill_width()-83)<0.00001)
local dark=rects[1]

set("count",8,true); set("factor",0.9,true); frame()
assert(lit_tiles()==8 and math.abs(fill_width()-149.4)<0.00001)
assert(has("COUNT 8/10") and has("FACTOR 90%"))
set("count",9,false)
fail=true; set("factor",0.1,false); fail=false
frame(); assert(lit_tiles()==8 and has("FACTOR 90%"))
set("count",0,true); set("factor",0,true); frame()
assert(lit_tiles()==0 and fill_width()==0 and has("FACTOR 0%"))
set("count",10,true); set("factor",1,true); frame()
assert(lit_tiles()==10 and fill_width()==166 and has("FACTOR 100%"))

set("enabled",false,true); frame(); assert(#rects==0 and #texts==0)
local before_polls=polls; step(); assert(polls==before_polls)
set("enabled",true,true); step(); frame(); assert(#rects>0)
set("theme",1,true); frame(); assert(has("DARK") and same_color(rects[1],dark))
start(host()); step(); frame()
assert(has("LIGHT") and not same_color(rects[1],dark) and lit_tiles()==10 and fill_width()==166)
assert(writes==0) -- persistence was loaded, not rewritten

handlers["mcm.v1.discover"]({keybind=true})
set("hotkey",0x300+0x71,true); frame()
assert(has("KEY: Ctrl+Shift+F2") and not pulse_rect())
held.CTRL=true; held.SHIFT=true; held[0x71]=true; step(); frame()
assert(not pulse_rect()) -- held while assigning: no phantom action
held[0x71]=false; step(); held[0x71]=true; step(); frame()
assert(has("Keyboard pulse #1"))
local keyboard=pulse_rect(); assert(keyboard)
step(); frame(); assert(has("Keyboard pulse #1")) -- no repeat on hold
for i=1,7 do step(0.25) end
frame(); assert(not pulse_rect() and has("Keyboard | pulses: 1"))

set("gamepad_profile",1,true); frame(); assert(has("PAD: LB+RB"))
pad.LB=true; pad.RB=true; step(); frame(); assert(not pulse_rect())
pad.LB=false; pad.RB=false; step()
pad.LB=true; pad.RB=true; step(); frame()
local controller=pulse_rect()
assert(controller and has("Controller pulse #2") and not same_color(keyboard,controller))
set("hotkey",0,true); set("gamepad_profile",0,true); frame()
assert(has("KEY: Unbound") and has("PAD: Disabled"))
set("enabled",false,true); step(); frame(); assert(#rects==0)
set("enabled",true,true); step(); frame(); assert(not pulse_rect())

wall+=0.4; frame(); assert(#rects==0) -- no recent script tick (e.g. paused)
step(); frame(); assert(#rects>0)
available=false; frame(); assert(#rects==0)
available=true
width=3840; height=2160; frame(); assert(#rects>0 and rects[1].x==3488)
width=320; height=160; frame(); assert(#rects==0)
width=0/0; height=1080; frame(); assert(#rects==0)
width=1920; height=1080
has_ui=false; start(host()); step(); frame(); assert(hud==nil and #rects==0)
set("count",6,true); assert(saved["example.count"]==6) -- older/no-overlay host still accepts settings

print("PASS: actual Example entrypoint HUD, six visible settings, count/factor endpoints, confirmed writes only, hidden/off, restart theme, free VK + controller pulse and held-input gate, viewport/overlay/tick lifecycle; no render writes/events/input")
"""
with tempfile.TemporaryDirectory() as td:
    path = pathlib.Path(td) / "visual_fixture.luau"
    path.write_text(harness.replace("--ENTRYPOINT--", script), encoding="utf-8")
    subprocess.run([sys.argv[1], str(path)], check=True)
