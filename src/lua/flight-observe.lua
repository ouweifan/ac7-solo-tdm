-- Read-only observers. Never open a room, request a session, or change actor state.
return function(c,out)
    local stage,live,untilTime="menu",true,os.time()+c.seconds+78
    local function valid(x) return x and x:IsValid() end
    local function name(x) return valid(x) and x:GetFName():ToString() or "-" end
    local function cls(x) return valid(x) and name(x:GetClass()) or "-" end
    local function same(x,y) return valid(x) and valid(y) and x:GetAddress()==y:GetAddress() or false end
    local function read(f)
        local ok,v=pcall(f)
        if ok and v~=nil then return tostring(v) end
        return "?"
    end
    local function one(k)
        local a=FindAllOf(k) or {}
        if #a==1 and valid(a[1]) then return a[1] end
    end
    -- The native session tracks the result object and collection. Avoid
    -- observing unrelated object constructors during the end-of-round transition.

    local experiment=dofile(c.dir.."watch-seats.lua")(c,out)
    return function(w,event,tag)
        stage=event.."_"..tag
        if stage=="PRE_"..c.map.tag and c.stopFeedback then c.stopFeedback() end
        c.trace(stage)
        if stage=="POST_menu" then live=false if c.stopEvents then c.stopEvents() end end
        local manager=c.gi.MapChangeManager
        local def=manager.DefaultTransitionDelay
        local cur=manager.CurrentRequestInfo.TransitionDelay
        out("DELAY",stage,cls(cur),cls(def),tostring(same(cur,def)),read(function() return valid(cur) and cls(cur:GetOuter()) or "-" end))
        local function dialogs(t)
            local d=one("DialogManager")
            out("DIALOG",t,cls(d),read(function() return d:GetCurrentDialogID() end),
                read(function() return d:IsDialogStackEmpty() end),read(function() return d:IsDialogOpen(true) end))
        end
        dialogs(stage)
        if stage=="POST_menu" then
            for _,ms in ipairs({500,2000,5000,9000,14000,20000,30000,45000,65000,95000,135000,180000,240000,330000,420000,540000}) do
                ExecuteInGameThreadWithDelay(ms,function()
                    if c.returnChecked or (ms<5000 and os.time()>untilTime+5) then return end
                    local gm=one("NimbusGameMode")
                    if cls(gm)=="AceUIGameMode_C" and c.sys:IsStandalone(gm) then
                        pcall(dialogs,"menu"..ms)
                        if ms>=5000 then
                            local ok=pcall(c.nextRound,c)
                            if not ok then out("POST_READ_FAILED",ms) end
                        end
                    end
                end)
            end
        end
        if tag~=c.map.tag then return end
        local m=c.gs:GetGameMode(w)
        if cls(m)~="AceTeamDeathMatchGameMode_C" or not c.sys:IsStandalone(m) then out("NO_MODE",stage) return end
        local pc=c.gs:GetPlayerController(m,0)
        if not valid(pc) or not pc:IsLocalController() or valid(c.gs:GetPlayerController(m,1)) then return end
        local ms=one("Mission")
        local dialog=one("DialogManager")
        out("LEAVE",stage,read(function() return dialog:IsDialogStackEmpty() end),
            read(function() return dialog:GetCurrentDialogID() end),
            read(function() return dialog:IsDialogOpen(true) end),c.gs:GetTimeSeconds(m),c.gs:GetRealTimeSeconds(m),
            tostring(c.gs:IsGamePaused(m)),read(function() return ms:IsMissionStarted() end))
        out("ROSTER",stage,m.NumPlayers,m.NumBots,m.NumSpectators,m.GameState.PlayerArray:GetArrayNum(),
            #(FindAllOf("NetworkDummyController") or {}),#(FindAllOf("AIPlane") or {}),
            read(function() return pc.Pawn:IsActivated() end),tostring(same(pc.Pawn,m.LocalPlayerPlane)))
        local s=one("MissionStateManager")
        for _,k in ipairs({"MissionStateStack","RequestedMissionStateQueue","InterruptMissionStateQueue"}) do
            out("QUEUE",stage,k,read(function() return s[k]:GetArrayNum() end),read(function()
                local values={}
                s[k]:ForEach(function(_,v) values[#values+1]=cls(v:get()) end)
                return table.concat(values,",")
            end))
        end
        if valid(ms) then
            out("FILTER",stage,read(function() return same(ms,ms:GetCurrentMission(false)) end),
                read(function() return same(ms,ms:GetCurrentMission(true)) end))
        end
        experiment(m,pc,ms,stage)
    end
end
