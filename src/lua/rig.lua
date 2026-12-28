-- Single-world test rig. Slot numbers follow the original TeamPlayer anchors.
return function(c,out,m,pc)
    local function valid(v) return v and v:IsValid() end
    local function same(a,b) return valid(a) and valid(b) and a:GetAddress()==b:GetAddress() or false end
    local function slot(p)
        if not valid(p) then return "-" end
        for i=0,7 do if p:GetAddress()==c.slots[i].pawn then return i end end
        return "other"
    end
    local ty=StaticFindObject("/Script/Nimbus.TargetSelectionComponent")
    local objects={retired={}}
    -- Only use a number here. Never dereference a saved pointer after a respawn.
    objects.remember=function(seat,old)
        if slot(old)~="other" or old:IsAlive() or old:GetHealth()~=0 then return end
        objects.retired[old:GetAddress()]=seat
    end
    local planes,selectors={},{}
    m.GameState.PlayerArray:ForEach(function(_,entry)
        local s=entry:get()
        local a=s:GetOwner()
        local p=a.Pawn
        local i=slot(p)
        assert(type(i)=="number" and not planes[i] and s.bIsABot==(i~=0))
        assert(c.slots[i].controller==a:GetAddress() and c.slots[i].state==s:GetAddress())
        assert(same(p.PlayerState,s) and same(p:GetController(),a) and p:IsAlive() and p:IsActivated())
        local x=p:GetComponentByClass(ty)
        assert(valid(x) and same(x:GetOwner(),p) and same(x.PlayerWeaponActivator,p.PlayerWeaponActivator))
        planes[i],selectors[i]=p,x
    end)
    local function safe(i)
        local p,x=planes[i],selectors[i]
        local q=c.gi.MapChangeManager
        return valid(m) and valid(pc) and pc:IsLocalController() and c.sys:IsStandalone(m) and c.gi:GetMissionID()==c.map.id
            and m:GetWorld():GetFullName()==c.map.world and same(m,c.gs:GetGameMode(m)) and same(c.gs:GetGameInstance(m),c.gi)
            and m:IsActorTickEnabled() and not c.gs:IsGamePaused(m) and not valid(c.gs:GetPlayerController(m,1))
            and same(pc.Pawn,planes[0]) and same(m.LocalPlayerPlane,pc.Pawn) and slot(p)==i
            and valid(p.PlayerState) and p.PlayerState.bIsABot==(i~=0) and same(p:GetController(),p.PlayerState:GetOwner())
            and same(x:GetOwner(),p) and p:IsAlive() and p:IsActivated()
            and not valid(q.CurrentRequestInfo.TransitionDelay) and not valid(q.PendingRequestInfo.TransitionDelay)
    end
    local function sight(i,j)
        local p,t=planes[i],planes[j]
        local a,b=p:K2_GetActorLocation(),t:K2_GetActorLocation()
        local x,y,z=b.X-a.X,b.Y-a.Y,b.Z-a.Z
        local d=math.sqrt(x*x+y*y+z*z)
        if d<1 then return d,-1 end
        local f=p:GetActorForwardVector()
        return d,(f.X*x+f.Y*y+f.Z*z)/d
    end
    local function report(tag,i,j)
        local p,x=planes[i],selectors[i]
        local d,dot=sight(i,j)
        local w=p.PlayerWeaponActivator
        out("SENSOR",tag,i,j,math.floor(d),string.format("%.6f",dot),x.TargetCandidates:GetArrayNum(),
            slot(x:GetSelectedTarget()),x.LockedTargets:GetArrayNum(),slot(x:GetFirstLockedOnTarget()),
            slot(p:GetSelectedTarget()),slot(p:GetLockedOnTarget()),w.HomingTargets:GetArrayNum(),w:GetMainWeaponCount(),
            tostring(p:IsAttackedByMainWeapon()),p:GetHealth(),tostring(valid(x.HUD)),x.UpdateTargetCandidatesRate)
    end
    -- Calibrate to the eight original team starts. Only accept map-owned respawn
    -- actors, never construct a position relative to terrain or the combatants.
    local lowest=math.huge
    for i=0,7 do
        local z=planes[i]:K2_GetActorLocation().Z
        assert(z==z and math.abs(z)<1000000)
        lowest=math.min(lowest,z)
    end
    objects.spawnFloor=math.max(4000,math.min(21000,lowest*0.75))
    objects.turnFloor=math.max(4500,math.min(20500,lowest*0.82))
    out("MAP_FLOOR",c.map.tag,lowest,objects.spawnFloor,objects.turnFloor)
    objects.valid,objects.same,objects.slot=valid,same,slot
    objects.planes,objects.selectors=planes,selectors
    objects.safe,objects.sight,objects.report=safe,sight,report
    return objects
end
