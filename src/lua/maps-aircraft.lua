-- Local aircraft readiness, using the game's normal GameObject interface.
return function(c,out)
    local gs=c.gs
    local function valid(v) return v and v:IsValid() end
    local function same(a,b) return valid(a) and valid(b) and a:GetAddress()==b:GetAddress() or false end
    local function name(a) return a:GetFName():ToString() end
    local function cls(a) return valid(a) and name(a:GetClass()) or "-" end
    local function read(f)
        local ok,r=pcall(f)
        if ok and r~=nil then return tostring(r) end
        return "?"
    end
    local service={}
    local bind=dofile(c.dir.."bot-model.lua")(c,out)
    local issue=dofile(c.dir.."bot-issue.lua")
    c.bindBotModel=function(m,i,p,stage)
        bind(m,i,p,stage)
        issue(c,out,m,i,p,stage)
    end
    function service.inspect(m,pc,ms,planes,stage)
        local q=c.gi.MapChangeManager
        out("WORLD",stage,tostring(ms:IsMissionStarted()),tostring(gs:IsGamePaused(m)),
            cls(q.CurrentRequestInfo.TransitionDelay),cls(q.PendingRequestInfo.TransitionDelay),
            gs:GetTimeSeconds(m),gs:GetRealTimeSeconds(m),tostring(same(pc:GetViewTarget(),pc.Pawn)))
        for i=0,7 do
            local a=planes[i]
            out("STATUS",stage,i,tostring(a:IsActivated()),tostring(a:IsAlive()),
                tostring(a:IsActorTickEnabled()),tostring(a:GetActorEnableCollision()),tostring(a.bHidden),
                tostring(a.bEnableMovmentInput),tostring(a.bEnableWingInput),tostring(a.bEnableCameraInput),
                tostring(a.bEnableWeaponInput),tostring(a.bIsWeaponSystemDisabled))
            out("ARMAMENT",stage,i,cls(a.WeaponManager),cls(a.PlayerWeaponActivator),
                cls(a.TargetContainerActor),tostring(a.bIsAttackTargetsException),tostring(a.bIsInvincible),
                read(function() return a:GetHealth() end),read(function() return cls(a:GetUnit()) end),
                read(function() local v=a:GetVelocity() return string.format("%.3f",math.sqrt(v.X^2+v.Y^2+v.Z^2)) end))
        end
    end
    local once=false
    function service.run(m,pc,ms,planes,last)
        assert(not once and (last==0 or last==1 or last==7),"one local request")
        once=true
        local args={}
        StaticFindObject("/Script/Nimbus.GameObject"):ForEachFunction(function(fn)
            if name(fn)=="SetActive" then
                fn:ForEachProperty(function(p) args[#args+1]=name(p)..":"..cls(p) end)
            end
        end)
        assert(table.concat(args,",")=="bActive:BoolProperty,bReset:BoolProperty","unexpected activation signature")
        local w=m:GetWorld()
        assert(w:GetFullName()==c.map.world and cls(m)=="AceTeamDeathMatchGameMode_C")
        assert(c.gi:GetMissionID()==c.map.id and same(gs:GetGameInstance(m),c.gi) and same(gs:GetGameMode(w),m))
        for i=0,last do
            local a=planes[i]
            local q=c.gi.MapChangeManager
            assert(c.sys:IsStandalone(m) and pc:IsLocalController() and not valid(gs:GetPlayerController(m,1)))
            assert(m.NumPlayers==1 and m.NumSpectators==0 and m.GameState.PlayerArray:GetArrayNum()==8)
            assert(not valid(q.CurrentRequestInfo.TransitionDelay) and not valid(q.PendingRequestInfo.TransitionDelay))
            assert(same(planes[0],pc.Pawn) and same(pc.Pawn,m.LocalPlayerPlane) and same(pc.Pawn,ms.PlayerPlane))
            assert(cls(a)==(c.lineup and c.lineup[i] or c.plane).class and same(a:GetWorld(),w) and a:IsAlive() and not a:IsActivated())
            assert(a.PlayerState.bIsABot==(i~=0) and same(a.PlayerState:GetOwner(),a:GetController()))
            assert(gs:IsGamePaused(m) and not ms:IsMissionStarted())
            if i~=0 then c.bindBotModel(m,i,a,"initial") end
            out("ACTIVATION","request",i)
            a:SetActive(true,false)
            out("ACTIVATION","returned",i,tostring(a:IsActivated()),tostring(a:IsActorTickEnabled()),
                tostring(a:GetActorEnableCollision()))
            if not a:IsActivated() then break end
        end
    end
    return service
end
