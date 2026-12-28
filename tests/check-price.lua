-- Validate the live-table path, late/missing native quotes, and mismatches
-- without using any running game's files or loading its native module.
local dir=... or "./"
local h=dofile(dir.."hangar.lua")(dir)
local env=setmetatable({},{__index=_G})
local response,payload
env.os={remove=function() payload=nil return true end}
env.io={open=function(path,mode)
    assert(path==dir.."cost.tmp" and mode=="rb")
    if payload then return {read=function() return payload end,close=function() end} end
end}
env.package={loadlib=function(_,_) return function() payload=response end end}
local query=assert(loadfile(dir.."local-price.lua","t",env))()
local lead=h.get(118,2,{136,135,134,10,97,91,139,117})
local c={round=2,dir=dir,plane=lead,lineup=h.plan({"116 2 -","R","R","R","R","R","R","R"},102,lead,2250),
    equipped={},gi={GetSelectedPlaneSWP=function() return 2 end,GetSelectedPlaneID=function() return 118 end}}
local lines={"COST 2 118 2 2220 8"}
for i=0,7 do
    local v=c.lineup[i]
    c.equipped[i]={rounds=v.ammo,name=v.weapon,planeCost=v.cost-100,weaponCost=100}
    lines[#lines+1]=v.cost+v.partCost
end
local log=function() end
assert(query(c,log)==2220 and c.priceSource=="live-kit")
for i=0,7 do assert(c.seatPrice[i]==lines[i+2]) end
response=table.concat(lines,"\n").."\n"
assert(query(c,log)==2220 and c.priceSource=="native")
lines[7]=lines[7]+10
response=table.concat(lines,"\n").."\n"
assert(not query(c,log) and not c.seatPrice)
response=nil
c.equipped[5]=nil
assert(not query(c,log) and not c.seatPrice)
print("PASS: full kit prices, native validation, conflicts, and missing live seats")
