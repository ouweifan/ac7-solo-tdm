-- Four-aircraft closing shot inside the local map. No gameplay pawns are moved.
local function valid(x) return x and x:IsValid() end
local function id(x) return valid(x) and x:GetAddress() or 0 end
local function kind(x) return valid(x) and x:GetClass():GetFName():ToString() or "-" end
local names={[109]="f16c",[128]="su30sm",[140]="fa44"}
local function vec(x,y,z) return {X=x,Y=y,Z=z} end
local function ang(p,y,r) return {Pitch=p,Yaw=y,Roll=r} end
local function shift(actor,v,a)
    assert(valid(actor))
    actor:K2_SetActorLocationAndRotation(v,a,false,{},true)
end
local function pose(o,t,i)
    -- Continuous turn at 180 game metres/s. The camera falls behind.
    local rate,speed=0.079,1800
    local yaw=rate*t
    local sn,cs=math.sin(yaw),math.cos(yaw)
    local x=o.X+speed/rate*sn
    local y=o.Y+speed/rate*(1-cs)
    local z=o.Z+t*100
    if i==0 then
        local dx=970+150*t*t
        local dy=210-65*t
        local dz=215-100*t
        return vec(x-dx,y-dy,z+dz),ang(math.deg(math.atan(-dz,dx)),math.deg(math.atan(dy,dx)),0)
    end
    local wing=({-1.5,-0.5,0.5,1.5})[i]
    local across=wing*235
    local behind=math.abs(wing)*155+(i==2 and 0 or 60)
    return vec(x-cs*behind-sn*across,y-sn*behind+cs*across,z-0.15*behind-0.12*across),
        ang(3.2,math.deg(yaw),math.deg(math.atan(speed*rate/98.1))*math.min(1,t*0.7))
end
return function(c,out)
    for i=0,7 do local q=c.lineup[i] names[q.id]=q.tag end
    local items,cam,pc,mode,side,origin,start,frames,cut
    local flames={}
    local layers,fit={},{}
    local function layer(mesh,seat,f,key)
        if not f or not valid(f.template) or id(f.template)~=f.addr or
            f.template:GetFName():ToString()~=key then out("EXIT_FX_SKIP",seat,"template") return end
        local cl=c.gs:GetClass()
        local args={}
        cl:ForEachFunction(function(fn)
            if fn:GetFName():ToString()=="SpawnEmitterAttached" then
                fn:ForEachProperty(function(p) args[#args+1]=p:GetFName():ToString() end)
            end
        end)
        local model=mesh.SkeletalMesh:GetFName():ToString()
        local sockets=model=="su30sm" and {"L_Nozzle","R_Nozzle"} or (model=="f16c" and {"burner_01"} or {"burner_01","burner_02"})
        for _,socket in ipairs(sockets) do
            local sock=FName(socket)
            if not mesh:DoesSocketExist(sock) then out("EXIT_FX_SKIP",seat,socket) return end
            local orig=fit[model.."/"..socket.."/"..key]
            local at=orig and orig.loc or vec(0,0,0)
            local f=orig or f
            local values={EmitterTemplate=f.template,AttachToComponent=mesh,AttachPointName=sock,Location=at,
                Rotation=f.rot,Scale=f.scale,LocationType=0,bAutoDestroy=true,PoolingMethod=0,bActivateOnSpawn=true,bAutoActivate=true,
                WorldContextObject=mode}
            local call={}
            for _,name in ipairs(args) do
                if name~="ReturnValue" then
                    if values[name]==nil then out("EXIT_FX_SKIP",seat,table.concat(args,",")) return end
                    call[#call+1]=values[name]
                end
            end
            if #call<7 or id(call[1])~=f.addr or id(call[2])~=id(mesh) then out("EXIT_FX_SKIP",seat,table.concat(args,",")) return end
            local fx=c.gs:SpawnEmitterAttached(table.unpack(call))
            if not valid(fx) then out("EXIT_FX_SKIP",seat,"spawn") return end
            -- Use the aft direction of the display mesh. The non-animated exhaust
            -- sockets on F-16C and CFA-44 are recessed behind the nozzle rim.
            local aft=model=="f16c" and 7.5 or model=="fa44" and 6.0 or 0
            if aft>0 then
                local axis=mesh:GetForwardVector()
                local a=mesh:GetSocketLocation(sock)
                fx:K2_SetWorldLocation(vec(a.X-aft*axis.X,a.Y-aft*axis.Y,a.Z-aft*axis.Z),false,{},true)
                local r=mesh:K2_GetComponentRotation()
                if key~="FX_AfterBurnerFakelight" then
                    fx:K2_SetWorldRotation(ang(-r.Pitch,r.Yaw+180,-r.Roll),false,{},true)
                end
                at=vec(-aft,0,0)
            end
            out("EXIT_MATCH",seat,key,socket,orig and 1 or 0,aft)
            flames[#flames+1]={fx=fx,addr=id(fx),mesh=mesh,socket=socket,i=seat,key=key,at=at}
            out(key=="FX_AfterBurnerCone" and "EXIT_FX" or "EXIT_"..key,seat,model,socket,tostring(fx:IsActive()),tostring(fx:IsVisible()),id(fx:GetAttachParent())==id(mesh) and 1 or 0)
        end
    end
    local function jets(mesh,seat)
        layer(mesh,seat,c.exitSource,"FX_AfterBurnerCone")
        for key,f in pairs(layers) do layer(mesh,seat,f,key) end
    end
    local function checkJets(t)
        for _,q in ipairs(flames) do
            local fx,mesh=q.fx,q.mesh
            if valid(fx) and id(fx)==q.addr and valid(mesh) then
                local a,b=fx:K2_GetComponentLocation(),mesh:GetSocketLocation(FName(q.socket))
                local gap=math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2)
                local off=q.at
                gap=math.abs(gap-math.sqrt(off.X^2+off.Y^2+off.Z^2))
                out(q.key=="FX_AfterBurnerCone" and "EXIT_FX_VIEW" or "EXIT_"..q.key.."_VIEW",q.i,q.socket,t,gap,tostring(fx:IsActive()),tostring(fx:IsVisible()))
            end
        end
    end
    local function clearJets()
        for _,q in ipairs(flames) do
            local v=q.fx
            if valid(v) and id(v)==q.addr and valid(q.mesh) and id(v:GetAttachParent())==id(q.mesh) then
                v:SetVisibility(false,false)
                v:Deactivate()
            end
        end
        flames={}
    end
    local function stop(reason)
        c.departureTick=nil
        if not items then return end
        pcall(clearJets)
        local removed=0
        local ok,err=pcall(function()
            if valid(cam) and valid(pc) and valid(pc.Pawn) and id(pc:GetViewTarget())==id(cam)
                and valid(mode) and c.sys:IsStandalone(mode) and pc:IsLocalController() then
                pc:SetViewTargetWithBlend(pc.Pawn,0,0,0,false)
            end
        end)
        if not ok then out("EXIT_CAMERA_ERROR",tostring(err)) end
        for _,a in pairs(items) do
            local good=pcall(function()
                if valid(a) then a:K2_DestroyActor() end
            end)
            if good then removed=removed+1 end
        end
        out("EXIT_RELEASE",side,reason,frames,removed,valid(pc) and kind(pc:GetViewTarget()) or "-")
        items,cam,mode,pc=nil,nil,nil,nil
    end
    local function tick()
        if not items then return end
        local ok,err=pcall(function()
            if c.departed or not valid(mode) or not valid(pc) or not valid(cam) or
                not c.sys:IsStandalone(mode) or not mode:HasMatchEnded() or id(pc:GetViewTarget())~=id(cam) then stop("view") return end
            local t=c.gs:GetTimeSeconds(mode)-start
            if t>=4.65 then stop("complete") return end
            frames=frames+1
            for i=0,4 do shift(items[i],pose(origin,t,i)) end
            if t>=cut then
                local loc=pc.PlayerCameraManager:GetCameraLocation()
                local visible,minRange,maxRange=0,1000000,0
                for j=1,4 do
                    local a=items[j]
                    local pos=a:K2_GetActorLocation()
                    local d=math.sqrt((loc.X-pos.X)^2+(loc.Y-pos.Y)^2+(loc.Z-pos.Z)^2)
                    local mesh=a.SkeletalMeshComponent
                    if mesh:IsVisible() and not a.bHidden and not mesh.bHiddenInGame then visible=visible+1 end
                    minRange,maxRange=math.min(minRange,d),math.max(maxRange,d)
                    local yes,v=pcall(function()return a:WasRecentlyRendered(0.25)end)
                    out("EXIT_AIR",side,2*(j-1)+side,mesh.SkeletalMesh:GetFName():ToString(),math.floor(d),yes and tostring(v) or "unknown")
                end
                out("EXIT_VIEW",side,frames,t,kind(pc:GetViewTarget()),visible,math.floor(minRange),math.floor(maxRange))
                local checked,err=pcall(checkJets,t)
                if not checked then out("EXIT_FX_SKIP",side,tostring(err)) end
                cut=cut+1
            end
        end)
        if not ok then out("EXIT_STEP_ERROR",tostring(err)) stop("rollback") end
    end
    local function begin(g,p,team)
        assert(valid(g) and valid(p) and valid(p.Pawn) and id(p:GetViewTarget())==id(p.Pawn))
        assert(c.sys:IsStandalone(g) and p:IsLocalController() and g:GetWorld():GetFullName()==c.map.world)
        assert(g.GameState.PlayerArray:GetArrayNum()==8 and g.NumBots==7 and g.NumPlayers==1 and g.NumSpectators==0)
        assert(not valid(c.gs:GetPlayerController(g,1)) and id(p.Pawn)==id(g.LocalPlayerPlane))
        assert(g:HasMatchEnded() and g:GetMatchState():ToString()=="WaitingPostMatch" and (team==0 or team==1))
        local src,byAddr={},{}
        for i=team,7,2 do byAddr[c.slots[i].pawn]=i end
        for _,v in ipairs(FindAllOf("SkeletalMeshComponent") or {}) do
            if valid(v) and valid(v.SkeletalMesh) then
                local a=v:GetOwner()
                local i=byAddr[id(a)]
                if i and names[c.lineup[i].id]==v.SkeletalMesh:GetFName():ToString() and
                    id(c.gs:GetGameMode(a))==id(g) and kind(a)==c.lineup[i].class then src[i]=v end
            end
        end
        if not c.exitSource or not valid(c.exitSource.template) then
            for _,fx in ipairs(FindAllOf("ParticleSystemComponent") or {}) do
                if valid(fx) and valid(fx.Template) and fx.Template:GetFName():ToString()=="FX_AfterBurnerCone"
                    and byAddr[id(fx:GetOwner())] and id(c.gs:GetGameMode(fx:GetOwner()))==id(g) then
                    local s,r=fx.RelativeScale3D,fx.RelativeRotation
                    c.exitSource={template=fx.Template,addr=id(fx.Template),rot=ang(r.Pitch,r.Yaw,r.Roll),scale=vec(s.X,s.Y,s.Z)}
                    break
                end
            end
        end
        for i=team,7,2 do assert(valid(src[i]),"no local mesh for slot "..i) end
        local aircraft=StaticFindObject("/Script/Engine.SkeletalMeshActor")
        local camera=StaticFindObject("/Script/Engine.CameraActor")
        assert(valid(aircraft) and valid(camera))
        local base=p.Pawn:K2_GetActorLocation()
        -- The post-match camera looks along +X. Keep all live target markers behind it.
        local front,center,highest=base.X,base.Y,base.Z
        local own={}
        for i=0,7 do own[c.slots[i].pawn]=true end
        for _,v in ipairs(FindAllOf("SkeletalMeshComponent") or {}) do
            if valid(v) and own[id(v:GetOwner())] and id(c.gs:GetGameMode(v:GetOwner()))==id(g) then
                local x=v:GetOwner():K2_GetActorLocation()
                if x.X>front then front,center=x.X,x.Y end
                highest=math.max(highest,x.Z)
            end
        end
        origin=vec(front+5500,center,highest+12000)
        layers={}
        for _,v in ipairs(FindAllOf("ParticleSystemComponent") or {}) do
            if valid(v) and valid(v.Template) and own[id(v:GetOwner())] then
                local key=v.Template:GetFName():ToString()
                if key=="FX_AfterBurnerCore" or key=="FX_AfterBurnerFakelight" or key=="FX_AfterBurnerCone" then
                    local who=v:GetOwner()
                    local m=v:GetAttachParent()
                    if kind(m)=="SkeletalMeshComponent" and valid(m.SkeletalMesh) and id(m:GetOwner())==id(who) then
                        local tag=m.SkeletalMesh:GetFName():ToString().."/"..v:GetAttachSocketName():ToString().."/"..key
                        local l,r,s=v.RelativeLocation,v.RelativeRotation,v.RelativeScale3D
                        if not fit[tag] and l.X*l.X+l.Y*l.Y+l.Z*l.Z<2500 then
                            fit[tag]={template=v.Template,addr=id(v.Template),rot=ang(r.Pitch,r.Yaw,r.Roll),scale=vec(s.X,s.Y,s.Z),loc=vec(l.X,l.Y,l.Z)}
                            out("EXIT_FIT",tag,l.X,l.Y,l.Z,r.Pitch,r.Yaw,r.Roll,s.X,s.Y,s.Z)
                        end
                    end
                end
                if (key=="FX_AfterBurnerCore" or key=="FX_AfterBurnerFakelight") and not layers[key] then
                    local r,s=v.RelativeRotation,v.RelativeScale3D
                    layers[key]={template=v.Template,addr=id(v.Template),rot=ang(r.Pitch,r.Yaw,r.Roll),scale=vec(s.X,s.Y,s.Z)}
                    out("EXIT_LAYER",key,s.X,s.Y,s.Z,r.Pitch,r.Yaw,r.Roll)
                end
            end
        end
        if c.exitSource then
            local f=c.exitSource
            out("EXIT_LAYER","FX_AfterBurnerCone",f.scale.X,f.scale.Y,f.scale.Z,f.rot.Pitch,f.rot.Yaw,f.rot.Roll)
            for _,v in ipairs(FindAllOf("ParticleSystem") or {}) do
                if valid(v) then
                    local key=v:GetFName():ToString()
                    if (key=="FX_AfterBurnerCore" or key=="FX_AfterBurnerFakelight") and not layers[key] then
                        layers[key]={template=v,addr=id(v),scale=f.scale,rot=f.rot}
                        out("EXIT_LAYER",key,"loaded")
                    end
                end
            end
        end
        items,pc,mode,side,frames,cut={},p,g,team,0,0.35
        for j=0,4 do
            local v,r=pose(origin,0,j)
            local a=g:GetWorld():SpawnActor(j==0 and camera or aircraft,v,r)
            assert(kind(a)==(j==0 and "CameraActor" or "SkeletalMeshActor"))
            items[j]=a
            a:SetActorEnableCollision(false)
            a:SetLifeSpan(5.5)
            assert(not a:GetActorEnableCollision())
            if j==0 then cam=a
            else
                local i=2*(j-1)+side
                local original=src[i]
                local mesh=a.SkeletalMeshComponent
                mesh:SetSkeletalMesh(original.SkeletalMesh,true)
                assert(id(mesh.SkeletalMesh)==id(original.SkeletalMesh))
                for k=0,math.min(mesh:GetNumMaterials(),original:GetNumMaterials(),32)-1 do
                    local mat=original:GetMaterial(k)
                    if valid(mat) then mesh:SetMaterial(k,mat) end
                end
                local ok,msg=pcall(jets,mesh,i)
                if not ok then out("EXIT_FX_SKIP",i,tostring(msg)) end
                out("EXIT_SEAT",team,i,mesh.SkeletalMesh:GetFName():ToString())
            end
        end
        start=c.gs:GetTimeSeconds(g)
        p:SetViewTargetWithBlend(cam,0,0,0,false)
        c.departureTick=tick
        out("EXIT_BEGIN",side,kind(p:GetViewTarget()),c.tally.teams[0],c.tally.teams[1])
    end
    return function(g,p,team)
        local ok,msg=pcall(begin,g,p,team)
        if not ok then out("EXIT_SETUP_ERROR",tostring(msg)) stop("setup") end
    end,stop
end
