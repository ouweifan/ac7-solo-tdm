-- Listen to exposed callbacks in one local map load. No replacements.
return function(c,out)
    local live,untilTime,stage,count=true,os.time()+c.seconds+78,"menu",0
    local core,level={},{}
    local function valid(o) return o and o:IsValid() end
    local function name(o) return o:GetFName():ToString() end
    local function cls(o) return valid(o) and name(o:GetClass()) or "-" end
    local function value(v)
        if not v then return "-" end
        local ok,x=pcall(function() return v:get() end)
        if ok and (type(x)=="number" or type(x)=="boolean") then return tostring(x) end
        return "-"
    end
    local function read(fn)
        local ok,x=pcall(fn)
        if ok and x~=nil then return tostring(x) end
        return "?"
    end
    local function mark(event,subject,first,second)
        local mapClass=c.map.tag.."_C"
        local entry
        if event=="before_begin" then
            if subject==mapClass then entry="atMapBegin"
            elseif subject=="AceTeamDeathMatchGameMode_C" then entry="atModeBegin"
            elseif subject=="Radio_TeamDeathMatchPlayByPlay_C" then entry="atAnnouncer"
            elseif subject=="MultiMissionUIActor_C" then entry="atOverlay" end
        end
        if entry then
            local success=pcall(function() assert(package.loadlib(c.dir.."wing.dll",entry))() end)
            if not success then out("MAP_LOAD_FAILED",entry) end
        end
        if event==(mapClass..".OnReadyToPlay") and subject==mapClass then
            local ok=pcall(function()
                assert(package.loadlib(c.dir.."wing.dll","atMapReady"))()
                local w=c.gi:GetWorld()
                local l=w.PersistentLevel
                out("MAP_CLASSES",cls(w),cls(l),cls(l.LevelScriptActor),cls(l.WorldSettings))
            end)
            if not ok then out("MAP_NO_CLASS") end
        end
        if c.flameTick and event=="common_TeamDeathMatch_C.ReceiveTick" and stage=="POST_"..c.map.tag then c.flameTick() end
        if c.departureTick and event=="common_TeamDeathMatch_C.ReceiveTick" and stage=="POST_"..c.map.tag then c.departureTick() end
        if c.sample then c.sample(event,stage,subject,first) end
        if event:match("%.ReceiveTick$") or count>=240 then return end
        count=count+1
        local mc=c.gi.MapChangeManager
        out("EVENT",count,stage,event,subject,first or "-",second or "-",
            cls(mc.CurrentRequestInfo.TransitionDelay),cls(mc.PendingRequestInfo.TransitionDelay))
    end
    local function hook(bucket,path,label)
        if bucket[path] then return end
        local ok,a,b=pcall(RegisterHook,path,function(ctx,a1,a2)
            if not live or os.time()>untilTime then return end
            local good,err=pcall(function() mark(label,cls(ctx:get()),value(a1),value(a2)) end)
            if not good then out("NOTICE_ERROR",label,tostring(err)) end
            if (stage=="PRE_menu" or (stage=="PRE_transition" and c.actualKit)) and c.opening and (label=="Engine.GameModeBase.HandleStartingNewPlayer" or
                label=="Engine.GameMode.ReadyToStartMatch") then
                local ok,reason=pcall(function() c.opening(ctx:get(),label) end)
                if not ok then out("SETUP_ERROR",label,tostring(reason)) end
            end
        end)
        if ok and type(a)=="number" and type(b)=="number" and (a>=0 or b>=0) then
            bucket[path]={a,b}
            out("LISTEN",label,path)
        else out("UNAVAILABLE",label,path) end
    end
    local function clear(bucket)
        for path,ids in pairs(bucket) do
            local ok=pcall(UnregisterHook,path,ids[1],ids[2])
            if not ok then c.unhookFailed=true end
            out("REMOVE",path,tostring(ok))
        end
    end
    local function watch(k,names)
        for n in names:gmatch("%S+") do
            local path="/Script/"..k..":"..n
            if valid(StaticFindObject(path)) then hook(core,path,k.."."..n)
            else out("MISSING_FUNCTION",path) end
        end
    end
    -- The native result path needs no reflected end-match event handlers.
    watch("Engine.GameModeBase","HandleStartingNewPlayer")
    watch("Engine.GameMode","ReadyToStartMatch")
    local interest={
        AceTeamDeathMatchGameMode_C=true,[c.map.tag.."_C"]=true,common_TeamDeathMatch_C=true,
        Radio_TeamDeathMatchPlayByPlay_C=true,MP_IGC_TDM_Intro_A_C=true,
        MissionSetupFrameManager=true,MultiMissionUIActor_C=true
    }
    local function begin(ctx)
        if not live or os.time()>untilTime then return end
        local a=ctx:get()
        local k=cls(a)
        if not interest[k] or (stage~="PRE_menu" and not (c.actualKit and stage=="PRE_transition")) then return end
        local ok,err=pcall(function()
            mark("before_begin",k)
            out("TICK_FLAGS",k,a.PrimaryActorTick.TickGroup,tostring(a.PrimaryActorTick.bCanEverTick),tostring(a:IsActorTickEnabled()))
            if k=="common_TeamDeathMatch_C" then c.common=a end
            a:GetClass():ForEachFunction(function(fn)
                local key=name(fn)
                if not ((k=="common_TeamDeathMatch_C" and key=="ReceiveTick") or
                    (k==c.map.tag.."_C" and key=="OnReadyToPlay")) then return end
                local path=fn:GetFullName():match("^Function (.+)$")
                if path and path:sub(1,6)=="/Game/" then hook(level,path,k.."."..key) end
            end)
        end)
        if not ok then out("BEGIN_ERROR",k,tostring(err)) end
    end
    c.bind("trace",RegisterBeginPlayPreHook,begin)
    local function state(markName)
        local modes=FindAllOf("TeamDeathMatchGameMode") or {}
        if #modes~=1 or not valid(modes[1]) then return end
        local m=modes[1]
        if cls(m)~="AceTeamDeathMatchGameMode_C" or not c.sys:IsStandalone(m) then return end
        local u=m.InGameHudWidget
        local missions=FindAllOf("Mission") or {}
        out("OBS",markName,c.gs:GetTimeSeconds(m),c.gs:GetRealTimeSeconds(m),tostring(m:IsActorTickEnabled()),
            tostring(c.gs:IsGamePaused(m)),m:GetMatchState():ToString(),m.GameState.PlayerArray:GetArrayNum(),
            read(function() return u.StartPanel.Visibility end),read(function() return u.RemainingTime.Visibility end),
            read(function() return u.RemainingTimeTextBlock:GetText():ToString() end),
            read(function() return missions[1]:IsMissionStarted() end),
            cls(c.gi.MapChangeManager.CurrentRequestInfo.TransitionDelay))
    end
    c.observeState=state
    local function step(point)
        stage=point
        mark("map",point)
        if point=="PRE_"..c.map.tag then c.common=nil end
        if point==("POST_"..c.map.tag) then state(point)
        elseif point==("PRE_"..c.map.tag) then state(point) clear(level)
        elseif point=="POST_menu" then live=false clear(core) end
    end
    local e=StaticFindObject("/Script/Nimbus.EMissionCondition_MultiplayerEvent")
    if valid(e) then e:ForEachName(function(k,v) out("ENUM",k:ToString(),v) end) end
    return step
end
