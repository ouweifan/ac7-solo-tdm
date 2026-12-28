-- The local player's weapon inputs remain manual. All engines, seekers and projectiles belong to AC7.
return function(c,out,m,pc,r,plans)
    local volleyAt={}
    local closing=dofile(c.dir.."initial-window.lua")
    local firstLock={}
    local nextPoll=0
    c.history={}
    local held,fired,racks,meshes={},{},{},{}
    local missile=StaticFindObject("/Script/Nimbus.Missile")
    assert(r.valid(missile))
    local tickGun,stopGun=dofile(c.dir.."gun-control.lua")(c,out,m,pc,r,plans)
    local function release(i)
        local w=held[i] and held[i].weapon
        held[i]=nil
        if w and r.valid(w) and r.valid(m) and c.sys:IsStandalone(m) and r.slot(w:GetOwner())==i then
            w:MainWeaponReleased()
            out("RELEASE",i)
        end
    end
    local function body(i)
        local p=r.planes[i]
        if not r.safe(i) then return end
        if i==0 then
            assert(r.same(p,pc.Pawn) and p:IsPlayerControlled() and not p.PlayerState.bIsABot)
        else
            assert(not p:IsPlayerControlled() and p.PlayerState.bIsABot)
        end
        local v=p.PlaneBodyMesh
        assert(r.same(v:GetOwner(),p) and v:GetCollisionProfileName():ToString()=="PlayerPawn"
            and v:GetCollisionObjectType()==23 and v:GetCollisionResponseToChannel(15)==0)
        meshes[i]=v
        v:SetCollisionProfileName(FName("EnemyPawn"))
        assert(v:GetCollisionProfileName():ToString()=="EnemyPawn" and v:GetCollisionResponseToChannel(15)==2)
        out("BODY",i,"on",v:GetCollisionObjectType())
    end
    local function revert()
        if not r.valid(m) or not c.sys:IsStandalone(m) then return end
        for i=0,7 do
            stopGun(i)
            release(i)
            local v=meshes[i]
            if r.valid(v) and r.slot(v:GetOwner())==i and v:GetCollisionProfileName():ToString()=="EnemyPawn" then
                v:SetCollisionProfileName(FName("PlayerPawn"))
                out("BODY",i,"off",v:GetCollisionObjectType())
            end
            meshes[i]=nil
        end
    end
    local function tryFire(i,ms)
        if not racks[i] or held[i] or not r.safe(i) then return end
        local n=fired[i] or 0
        local p,x=r.planes[i],r.selectors[i]
        local j=r.slot(x:GetFirstLockedOnTarget())
        if type(j)~="number" or j~=plans[i] or j%2==i%2 or not r.safe(j) then firstLock[i]=nil return end
        if not r.valid(meshes[j]) then return end
        local t,w=r.planes[j],p.PlayerWeaponActivator
        local d,dot=r.sight(i,j)
        local delay=t:GetHealth()<=40 and 1100 or 5100
        if volleyAt[i] and ms-volleyAt[i]<delay then return end
        local previous=firstLock[i]
        local widened=false
        if n==0 then
            local now={self=p:GetAddress(),target=t:GetAddress(),ms=ms,d=d,dot=dot}
            widened=closing(previous,now,n,(c.lineup and c.lineup[i] or c.plane).id,(c.lineup and c.lineup[i] or c.plane).missile)
            if not previous or previous.target~=now.target or previous.self~=now.self or ms-previous.ms>=90 then firstLock[i]=now end
        end
        if d>20500 or (dot<=0.991 and not widened) then return end
        -- Never fire from an uninitialised or empty magazine.
        local ammo=w:GetMainWeaponCount()
        if ammo<1 or ammo>w.MaxMainWeaponCount then return end
        if not (d>5000 and d<math.min(30000,x.TargetDistanceLimit) and (dot>0.991 or widened)
            and p.PlayerState.bIsABot and not p:IsPlayerControlled() and not p:IsWeaponSystemDisabled()
            and p.bEnableWeaponInput and not p:IsSpecialWeaponArmed()
            and r.same(w,x.PlayerWeaponActivator) and r.same(w:GetOwner(),p)
            and r.same(x:GetSelectedTarget(),t) and r.same(p:GetLockedOnTarget(),t)
            and x.LockedTargets:GetArrayNum()==1 and r.valid(w:GetArmedWeapon())
            and w:GetArmedWeapon():GetClass():GetFName():ToString()==(c.lineup and c.lineup[i] or c.plane).missile) then return end
        if widened then
            out("FIRST_CLOSING",ms,i,j,d,dot,previous.ms,previous.d,previous.dot,n)
        end
        firstLock[i]=nil
        volleyAt[i]=ms
        out('WINDOW',ms,i,j,c.relock[i] or 0,n,t:GetHealth(),w:GetMainWeaponCount(),math.floor(d),dot)
        fired[i]=(fired[i] or 0)+1
        held[i]={weapon=w,untilMs=ms+150}
        out("SHOT",ms,i,j,math.floor(d),string.format("%.6f",dot))
        w:MainWeaponPressed()
        out("PRESSED",i)
    end
    -- Collect fresh, active, uncollided standard missiles observed moving between
    -- consecutive scans. Slots, owners and targets are checked again by C++.
    c.flying={}
    c.mainDamage={}
    c.flightKind=dofile(c.dir.."flight-kind.lua")
    local scan=dofile(c.dir.."weapon-sample.lua")(c,out,m,pc,r)
    local function monitor(ms)
        if ms<c.zeroMs then scan(ms) end
        for i=1,7 do
            if held[i] and ms>=held[i].untilMs then release(i) end
        end
        for i=1,7 do
            tickGun(i,ms,racks[i] and r.valid(meshes[i]))
            tryFire(i,ms)
        end
        if ms>=nextPoll then
            nextPoll=ms+220
            c.flying={}
            c.mapFlights={}
            local all={}
            c.gs:GetAllActorsOfClass(m,missile,all)
            for _,e in ipairs(all) do
                local w=e:get()
                if r.valid(w) then
                    local i,j=r.slot(w:GetOwner()),r.slot(w.TargetToHome)
                    -- Map telemetry is independent of impact and score eligibility.
                    -- Include a free shot, never a Bot-versus-Bot missile.
                    if (i==0 or (type(i)=="number" and i%2==1 and j==0)) and
                        not w.bCollided and not w.bHidden and w:IsActorTickEnabled() and
                        w:GetActorEnableCollision() then
                        c.mapFlights[#c.mapFlights+1]={w=w,i=i,ms=ms}
                    end
                    -- A locally fired unguided missile has no TargetToHome even at launch.
                    -- Track it without assigning an opponent or crediting a hit.
                    local loose=i==0 and j=="-" and not r.valid(w.TargetToHome) and r.same(w:GetOwner(),pc.Pawn)
                    if type(i)=="number" and ((type(j)=="number" and i%2~=j%2) or loose) and not w.bCollided then
                        c.seenType=c.seenType or {}
                        local kind=w:GetClass():GetFName():ToString()
                        local identity=tostring(i)..":"..kind
                        if not c.seenType[identity] then
                            local spec=c.lineup[i]
                            out("SEAT_ROUND",ms,i,spec.id,spec.slot,kind,w.Damage,w.LifeTime,spec.missile,tostring(spec.missile==kind))
                            c.seenType[identity]=true
                        end
                        local a=w:GetAddress()
                        local prev=c.history[a]
                        if not prev or not r.same(prev.owner,w:GetOwner()) or ms-prev.last>700 then
                            c.history[a]={missile=w,owner=w:GetOwner(),seen=c.gs:GetTimeSeconds(m),time=w.LifeTime}
                        end
                        local record=c.history[a]
                        if i==0 and kind=="plwp_admm_x0_C" and not record.salvo then
                            record.salvo=true
                            out("SALVO",ms,j,w.Damage,w.LifeTime,tostring(w:IsActorTickEnabled()),tostring(w:GetActorEnableCollision()))
                        end
                        local family=not loose and c.flightKind(c.lineup and c.lineup[i] or c.plane,i,j,w:GetClass():GetFName():ToString(),w.Damage,w.LifeTime)
                        if family==60 then c.mainDamage[i]=60 end
                        if family and not w.bHidden and w:IsActorTickEnabled() and
                            w:GetActorEnableCollision() then
                            local loc=w:K2_GetActorLocation()
                            local before=record.position
                            if before and ms-before.ms<=500 and ms>before.ms and before.target==j and before.family==family and
                                (loc.X-before.x)^2+(loc.Y-before.y)^2+(loc.Z-before.z)^2>10000 then
                                c.flying[#c.flying+1]={w=w,i=i,j=j,ms=ms,family=family}
                            end
                            record.position={x=loc.X,y=loc.Y,z=loc.Z,target=j,family=family,ms=ms}
                        else record.position=nil end
                        if loose and not record.observed and not w.bHidden and w:IsActorTickEnabled() and
                            (w.Damage==40 or w.Damage==60) and (w.LifeTime==9 or w.LifeTime==10.5)
                            and c.lineup[i] and w:GetClass():GetFName():ToString()==c.lineup[i].missile and w:GetActorEnableCollision() then
                            record.observed=true
                            out("LOOSE_TRACK",ms,i,w.LifeTime,w.Damage)
                        end
                        if not loose then record.observed=true end
                        if loose and not record.targeted and record.observed and not record.unguided then
                            record.unguided=true
                            out("NO_LOCK_BIRTH",ms,w.LifeTime)
                        end
                        if not loose then record.targeted=true end
                        record.last=ms
                    end
                    if i==0 and ms<14000 then
                        local distance=-1
                        if type(j)=="number" and r.safe(j) then
                            local a,b=w:K2_GetActorLocation(),r.planes[j]:K2_GetActorLocation()
                            distance=math.floor(math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2))
                        end
                        out("PILOT_PROJECTILE",ms,i,j,w:GetClass():GetFName():ToString(),w.Damage,w.LifeTime,
                            tostring(w.bCollided),tostring(w.bHidden),tostring(w:IsActorTickEnabled()),distance)
                    end
                    out("IN_FLIGHT",ms,i,j,w.Damage,tostring(w.bCollided))
                end
            end
            if #c.flying>0 and c.observeDuringLoss then c.observeDuringLoss(ms) end
        end
    end
    local function update(t)
        if t==2000 then for i=0,7 do body(i) end end
        if t==3000 then
            local f=assert(io.open(c.dir..c.key.."-meta.tsv","r"))
            for line in f:lines() do
                local id=line:match("^RACK\t3000\t([1-7])\t1\t")
                if id then racks[tonumber(id)]=true end
            end
            f:close()
            c.engage=monitor
        end
        if t>=3000 then
            for i=0,7 do
                local p=r.planes[i]
                if r.valid(p) then
                    out("AIR",t,i,p:GetHealth(),tostring(p:IsAttackedByMainWeapon()),tostring(p:IsAlive()),
                        p.PlayerWeaponActivator:GetMainWeaponCount(),p.PlayerState.Score)
                end
            end
        end
        if t>=c.zeroMs-500 and c.stopFeedback then c.stopFeedback() end
        if t>=c.zeroMs then for i=1,7 do stopGun(i,t) release(i) end end
    end
    c.retire=function(i)
        stopGun(i)
        release(i)
        local v=meshes[i]
        if r.valid(v) and r.slot(v:GetOwner())==i and v:GetCollisionProfileName():ToString()=="EnemyPawn" then
            v:SetCollisionProfileName(FName("PlayerPawn"))
        end
        meshes[i]=nil
    end
    c.secondBody=body
    c.secondClear=revert
    return update,function() if c.stopFeedback then c.stopFeedback() end c.engage=nil revert() end
end
