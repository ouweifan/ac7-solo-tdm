-- Presentation only. Keep the sequence's existing keyframes and use the
-- meshes already loaded for this sortie. Never hide a playing pawn.
local function valid(v) return v and v:IsValid() end
local function id(v) return valid(v) and v:GetAddress() or 0 end
local function cls(v) return valid(v) and v:GetClass():GetFName():ToString() or "-" end
local function pos(v) return {X=v.X,Y=v.Y,Z=v.Z} end
local function rot(v) return {Pitch=v.Pitch,Roll=v.Roll,Yaw=v.Yaw} end
local models={[128]="su30sm",[109]="f16c",[140]="fa44"}
local function dist(a,b)
    return math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2)
end
return function(c,out)
    for i=0,7 do local q=c.lineup[i] models[q.id]=q.tag end
    local active,applied={},false
    -- The IGC creates its own effects. Keep the real template, timing and
    -- parent, but move its origin to the matching socket on the displayed model.
    local burn={FX_AfterBurnerCore=true,FX_AfterBurnerCone=true,FX_AfterBurnerFakelight=true,FX_AfterBurner_HeatDistortion_02=true}
    local function relocate(item,rec,code)
        local part=rec.v
        if cls(part)~="ParticleSystemComponent" or not valid(part.Template) then return end
        local key=part.Template:GetFName():ToString()
        if not burn[key] or id(part:GetAttachParent())~=id(item.host) then return end
        if key=="FX_AfterBurnerCone" and part:IsActive() then
            c.exitSource={template=part.Template,addr=id(part.Template),rot=rot(part.RelativeRotation),scale=pos(part.RelativeScale3D)}
        end
        local from=part:GetAttachSocketName():ToString()
        local left=from=="L_Nozzle" or from=="burner_01"
        if not left and from~="R_Nozzle" and from~="burner_02" then return end
        if not left and item.desired=="f16c" then return end
        local mesh=item.copy.SkeletalMeshComponent
        local target=item.desired=="su30sm" and (left and "L_Nozzle" or "R_Nozzle") or (left and "burner_01" or "burner_02")
        if not mesh:DoesSocketExist(FName(target)) then out("BURN_SOCKET_MISSING",item.seat,target) return end
        local b=mesh:GetSocketLocation(FName(target))
        local delta=dist(b,mesh:K2_GetComponentLocation())
        if delta<15 or delta>75 then out("BURN_RANGE",item.seat,delta) return end
        rec.before=pos(part.RelativeLocation)
        rec.target=target
        rec.kind=key
        part:K2_SetWorldLocation(pos(b),false,{},true)
        if dist(b,part:K2_GetComponentLocation())>0.5 then return end
        part:SetVisibility(true,false)
        out("BURN_SOCKET",code,item.seat,item.desired,key,from,target,delta,tostring(part:IsActive()))
    end
    local function checkFlames(code,sample)
        if c.departed then return end
        for _,item in ipairs(active) do
            if item.code==code and valid(item.copy) and id(item.copy)==item.addr then
                for _,rec in ipairs(item.parts or {}) do
                    local v=rec.v
                    if rec.before and rec.target and valid(v) and id(v)==rec.addr and id(v:GetOwner())==rec.parent then
                        local loc=item.copy.SkeletalMeshComponent:GetSocketLocation(FName(rec.target))
                        local d=dist(loc,v:K2_GetComponentLocation())
                        if d>0.06 and d<35 then
                            v:K2_SetWorldLocation(pos(loc),false,{},true)
                            d=dist(loc,v:K2_GetComponentLocation())
                            item.adjusted=(item.adjusted or 0)+1
                        end
                        if v:IsVisible()~=(d<=0.75) then v:SetVisibility(d<=0.75,false) end
                        if sample and rec.kind=="FX_AfterBurnerCone" then
                            out("BURN_CHECK",code,item.seat,item.desired,rec.target,d,tostring(v:IsActive()),tostring(v:IsVisible()))
                        end
                    end
                end
            end
        end
    end
    local function release(tag)
        c.flameTick=nil
        if #active==0 then return end
        for _,item in ipairs(active) do
            local ok,err=pcall(function()
                out("BURN_RESTORE",item.code or 0,item.seat,item.adjusted or 0)
                local v=item.host
                for _,rec in ipairs(item.parts or {}) do
                    local part=rec.v
                    if valid(part) and id(part)==rec.addr and id(part:GetOwner())==rec.parent then
                        if rec.before then pcall(function() part:K2_SetRelativeLocation(rec.before,false,{},true) end) end
                        if not part:IsVisible() then part:SetVisibility(true,false) end
                    end
                end
                if cls(item.copy)=="SkeletalMeshActor" and id(item.copy)==item.addr then item.copy:K2_DestroyActor() end
            end)
            if not ok then out("CAST_RELEASE_ERROR",tag,tostring(err)) end
        end
        out("CAST_RELEASE",tag,#active)
        active={}
    end
    local function draw(code,m,pc,delay,team)
        if applied or c.departed or not valid(m) or not valid(pc) or not c.sys:IsStandalone(m)
            or not pc:IsLocalController() or m.NumPlayers~=1 or m.NumBots~=7 or m.GameState.PlayerArray:GetArrayNum()~=8
            or m:GetWorld():GetFullName()~=c.map.world or id(c.gs:GetGameMode(pc))~=id(m)
            or cls(pc:GetViewTarget())~="CameraActor" then return end
        local side=team or 0
        if code==10 and c.tally and c.tally.teams[1]>c.tally.teams[0] then side=1 end
        local cam=pc.PlayerCameraManager:GetCameraLocation()
        local byAddr,source,casts={},{},{}
        for i=0,7 do byAddr[c.slots[i].pawn]=i end
        local seen={}
        for _,v in ipairs(FindAllOf("SkeletalMeshComponent") or {}) do
            if valid(v) and valid(v.SkeletalMesh) then
                local a=v:GetOwner()
                local model=v.SkeletalMesh:GetFName():ToString()
                if cls(a)=="AcePlayerPawn_"..model.."_C" and id(c.gs:GetGameMode(a))==id(m) then
                    local i=byAddr[id(a)]
                    if i~=nil then
                        if model==models[c.lineup[i].id] then source[i]=v end
                    elseif not seen[id(a)] and v:IsVisible() and not a.bHidden and not v.bHiddenInGame then
                        local d=dist(cam,v:K2_GetComponentLocation())
                        if d<12000 then
                            out("CAST_PROXY",code,delay,a:GetFName():ToString(),model,tostring(a.bIsIGCMode),cls(a:GetController()),cls(a.PlayerState),math.floor(d))
                            if a.bIsIGCMode and not valid(a:GetController()) and not valid(a.PlayerState) and id(m.LocalPlayerPlane)~=id(a) then
                                seen[id(a)]=true
                                casts[#casts+1]={host=v,owner=id(a),model=model,order=a:GetFName():ToString(),range=d}
                            end
                        end
                    end
                end
            end
        end
        local count=0
        for i=0,7 do if source[i] then count=count+1 end end
        out("CAST_INPUT",code,delay,side,#casts,count)
        if #casts~=4 then return end
        table.sort(casts,function(a,b)
            local i=tonumber(a.order:match("_(%d+)$"))
            local j=tonumber(b.order:match("_(%d+)$"))
            if i and j then return i<j end
            return a.range<b.range
        end)
        for j,item in ipairs(casts) do
            local seat=2*(j-1)+side
            item.seat=seat
            item.desired=assert(models[c.lineup[seat].id])
            if item.desired~=item.model and not source[seat] then return end
        end
        -- Match the nearest close-up to an unmodified IGC aircraft when
        -- that type is in the requested formation. Preserve the four seats.
        local near=1
        for j=2,4 do if casts[j].range<casts[near].range then near=j end end
        local hero=casts[near]
        if hero.model~=hero.desired then
            for j,other in ipairs(casts) do
                if j~=near and other.model==hero.model and other.desired==hero.model and source[hero.seat] then
                    hero.seat,other.seat=other.seat,hero.seat
                    hero.desired,other.desired=other.desired,hero.desired
                    out("CAST_CLOSE",code,hero.seat,hero.model)
                    break
                end
            end
        end
        local ty=StaticFindObject("/Script/Engine.SkeletalMeshActor")
        assert(valid(ty))
        for _,item in ipairs(casts) do
            if item.desired~=item.model then
                local host=item.host
                local v=source[item.seat]
                local actor=m:GetWorld():SpawnActor(ty,pos(host:K2_GetComponentLocation()),rot(host:K2_GetComponentRotation()))
                assert(cls(actor)=="SkeletalMeshActor","display actor")
                item.copy,item.addr=actor,id(actor)
                active[#active+1]=item
                actor:SetActorEnableCollision(false)
                actor:SetLifeSpan(6.5)
                local mesh=actor.SkeletalMeshComponent
                assert(valid(mesh) and id(mesh:GetOwner())==id(actor) and not actor:GetActorEnableCollision())
                mesh:SetSkeletalMesh(v.SkeletalMesh,true)
                assert(id(mesh.SkeletalMesh)==id(v.SkeletalMesh))
                local n=math.min(32,v:GetNumMaterials(),mesh:GetNumMaterials())
                for i=0,n-1 do
                    local mat=v:GetMaterial(i)
                    if valid(mat) then mesh:SetMaterial(i,mat) end
                end
                actor:K2_AttachToComponent(host,FName("None"),2,2,2,false)
                assert(id(actor:GetAttachParentActor())==item.owner and mesh:IsVisible() and
                    dist(mesh:K2_GetComponentLocation(),host:K2_GetComponentLocation())<1,"attachment")
            end
        end
        -- The sequence resets Actor.bHidden on its next frame. Keep the
        -- visibility state of components owned by the presentation proxy.
        local masks={}
        for _,item in ipairs(casts) do
            if item.copy then
                local a=item.host:GetOwner()
                assert(id(a)==item.owner and a.bIsIGCMode and not a.bHidden and not valid(a:GetController()) and not valid(a.PlayerState))
                masks[item.owner]=item
                item.parts={}
            end
        end
        local hidden={}
        local function mask(v)
            if not valid(v) or hidden[id(v)] or not v:IsVisible() then return end
            local a=v:GetOwner()
            local item=masks[id(a)]
            if not item then return end
            hidden[id(v)]=true
            item.parts[#item.parts+1]={v=v,addr=id(v),parent=id(a)}
            v:SetVisibility(false,false)
            local k=cls(v)
            out("CAST_PART",code,item.seat,k,v:GetFName():ToString())
        end
        local primitive=StaticFindObject("/Script/Engine.PrimitiveComponent")
        local fast=valid(primitive) and valid(StaticFindObject("/Script/Engine.Actor:GetComponentsByClass"))
        if fast then
            for _,item in pairs(masks) do
                local ok=pcall(function()
                    local list=item.host:GetOwner():GetComponentsByClass(primitive)
                    list:ForEach(function(_,entry) mask(entry:get()) end)
                end)
                if not ok or #item.parts<=1 then fast=false end
            end
        end
        if not fast and next(masks) then
            for _,tyName in ipairs({"SkeletalMeshComponent","StaticMeshComponent","ParticleSystemComponent"}) do
                for _,v in ipairs(FindAllOf(tyName) or {}) do mask(v) end
            end
        end
        for _,item in ipairs(casts) do
            if item.copy then
                mask(item.host)
                item.code=code
                for _,rec in ipairs(item.parts) do
                    local ok,why=pcall(relocate,item,rec,code)
                    if not ok then out("BURN_SKIP",code,item.seat,tostring(why)) end
                end
                assert(not item.host:IsVisible() and item.copy.SkeletalMeshComponent:IsVisible())
                out("CAST_MASK",code,item.seat,item.model,item.desired,#item.parts,tostring(not item.host:IsVisible()),tostring(item.copy.bHidden))
            end
            out("CAST_SEAT",code,item.seat,item.order,item.model,item.desired,item.copy and 1 or 0)
        end
        local nextAt=0
        local function align()
            if c.departed or not valid(m) or not valid(pc) or cls(pc:GetViewTarget())~="CameraActor" or not c.sys:IsStandalone(m) then
                c.flameTick=nil
                return
            end
            local t=c.gs:GetTimeSeconds(m)
            if t>=nextAt then
                nextAt=t+0.035
                checkFlames(code,false)
            end
        end
        if #active>0 then c.flameTick=function()
            local ok,msg=pcall(align)
            if not ok then out("BURN_TICK_ERROR",code,tostring(msg)) c.flameTick=nil end
        end end
        applied=true
        out("CAST_APPLIED",code,delay,side,#active)
    end
    return function(code,g,p,team)
        release("before")
        applied=false
        for _,delay in ipairs({120,350,750}) do
            ExecuteInGameThreadWithDelay(delay,function()
                if c.departed or applied then return end
                local ok,msg=pcall(draw,code,g,p,delay,team)
                if not ok then
                    out("CAST_ERROR",code,delay,tostring(msg))
                    release("rollback")
                    applied=true
                end
            end)
        end
        for _,delay in ipairs({650,1800,3000}) do
            ExecuteInGameThreadWithDelay(delay,function()
                if c.departed then return end
                local ok,why=pcall(checkFlames,code,true)
                if not ok then out("BURN_CHECK_SKIP",code,tostring(why)) end
            end)
        end
        ExecuteInGameThreadWithDelay(5500,function()
            if not c.departed then release("after") end
        end)
    end
end
