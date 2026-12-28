-- Called from a verified TDM sample, only after the active local countdown reached zero.
return function(c,out,m,pc,r)
    local released,ended={},false
    local previous,readAt,closed=c.sample,0,false
    local samples={}
    local track=dofile(c.dir.."late-flight.lua")(c,out,r)
    local lastClear,quietSince,lastSample
    local expired=dofile(c.dir.."missile-stop.lua")
    local missile=StaticFindObject("/Script/Nimbus.Missile")
    local function clear()
        closed=true
        for i,p in pairs(released) do
            if r.valid(m) and c.sys:IsStandalone(m) and r.valid(p) and r.same(r.planes[i],p) and r.slot(p)==i and
                p:IsWeaponSystemDisabled() and r.same(p:GetWorld(),m:GetWorld()) then
                p:DisableWeaponSystem(false)
                out("CEASE_CLEAR",i,tostring(p:IsWeaponSystemDisabled()))
            end
        end
        released={}
    end
    local function check(t)
        if t<c.zeroMs-500 or not r.safe(0) or not r.same(pc.Pawn,r.planes[0]) then return end
        if not ended then
            local clean=false
            local f=assert(io.open(c.dir..c.key.."-meta.tsv","r"))
            assert(f:seek("set",readAt))
            for l in f:lines() do
                if l:match("^ACTOR\tCLOCK_ZERO\t%d+\t%d+\t%d+\t1\t") then clean=true end
                if l:match("^ACTOR\tCLOCK_STOP") or l:match("^ACTOR\tRESTORE") then clean=false end
            end
            readAt=f:seek()
            f:close()
            if not clean then return end
            assert(m.GameState.PlayerArray:GetArrayNum()==8 and r.valid(missile))
            assert(r.valid(StaticFindObject("/Script/Nimbus.PlayerWeaponActivator:ReleaseWeaponInput")))
            assert(r.valid(StaticFindObject("/Script/Nimbus.PlayerPlane:DisableWeaponSystem")))
            for i=0,7 do
                local p=r.planes[i]
                if not r.safe(i) then
                    readAt=0
                    out("PENDING_LIFE",t,i)
                    return
                end
                -- AC7 can disable a destroyed/respawning pawn before the Lua
                -- observer runs. Never take ownership of that lock.
                if not p:IsWeaponSystemDisabled() then
                    local control=p.PlayerWeaponActivator
                    if not r.valid(control) or not r.same(control:GetOwner(),p) then
                        readAt=0
                        out("PENDING_ACTIVATOR",t,i)
                        return
                    end
                end
            end
            ended=true
            for i=0,7 do
                local p=r.planes[i]
                if not p:IsWeaponSystemDisabled() then
                    p.PlayerWeaponActivator:ReleaseWeaponInput()
                    p:DisableWeaponSystem(true)
                    if p:IsWeaponSystemDisabled() then released[i]=p end
                end
                out("HOLD_FIRE",t,i,tostring(p:IsWeaponSystemDisabled()),tostring(p:IsActivated()),p:GetHealth())
            end
            out("PERIOD",t,c.tally.teams[0],c.tally.teams[1])
            out("STOP_TIME",c.gs:GetTimeSeconds(m),c.roundStart,c.gs:GetTimeSeconds(m)-c.roundStart)
        end
        local count,live=0,0
        for i=0,7 do
            if r.safe(i) and r.planes[i]:IsWeaponSystemDisabled() then count=count+1 end
        end
        local now=c.gs:GetTimeSeconds(m)
        if count~=8 or not lastSample or t<=lastSample or t-lastSample>650 then quietSince=nil end
        if count==8 and not quietSince then quietSince=now end
        lastSample=t
        local quiet=quietSince and now-quietSince or 0
        local all={}
        c.gs:GetAllActorsOfClass(m,missile,all)
        for _,entry in ipairs(all) do
            local w=entry:get()
            if r.valid(w) and not w.bCollided and type(r.slot(w:GetOwner()))=="number" then
                local slot=r.slot(w:GetOwner())
                local a=w:K2_GetActorLocation()
                local ticking,collision=w:IsActorTickEnabled(),w:GetActorEnableCollision()
                local basis=c.history[w:GetAddress()]
                local late,id,state=track(w,slot,a,t,now,count,ticking,collision,basis~=nil and basis.observed==true)
                local proof=basis
                if late and (not basis or not basis.observed or not r.same(basis.owner,w:GetOwner()) or
                    not r.same(basis.missile,w) or not basis.last or basis.last<c.zeroMs-700) then proof=late end
                local prev=samples[w:GetAddress()]
                if prev and (not r.same(prev.owner,w:GetOwner()) or not r.same(w,prev.missile) or
                    prev.proof~=proof or prev.locked or r.valid(w.TargetToHome)) then prev=nil end
                local dt=prev and t-prev.t or 0
                local moved=prev and math.sqrt((a.X-prev.x)^2+(a.Y-prev.y)^2+(a.Z-prev.z)^2) or -1
                -- A miss can leave a stationary actor after its original flight lifetime.
                -- Keep observing it. Never destroy it or change projectile state.

                local still=prev and moved<=0.01 and dt>0 and dt<=600 and (prev.still+dt) or 0
                local retired=false
                if proof and proof.observed and r.same(w,proof.missile) and r.same(proof.owner,w:GetOwner()) and
                    r.same(proof.owner,r.planes[slot]) and proof.time==w.LifeTime and proof.time>0 and not r.valid(w.TargetToHome) and
                    (m:IsMatchInProgress() or (m:HasMatchEnded() and m:GetMatchState():ToString()=="WaitingPostMatch")) and t>=c.zeroMs+1000 and still>=1000 and count==8 then
                    local near=math.huge
                    for i=0,7 do
                        local b=r.planes[i]:K2_GetActorLocation()
                        near=math.min(near,math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2))
                    end
                    local age=c.gs:GetTimeSeconds(m)-proof.seen
                    local parked=w.bHidden and not ticking and still>=2000
                    local standard=(w.Damage==40 or w.Damage==60) and (w.LifeTime==9 or w.LifeTime==10.5) and c.lineup[slot]~=nil and w:GetClass():GetFName():ToString()==c.lineup[slot].missile
                    if t==c.zeroMs+10000 or t==c.zeroMs+16500 then
                        out("CEASE_CLASS",t,slot,w:GetClass():GetFName():ToString(),c.lineup[slot].missile,tostring(standard))
                    end
                    local why
                    retired,why=expired(age,proof.time,still,near,parked,quiet,standard)
                    out("STOP_CHECK",t,slot,age,proof.time,still,near,tostring(parked),quiet,tostring(standard),why)
                    if proof.unguided and retired then out("NO_LOCK_EXPIRED",t,slot,age,proof.time,still,near,tostring(parked)) end
                    if parked and retired then out("PARKED",t,slot,age,proof.time,still,near) end
                    out("MISS_CHECK",t,age,proof.time,still,near,tostring(retired))
                end
                if not retired then live=live+1 end
                if t%500==0 and (not retired or late) then
                    out("CEASE_PROOF",t,id,slot,state,proof==nil and "missing" or (proof==late and "late" or "history"),
                        still,tostring(retired))
                end
                samples[w:GetAddress()]={x=a.X,y=a.Y,z=a.Z,t=t,still=still,owner=w:GetOwner(),missile=w,proof=proof,locked=r.valid(w.TargetToHome)}
                out("PROJECTILE",t,slot,r.slot(w.TargetToHome),tostring(ticking),tostring(collision),
                    tostring(w.bHidden),w.LifeTime,math.floor(moved),dt,retired and "expired" or "pending")
            end
        end
        local ammo=pc.Pawn.PlayerWeaponActivator:GetMainWeaponCount()
        out("CEASE_STATUS",t,count,live,ammo,m:GetMatchState():ToString(),tostring(pc.Pawn:IsActivated()))
        if t==c.zeroMs or t==c.zeroMs+1000 or t==c.zeroMs+8000 or t==c.zeroMs+12000 then
            for _,spec in ipairs({
                {"GameMode",m,"IsMatchInProgress","HasMatchEnded","ReadyToEndMatch","EndMatch","K2_OnSetMatchState"},
                {"GameState",m.GameState,"HasMatchEnded","IsMatchInProgress","HasMatchStarted","GetMatchState"}
            }) do
                for i=3,#spec do
                    local key=spec[i]
                    local fn=StaticFindObject("/Script/Engine."..spec[1]..":"..key)
                    local value="-"
                    if r.valid(fn) then
                        value="present"
                        if key=="HasMatchEnded" or key=="IsMatchInProgress" or key=="HasMatchStarted" or key=="ReadyToEndMatch" then
                            local ok,result=pcall(function() return spec[2][key](spec[2]) end)
                            value=ok and tostring(result) or "unavailable"
                        end
                    end
                    out("FINISH_READ",t,spec[1],key,value)
                end
            end
        end
        c.allowFinish=false
        if t>=c.zeroMs+3000 and t<=c.zeroMs+16500 and t%500==0 and count==8 and live==0 and m:GetMatchState():ToString()=="InProgress" then
            c.allowFinish=lastClear~=nil and t-lastClear==500
            lastClear=t
            out("SETTLED",t,tostring(c.allowFinish))
        else
            lastClear=nil
        end
        if t==c.zeroMs+500 and count==8 and live==0 and ammo==149 then out("CHECK_FIRE",t,ammo) end
    end
    c.sample=function(event,stage,...)
        if previous then previous(event,stage,...) end
        if closed or ended or not c.roundStart or stage~=("POST_"..c.map.tag) or event~="common_TeamDeathMatch_C.ReceiveTick" then return end
        if not r.valid(m) or not c.sys:IsStandalone(m) then return end
        local elapsed=c.gs:GetTimeSeconds(m)-c.roundStart
        if elapsed<(c.stopSeconds or c.seconds)-0.08 or elapsed>(c.stopSeconds or c.seconds)+0.6 then return end
        local ok,msg=pcall(check,3000+math.floor(elapsed*1000))
        if not ok then closed=true out("STOP_ERROR",tostring(msg)) end
    end
    return check,clear
end
