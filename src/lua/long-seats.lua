-- Consume a confirmed native death once, preserve AIController, state, and team.
return function(c,out,m,pc,r,snapshot)
    local valid,same=r.valid,r.same
    local active=true
    c.deaths={}
    local path="/Script/Nimbus.GameObject:OnDeath"
    local aHook,bHook=RegisterHook(path,function(ctx)
        if not active or not valid(m) or not c.sys:IsStandalone(m) then return end
        local obj=ctx:get()
        local seat=r.slot(obj)
        if type(seat)~="number" or seat<0 or seat>7 or not same(obj,r.planes[seat]) or (c.deaths[seat] and not c.deaths[seat].reset) then return end
        c.deaths[seat]={when=c.gs:GetTimeSeconds(m),credit=false}
        out("DEATH",seat,c.deaths[seat].when)
        if seat==0 then
            pcall(function()
                local a=obj:K2_GetActorLocation()
                out("PILOT_DOWN",a.Z,obj:GetHealth(),tostring(same(obj,m.LocalPlayerPlane)),tostring(same(pc.Pawn,obj)))
            end)
        end
    end)
    local function stop()
        if not active then return end
        active=false
        local detached=pcall(UnregisterHook,path,aHook,bHook)
        if not detached then c.unhookFailed=true end
        out("DEATH_DETACHED",tostring(detached))
    end
    local function watch(seat)
    local old=r.planes[seat]
    local attempted,recheck=false,0
    local nextPawn
    local function point(o)
        local a=o:K2_GetActorLocation()
        return {a.X,a.Y,a.Z}
    end
    local function delta(a,b)
        return math.sqrt((a[1]-b[1])^2+(a[2]-b[2])^2+(a[3]-b[3])^2)
    end
    local function choose(a)
        local min=m.MinimumRespawnDistanceInMeter
        local delay=m.MinRespawnDelay
        out("RULES",min,delay,m.RespawnGodModeDurationInSeconds)
        assert(min>=0 and min<30000 and delay>=0 and delay<=6)
        local refs={}
        for i=0,7 do
            if i~=seat and r.safe(i) then refs[#refs+1]=point(r.planes[i]) end
        end
        assert(#refs>0)
        local options={}
        local spots,minimum,pick=r.starts(seat,refs)
        local best,bestDist,count=nil,math.huge,0
        local found,marked,localWorld=0,0,0
        local low,high=math.huge,-math.huge
        for _,entry in ipairs(spots) do
            local o=entry:get()
            if valid(o) then
                found=found+1
                if o.IsRespawn then marked=marked+1 end
                if same(o:GetWorld(),m:GetWorld()) then localWorld=localWorld+1 end
            end
            if valid(o) and o.IsRespawn and not o.IsTeam and
                o:GetFullName():find(c.map.respawnLevel,1,true) and
                same(c.gs:GetGameMode(o),m) and same(c.gs:GetGameInstance(o),c.gi) and c.sys:IsStandalone(o) then
                local a=point(o)
                local d=math.huge
                for _,other in ipairs(refs) do d=math.min(d,delta(other,a)) end
                low,high=math.min(low,a[3]),math.max(high,a[3])
                if a[3]>=r.spawnFloor and d>=minimum then
                    local f=o:GetActorForwardVector()
                    options[#options+1]={o=o,a=a,x=f.X,y=f.Y,z=f.Z,d=d}
                end

                count=count+1
            end
        end
        -- Rank map starts independently against the current live roster.
        local rank=math.huge
        for _,item in ipairs(pick and {} or options) do
            local cost=math.huge
            for j=0,7 do
                if seat%2~=j%2 and r.safe(j) then
                    local q=point(r.planes[j])
                    local d=delta(q,item.a)
                    local dot=(item.x*(q[1]-item.a[1])+item.y*(q[2]-item.a[2])+item.z*(q[3]-item.a[3]))/d
                    cost=math.min(cost,d+32000*(1-dot))
                end
            end
            if cost<rank then rank,best,bestDist=cost,item.o,item.d end
        end
        if pick then best,bestDist=pick.o,pick.d end
        out("ELEVATION",seat,count,low,high,#options,r.spawnFloor)
        out("SPAWN_POINT",seat,count,bestDist,best and best:GetFName():ToString() or "-")
        out("FILTER",#spots,found,marked,localWorld)
        if best then return best,pick end
        local original=m:K2_FindPlayerStart(a,("TeamPlayer"..seat))
        if not valid(original) or not same(original:GetWorld(),m:GetWorld()) or
            original.PlayerStartTag:ToString()~=("TeamPlayer"..seat) or not original.IsTeam or original.InTeamA~=(seat%2==0) then return end
        local d=math.huge
        for _,other in ipairs(refs) do d=math.min(d,delta(other,point(original))) end
        out("FALLBACK",("TeamPlayer"..seat),d)
        if d>=minimum then return original end
    end
    local function replace()
        assert(r.safe(0) and m.NumPlayers==1 and m.NumBots==c.engineBots and m.GameState.PlayerArray:GetArrayNum()==8)
        assert(valid(old) and old:GetAddress()==c.slots[seat].pawn and not old:IsAlive() and old:GetHealth()==0)
        local a,s=old:GetController(),old.PlayerState
        assert(valid(a) and valid(s) and a:GetAddress()==c.slots[seat].controller and s:GetAddress()==c.slots[seat].state)
        assert(a:GetClass():GetFName():ToString()=="AIController" and same(a.Pawn,old) and same(a.PlayerState,s))
        assert(s.bIsABot and same(s:GetOwner(),a) and not old:IsPlayerControlled())
        local spot,pick=choose(a)
        if not spot then out("WAIT_SPOT",seat) return end
        attempted=true
        assert(valid(StaticFindObject("/Script/Engine.Controller:UnPossess")) and r.safe(0))
        c.retire(seat)
        if old:IsActivated() then old:SetActive(false,false) end
        out("RETIRED",tostring(old:IsAlive()),tostring(old:IsActivated()),tostring(old:IsActorTickEnabled()),tostring(old:GetActorEnableCollision()))
        assert(not old:IsAlive() and same(a.Pawn,old) and same(a.PlayerState,s))
        out("RESTART","detach")
        a:UnPossess()
        assert(not valid(a.Pawn) and same(a.PlayerState,s) and same(s:GetOwner(),a) and s.bIsABot)
        out("RESTART","spawn")
        dofile(c.dir.."spawn-seat.lua")(c,out,m,a,seat,spot)
        local p=a.Pawn
        assert(valid(p) and not same(p,old) and same(p.PlayerState,s) and same(p:GetController(),a))
        assert(p:GetClass():GetFName():ToString()==(c.lineup and c.lineup[seat] or c.plane).class and p:IsAlive() and same(m:GetWorld(),p:GetWorld()))
        local dist=delta(point(p),point(spot))
        out("RESTART","bound",seat,tostring(p:IsActivated()),p:GetHealth(),dist)
        assert(dist<5 and r.safe(0) and m.GameState.PlayerArray:GetArrayNum()==8)
        c.bindBotModel(m,seat,p,"respawn")
        if pick and not p:IsActivated() then
            local rot=p:K2_GetActorRotation()
            rot.Yaw,rot.Pitch,rot.Roll=pick.yaw,0,0
            local moved=p:K2_TeleportTo(spot:K2_GetActorLocation(),rot)
            out("PICK_MOVE",seat,tostring(moved))
        end
        if not p:IsActivated() then p:SetActive(true,false) end
        if pick then
            out("PICK_ACTUAL",seat,delta(point(p),point(spot)),p:K2_GetActorRotation().Yaw,pick.yaw)
        end
        assert(p:IsAlive() and p:IsActivated() and not p:IsPlayerControlled() and same(a.PlayerState,s) and s.bIsABot)
        nextPawn=p
        local selector=p:GetComponentByClass(StaticFindObject("/Script/Nimbus.TargetSelectionComponent"))
        assert(valid(selector) and same(selector:GetOwner(),p) and same(selector.PlayerWeaponActivator,p.PlayerWeaponActivator))
        r.planes[seat],r.selectors[seat]=p,selector
        assert(same(p.PlayerState:GetOwner(),a) and same(a.PlayerState,s))
        c.slots[seat].pawn=p:GetAddress()
        c.relock[seat]=0
        snapshot(1176000+seat)
        c.secondBody(seat)
        c.deaths[seat].new=true
        r.remember(seat,old)
        out("REPLACED",seat,tostring(r.safe(seat)),c.gs:GetTimeSeconds(m)-c.deaths[seat].when)
    end
    return function(ms)
        local death=c.deaths[seat]
        -- A fresh airframe needs a full update before the native results snapshot.
        -- Never start a replacement on the frame that enters the post-match phase.
        if ms+1500>=c.zeroMs or c.finishMs or not m:IsMatchInProgress() then return end
        if c.roundStart and c.gs:GetTimeSeconds(m)-c.roundStart>=c.seconds-1.5 then return end
        if death and death.credit and not death.new and not attempted and ms>=8000 and r.safe(0) and
           c.gs:GetTimeSeconds(m)-death.when>=math.max(5.5,m.MinRespawnDelay) then
            if ms<recheck then return end
            recheck=ms+500
            replace()
        end
        if not valid(nextPawn) or not r.safe(0) then return end
        local fresh,stale=0,0
        local list=r.selectors[0].TargetCandidates
        if seat%2==0 then list=r.selectors[0].AllyGameObjects end
        list:ForEach(function(_,entry)
            local p=entry:get()
            if same(p,nextPawn) then fresh=fresh+1 elseif same(p,old) then stale=stale+1 end
        end)
        local a=point(nextPawn)
        local current=nextPawn:GetController()
        local v=nextPawn:GetVelocity()
        out("RETURNING",ms,seat,math.floor(delta(a,point(pc.Pawn))),tostring(nextPawn.bIsInvincible),tostring(nextPawn:IsActivated()),
            tostring(valid(current) and current:GetAddress()==c.slots[seat].controller),tostring(same(current.PlayerState,nextPawn.PlayerState)),
            math.floor(math.sqrt(v.X^2+v.Y^2+v.Z^2)))
        out("CONTACTS",ms,seat,fresh,stale,r.selectors[0].TargetCandidates:GetArrayNum(),r.selectors[0].AllyGameObjects:GetArrayNum(),
            tostring(valid(old)),tostring(valid(old) and old:IsActivated()),tostring(nextPawn:IsWeaponSystemDisabled()))
    end
    end
    local group={}
    for seat=1,7 do group[seat]=watch(seat) end
    return function(ms)
        for i,run in ipairs(group) do
            run(ms)
            if c.deaths[i] and c.deaths[i].new and not c.deaths[i].queued then
                c.deaths[i].queued=true
                group[i]=watch(i)
            end
        end
        if ms>=27500 then
            for _,side in ipairs({1,0}) do
                local list=r.selectors[0].TargetCandidates
                if side==0 then list=r.selectors[0].AllyGameObjects end
                local ids={}
                list:ForEach(function(_,e) ids[#ids+1]=tostring(r.slot(e:get())) end)
                table.sort(ids)
                out("ROSTER_IDS",ms,side,table.concat(ids,","))
            end
        end
    end,stop
end
