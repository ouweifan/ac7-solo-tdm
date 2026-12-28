-- Standalone room entry. A new menu context is built for each flight.
local key,stage,signal,dir=...
local getMap=dofile(dir.."map.lua")
local cfg,plane
assert(key:match("^[a-z]+$"))
local function valid(o) return o and o:IsValid() end
local function name(o) return o:GetFName():ToString() end
local function cls(o) return valid(o) and name(o:GetClass()) or "-" end
local function str(x) if type(x)=="userdata" then return x:ToString() end return tostring(x) end
local function one(k)
    local a=FindAllOf(k) or {}
    if #a==1 and valid(a[1]) then return a[1] end
end
local log=dofile(dir.."flight-log.lua")(dir,key)
local function read()
    local f=io.open(dir.."local.txt","r")
    if not f then return "" end
    local s=f:read("*l") or ""
    f:close()
    return s
end
local function context(cfg,plane)
    local gm,gi=one("NimbusGameMode"),one("NimbusGameInstance")
    local sys=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    local gs=StaticFindObject("/Script/Engine.Default__GameplayStatics")
    assert(valid(gm) and valid(gi) and not gi:IsVRMode() and sys:IsStandalone(gm)==true,"standalone")
    assert(gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu" and cls(gm)=="AceUIGameMode_C","menu")
    assert(one("LobbyGameMode"):GetAddress()==gm:GetAddress() and
        one("MultiPlayerGameMode"):GetAddress()==gm:GetAddress(),"mode")
    assert(gi:GetMissionID()==-1 and gi:GetSelectedPlaneID()==-1,"selection")
    local pc=gs:GetPlayerController(gm,0)
    assert(valid(pc) and pc:IsLocalController() and not valid(gs:GetPlayerController(gm,1)) and one("LocalPlayer"),"count")
    for _,k in ipairs({"MultiLobbyWidget","MultiMenuMainWidget","MultiSessionWidget","MultiCreateSessionWidget",
            "MultiQuickMatchWidget","MultiHangarSortieSelectWidget","NetworkDummyController","NimbusPlayerState",
            "TeamDeathMatchGameMode","DeathMatchGameMode","AIPlane","PlayerPlane"}) do
        assert(#(FindAllOf(k) or {})==0,"unexpected "..k)
    end
    assert(one("DialogManager"):IsDialogStackEmpty(),"dialog")
    local ready,state=dofile(dir.."main-ready.lua")(pc)
    log("LOCAL_SCREEN",state)
    assert(ready,"main-menu-required")
    local r=gi.GameInformation.MissionDataTable:FindRow(cfg.row)
    local p=gi.GameInformation.PlaneDataTable:FindRow(plane.row)
    assert(r.MissionID==cfg.id and str(r.MissionStringID)==cfg.tag and r.Category==2 and r.Rule==1 and r.StageNo==cfg.stage and r.bTestMission==false and p.PlaneID==plane.id and str(p.PlaneStringID)==plane.tag,"tables")
    return {map=cfg,plane=plane,gm=gm,gi=gi,pc=pc,sys=sys,gs=gs,log=log,dir=dir}
end
local function inspect(c)
    local gi=c.gi
    dofile(dir.."parts-tables.lua")(c,log,"menu")
    log("MENU",cls(c.gm),cls(c.pc.CheatManager),str(gi.TransitionMapName),str(gi.MainMenuMapName))
    local function describe(k,filter)
        local ty=StaticFindObject("/Script/"..k)
        if not valid(ty) then log("ABSENT",k) return end
        local function keep(key)
            return not filter or key:find("DebugLog") or key:find("DisplayDebug") or key:find("ErrorDelay") or key:find("ShowPause") or key:find("Multiplayer") or key:find("Connectivity") or key=="MakeTransform" or key=="GetTransform" or key=="K2_SetActorLocationAndRotation" or key:find("Map") or key:find("Travel") or key:find("Load") or key:find("Setup") or
                key:find("Level") or key:find("Mission") or key:find("GameMode") or key:find("Session") or
                key:find("StartFrame") or key:find("Transition") or key:find("Tick")
        end
        ty:ForEachProperty(function(p)
            if keep(name(p)) then log("FIELD",k,name(p),cls(p)) end
            if (k=="Nimbus.NimbusGameInstance" and name(p)=="MapChangeManager") or
               k=="Nimbus.NimbusMapChangeManager" or k=="Nimbus.NimbusMapChangeRequestInfo" then
                local ok,offset=pcall(function()return p:GetOffset_Internal()end)
                log("MAP_PROPERTY",k,name(p),ok and offset or "-")
            end
        end)
        if ty:GetFullName():match("^Class ") then
            ty:ForEachFunction(function(fn)
                if keep(name(fn)) then
                    local args={}
                    fn:ForEachProperty(function(p) args[#args+1]=name(p)..":"..cls(p) end)
                    log("FUNCTION",k,name(fn),table.concat(args,","))
                end
            end)
        end
    end
    for _,k in ipairs({"Nimbus.NimbusFadeManager","Nimbus.NimbusMapChangeManager","Nimbus.NimbusPauseManager",
        "Nimbus.NimbusGameMode","Nimbus.TeamDeathMatchGameMode","Nimbus.MultiPlayerGameMode",
        "Nimbus.MultiPlayerInGameWidget","Nimbus.NimbusLevelScriptActor","Nimbus.DebugLog",
        "Nimbus.NimbusEventParser","Nimbus.MissionSetupFrameManager","Nimbus.MissionEventListener",
        "Nimbus.DebugMenuMultiplayerOption","Nimbus.MissionStateManager","Nimbus.NimbusCheatManager",
        "Nimbus.MissionTransitionStateFactory","Nimbus.MissionTransitionStateBase","Nimbus.MissionTransitionState","Nimbus.MissionMultiTransitionState","Nimbus.NimbusLoadingScreenManager",
        "Nimbus.NimbusGameInstance","Nimbus.DialogManager","Nimbus.MissionFadeSoundManager","Nimbus.Mission",
        "Engine.GameSession","Engine.GameMode","Engine.GameModeBase","Engine.GameState"}) do
        local cl=StaticFindObject("/Script/"..k)
        if valid(cl) then log("PARENT",k,cl:GetSuperStruct():GetFullName()) end
        describe(k,k=="Nimbus.NimbusCheatManager")
    end
    describe("Nimbus.NimbusMapChangeRequestInfo",false)
    -- Class metadata at the main menu. No hit, sound or camera hook.
    for _,key in ipairs({"PlayerPlane","RemotePlayerPlane","PlayerPlaneSoundComponent",
        "NimbusSoundManager","NimbusActiveCameraShakeData","NimbusCameraShakePlayDelayData","NimbusCameraShakeData","PlayerPlaneCameraComponent","NimbusPlayerCameraManager","NimbusCameraShake","GameObject"}) do
        describe("Nimbus."..key,false)
    end
    local m=gi.MapChangeManager
    log("LOADERS",cls(m.TravelLoader),cls(m.TransitionLoader),cls(m.CurrentRequestInfo.TransitionDelay),
        cls(m.PendingRequestInfo.TransitionDelay))
    local tested=pcall(function() dofile(dir.."local-schema.lua")(c) end)
    log("TYPE_SCAN",tostring(tested))
    log("READY")
end
local permit=read()
local stamp=permit:match("^TDM445 (%d+)$")
if not stamp then return end
local which,duration=assert(io.open(dir.."round.ini","r")):read("*l"):match("^([1-6]) (%d+)$")
assert(which,"invalid stage")
cfg=getMap(tonumber(which))
local issued,seconds=tonumber(stamp),tonumber(duration)
if seconds~=75 and seconds~=180 and seconds~=300 then return end
if not issued or os.time()<issued or os.time()-issued>120 then return end
-- UE4SS object and travel callbacks have process lifetime. Each bridge owns
-- just a name, never a previous world's controllers or observers.
local handlers,registered={},{}
local function bind(id,install,fn)
    assert(not handlers[id],"duplicate local event "..id)
    handlers[id]=fn
    if registered[id] then return end
    install(function(...)
        local current=handlers[id]
        if current then current(...) end
    end)
    registered[id]=true
end
-- A Lua call that returned normally may still have read no rows.
-- Parse just this invocation, verify six distinct maps, and publish no inferred total.
local function inspectSorties(c,pass)
    local path,tmp=dir.."sorties.tsv",dir.."history-read.tmp"
    local ok,total=pcall(function()
        assert((pass==0 or pass==1) and read()==permit,"inactive")
        local gi,gm=c.gi,c.gm
        assert(valid(gm) and valid(gi) and valid(gi.GameInformation) and valid(c.sys) and c.sys:IsStandalone(gm),"scope")
        assert(cls(gm)=="AceUIGameMode_C" and gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu","world")
        assert(gi:GetMissionID()==-1 and not gi:IsVRMode(),"mission")
        local pc=c.gs:GetPlayerController(gm,0)
        assert(valid(pc) and pc:IsLocalController() and not valid(c.gs:GetPlayerController(gm,1)),"players")
        assert(c.gs:GetGameInstance(gm):GetAddress()==gi:GetAddress(),"instance")
        local old=io.open(path,"rb")
        local start=0
        if old then start=assert(old:seek("end")) old:close() end
        local inspect=assert(package.loadlib(dir.."history-read.dll","observeMenu"))
        local data=string.format("%x %x %x %x %x %u",gi:GetAddress(),gm:GetWorld():GetAddress(),
            gm:GetAddress(),gi:GetClass():GetAddress(),gi.GameInformation:GetAddress(),pass)
        local out=assert(io.open(tmp,"wb"))
        local saved=out:write(data)
        assert(out:close() and saved,"temporary")
        local ran=pcall(inspect)
        assert(os.remove(tmp))
        assert(ran,"reader")
        local f=assert(io.open(path,"rb"))
        assert(f:seek("set",start)==start)
        local block=f:read("*a")
        f:close()
        local index,seen,count,sum=0,{},0,0
        for v in block:gmatch("[^\r\n]+") do
            index=index+1
            if index==1 then assert(tonumber(v:match("^CONTEXT\t(%d+)\t"))==pass,"context")
            elseif index==2 then assert(v=="MENU_OWNER\t1","owner")
            elseif index==3 then assert(v=="STANDALONE\t1\t0\t0\t0","session")
            elseif index==4 then assert(v=="LENGTH\t6","history")
            elseif index<=10 then
                local map,tdm=v:match("^STAGE\t(%d+)\t%d+\t(%d+)$")
                map,tdm=tonumber(map),tonumber(tdm)
                assert(map and map>=1 and map<=6 and not seen[map] and tdm<=99999,"row")
                seen[map]=true
                count,sum=count+1,sum+tdm
            else assert(index==11 and v=="STATUS\t0","status") end
        end
        assert(index==11 and count==6,"incomplete")
        return sum
    end)
    log("HISTORY_SAMPLE",pass==0 and "before" or "after",tostring(ok),ok and tostring(total) or "unknown")
    return ok,ok and total or nil
end
local n,expires=1,issued+550
local pending,finish=false,false
-- Single round. Timers are installed together during map load, never from one another.
-- All callbacks obtain fresh mode/instance references. None advances game state.
local function checkQueue(c,gm,gi)
    if not (valid(gi) and valid(gm) and valid(c.gi) and valid(c.sys) and valid(c.gs)
        and read()==permit and gi:GetAddress()==c.gi:GetAddress() and not gi:IsVRMode()
        and cls(gm)=="AceUIGameMode_C" and c.sys:IsStandalone(gm)
        and gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu"
        and c.gs:GetGameInstance(gm):GetAddress()==gi:GetAddress()
        and not valid(c.gs:GetPlayerController(gm,1))) then return false end
    local tmp=dir.."history-read.tmp"
    local path=dir.."save-queue.tsv"
    local prev=io.open(path,"rb")
    local offset=0
    if prev then offset=assert(prev:seek("end")) prev:close() end
    local query=assert(package.loadlib(dir.."history-read.dll","observeQueue"))
    local request=string.format("%x %x %x",gi:GetAddress(),gm:GetWorld():GetAddress(),gm:GetAddress())
    local f=assert(io.open(tmp,"wb"))
    local ok=f:write(request)
    assert(f:close() and ok)
    local success=pcall(query)
    assert(os.remove(tmp))
    if not success then return false end
    local g=assert(io.open(path,"rb"))
    assert(g:seek("set",offset)==offset)
    local line=g:read("*a")
    g:close()
    return line=="QUEUE\t0\n"
end
local function nextRound(c)
    if not finish or c.round~=n or c.returnChecked then return end
    if c.releaseResult~="released" then c.quietSince=nil return end
    local gm,gi=one("NimbusGameMode"),one("NimbusGameInstance")
    local ok,quiet=pcall(checkQueue,c,gm,gi)
    if not ok or not quiet then
        c.quietSince=nil
        log("SAVE_WAIT",n,ok and "pending-or-unavailable" or "read-error")
        return
    end
    if not c.quietSince then c.quietSince=os.time() return end
    if os.time()-c.quietSince<3 then return end
    local post,total=inspectSorties({gm=gm,gi=gi,sys=c.sys,gs=c.gs},1)
    if not post and not c.retryRead then
        c.retryRead=true
        c.quietSince=nil
        return
    end
    local checked,stillQuiet=pcall(checkQueue,c,gm,gi)
    if not checked or not stillQuiet then c.quietSince=nil return end
    c.returnChecked=true
    handlers={}
    log("RETURN_RESULT",n,tostring(c.finishMs~=nil),tostring(c.departed==true),
        tostring(not c.failed and not c.unhookFailed),c.releaseResult or "unobserved",tostring(post))
    log("SORTIE_PAIR",n,tostring(c.baseline or "unknown"),tostring(total or "unknown"))
    log("PROCESS_END",n)
end
-- A selection is inert until a local menu hotkey. Never parse a travel URL.
local extended=dofile(dir.."hangar.lua")(dir)
local function selected(advance)
    local plan=extended.lineup(issued)
    return getMap(advance and cfg.stage%6+1 or cfg.stage),plan[0],seconds,"hangar",plan
end
-- This is called by timers registered during startup. Only the actual
-- standalone main menu is eligible for profile reads and room creation.
local submit=assert(package.loadlib(dir.."wing.dll","onStandalone"))
local observe=assert(package.loadlib(dir.."wing.dll","onObservation"))
local prepared
local function prepare()
    local map,aircraft,span,route,plan=selected(false)
    local c=context(map,aircraft)
    local ok,base=inspectSorties(c,0)
    assert(ok and base~=nil,"invalid-baseline")
    assert(type(base)=="number" and base>=0 and base<=599994 and base==math.floor(base),"baseline-out-of-range")
    if not checkQueue(c,c.gm,c.gi) then log("SAVE_WAIT",1) return end
    c.baseline=base
    local file=assert(io.open(dir.."plan.tsv","w"))
    file:write(issued," ",map.stage,"\n")
    for i=0,7 do
        local p=plan[i]
        file:write(i," ",p.id," ",p.slot)
        for k=1,8 do file:write(" ",p.parts[k] or 0) end
        file:write("\n")
    end
    file:close()
    prepared={c=c,map=map,aircraft=aircraft,span=span,route=route,plan=plan}
    log("BEFORE_CREATE",base)
    submit()
end
local function ready()
    local f=io.open(dir.."session.tsv","rb")
    if not f then return false end
    local t=f:read("*a")
    f:close()
    assert(not t:find("SUBMITTED\t0",1,true) and not t:find("FAULT") and not t:find("_STOP") and not t:find("STEP\t3\t0"),"host-failed")
    return t:find("READY\t1\t255\t8\t8",1,true)~=nil
end
local function enter(reuse)
    local c=prepared.c
    assert(valid(c.gm) and valid(c.gi) and valid(c.pc) and c.sys:IsStandalone(c.gm))
    assert(c.gs:GetGameInstance(c.gm):GetAddress()==c.gi:GetAddress() and c.pc:IsLocalController())
    assert(c.gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu" and (reuse or c.gi:GetMissionID()==-1))
    assert(not valid(c.gs:GetPlayerController(c.gm,1)) and (reuse or not valid(one("MultiLobbyWidget"))))
    local map,aircraft,span,route,plan=prepared.map,prepared.aircraft,prepared.span,prepared.route,prepared.plan
    cfg,plane,seconds=map,aircraft,span
    log("LOCAL_SOURCE","primary",8,c.baseline)
    log("ROUND",n)
    log("SELECTED",route,n,cfg.stage,seconds,plane.id)
    log("MAP",cfg.tag,cfg.id,cfg.row,cfg.world)
    log("PLANE",plane.id,plane.tag,plane.class)
    log("PRESET",plane.id,plane.slot)
    c.round,c.bind,c.nextRound,c.checkQueue=n,bind,nextRound,checkQueue
    c.lineup=plan
    for i=0,7 do
        local a=plan[i]
        local row=assert(c.gi.GameInformation.PlaneDataTable:FindRow(a.row))
        assert(row.PlaneID==a.id and str(row.PlaneStringID)==a.tag and row.MainWeaponLoadCount==a.main
            and row["SpWeaponLoadCount"..(a.slot+1)]==a.ammo and str(row["SpWeaponID"..(a.slot+1)]):lower()==a.weapon)
        log("FLIGHT_PLAN",i,(i%2==0 and "A" or "B")..(i//2+1),1,a.id,a.slot)
        log("PART_PLAN",i,a.partCost,table.concat(a.parts,","))
    end
    -- Immutable type metadata only. context() and regulation() still run every round.
    if n==1 then inspect(c) else log("REUSE_TYPES",n) end
    c.key=key
    c.seconds=seconds
    dofile(dir.."regulation.lua")(c)
    c.zeroMs=3000+seconds*1000
    log("DURATION",c.seconds,c.zeroMs)
    c.trial=assert(loadfile(dir..key.."-trial.lua"))(dir)
    c.resume=function(nextMenu)
        assert(c.postOpened and not c.unhookFailed and not c.returnChecked and n==c.round)
        local gi=nextMenu.gs:GetGameInstance(nextMenu.gm)
        assert(valid(gi) and gi:GetAddress()==c.gi:GetAddress() and not gi:IsVRMode())
        local marker=assert(io.open(dir.."room.tsv","rb"))
        local pos=assert(marker:seek("end")) marker:close()
        assert(package.loadlib(dir.."wing.dll","restartRound"))()
        marker=assert(io.open(dir.."room.tsv","rb"))
        assert(marker:seek("set",pos)==pos)
        local data=marker:read("*a") marker:close()
        local epoch,why=data:match("REARM_RESULT\t(%d+)\t(%d+)\t")
        local prev,base,total,pid=data:match("POST_HISTORY\t(%d+)\t(%d+)\t(%d+)\t(%d+)")
        log("SORTIE_PAIR",n,base or "?",total or "?",pid or "?")
        assert(tonumber(epoch)==n+1 and tonumber(prev)==n and why=="0","rearm failed "..tostring(why))
        c.returnChecked=true
        handlers={}
        n=n+1
        local plan=extended.lineup(os.time()+n,log)
        nextMenu.log=log
        nextMenu.gi=gi
        nextMenu.sameRoom=true
        log("RETAINED_MISSION",n,gi:GetMissionID(),c.map.id)
        nextMenu.map=getMap(c.map.stage)
        nextMenu.plane=plan[0]
        nextMenu.baseline=tonumber(total)
        prepared={c=nextMenu,map=nextMenu.map,aircraft=plan[0],span=seconds,route="retained",plan=plan}
        enter(true)
    end
    signal("native",c)
    assert(loadfile(dir.."lobby.lua"))(c,signal,reuse)
end
local function update()
    if finish or os.time()>expires or read()~=permit then return end
    if not prepared then
        local gm=one("NimbusGameMode")
        if not valid(gm) or cls(gm)~="AceUIGameMode_C" then return end
        local gs=StaticFindObject("/Script/Engine.Default__GameplayStatics")
        local ok,state=dofile(dir.."main-ready.lua")(gs:GetPlayerController(gm,0))
        log("SCREEN",state)
        if not ok then
            return
        end
        prepare()
    elseif ready() then
        finish=true
        -- Leave the delayed-callback iteration before registering the level's timers.
        ExecuteInGameThread(function()
            local ok,msg=pcall(enter)
            if not ok then log("ERROR",tostring(msg)) signal("fail",tostring(msg)) end
        end)
    else
        observe()
    end
end
for ms=200,33200,1100 do
    ExecuteInGameThreadWithDelay(ms,function()
        if finish then return end
        local ok,msg=pcall(update)
        if not ok then
            log("PREPARE_ERROR",tostring(msg))
            finish=true signal("fail",tostring(msg))
            if prepared then finish=true end
        end
    end)
end
log("LOADED","primary")
