-- Fixed local map and a real player start tag. No server, matchmaking, or travel options.
return function(c)
    local gi,gm,pc=c.gi,c.gm,c.pc
    local row=assert(gi.GameInformation.MissionDataTable:FindRow(c.map.row))
    local raw=row.MissionStringID
    local tag=type(raw)=="userdata" and raw:ToString() or tostring(raw)
    local pkg=dofile(c.dir.."mission-path.lua")(c.map,row.MissionID,tag,
        row.Category,row.Rule,row.StageNo,row.bTestMission)
    local function valid(x) return x and x:IsValid() end
    local function name(x) return x:GetFName():ToString() end
    local function cls(x) return valid(x) and name(x:GetClass()) or "-" end
    local function read(fn)
        local ok,x=pcall(fn)
        if ok and x~=nil then return tostring(x) end
        return "?"
    end
    local function out(...)
        local label=select(1,...)
        if type(label)=="string" and label:match("ERROR$") then c.failed=true end
        local f=assert(io.open(c.dir..c.key..".tsv","a"))
        f:write(os.time(),"\t",table.concat({...},"\t"),"\n")
        f:close()
    end
    local labels={["World /Game/UI/Menu/Menu.Menu"]="menu",[c.map.world]=c.map.tag,
        ["World /Game/Maps/Transition/Transition.Transition"]="transition"}
    local function worlds(obj)
        if not valid(obj) then return "-" end
        return read(function() return obj.CachedWorlds:GetArrayNum() end)
    end
    local function cache(point)
        local manager=gi.MapChangeManager
        out("MAP_MANAGER",point,cls(manager),read(function()
            return tostring(manager.GameInstance:GetAddress()==gi:GetAddress())
        end),cls(manager.DefaultTransitionDelay),cls(manager.TransitionLoader),cls(manager.TravelLoader))
        local transition=manager.TransitionLoader.Cache
        local travel=manager.TravelLoader.Cache
        out("CACHE",point,gi:GetMissionID(),gi:GetSelectedPlaneID(),cls(manager.CurrentRequestInfo.TransitionDelay),
            cls(manager.PendingRequestInfo.TransitionDelay),worlds(transition.MainWorldContainer),
            worlds(travel.MainWorldContainer),worlds(travel.SubWorldContainer),
            valid(travel.PlayerPlaneClass) and name(travel.PlayerPlaneClass) or "-",
            read(function() return travel.PreloadAssets:GetArrayNum() end))
    end
    local function snapshot(w,point)
        local mode=c.gs:GetGameMode(w)
        assert(valid(mode) and c.sys:IsStandalone(mode)==true and labels[w:GetFullName()],"not local")
        local pilot=c.gs:GetPlayerController(mode,0)
        assert(not valid(c.gs:GetPlayerController(mode,1)) and (not valid(pilot) or pilot:IsLocalController()),"not single")
        out("MODE",point,cls(mode),read(function() return mode:GetMatchState():ToString() end),
            read(function() return mode.bDelayedStart end),read(function() return c.gs:IsGamePaused(mode) end),
            read(function() return mode.PrimaryActorTick.bTickEvenWhenPaused end),
            read(function() return mode.PrimaryActorTick.bCanEverTick end),
            read(function() return mode.PrimaryActorTick.TickGroup end))
        if cls(mode)~="AceTeamDeathMatchGameMode_C" then return end
        local p=mode.LocalPlayerPlane
        local active={}
        for _,v in ipairs(FindAllOf("MissionStateBase") or {}) do
            if valid(v) then active[#active+1]=cls(v) end
        end
        out("FLIGHT",point,mode.NumPlayers,mode.NumBots,cls(p),valid(p) and tostring(p:IsActivated()) or "-",
            cls(mode.InGameHudWidget),read(function() return mode.InGameHudWidget.Visibility end),
            #active>0 and table.concat(active,",") or "-")
    end
    local watch=dofile(c.dir.."flight-observe.lua")(c,out)
    local alive,deadline=true,os.time()+c.seconds+145
    local oldMode
    local function verifyReturn(w)
        if not oldMode or valid(oldMode) or not valid(w) or labels[w:GetFullName()]~="menu" then return false end
        local menu=c.gs:GetGameMode(w)
        if not valid(menu) or cls(menu)~="AceUIGameMode_C" or not c.sys:IsStandalone(menu) or
            valid(c.gs:GetPlayerController(menu,1)) then return false end
        local current=c.gs:GetGameInstance(menu)
        if not valid(current) or not valid(gi) or current:GetAddress()~=gi:GetAddress() then return false end
        if c.releaseResult=="released" then return true end
        -- afterMenu checks the save queue independently. The history reader
        -- cannot authorize this transition because it requires the stock table.
        local path=c.dir.."room.tsv"
        local f=assert(io.open(path,"rb"))
        local pos=assert(f:seek("end"))
        f:close()
        c.releaseResult="unconfirmed"
        assert(package.loadlib(c.dir.."wing.dll","afterMenu"))()
        local g=assert(io.open(path,"rb"))
        assert(g:seek("set",pos)==pos)
        local added=g:read("*a")
        g:close()
        if added:find("LOBBY_RETURN\t1\t8\t0",1,true) and c.onLobby and not c.postOpened then
            c.safeSamples=(c.safeSamples or 0)+1
            if c.safeSamples>=2 then c.postOpened=true ExecuteInGameThread(function() c.onLobby(w) end) end
        end
        local released=added:match("MENU_RELEASE\t([01])[\r\n]+$")
        if released=="1" then
            c.releaseResult="released"
        elseif released=="0" then c.releaseResult="retained" end
        return released=="1"
    end
    local function listener(stage)
        return function(_,arg)
            if not alive then return end
            if os.time()>deadline then
                -- A player can remain on the native end screens. Observe the eventual
                -- return only for the very same GI and only when it is standalone.
                if stage~="POST" or not oldMode then return end
                local ok,match=pcall(function()
                    local w=arg:get()
                    if not valid(w) or labels[w:GetFullName()]~="menu" then return false end
                    local mode=c.gs:GetGameMode(w)
                    return valid(mode) and cls(mode)=="AceUIGameMode_C" and c.sys:IsStandalone(mode)
                        and valid(gi) and c.gs:GetGameInstance(mode):GetAddress()==gi:GetAddress()
                        and not valid(c.gs:GetPlayerController(mode,1))
                end)
                if not ok or not match then return end
            end
            local ok,err=pcall(function()
                local w=arg:get()
                local tag=valid(w) and labels[w:GetFullName()]
                if not tag then
                        alive=false out("STOP","unknown map") return
                end
                out(stage,tag)
                if not c.actualKit and not oldMode then
                    c.actualKit=c.readKit(stage.."_"..tag)
                    if tag==c.map.tag then assert(c.actualKit,"empty native loadout") end
                end
                local point=stage.."_"..tag
                cache(point)
                watch(w,stage,tag)
                if stage=="POST" then
                    snapshot(w,point)
                    if tag==c.map.tag then oldMode=c.gs:GetGameMode(w) end
                    if tag=="menu" then
                        alive=false
                        for _,ms in ipairs({2500,6500,12000,17000,24000,37000,51000,74000,105000,150000,200000,270000,370000,480000}) do
                            ExecuteInGameThreadWithDelay(ms,function()
                                if c.releaseResult=="released" or c.returnChecked or c.postOpened then return end
                                local ok,called=pcall(verifyReturn,w)
                                out("MENU_CHECK",ms,tostring(ok),tostring(ok and called==true),c.releaseResult or "not-attempted")
                            end)
                        end
                        out("END")
                    end
                end
            end)
            if not ok then out("HOOK_ERROR",tostring(err)) end
        end
    end
    assert(c.sys:IsStandalone(gm) and pc:IsLocalController(),"standalone")
    local dest=pkg.."#TeamPlayer0"
    assert(dest==string.format("/Game/Maps/Multiplayer/mp%02d/td%02d#TeamPlayer0",c.map.stage,c.map.stage))
    c.trial(c,out,"init",gm,pc)
    c.trace=dofile(c.dir.."flight-trace.lua")(c,out)
    cache("before")
    snapshot(gm:GetWorld(),"before")
    local function checkpoint(tag)
        out("TRAVEL_STEP",c.round,tag)
    end
    checkpoint("bind")
    c.bind("travel-pre",RegisterLoadMapPreHook,listener("PRE"))
    c.bind("travel-post",RegisterLoadMapPostHook,listener("POST"))
    checkpoint("bound")
    -- The init trial already sampled the menu. Revalidate ownership after installing callbacks.
    assert(valid(gm) and valid(gi) and valid(pc) and pc:IsLocalController() and c.sys:IsStandalone(gm))
    assert(c.gs:GetGameInstance(gm):GetAddress()==gi:GetAddress() and gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu")
    assert(gi:GetMissionID()==c.map.id)
    checkpoint("native-select")
    assert(c.round>=1 and c.map.stage>=1 and c.map.stage<=6 and c.sys:IsStandalone(gm) and pc:IsLocalController())
    local cleanup=assert(package.loadlib(c.dir.."wing.dll","releaseRoom"))
    local commit=assert(package.loadlib(c.dir.."wing.dll","commitTravel"))
    local report=c.dir.."room.tsv"
    local level=assert(FName(dest))
    out("LOCAL_ROOM",8)
    out("MAP_PACKAGE",c.map.row,c.map.id,c.map.tag,pkg)
    out("REQUEST","NativeSortie",dest)
    local pre=assert(io.open(report,"rb"))
    local offset=assert(pre:seek("end"))
    pre:close()
    commit()
    local post=assert(io.open(report,"rb"))
    assert(post:seek("set",offset)==offset)
    local accepted=post:read("*a")
    post:close()
    if accepted~="TRAVEL_CONFIRMED\t1\n" then cleanup() error("primary travel not confirmed") end
    -- Original multiplayer sortie selection owns the travel request.
    out("RETURN")
    cache("after")
    ExecuteInGameThreadWithDelay(12000,function()
        if not alive then return end
        local ok,err=pcall(function()
            local t=FindAllOf("NimbusGameMode") or {}
            if #t==1 and valid(t[1]) and valid(t[1]:GetWorld()) then
                local w=t[1]:GetWorld()
                if labels[w:GetFullName()] then cache("later") snapshot(w,"later") end
            end
        end)
        if not ok then out("ERROR",tostring(err)) end
    end)
end
