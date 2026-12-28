-- Flight inputs only. Use the measured AC7 roll response to turn
-- back towards the opponent. This does not move actors or change their velocity.
return function(c,out,m,r,plans)
    local prior=c.sample
    local recoverClimb=dofile(c.dir.."recover-climb.lua")
    local pilots={}
    local done=false
    local nextAt=0
    local tracking={}
    c.relock={}
    local function clamp(x,a,b) return math.max(a,math.min(x,b)) end
    local function signed(x) return (x+180)%360-180 end
    local function stop()
        if done then return end
        done=true
        c.sample=prior
        for i,s in pairs(pilots) do
            local p=r.planes[i]
            if r.valid(p) and r.slot(p)==i and p.PlayerState.bIsABot then
                p.InputPitch,p.InputRoll,p.InputThrottle=0,0,0
                out("NEUTRAL",i,s.n,p.InputRoll,p.InputPitch,p.InputThrottle)
            end
        end
    end
    local function steer(t,i,j)
        if not r.safe(i) or not r.safe(j) then return end
        local p,v=r.planes[i],r.planes[j]
        assert(p.PlayerState.bIsABot and not p:IsPlayerControlled() and i%2~=j%2)
        local dist,dot=r.sight(i,j)
        local x=r.selectors[i]
        local first=r.slot(x:GetFirstLockedOnTarget())
        local locked=r.slot(p:GetLockedOnTarget())
        local n=x.LockedTargets:GetArrayNum()
        local picked=r.slot(x:GetSelectedTarget())
        local event=table.concat({picked,first,locked,n},",")
        if tracking[i]~=event then
            out("LOCK_STATE",string.format("%.3f",t),i,j,picked,first,locked,n,math.floor(dist),dot)
            tracking[i]=event
        end
        local pass=c.relock[i] or 0
        if pass==0 and first==j and locked==j and n==1 then c.relock[i]=1
        elseif pass==1 and n==0 and first=="-" and locked=="-" and dot<0 then
            c.relock[i]=2
            out("AWAY",t,i,j,dot)
        elseif pass==2 and picked==j and first==j and locked==j and n==1 and dot>0 then
            c.relock[i]=3
            out("FRESH",t,i,j,dist,dot)
        elseif pass==3 and n==0 then c.relock[i]=2 end

        local ang=p:K2_GetActorRotation()
        local a,b=p:K2_GetActorLocation(),v:K2_GetActorLocation()
        local s=pilots[i]
        if not s or s.airframe~=p:GetAddress() then
            s={airframe=p:GetAddress(),began=t,n=0,last=-1,initial=ang.Yaw,roll=ang.Roll}
            pilots[i]=s
        end
        local age=t-s.began
        local yaw=signed(ang.Yaw-s.initial)
        local errorYaw=signed(math.deg(math.atan(b.Y-a.Y,b.X-a.X))-ang.Yaw)
        local pitch,roll=0,0
        local side=i%2==1 and 1 or -1
        local dt=math.max(0.01,t-(s.time or t))
        local yawRate=s.yaw and signed(yaw-s.yaw)/dt or 0
        local rollRate=s.bank and signed(ang.Roll-s.bank)/dt or 0
        s.time,s.yaw,s.bank=t,yaw,ang.Roll
        local horizontal=math.sqrt((b.X-a.X)^2+(b.Y-a.Y)^2)
        local elev=math.deg(math.atan(b.Z-a.Z,math.max(horizontal,4000)))
        local el=ang.Pitch-elev
        local bank=0
        -- Open room after the merge, then bank toward the current opponent.
        if dot<0 and dist<5600 then
            s.reverse=nil
            pitch=clamp(ang.Pitch*0.04,-0.45,0.45)
        elseif math.abs(errorYaw)>68 then
            if not s.reverse then s.reverse=math.abs(errorYaw)>162 and side or (errorYaw>0 and 1 or -1) end
            bank=s.reverse*clamp(90+el*1.45,70,110)
            if math.abs(ang.Roll)>52 and ang.Roll*s.reverse>0 then pitch=-0.91 end
        else
            s.reverse=nil
            local error=errorYaw-0.24*yawRate
            if math.abs(error)>5 then
                local direction=error>0 and 1 or -1
                bank=direction*clamp(90+el*2,58,120)
                local pull=error*math.sin(math.rad(ang.Roll))-el*math.cos(math.rad(ang.Roll))
                pitch=-clamp(pull*0.043,-0.65,0.88)
            else
                pitch=clamp(el*0.050,-0.7,0.7)
            end
        end
        -- If a close turning fight persists below the level-flight threshold,
        -- roll out first and climb. Never lower the original extension floor.
        local limit=(c.stopSeconds or c.seconds)
        local remains=c.roundStart and limit-(t-c.roundStart) or 0
        local clearance=a.Z-r.turnFloor
        local target=v:GetAddress()
        if s.paired~=target or dt>0.4 then
            if s.climb or s.extend then out("BREAK_CANCEL",t,i,j,math.floor(dist),clearance) end
            s.paired,s.nearSince,s.extend,s.climb=target,nil,nil,nil
        end
        local near=dist<5200 and math.abs(ang.Pitch)<28
        if near then s.nearSince=s.nearSince or t else s.nearSince=nil end
        local open=false
        if s.climb then
            if t>=s.climb or dist>14500 or remains<6 or math.abs(ang.Pitch)>38 then
                s.climb,s.nearSince,s.retryAt=nil,nil,t+6+0.8*i
                out("CLIMB_END",t,i,j,math.floor(dist),clearance)
            elseif clearance>3000 and math.abs(ang.Pitch)<28 then
                s.climb=nil
                open=true
            end
        elseif not s.extend and s.nearSince and t-s.nearSince>=2.1+0.43*i and
               t>=(s.retryAt or 0) and age>8 and remains>10 then
            if clearance>3000 then
                open=true
            elseif remains>15 then
                s.climb=t+8
                s.reverse=nil
                out("CLIMB_OUT",t,i,j,math.floor(dist),clearance,ang.Pitch)
            end
        end
        if open then
            s.extend=t+4.4+0.31*(i%4)
            s.retryAt=s.extend+8+0.8*i
            s.reverse=nil
            out("EXTEND",t,i,j,math.floor(dist),dot,clearance,ang.Pitch)
        end
        if s.extend and (t>=s.extend or dist>14500 or clearance<1600 or math.abs(ang.Pitch)>35) then
            s.extend,s.nearSince=nil,nil
            out("PURSUE",t,i,j,math.floor(dist),dot)
        end
        if s.climb then
            bank=0
            pitch=math.abs(ang.Roll)<38 and clamp((ang.Pitch-21)*0.055,-0.87,0.45) or 0
        elseif s.extend then
            bank=0
            pitch=math.abs(ang.Roll)<40 and clamp((ang.Pitch-3)*0.05,-0.55,0.55) or 0
        end
        if t-c.roundStart<55 or s.levelTarget then
            local push,mode=recoverClimb(s,t,target,dt,dist,clearance,ang.Pitch,ang.Roll,elev)
            if push then
                bank,pitch,s.reverse=0,push,nil
            end
            if mode and mode~="hold" then
                out("LEVEL_OUT",mode,t,i,j,dist,clearance,ang.Pitch,ang.Roll,elev,bank,pitch)
            end
        end
        if a.Z<r.turnFloor then bank=0 pitch=-0.6 end
        roll=clamp((signed(bank-ang.Roll)-0.15*rollRate)*0.014,-0.94,0.94)
        p.InputPitch,p.InputRoll,p.InputThrottle=pitch,roll,(s.climb or s.extend) and 0.95 or (dot>0.89 and (dist>26000 or (dist>8500 and select(2,r.sight(j,i))<0))) and 0.72 or 0
        s.n=s.n+1
        if math.floor(age*2)>s.last then
            s.last=math.floor(age*2)
            local dist,dot=r.sight(i,j)
            local x=r.selectors[i]
            out("BEARING",string.format("%.2f",t),i,j,dot,r.slot(x:GetSelectedTarget()),r.slot(x:GetFirstLockedOnTarget()),
                x.LockedTargets:GetArrayNum(),x.TargetCandidates:GetArrayNum(),p.PlayerWeaponActivator.HomingTargets:GetArrayNum())
            out("TURN",string.format("%.2f",t),i,j,math.floor(dist),dot,ang.Roll,ang.Pitch,yaw,errorYaw,roll,pitch,a.Z)
        end
    end
    local nextChoice,choice={},{}
    local intercept=dofile(c.dir.."intercept.lua")()
    local lastHold={}
    local recover=dofile(c.dir.."stale-lock.lua")(c,out,m,r)
    local function choose(i,t)
        local p=r.planes[i]
        if not r.safe(i) then
            plans[i],choice[i],lastHold[i]=nil,nil,nil
            intercept(i,0,nil,nil,{},nil)
            return
        end
        local elapsed=t-c.roundStart
        local candidates=elapsed<55 and {} or nil
        local prev=plans[i]
        local best,score,range,heading
        for j=0,7 do
            if i%2~=j%2 and c.teamSide[i]~=c.teamSide[j] and r.safe(j) then
                local d,cos=r.sight(i,j)
                local cost=d+14500*(1-cos)
                if prev==j then cost=cost-16000 end
                local covered=false
                for k,jj in pairs(plans) do
                    if jj==j and k~=i and r.safe(k) then cost=cost+6500 covered=true end
                end
                if candidates then
                    candidates[j]={actor=r.planes[j]:GetAddress(),d=d,dot=cos,
                        reverse=select(2,r.sight(j,i)),covered=covered}
                end
                if not score or cost<score then best,score,range,heading=j,cost,d,cos end
            end
        end
        if candidates or lastHold[i] then
            local proposed=best
            local picked,held,closure=intercept(i,elapsed,p:GetAddress(),prev,candidates or {},proposed)
            if held then
                local q=candidates[picked]
                best,range,heading=picked,q.d,q.dot
                if not lastHold[i] then
                    out("INTERCEPT",elapsed,i,picked,proposed,q.d,q.dot,q.reverse,closure)
                end
                lastHold[i]=picked
            elseif lastHold[i] then
                out("INTERCEPT_RELEASE",elapsed,i,lastHold[i],best or "-")
                lastHold[i]=nil
            end
        end
        if best~=prev or best and choice[i] and choice[i].target~=r.planes[best]:GetAddress() then
            out("RETASK",t,i,prev or "-",best or "-",range or "-",heading or "-")
            plans[i],choice[i],tracking[i],c.relock[i]=best,nil,nil,0
            if pilots[i] then pilots[i].reverse=nil end
        end
        if not best then
            p.InputPitch,p.InputRoll,p.InputThrottle=0,0,0
            return
        end
        local x,tgt=r.selectors[i],r.planes[best]
        local w=p.PlayerWeaponActivator
        if x.LockedTargets:GetArrayNum()==1 and r.slot(x:GetSelectedTarget())=="other" then
            if recover(i,best,t,range,heading) then
                choice[i]={target=tgt:GetAddress(),ready=false}
                c.relock[i]=0
                tracking[i]=nil
            end
            return
        end
        local info=choice[i]
        if not info then
            info={target=tgt:GetAddress(),ready=r.same(x:GetSelectedTarget(),tgt) and not c.deaths[i]}
            choice[i]=info
        end
        if info.ready and r.same(x:GetSelectedTarget(),tgt) then return end
        info.ready=false
        if not (range>4800 and range<math.min(x.TargetDistanceLimit,30000) and heading>0.9 and
            p.PlayerState.bIsABot and not p:IsPlayerControlled() and r.same(w,x.PlayerWeaponActivator) and
            not r.valid(x.HUD) and x.LockedTargets:GetArrayNum()==0 and not p:IsWeaponSystemDisabled()) then return end
        if not r.same(x:GetSelectedTarget(),tgt) then
            if info.retry and t<info.retry then return end
            info.retry=t+1
            info.notified=false
            x.NextTarget=tgt
            x:StartSelectTarget()
            local picked=x:SelectTarget(true)
            out("ACQUIRE",t,i,best,r.slot(picked),r.slot(x:GetSelectedTarget()))
        elseif not info.notified then
            local weapon,config=w:GetArmedWeapon(),w:GetArmedWeaponParameters()
            if r.valid(weapon) and r.valid(config) and weapon:GetClass():GetFName():ToString()==(c.lineup and c.lineup[i] or c.plane).missile and
                config:GetClass():GetFName():ToString()=="MissileParameters" then
                x:OnToggleWeapon(weapon,config,false)
                info.notified=true
                out("NOTIFY_LOCK",t,i,best)
            end
        else
            c.rearm(i)
            info.ready=true
            out("SEEK",t,i,best)
        end
    end

    local circuit={sample=-2}
    local function flight(t)
        if not r.safe(0) or not c.sys:IsStandalone(m) then return end
        local p=r.planes[0]
        if not r.same(p,m.LocalPlayerPlane) or not p:IsPlayerControlled() or p.PlayerState.bIsABot then return end
        local a,ang=p:K2_GetActorLocation(),p:K2_GetActorRotation()
        local q=circuit
        if not q.x then
            local b=r.planes[3]:K2_GetActorLocation()
            q.x,q.y,q.z=(a.X+b.X)/2,(a.Y+b.Y)/2,math.max(a.Z,r.turnFloor+3500)
        end
        local dx,dy=q.x-a.X,q.y-a.Y
        local radius=math.sqrt(dx*dx+dy*dy)
        if t-q.sample>=1 then
            out("TEST_FLIGHT",math.floor(t),math.floor(radius),math.floor(a.Z),math.floor(ang.Yaw),math.floor(ang.Pitch),math.floor(ang.Roll),p:GetHealth())
            q.sample=t
        end
        q.yaw,q.bank,q.time=ang.Yaw,ang.Roll,t
    end

    c.sample=function(event,stage,...)
        if prior then prior(event,stage,...) end
        if done or stage~=("POST_"..c.map.tag) or event~="common_TeamDeathMatch_C.ReceiveTick" then return end
        if not r.valid(m) or not c.sys:IsStandalone(m) then stop() return end
        local t=c.gs:GetTimeSeconds(m)
        if t<nextAt then return end
        if not c.roundStart then return end
        local elapsed=t-c.roundStart
        if elapsed>=(c.stopSeconds or c.seconds) or not m:IsMatchInProgress() then stop() return end
        nextAt=t+0.04
        if not circuit.failed then
            local ok,msg=pcall(flight,elapsed)
            if not ok then circuit.failed=true out("TEST_FLIGHT_STOP",t,tostring(msg)) end
        end
        local ok,msg=pcall(function()
            for i=1,7 do
                if t>=(nextChoice[i] or 0) then
                    nextChoice[i]=t+0.25
                    choose(i,t)
                end
                if plans[i] then steer(t,i,plans[i]) end
            end
            if c.updateReadout then c.updateReadout(3000+math.floor(elapsed*1000)) end
            if c.engage then c.engage(3000+math.floor(elapsed*1000)) end
        end)
        if not ok then stop() out("TURN_ERROR",t,tostring(msg)) end
    end
    return stop
end
