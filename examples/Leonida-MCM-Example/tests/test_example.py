"""Entrypoint test using the pinned Luau command-line VM, mocked VISE API."""
import pathlib, subprocess, sys, tempfile
package = pathlib.Path(__file__).resolve().parents[1]
script = (package / "packages/leonida_mcm_example/scripts/main.luau").read_text()
harness = r"""
local saved, handlers, emitted, logs, held = {}, {}, {}, {}, {}
local fail = false
local mode = "normal"
local tick, unload
local pad, connected, pad_polls, pad_available = {}, false, 0, true
local writes, polls = 0, 0
local function host()
    handlers, emitted, logs, held = {}, {}, {}, {}
    tick, unload = nil, nil
    writes, polls = 0, 0
    pad, connected, pad_polls = {}, false, 0
    return {
        mod={id="leonida_mcm_example"},
        storage={
            get=function(k) return saved[k] end,
            set=function(k,v)
                writes += 1
                if fail then return false end
                saved[k]=v
                return true
            end,
        },
        events=if mode=="normal" then {
            on=function(topic,fn) handlers[topic]=fn end,
            emit=function(topic,p) table.insert(emitted,{topic,p}) end,
        } else nil,
        on_tick=function(fn) tick=fn end,
        on_unload=function(fn) unload=fn end,
        input={
            is_down=function(k) polls+=1; return held[k]==true end,
            pad_connected=if pad_available then function() return connected end else nil,
            pad_is_down=if pad_available then function(k) pad_polls+=1; return pad[k]==true end else nil,
        },
        log=function(msg) if not string.find(msg,"Free keyboard binding negotiated",1,true) and not string.find(msg,"Loaded preferences:",1,true) and not string.find(msg,"Startup theme applied:",1,true) then table.insert(logs,msg) end end,
    }
end
local function start(vise)
--ENTRYPOINT--
end
local function latest(topic)
    for i=#emitted,1,-1 do if emitted[i][1]==topic then return emitted[i][2] end end
    error("missing " .. topic)
end
local function invoke(id,value,req,mod)
    handlers["mcm.v1.set"]({mod_id=mod or "leonida_mcm_example",id=id,value=value,request_id=req})
end
local function expect(id,value,req,ok)
    local p=latest("mcm.v1.state")
    assert(p.id==id and p.value==value and p.request_id==req and p.ok==ok)
end
start(host())
local p=latest("mcm.v1.register")
assert(p.settings[4].requires_restart==true and p.settings[4].startup_recovery==true)
assert(p.mod_id=="leonida_mcm_example" and #p.settings==6 and p.request_keybind==true)
for _, s in ipairs(p.settings) do
    assert(s.label_ru and s.section_ru and s.help_ru and s.value==s.default)
    if s.kind=="list" then assert(#s.options==#s.options_ru) end
end
tick(); assert(polls==0 and pad_polls==0 and #logs==0)
handlers["mcm.v1.discover"]({}); assert(#emitted==2)
invoke("enabled",false,1); expect("enabled",false,1,true)
invoke("enabled",1,2); expect("enabled",false,2,false)
invoke("count",8,3); expect("count",8,3,true)
invoke("count",9,4); expect("count",8,4,false)
invoke("factor",0.30000001192092896,5); expect("factor",0.3,5,true)
invoke("factor",0.35,6); expect("factor",0.3,6,false)
invoke("theme",1,7); expect("theme",1,7,true)
invoke("theme",2,8); expect("theme",1,8,false)
invoke("hotkey",1,9); expect("hotkey",1,9,true)
invoke("hotkey",4,10); expect("hotkey",1,10,false)
local n=#emitted
invoke("count",6,0); invoke("count",6,11,"other"); invoke("unknown",6,11)
assert(#emitted==n)
fail=true
invoke("count",6,12); expect("count",8,12,false)
assert(saved["example.count"]==8)
fail=false
invoke("enabled",true,13); expect("enabled",true,13,true)
held[0x61]=true; held.CTRL=true; held.SHIFT=true
tick(); assert(#logs==0) -- held during setting change
held[0x61]=false; tick()
held[0x61]=true; tick(); tick(); assert(#logs==1)
assert(string.find(logs[1],"integer=8",1,true) and string.find(logs[1],"factor=0.3",1,true) and string.find(logs[1],"theme=Dark",1,true))
held.CTRL=false; tick(); held.CTRL=true; tick(); assert(#logs==1)
held[0x61]=false; tick(); held.ALT=true; held[0x61]=true; tick(); assert(#logs==1)
held.ALT=false; tick(); assert(#logs==1)
held[0x61]=false; tick(); held[0x61]=true; tick(); assert(#logs==2)
invoke("hotkey",2,14); expect("hotkey",2,14,true)
held[0x62]=true; tick(); assert(#logs==2)
held[0x62]=false; tick(); held[0x62]=true; tick(); assert(#logs==3)
invoke("enabled",false,15); expect("enabled",false,15,true)
local polled=polls; tick(); assert(polls==polled)
unload(); assert(latest("mcm.v1.unregister").mod_id=="leonida_mcm_example")
start(host())
p=latest("mcm.v1.register")
assert(p.settings[1].value==false and p.settings[2].value==8 and p.settings[3].value==0.3 and p.settings[4].value==1 and p.settings[5].value==2)
-- New host advertises free keyboard binding. Old chord is preserved, then
-- assign a new key and verify exact single-key / modifier / release semantics.
local before_cap=#emitted
handlers["mcm.v1.capabilities"]({mod_id="another_mod",keybind=true});assert(#emitted==before_cap)
handlers["mcm.v1.capabilities"]({mod_id="leonida_mcm_example",keybind=true})
p=latest("mcm.v1.register")
assert(p.settings[5].kind=="keybind" and p.settings[5].value==0x362 and p.request_keybind==false)
local after_cap=#emitted
handlers["mcm.v1.capabilities"]({mod_id="leonida_mcm_example",keybind=true});assert(#emitted==after_cap)
handlers["mcm.v1.discover"]({});assert(latest("mcm.v1.register").settings[5].kind=="keybind")
invoke("enabled",true,16); expect("enabled",true,16,true)
invoke("hotkey",0x41,17); expect("hotkey",0x41,17,true)
assert(saved["example.keybind.v1"]==0x41)
invoke("hotkey",0x1b,18); expect("hotkey",0x41,18,false)
invoke("hotkey",0x400,19); expect("hotkey",0x41,19,false)
invoke("hotkey",2.5,20); expect("hotkey",0x41,20,false)
held[0x41]=true; tick(); assert(#logs==0)
held[0x41]=false; tick(); held[0x41]=true; tick(); tick(); assert(#logs==1 and string.find(logs[1],"theme=Light",1,true))
held[0x41]=false; tick(); held.CTRL=true; held[0x41]=true; tick(); assert(#logs==1)
invoke("hotkey",0x100+0x75,21); expect("hotkey",0x175,21,true)
held[0x75]=false; tick(); held[0x75]=true; tick(); tick(); assert(#logs==2)
fail=true; invoke("hotkey",0,22); expect("hotkey",0x175,22,false); fail=false
start(host())
p=latest("mcm.v1.register");assert(p.settings[5].kind=="list" and p.settings[5].value==0)
handlers["mcm.v1.discover"]({keybind=true})
p=latest("mcm.v1.register");assert(p.settings[5].kind=="keybind" and p.settings[5].value==0x175)
invoke("hotkey",0,23);expect("hotkey",0,23,true)
saved["example.keybind.v1"]=nil;saved["example.hotkey"]=3
start(host()); handlers["mcm.v1.discover"]({keybind=true})
assert(latest("mcm.v1.register").settings[5].value==0x363)
saved["example.count"]=999; saved["example.factor"]=0/0
start(host())
p=latest("mcm.v1.register")
assert(p.settings[2].value==4 and p.settings[3].value==0.5)
-- Separate controller profile: disabled default, stable list indices,
-- persistence, reconnect, single fire, no keyboard regression or input blocking.
saved["example.enabled"]=true
saved["example.keybind.v1"]=0
start(host())
p=latest("mcm.v1.register")
assert(p.settings[6].id=="gamepad_profile" and p.settings[6].kind=="list" and p.settings[6].value==0 and #p.settings[6].options==4)
connected=true; tick(); assert(pad_polls==0)
invoke("gamepad_profile",1,24); expect("gamepad_profile",1,24,true)
assert(saved["example.gamepad_profile"]==1)
invoke("gamepad_profile",4,25); expect("gamepad_profile",1,25,false)
invoke("gamepad_profile",1.5,26); expect("gamepad_profile",1,26,false)
pad.LB=true; pad.RB=true; tick(); assert(#logs==0)
pad.LB=false; pad.RB=false; tick()
pad.LB=true; tick(); assert(#logs==0)
pad.RB=true; tick(); tick(); assert(#logs==1 and string.find(logs[1],"Controller LB + RB",1,true))
pad.RB=false; tick(); pad.RB=true; tick(); assert(#logs==1)
pad.LB=false; pad.RB=false; tick(); pad.RB=true; pad.LB=true; tick(); assert(#logs==2)
connected=false; tick(); connected=true; tick(); assert(#logs==2)
pad.LB=false; pad.RB=false; tick(); pad.LB=true; pad.RB=true; tick(); assert(#logs==3)
fail=true; invoke("gamepad_profile",2,27); expect("gamepad_profile",1,27,false); fail=false
invoke("gamepad_profile",2,28); expect("gamepad_profile",2,28,true)
pad.LS=true; pad.RS=true; tick(); assert(#logs==3)
pad.LS=false; pad.RS=false; tick(); pad.LS=true; pad.RS=true; tick(); assert(#logs==4)
handlers["mcm.v1.discover"]({keybind=true})
invoke("hotkey",0x41,29); expect("hotkey",0x41,29,true)
held[0x41]=false; tick(); held[0x41]=true; tick()
assert(#logs==5 and string.find(logs[5],"Hotkey VK 65",1,true))
invoke("enabled",false,30); expect("enabled",false,30,true)
local before_pad=pad_polls; tick(); assert(pad_polls==before_pad)
invoke("enabled",true,31); expect("enabled",true,31,true)
tick(); assert(#logs==5)
start(host()); p=latest("mcm.v1.register"); assert(p.settings[6].value==2)
invoke("gamepad_profile",3,32); expect("gamepad_profile",3,32,true)
connected=true; tick(); pad.LB=true; pad.DPAD_UP=true; tick()
assert(#logs==1 and string.find(logs[1],"D-pad Up",1,true))
invoke("gamepad_profile",0,33); expect("gamepad_profile",0,33,true)
local after_pad=pad_polls; tick(); assert(pad_polls==after_pad)
saved["example.gamepad_profile"]=999; start(host()); assert(latest("mcm.v1.register").settings[6].value==0)
-- A recovered startup theme is activated during THIS launch, not next.
saved["example.enabled"]=true; saved["example.theme"]=0
saved["example.keybind.v1"]=0x41; saved["example.gamepad_profile"]=0
start(host()); handlers["mcm.v1.discover"]({keybind=true})
handlers["mcm.v1.set"]({mod_id="leonida_mcm_example",id="theme",value=1,request_id=40,startup_recovery=true})
expect("theme",1,40,true); assert(latest("mcm.v1.state").applied_on_startup==true)
tick(); held[0x41]=true; tick(); assert(#logs==1 and string.find(logs[1],"theme=Light",1,true))
-- Ordinary change after startup is persisted, not activated.
invoke("theme",0,41); expect("theme",0,41,true); assert(not latest("mcm.v1.state").applied_on_startup)
held[0x41]=false; tick(); held[0x41]=true; tick(); assert(#logs==2 and string.find(logs[2],"theme=Light",1,true))
-- A late replay cannot claim to initialize an already running subsystem.
start(host()); for i=1,120 do tick() end
handlers["mcm.v1.set"]({mod_id="leonida_mcm_example",id="theme",value=1,request_id=42,startup_recovery=true})
expect("theme",1,42,true); assert(not latest("mcm.v1.state").applied_on_startup)
saved["example.gamepad_profile"]=1; pad_available=false; start(host()); tick(); assert(pad_polls==0 and #logs==0)
mode="absent"; saved["example.gamepad_profile"]=0; start(host()); tick(); assert(#emitted==0 and #logs==0)
print("PASS: entrypoint, six bilingual rows, discovery, validation, float32 canonicalization, persistence, failed write, exact chord edge/non-blocking, late targeted capability handshake, free VK capture contract, migration, compatibility, controller profiles/reconnect/edge/reset, unload, no MCM")
"""
with tempfile.TemporaryDirectory() as td:
    path = pathlib.Path(td) / "fixture.luau"
    path.write_text(harness.replace("--ENTRYPOINT--", script), encoding="utf-8")
    subprocess.run([sys.argv[1], str(path)], check=True)
