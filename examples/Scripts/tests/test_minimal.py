"""Regression test for the hand-written one-switch tutorial with isolated VISE mock."""
import pathlib, subprocess, sys, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
src = (root / "minimal_adapter.luau").read_text()
harness = r"""
local saved, handlers, emitted, unload = {}, {}, {}, nil
local reject = false
local function host()
    handlers, emitted = {}, {}
    unload = nil
    return {
        -- Flat script: real VISE does not expose vise.mod.
        storage={
            get=function(k) return saved[k] end,
            set=function(k,v) if reject then return false end; saved[k]=v; return true end,
        },
        events={
            on=function(topic,fn) handlers[topic]=fn end,
            emit=function(topic,p) table.insert(emitted,{topic,p}) end,
        },
        on_unload=function(fn) unload=fn end,
    }
end
local function start(vise)
--ENTRYPOINT--
end
local function latest(topic)
    for i=#emitted,1,-1 do if emitted[i][1]==topic then return emitted[i][2] end end
    error("missing " .. topic)
end
local function send(value,req,id)
    handlers["mcm.v1.set"]({mod_id=id or "my_example_mod",id="enabled",value=value,request_id=req})
end
start(host())
assert(latest("mcm.v1.register").settings[1].value==true)
send(false,1)
local p=latest("mcm.v1.state")
assert(p.ok and p.value==false and p.request_id==1 and saved.enabled==false)
send(7,2); p=latest("mcm.v1.state"); assert(not p.ok and p.value==false and p.request_id==2)
local n=#emitted; send(true,3,"other"); send(true,0); assert(#emitted==n)
reject=true; send(true,4); p=latest("mcm.v1.state"); assert(not p.ok and not p.value and saved.enabled==false)
reject=false
unload(); assert(latest("mcm.v1.unregister").mod_id=="my_example_mod")
start(host()); assert(latest("mcm.v1.register").settings[1].value==false)
handlers["mcm.v1.discover"]({}); assert(latest("mcm.v1.register").settings[1].value==false)
send(true,5); assert(latest("mcm.v1.state").ok and saved.enabled==true)
local no_mcm=host(); no_mcm.events=nil; start(no_mcm); assert(#emitted==0)
print("PASS: minimal tutorial registration, false persistence, invalid/rejected/wrong-target requests, restart, discovery, unload, absent MCM")
"""
with tempfile.TemporaryDirectory() as td:
    path = pathlib.Path(td) / "fixture.luau"
    path.write_text(harness.replace("--ENTRYPOINT--", src), encoding="utf-8")
    subprocess.run([sys.argv[1], str(path)], check=True)
