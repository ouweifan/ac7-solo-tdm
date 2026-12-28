-- Run in standalone Lua 5.4 from this directory. Never loaded by AC7.
local lobby=assert(loadfile("lobby.lua"))

local state="2 0 4 5 1 8 1 255 COST=2250 "
local screen,controls=true,true
local function yes()return true end
local function forbidden()error("unexpected preview read or dispatch")end
local function blank()end
local count,seen,opened=0,0,0
local function actor(kind)
    local a={IsValid=yes,IsEnableControl=function()return controls end,IsVisible=function()return screen end}
    a.GetClass=function()return {GetFName=function()return {ToString=function()return kind end}end}end
    a.GetAddress=function()return 123 end
    a.GetCurrentUIManagerActor=function()return a end
    a.OpenMenu=function(_,id) opened=id end
    a.IsDialogStackEmpty=yes
    return a
end
local ui=actor('UIManagerActor_C')
local active=actor('MultiMenuLobby_C')
local gi=actor("instance")
gi.GetMissionID=forbidden
gi.GetSelectedPlaneID=forbidden
gi.GetSelectedPlaneSWP=forbidden
local gm=actor('mode')
gm.GetWorld=function() return {GetFullName=function()return "World /Game/UI/Menu/Menu.Menu"end}end
local c={gi=gi,gm=gm,gs={GetGameInstance=function()return gi end},sys={IsStandalone=yes},
    pc={IsValid=yes,IsLocalController=yes},dir="./",log=blank}
function FindAllOf(name)
    if name=="UIManagerActor" or name=="DialogManager" then return {ui} end
    if name=="MultiLobbyWidget" then seen=seen+1 return {active} end
    forbidden()
end
ExecuteInGameThread=forbidden
ExecuteInGameThreadWithDelay=forbidden
package.loadlib=function() return blank end
os.remove=yes
local orig=dofile
dofile=function(path)
    if path:match("hangar%-screen") then return function()
        count=count+1
        return {owner=123,status=blank,live=yes,remove=function()count=count-1 end}
    end end
    return orig(path)
end
io.open=function(path)
    return {write=yes,close=yes,read=function()
        return path:match("room.tsv") and "\nSAMPLE\t1\t1\t1\t0\n" or state
    end}
end
c.map={stage=5} c.round=2 c.sameRoom=true
lobby(c,forbidden,true)
c.scan() assert(c.inRoom)
c.input("F5") assert(opened==23)
screen=false
for i=1,350 do c.scan() assert(not c.inRoom) end
state="2 2 1 6 1 2 1 255 COST=2250 "
local old=seen
for i=1,350 do c.scan() c.input("RETURN") assert(not c.inRoom) end
assert(seen==old)
state="2 0 4 6 1 2 1 255 COST=2250 " screen=true
c.scan()
c.input("F6") c.input("F6")
assert(count==1 and opened==23)
state="2 0 4 6 1 8 1 4 COST=2250 "
c.scan() c.input("F6") assert(count==1 and opened==23)
state="2 0 4 6 1 8 1 5 COST=2250 "
c.scan() assert(count==0 and c.inRoom)
local label,help=actor('item'),actor('help')
active.ItemList={{ItemText="MultiLobbyRoomaction_Select_Sortie",DescriptionText="MultiLobbyRoomaction_Description_Sortie",bIsItemLocked=true,DialogID=0}}
active.UmgList={{UmgItemText=label}}
active.UmgDescriptionText=help
label.GetText=function()return "SORTIE"end
local description="not enough players"
help.GetText=function()return description end
active.ItemList[1].DescriptionText="MultiLobbyRoomaction_Description_Playershortagecommon"
state=state..string.rep(" 2:0",7)
c.input("RETURN") assert(opened==23)
state=state.." 2:1"
description="hangar"
c.input("RETURN") assert(opened==23)
description="not enough players"
c.input("RETURN") assert(opened==36)

print('PASS: room eligibility and SORTIE focus after return')
