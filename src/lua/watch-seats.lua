-- Local TDM bot controllers. Every state and possessed aircraft is created by UE/AC7.
-- No assignments to PlayerArray, numeric counts, user data, faction or scores.
return function(c,out)
    local gs=c.gs
    local validate=dofile(c.dir.."maps-anchors.lua")
    local klass=StaticFindObject("/Script/AIModule.AIController")
    local defaults=StaticFindObject("/Script/AIModule.Default__AIController")
    local function valid(v) return v and v:IsValid() end
    local function id(v) return valid(v) and v:GetAddress() or nil end
    local function same(a,b) return id(a)~=nil and id(a)==id(b) end
    local function name(x) return x:GetFName():ToString() end
    local function cls(x) return valid(x) and name(x:GetClass()) or "-" end
    local function actors(m,ty)
        local entries,result={},{}
        gs:GetAllActorsOfClass(m,ty,entries)
        for _,e in ipairs(entries) do
            local a=e:get()
            if valid(a) then result[#result+1]=a end
        end
        return result
    end
    local ambient,seal=dofile(c.dir.."map-controllers.lua")(c.map.stage)
    local function describeActor(actor)
        local pawn=actor.Pawn
        return {controller=cls(actor),origin=actor:GetFullName():match(" /Game/([^:]+):PersistentLevel%.") or "unknown",
            exact=same(actor:GetClass(),klass),state=valid(actor.PlayerState) and true or false,
            wants=actor.bWantsPlayerState,pawn=cls(pawn),pawnId=id(pawn),id=id(actor)}
    end
    local function participants(m,raw)
        local entries=raw or actors(m,klass)
        local accepted=0
        for _,actor in ipairs(entries) do
            if not ambient(describeActor(actor)) then accepted=accepted+1 end
        end
        if raw then seal() end
        out("CONTROLLER_COUNTS",raw and "entry" or "verify",#entries,#entries-accepted,accepted)
        return accepted
    end
    local function position(x)
        local v=x:K2_GetActorLocation()
        return {X=v.X,Y=v.Y,Z=v.Z}
    end
    local function distance(a,b)
        return math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2)
    end
    local function safe(m,pc,ms)
        assert(cls(m)=="AceTeamDeathMatchGameMode_C" and gs:GetGameMode(m):GetAddress()==id(m))
        assert(m:GetWorld():GetFullName()==c.map.world)
        assert(c.sys:IsStandalone(m) and same(gs:GetGameInstance(m),c.gi) and c.gi:GetMissionID()==c.map.id)
        assert(pc:IsLocalController() and same(gs:GetPlayerController(m,0),pc) and not valid(gs:GetPlayerController(m,1)))
        assert(same(pc.Pawn,m.LocalPlayerPlane) and same(pc.Pawn,ms.PlayerPlane))
        assert(same(pc.Pawn.PlayerState,pc.PlayerState) and same(pc.Pawn:GetController(),pc))
        assert(pc.PlayerState.bIsABot==false and m.NumPlayers==1 and m.NumSpectators==0)
    end
    local pending,seen,attempted=nil,nil,false
    local slots,byState={},{}
    assert(valid(klass) and valid(defaults) and defaults.bWantsPlayerState==false,"controller default")
    c.bind("/Script/AIModule.AIController",function(fn) NotifyOnNewObject("/Script/AIModule.AIController",fn) end,function(v)
        if not pending or seen or not valid(v) or same(defaults,v) or not same(v:GetClass(),klass) then return end
        if not v:GetFullName():match(c.map.controllerPattern) then return end
        if v.bWantsPlayerState~=false then return end
        seen=id(v)
        v.bWantsPlayerState=true
        out("CONSTRUCT",pending,tostring(v.bWantsPlayerState),tostring(defaults.bWantsPlayerState))
    end)
    local function bind(i,a,point)
        assert(valid(a.PlayerState) and cls(a.PlayerState)=="NimbusPlayerState" and not byState[id(a.PlayerState)])
        assert(valid(a.Pawn) and same(a.Pawn:GetController(),a) and same(a.Pawn.PlayerState,a.PlayerState))
        assert(same(a.PlayerState:GetOwner(),a) and a.PlayerState.bIsABot==(i~=0) and not a.PlayerState.bIsSpectator)
        assert(distance(position(a.Pawn),point)<1)
        for _,slot in pairs(slots) do assert(slot.pawn~=id(a.Pawn) and slot.controller~=id(a)) end
        slots[i]={controller=id(a),pawn=id(a.Pawn),state=id(a.PlayerState),pos=point}
        byState[id(a.PlayerState)]=i
    end
    c.slots=slots
    c.ueTable=dofile(c.dir.."ue-table.lua")(c,out)
    local activate=dofile(c.dir.."maps-aircraft.lua")(c,out)
    local function audit(m,pc,ms,stage)
        safe(m,pc,ms)
        local human,bots,active=0,0,0
        local checked,planes={},{}
        m.GameState.PlayerArray:ForEach(function(_,entry)
            local s=entry:get()
            local i=byState[id(s)]
            assert(i and not checked[i],"unexpected player state")
            checked[i]=true
            local a=s:GetOwner()
            local p=a.Pawn
            planes[i]=p
            assert(slots[i].controller==id(a) and slots[i].pawn==id(p) and slots[i].state==id(s))
            assert(same(a.PlayerState,s) and same(p.PlayerState,s) and same(p:GetController(),a))
            assert(s.bIsABot==(i~=0) and not s.bIsSpectator and same(a,pc)==(i==0))
            if i==0 then human=human+1 else bots=bots+1 end
            if p:IsActivated() then active=active+1 end
            out("SLOT",stage,i,cls(a),cls(s),tostring(s.bIsABot),cls(p),tostring(p:IsAlive()),
                tostring(p:IsActivated()),string.format("%.3f",distance(position(p),slots[i].pos)))
        end)
        out("TOTAL",stage,human,bots,active,m.GameState.PlayerArray:GetArrayNum(),participants(m),
            m.NumPlayers,m.NumBots,m.NumSpectators,tostring(gs:IsGamePaused(m)),tostring(ms:IsMissionStarted()),
            m.InGameHudWidget.Visibility,tostring(defaults.bWantsPlayerState))
        assert(human==1 and bots==7 and m.GameState.PlayerArray:GetArrayNum()==8 and participants(m)==7)
        activate.inspect(m,pc,ms,planes,stage)
        return planes
    end
    -- Create both states and aircraft before the mode enters BeginPlay.
    local staged,finished,deadline={},false,os.time()+120
    local function inspect(m,phase)
        local w=m:GetWorld()
        assert(w:GetFullName()==c.map.world)
        assert(c.sys:IsStandalone(m) and same(gs:GetGameInstance(m),c.gi) and c.gi:GetMissionID()==c.map.id)
        assert(same(m,gs:GetGameMode(w)) and valid(m.GameState))
        local pc=gs:GetPlayerController(m,0)
        assert(valid(pc) and pc:IsLocalController() and not valid(gs:GetPlayerController(m,1)))
        out("OPENING",phase,m:GetMatchState():ToString(),m.NumPlayers,m.NumBots,m.NumSpectators,
            m.GameState.PlayerArray:GetArrayNum(),cls(pc),cls(pc.Pawn),cls(m.LocalPlayerPlane),
            cls(m.InGameHudWidget),tostring(gs:IsGamePaused(m)))
        return pc,w
    end
    local controllers,team,all,initial,attemptedEarly={},{},nil,nil,false
    local planned={}
    local init=assert(package.loadlib(c.dir.."wing.dll","initBot"))
    local function register(m,w,pc,ai,i)
        assert(not valid(ai.Pawn) and cls(ai)=="AIController" and same(ai:GetClass(),klass))
        local state=ai.PlayerState
        assert(valid(state) and state.bIsABot and not state.bIsSpectator and same(state:GetOwner(),ai))
        assert(same(gs:GetGameMode(ai),m) and same(gs:GetGameInstance(ai),c.gi) and c.sys:IsStandalone(ai))
        assert(same(w,ai:GetWorld()) and same(w,m:GetWorld()) and (not valid(pc.Pawn) and not valid(m.LocalPlayerPlane)))
        assert(m.NumPlayers==1 and m.NumSpectators==0 and m.NumBots==i-1 and not valid(gs:GetPlayerController(m,1)))
        assert(m:GetMatchState():ToString()=="EnteringMap" and m.GameState.PlayerArray:GetArrayNum()==8)
        local f=assert(io.open(c.dir.."transfer.tmp","wb"))
        local row={id(m),id(w),id(c.gi),id(pc),id(ai),id(state),id(klass),id(defaults),i}
        for n=1,9 do assert(row[n] and row[n]~=0 and f:write(string.format("%x ",row[n]))) end
        assert(f:close())
        local ok,why=pcall(init)
        if ok and i==7 then
            local file=io.open(c.dir.."transfer.tmp","rb")
            if file then
                local data=file:read("*a")
                file:close()
                local tags=data and data:match("\nTEAMS ([0-7]+)\n$")
                local used={}
                if tags and #tags==8 and tags:sub(1,1)=="0" then
                    for k=0,7 do
                        local t=tonumber(tags:sub(k+1,k+1))
                        if used[t] or t%2~=k%2 or not team[t] or team[t].InTeamA~=(k%2==0) then planned={} break end
                        used[t],planned[k]=true,t
                    end
                end
            end
            out("PLAN_SOURCE",planned[7] and "native" or "refused")
        end
        assert(os.remove(c.dir.."transfer.tmp"))
        assert(ok,why)
        out("ENGINE_INIT",i,m.NumPlayers,m.NumBots,m.NumSpectators,m.GameState.PlayerArray:GetArrayNum(),
            tostring(same(ai.PlayerState,state)),tostring(valid(ai.Pawn)),tostring((not valid(pc.Pawn) and not valid(m.LocalPlayerPlane))))
        assert(same(state,ai.PlayerState) and same(ai,state:GetOwner()) and state.bIsABot and not valid(ai.Pawn))
        assert(m.NumPlayers==1 and m.NumSpectators==0 and m.GameState.PlayerArray:GetArrayNum()==8)
        assert(m.NumBots==i or (i==1 and m.NumBots==0))
        return m.NumBots==i
    end
    c.opening=function(m,label)
        if finished or os.time()>deadline or cls(m)~="AceTeamDeathMatchGameMode_C" then return end
        local pc,w=inspect(m,label)
        if label=="Engine.GameMode.ReadyToStartMatch" then
            local bound=0
            for i=1,7 do
                local a=controllers[i]
                if valid(a) and valid(a.Pawn) and slots[i] and slots[i].pawn==id(a.Pawn) then bound=bound+1 end
            end
            if attemptedEarly and c.engineBots then c.ueTable.observe(m,"ready",0) end
            out("READY_BOUND",bound,cls(pc.Pawn),cls(m.LocalPlayerPlane))
        end
        if label~="Engine.GameModeBase.HandleStartingNewPlayer" or attemptedEarly then return end
        attemptedEarly=true
        initial=id(pc)
        local pre=actors(m,klass)
        local dummy=actors(m,StaticFindObject("/Script/Nimbus.NetworkDummyController"))
        local localpc=valid(pc) and pc:IsLocalController()
        local state=localpc and valid(pc.PlayerState)
        out("ENTRY_GUARDS",c.map.stage,tostring(localpc),tostring(valid(gs:GetPlayerController(m,1))),
            tostring(state),tostring(state and pc.PlayerState.bIsABot),m.GameState.PlayerArray:GetArrayNum(),
            m.NumPlayers,m.NumBots,m.NumSpectators,#pre,#dummy)
        for j,actor in ipairs(pre) do
            if j>32 then break end
            local ok,err=pcall(function()
                local info=actor:GetFullName()
                local level=info:match(" /Game/([^:]+):PersistentLevel%.") or "unknown"
                out("ENTRY_ACTOR",j,cls(actor),level,tostring(same(actor:GetWorld(),w)),
                    tostring(valid(actor.PlayerState)),tostring(actor.bWantsPlayerState),cls(actor.Pawn),
                    tostring(same(actor:GetClass(),klass)))
            end)
            if not ok then out("ENTRY_UNREADABLE",j) end
        end
        if not valid(pc) or not pc:IsLocalController() or valid(gs:GetPlayerController(m,1)) or
            not valid(pc.PlayerState) or pc.PlayerState.bIsABot or m.GameState.PlayerArray:GetArrayNum()~=1
            or m.NumBots~=0 or m.NumSpectators~=0 or participants(m,pre)~=0
            or #actors(m,StaticFindObject("/Script/Nimbus.NetworkDummyController"))~=0 then
            out("SKIP","roster not ready") return
        end
        local manager=c.gi.MapChangeManager
        assert((not valid(manager.CurrentRequestInfo.TransitionDelay) or (c.actualKit and cls(manager.CurrentRequestInfo.TransitionDelay)=="MapChangeTransitionDelayObject")) and not valid(manager.PendingRequestInfo.TransitionDelay))
        all=actors(m,StaticFindObject("/Script/Nimbus.MultiPlayerStart"))
        for _,a in ipairs(all) do
            if same(a:GetWorld(),w) and a.IsTeam and not a.IsRespawn then
                local i=tonumber(a.PlayerStartTag:ToString():match("^TeamPlayer([0-7])$"))
                if i then assert(not team[i] and a.InTeamA==(i%2==0)) team[i]=a end
            end
        end
        for i=0,7 do if not team[i] then out("SKIP","no active start",i) return end end
        for i=1,7 do
            local pos=position(team[i])
            local r=team[i]:K2_GetActorRotation()
            local rot={Pitch=r.Pitch,Yaw=r.Yaw,Roll=r.Roll}
            assert(m.GameState.PlayerArray:GetArrayNum()==i and defaults.bWantsPlayerState==false)
            pending,seen=i,nil
            local ok,a=pcall(function() return w:SpawnActor(klass,pos,rot) end)
            pending=nil
            assert(ok and valid(a) and id(a)==seen and same(a:GetClass(),klass),"controller")
            assert(valid(a.PlayerState) and a.PlayerState.bIsABot and same(a.PlayerState:GetOwner(),a))
            staged[i]=id(a)
            controllers[i]=a
            out("STAGED",i,m.GameState.PlayerArray:GetArrayNum(),cls(a.Pawn))
        end
        assert(m.GameState.PlayerArray:GetArrayNum()==8 and participants(m)==7)
        c.engineBots=0
        for i=1,7 do
            if not register(m,w,pc,controllers[i],i) then break end
            c.engineBots=i
        end
        c.ueTable.open(m,pc,controllers)
        out("PREPARED",m:GetMatchState():ToString(),m.GameState.PlayerArray:GetArrayNum(),m.NumPlayers,m.NumBots)
        assert(m:GetMatchState():ToString()=="EnteringMap" and not valid(pc.Pawn) and not valid(m.LocalPlayerPlane))
    end
    local function prepare(m)
        local pc,w=inspect(m,"mode_begin")
        if not planned[7] or c.engineBots~=7 then
            out("FORMATION_REFUSED","missing validated team order")
            return
        end
        out("FORMATION_READY",m:GetMatchState():ToString(),m.GameState.PlayerArray:GetArrayNum(),m.NumBots)
        c.ueTable.observe(m,"begin",0)
        assert(id(pc)==initial and m.GameState.PlayerArray:GetArrayNum()==8 and participants(m)==7)
        assert(valid(pc.Pawn) and same(pc.Pawn,m.LocalPlayerPlane))
        local manager=c.gi.MapChangeManager
        if c.actualKit then
            local actual=cls(pc.Pawn)
            assert(actual==c.plane.class or actual:match("^AcePlayerPawn_"..c.plane.tag.."_s%d+_C$"),actual)
            c.plane.class=actual
        end
        out("SPLIT",m:GetMatchState():ToString(),cls(pc.Pawn),cls(controllers[1].Pawn))
        for i=1,7 do
            assert(c.sys:IsStandalone(m) and same(pc.Pawn,m.LocalPlayerPlane) and not valid(gs:GetPlayerController(m,1)))
            assert(m.GameState.PlayerArray:GetArrayNum()==8 and (not valid(manager.CurrentRequestInfo.TransitionDelay) or (c.actualKit and cls(manager.CurrentRequestInfo.TransitionDelay)=="MapChangeTransitionDelayObject")))
            assert(not valid(manager.PendingRequestInfo.TransitionDelay) and not valid(m.InGameHudWidget))
            local tag=assert(planned[i])
            local spot=team[tag]
            local pos=position(spot)
            local a=controllers[i]
            assert(valid(a) and not valid(a.Pawn) and a.PlayerState.bIsABot and same(a.PlayerState:GetOwner(),a))
            local location=m:K2_FindPlayerStart(a,"TeamPlayer"..tag)
            assert(same(location,spot))
            dofile(c.dir.."spawn-seat.lua")(c,out,m,a,i,spot)
            out("TEAM_ANCHOR",i,tag,spot.PlayerStartTag:ToString(),tostring(spot.InTeamA),distance(position(a.Pawn),pos),distance(pos,position(team[0])))
            bind(i,a,pos)
            out("BOUND",i,cls(a.Pawn),m.GameState.PlayerArray:GetArrayNum())
        end
        assert((c.engineBots==7 or c.engineBots==0) and m.NumBots==c.engineBots)
        out("STANDBY",m:GetMatchState():ToString(),cls(pc.Pawn),cls(m.LocalPlayerPlane),m.NumPlayers,m.NumBots)
        if not slots[7] then out("SKIP","no complete initial roster") return end
        assert(id(pc)==initial and m.GameState.PlayerArray:GetArrayNum()==8 and participants(m)==7)
        local manager=c.gi.MapChangeManager
        assert((not valid(manager.CurrentRequestInfo.TransitionDelay) or (c.actualKit and cls(manager.CurrentRequestInfo.TransitionDelay)=="MapChangeTransitionDelayObject")) and not valid(manager.PendingRequestInfo.TransitionDelay))
        assert(same(pc.Pawn,m.LocalPlayerPlane) and same(pc.Pawn.PlayerState,pc.PlayerState) and same(pc.Pawn:GetController(),pc))
        validate(all,pc.Pawn,w,out,c.map)
        bind(0,pc,position(team[0]))
        out("TEAM_ANCHOR",0,0,team[0].PlayerStartTag:ToString(),tostring(team[0].InTeamA),distance(position(pc.Pawn),position(team[0])),0)
        for i=1,7 do
            local a=controllers[i]
            assert(id(a)==staged[i] and id(a.Pawn)==slots[i].pawn and id(a.PlayerState)==slots[i].state)
            assert(same(a.Pawn:GetController(),a) and same(a.Pawn.PlayerState,a.PlayerState))
        end
        c.teamSide={}
        for i=0,7 do
            local point=team[assert(planned[i])]
            assert(valid(point) and same(point:GetWorld(),w) and point.InTeamA==(i%2==0))
            c.teamSide[i]=point.InTeamA and 0 or 1
        end
        out("RETAINED",7,m:GetMatchState():ToString(),tostring(same(pc.Pawn,m.LocalPlayerPlane)))
        c.trial(c,out,"allocated",m,pc)
        out("BEFORE_PLAY",tostring(same(pc.Pawn,m.LocalPlayerPlane)),m.GameState.PlayerArray:GetArrayNum(),
            m.NumPlayers,m.NumBots,tostring(gs:IsGamePaused(m)),cls(m.InGameHudWidget))
    end
    c.bind("seats",RegisterBeginPlayPreHook,function(ctx)
        if finished or os.time()>deadline then return end
        local m=ctx:get()
        if cls(m)~="AceTeamDeathMatchGameMode_C" then return end
        finished=true
        local ok,err=pcall(prepare,m)
        if not ok then out("EARLY_ERROR",tostring(err)) end
    end)
    return function(m,pc,ms,stage)
        if stage==("PRE_"..c.map.tag) then
            c.trial(c,out,"leave",m,pc)
            c.departed=true
            c.localMode=nil
            out("DEPART",m.GameState.PlayerArray:GetArrayNum(),m.NumPlayers,m.NumBots)
            return
        end
        if attempted or stage~=("POST_"..c.map.tag) then return end
        attempted=true
        finished=true
        if not slots[0] or not slots[7] then out("INCOMPLETE") return end
        local planes=audit(m,pc,ms,"after_allocation")
        activate.run(m,pc,ms,planes,7)
        audit(m,pc,ms,"after_activation")
        local mc=c.gi.MapChangeManager
        safe(m,pc,ms)
        assert(gs:IsGamePaused(m) and gs:GetTimeSeconds(m)==0 and not ms:IsMissionStarted())
        assert(not valid(mc.CurrentRequestInfo.TransitionDelay) and not valid(mc.PendingRequestInfo.TransitionDelay))
        for i=0,7 do
            local a=planes[i]
            assert(a:IsAlive() and a:IsActivated() and a:IsActorTickEnabled() and a:GetActorEnableCollision())
        end
        assert(m:IsActorTickEnabled())
        c.localMode=m
        if c.actualKit then assert(package.loadlib(c.dir.."wing.dll","botLoading"))() end
        c.trial(c,out,"flight",m,pc)
        out("WAIT_NATIVE",tostring(gs:IsGamePaused(m)),gs:GetTimeSeconds(m))
    end
end
