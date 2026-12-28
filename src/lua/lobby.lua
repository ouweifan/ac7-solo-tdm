local c,signal,reuse=...
local dir,gi,gm,log=c.dir,c.gi,c.gm,c.log
local function call(k) return assert(package.loadlib(dir.."wing.dll",k)) end
local function valid(x) return x and x:IsValid() end
local function cls(x) return x:GetClass():GetFName():ToString() end
local function read(n)
    local f=assert(io.open(dir..n,"rb")) local v=f:read("*a") f:close() return v
end
local function localMenu()
    return valid(gm) and valid(gi) and valid(c.pc) and c.pc:IsLocalController() and c.sys:IsStandalone(gm)
        and gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu"
        and c.gs:GetGameInstance(gm):GetAddress()==gi:GetAddress()
end
assert(localMenu())
if not reuse then
local marker=assert(io.open(dir.."local-gi.tmp","wb"))
assert(marker:write(string.format("%x",gi:GetAddress()))) assert(marker:close())
call("prepareRoom")()
assert(os.remove(dir.."local-gi.tmp"))
assert(read("room.tsv"):match("\nSAMPLE\t1\t1\t1\t0\n$"),"no fresh eight-seat room")
end
local sample=call("lobbyRead")
local function snap()
    sample()
    return read("lobby.tmp")
end
local manager
for _,v in ipairs(FindAllOf("UIManagerActor") or {}) do
    if valid(v) then
        log("UI_ACTOR",cls(v))
        local active=v:GetCurrentUIManagerActor()
        if valid(active) then manager=active end
    end
end
assert(valid(manager),"no menu manager")
local last=""
local armed=false
local hangar=dofile(dir.."hangar.lua")(dir)
local function kit(tag)
    call("readKit")()
    local data=read("kit.tmp")
    log("ACTUAL_KIT",tag,data,gi:GetMissionID(),gi:GetSelectedPlaneID(),gi:GetSelectedPlaneSWP())
    local v={}
    for s in data:match("^[^|]+"):gmatch("%-?%d+") do v[#v+1]=tonumber(s) end
    if v[1]~=gi:GetSelectedPlaneID() or v[1]<100 or v[2]~=gi:GetSelectedPlaneSWP() or v[7]>8 then return false end
    local parts={}
    for i=1,v[7] do parts[i]=assert(v[7+i]) end
    local craft=hangar.get(v[1],v[2],parts)
    log("NATIVE_PRESET",craft.id,craft.slot,table.concat(parts,","))
    -- The final native preset is authoritative, even if it changed on
    -- the timed SORTIE screen after opening Bot settings.
    local final,why=hangar.lineup(c.roll,log,craft,c.budget)
    assert(final,why)
    for i=0,7 do c.lineup[i]=final[i] end
    c.plane=craft
    return true
end
local function limit(info)
    local n=tonumber(info:match(" COST=(%d+)"))
    if n==2000 or n==2250 or n==2500 or n==10000 then return n end
    return nil
end
local function arm(info)
    if armed then return end
    local sync,view,mode,stage,rule,size=info:match("^(%d+) (%d+) (%d+) (%d+) (%d+) (%d+)")
    assert(rule=="1" and size=="8","TDM room changed")
    c.map=dofile(dir.."map.lua")(tonumber(stage))
    if gi:GetMissionID()~=c.map.id then return end
    c.budget=limit(info)
    if not c.budget then return end
    c.roll=os.time()+c.round*7919
    armed=true
    c.inRoom=false
    call("localSets")()
    c.readKit=kit
    dofile(dir.."flight-travel.lua")(c)
    call("readyBots")()
    log("SORTIE_ARMED",snap())
    signal("flight",c)
end
local editor
local focused=dofile(dir.."sortie-link.lua")
local opening,queued=0,false
-- The last field is the previous map. Only a fresh room has no
-- previous selection (255). Seat ownership is checked by the host.
local previousStage=reuse and c.map.stage or nil
local function validRules(info,view)
    local last=tonumber(info:match("^2 "..view.." [1-6] 1 8 1 (%d+) "))
    return last==255 or (previousStage~=nil and last==previousStage)
end
local function fullLobby(info)
    if not validRules(info,"[01] 4") then return false end
    local count=0
    for _ in info:gmatch(" 2:%d+") do count=count+1 end
    return count==8
end
local function sortieReady(info)
    return validRules(info,"3 3")
end
local function prepare()
    queued=false
    if armed or c.leaving then return end
    local info=snap()
    if not sortieReady(info) or not localMenu() then return end
    for _,v in ipairs(FindAllOf("MenuBaseWidget") or {}) do
        if valid(v) and cls(v)=="MultiSortie_C" and v:IsVisible() and v:IsEnableControl() then
            arm(info)
            return
        end
    end
end
local function tryPrepare()
    local ok,err=pcall(prepare)
    if not ok then
        log("ROOM_ERROR",tostring(err))
        if armed then signal("fail",tostring(err)) end
    end
end
-- F5 enters the hangar via OpenMenu, which can leave the room mode
-- unchanged. Check the lobby widget itself, never the hangar's preview.
local function lobbyWidget()
    local base
    for _,v in ipairs(FindAllOf("MultiLobbyWidget") or {}) do
        if valid(v) and v:IsVisible() and cls(v)=="MultiMenuLobby_C" then base=v end
    end
    return base
end
local visible
c.scan=function()
    c.inRoom=false
    if armed or c.leaving then return end
    local info=snap()
    if info~=last then log("NATIVE_UI",info) last=info end
    if info:match("^2 [01] 4 ") then
        c.budget=limit(info)
        local w=lobbyWidget()
        c.inRoom=w~=nil and w:IsEnableControl() and opening==0
        if c.rulesTip and not c.rulesTip.blocked and c.inRoom and validRules(info,"[01] 4") then
            local tip=c.rulesTip
            c.rulesTip=nil
            if tip.owner==w:GetAddress() and tip.live() then tip.remove() end
        end
    end
    if c.inRoom~=visible then
        visible=c.inRoom
        log("LOBBY_INPUT",visible)
    end
    if opening>0 then opening=opening-1 end
    if not queued and sortieReady(info) then
        -- flight-travel registers timers. Leave the delayed action first.
        queued=true
        ExecuteInGameThread(tryPrepare)
    end
end
local function saveBots(_,data)
    if not localMenu() or not snap():match("^2 ") then return false,"房间状态已变化" end
    local lines={}
    for l in data:gmatch("[^\r\n]+") do lines[#lines+1]=l end
    local cap=limit(snap())
    if not cap then return false,"请重新确认 ROOM SETTINGS 的 COST 上限" end
    local plan,msg=hangar.plan(lines,os.time(),nil,cap)
    if not plan then return false,msg end
    local file=assert(io.open(dir.."roster.ini","wb"))
    assert(file:write(data)) assert(file:close())
    for i=1,7 do c.lineup[i]=plan[i] end
    log("BOT_LINEUP_SAVED")
    return true
end
c.input=function(k)
    if armed or c.leaving then return end
    local info=snap()
    local room=info:match("^2 [01] 4 ")
    if not room and not (k=="F5" and info:match("^2 2 1 ")) then return end
    if not localMenu() or not valid(manager) then return end
    local base=lobbyWidget()
    if not base then
        if k=="F5" then
            for _,v in ipairs(FindAllOf("MenuBaseWidget") or {}) do
                if valid(v) and v:IsVisible() and cls(v)=="MultiHangarMainWidget_C" and v:IsEnableControl() then
                    local dlg=(FindAllOf("DialogManager") or {})[1]
                    if valid(dlg) and dlg:IsDialogStackEmpty() then manager:OpenMenu(66) end
                    return
                end
            end
        end
        return
    end
    if editor and editor.active() then
        if base:GetAddress()~=editor.owner then editor=nil c.botEditing=false return end
        editor.input(k)
        if not editor.active() then c.botEditing=false editor.remove() editor=nil end
        return
    end
    local dlg=(FindAllOf("DialogManager") or {})[1]
    if opening>0 or not base:IsEnableControl() or not valid(dlg) or not dlg:IsDialogStackEmpty() then return end
    if k=="F5" then opening=3 c.inRoom=false manager:OpenMenu(23)
    elseif k=="F6" or focused(base,k,fullLobby(info)) then
        local cap=limit(info)
        local okBudget,budgetError=nil,"请重新确认 ROOM SETTINGS 的 COST 上限"
        if cap then okBudget,budgetError=hangar.lineup(os.time(),nil,nil,cap) end
        if not okBudget then
            log("COST_LIMIT",budgetError)
            if not (c.rulesTip and c.rulesTip.owner==base:GetAddress() and c.rulesTip.live()) then
                c.rulesTip=dofile(dir.."hangar-screen.lua")(c,base,nil,true)
            end
            c.rulesTip.status(budgetError.."    /    F8   BOT SETUP")
            c.rulesTip.blocked=true
            return
        end
        if not validRules(info,"[01] 4") then
            log("SORTIE_WAIT",info)
            if c.rulesTip and c.rulesTip.owner==base:GetAddress() and c.rulesTip.live() then return end
            local tip=dofile(dir.."hangar-screen.lua")(c,base,nil,true)
            tip.status("本地房间需要 8 人团队殊死战。请检查 ROOM SETTINGS，或按 F4 返回主菜单重建。")
            c.rulesTip=tip
            return
        end
        if c.rulesTip and c.rulesTip.owner==base:GetAddress() and c.rulesTip.live() then c.rulesTip.remove() end
        c.rulesTip=nil
        opening=4
        log("SORTIE_CONFIRM",k)
        c.inRoom=false
        manager:OpenMenu(36)
    elseif k=="F8" then
        if c.rulesTip and c.rulesTip.owner==base:GetAddress() and c.rulesTip.live() then c.rulesTip.remove() end
        c.rulesTip=nil
        editor=dofile(dir.."bots.lua")(c,base,saveBots,false)
        editor.input(k)
        c.botEditing=editor.active()
        log("BOT_MENU")
    end
end
call("localSets")()
local state=snap()
log("NATIVE_OPEN",cls(manager),state)
assert(state:match("^2 ") and valid(manager))
if not reuse then manager:OpenMenu(66) log("OPENED",66) else log("ROOM_REUSED",c.round,state) end
