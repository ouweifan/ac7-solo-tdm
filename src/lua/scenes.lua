-- Single local round. Never change game state or synthesize IGC completion.
local function valid(o) return o and o:IsValid() end
local function id(o) return valid(o) and o:GetAddress() or 0 end
local function name(o) return valid(o) and o:GetClass():GetFName():ToString() or "-" end
return function(c,out)
    local done={}
    local depart,release=dofile(c.dir..'departure.lua')(c,out)
    local display=dofile(c.dir.."display.lua")(c,out)
    local function dispatch(t,g,p,code,label,variant,team)
        variant=variant or 0
        local unique=code*10+variant
        if done[unique] then return end
        done[unique]=true
        local a=c.common
        out("SCENE_GATE",t,label,name(a),valid(a) and name(a.MissionGameMode) or "-",name(g))
        if name(a)~="common_TeamDeathMatch_C" or name(g)~="AceTeamDeathMatchGameMode_C" then return end
        -- Streamed maps have a separate asset World. Resolve against the active
        -- world actor list and the actual authoritative mode, including owner.
        local list={}
        c.gs:GetAllActorsOfClass(g,a:GetClass(),list)
        local found=0
        for _,entry in ipairs(list) do if id(entry:get())==id(a) then found=found+1 end end
        local linked=id(a.MissionGameMode)==id(g)
        local mode=id(c.gs:GetGameMode(a))==id(g)
        local inst=id(c.gs:GetGameInstance(a))==id(c.gi)
        out("SCENE_WORLD",t,tostring(id(a:GetWorld())==id(g:GetWorld())),tostring(linked),tostring(mode),tostring(inst),#list,found,
            tostring(c.sys:IsStandalone(g)),tostring(g:GetWorld():GetFullName()==c.map.world),c.gi:GetMissionID(),c.map.id,
            tostring(p:IsLocalController()),g.NumPlayers,g.NumBots,g.NumSpectators,g.GameState.PlayerArray:GetArrayNum(),
            id(c.gs:GetPlayerController(g,1)),tostring(id(p.Pawn)==id(g.LocalPlayerPlane)),tostring(valid(p.Pawn)))
        if not linked or not mode or not inst or found~=1 or #list~=1 or not c.sys:IsStandalone(g)
            or g:GetWorld():GetFullName()~=c.map.world or c.gi:GetMissionID()~=c.map.id or not p:IsLocalController()
            or g.NumPlayers~=1 or g.NumBots~=7 or g.NumSpectators~=0 or g.GameState.PlayerArray:GetArrayNum()~=8
            or valid(c.gs:GetPlayerController(g,1)) or id(p.Pawn)~=id(g.LocalPlayerPlane) or not valid(p.Pawn) then return end
        local verified=false
        local e=StaticFindObject("/Script/Nimbus.EMultiplayerIGCType")
        if valid(e) then e:ForEachName(function(n,v)
            if v==code and n:ToString()=="EMultiplayerIGCType::"..label then verified=true end
        end) end
        local args={}
        a:GetClass():ForEachFunction(function(f)
            if f:GetFName():ToString()=="PlayIGC" then
                f:ForEachProperty(function(k) args[#args+1]=k:GetFName():ToString().."="..k:GetClass():GetFName():ToString() end)
            end
        end)
        out("SCENE_SIGNATURE",t,tostring(verified),table.concat(args,","))
        if verified and table.concat(args,",")=="IGCType=EnumProperty,IGCSet=IntProperty" then
            out("SCENE_CALL",t,code,label,variant)
            a:PlayIGC(code,variant)
            out("SCENE_RETURN",t,code,label)
            display(code,g,p,team)
        end
    end
    -- Sample components rather than just actors. Reused emitters never start
    -- another BeginPlay. No particle or rendering settings are changed.
    local seen={}
    local function effects(t,g)
        if not (t==2000 or t==8500 or t==23000 or t==c.bannerMs or
            t>=25000 and t<c.zeroMs and t%2000==0) then return end
        if not c.sys:IsStandalone(g) or g:GetWorld():GetFullName()~=c.map.world then return end
        local list=FindAllOf("ParticleSystemComponent") or {}
        local live,visible,count=0,0,0
        local families={}
        for _,o in ipairs(list) do
            if valid(o) and valid(o.Template) and o:IsActive() then
                local actor=o:GetOwner()
                if valid(actor) and id(c.gs:GetGameMode(actor))==id(g) then
                    live=live+1
                    if o:IsVisible() then
                        visible=visible+1
                        local k=o.Template:GetFName():ToString().."/"..name(actor)
                        families[k]=(families[k] or 0)+1
                        if t==23000 and k:find("FX_AfterBurnerCone/") then
                            local ok,reason=pcall(function()
                                local body=actor.PlaneBodyMesh
                                local a,b=o:K2_GetComponentLocation(),body:K2_GetComponentLocation()
                                local q=o:K2_GetComponentRotation()
                                local f,r,u=body:GetForwardVector(),body:GetRightVector(),body:GetUpVector()
                                local function dot(v)return v.X*(a.X-b.X)+v.Y*(a.Y-b.Y)+v.Z*(a.Z-b.Z) end
                                out("NOZZLE",name(actor),dot(f),dot(r),dot(u),q.Pitch,q.Yaw,q.Roll,
                                    name(o:GetAttachParent()),o:GetAttachSocketName():ToString())
                            end)
                            if not ok then out("NOZZLE_SKIP",t,tostring(reason)) end
                        end
                    end
                end
            end
        end
        for k,n in pairs(families) do
            count=count+1
            if not seen[k] or seen[k]<t-8000 then out("FX_COMPONENT",t,k,n) seen[k]=t end
        end
        out("FX_TOTAL",t,#list,live,visible,count)
    end
    local function models(t,g,p)
        local cam=p.PlayerCameraManager:GetCameraLocation()
        local actors={}
        for _,v in ipairs(FindAllOf("SkeletalMeshComponent") or {}) do
            if valid(v) and valid(v.SkeletalMesh) and v:IsVisible() and not v.bHiddenInGame then
                local a=v:GetOwner()
                if valid(a) and not a.bHidden and id(c.gs:GetGameMode(a))==id(g) then
                    local b=v:K2_GetComponentLocation()
                    local d=math.floor(math.sqrt((cam.X-b.X)^2+(cam.Y-b.Y)^2+(cam.Z-b.Z)^2))
                    if d<50000 then
                        local k=v.SkeletalMesh:GetFName():ToString()
                        out("SCENE_MESH",t,name(a),k,d)
                        actors[id(a)]=true
                    end
                end
            end
        end
        local total=0
        for _ in pairs(actors) do total=total+1 end
        out("SCENE_MODELS",t,total)
    end
    -- The result board displays the verdict. Hide all three layers of the
    -- current pilot's instruments in WaitingPostMatch. Travel frees this HUD.
    local function cinema(t,g,p)
        if not (valid(g) and c.sys:IsStandalone(g) and g:HasMatchEnded()
            and g:GetMatchState():ToString()=="WaitingPostMatch" and valid(p) and p:IsLocalController()
            and valid(p.Pawn) and p.Pawn:IsPlayerControlled()) then return end
        local h=p.Pawn:GetNimbusHUD()
        if not valid(h) or id(h.PlayerPlane)~=id(p.Pawn) then return end
        local w=h.HudWidget
        if name(w)~="AceMainFlightHUD_C" or not w:IsInViewport() or not valid(w.WidgetTree) then return end
        local base=w.WidgetTree.RootWidget
        local function is(v,k)return name(v)=="CanvasPanel" and v:GetFName():ToString()==k end
        if not is(base,"BaseCanvas") or base:GetChildrenCount()<1 then return end
        local main=base:GetChildAt(0)
        if not is(main,"MainCanvas") or main:GetChildrenCount()~=3 then return end
        local a,b,s=main:GetChildAt(0),main:GetChildAt(1),main:GetChildAt(2)
        if not (is(a,"ConditionallyVisibleCanvas") and is(b,"AlwaysVisibleCanvas") and is(s,"SystemMessageCanvas")) then return end
        for _,v in ipairs({a,b,s}) do
            if v:GetVisibility()~=2 then v:SetVisibility(2) end
        end
        -- Target boxes can also be drawn by the player's HUD on the 3D canvas.
        -- The local results panel belongs to a different viewport widget.
        if w:GetVisibility()~=2 then w:SetVisibility(2) end
        if h.bShowHUD==true then h.bShowHUD=false end
        out("EXIT_MARKERS",t,w:GetVisibility(),tostring(h.bShowHUD))
        out("EXIT_HUD",t,a:GetVisibility(),b:GetVisibility(),s:GetVisibility())
    end
    local function inspect(t,g,p)
        if c.bannerMs and t>=c.bannerMs and t<=c.detailMs then
            local ok,why=pcall(cinema,t,g,p)
            if not ok and not done.hud then out("EXIT_HUD_SKIP",t,tostring(why)) done.hud=true end
        end
        if t==1500 then out("NO_MANUAL_INTRO",t) end
        if t==c.bannerMs and (c.detailMs or 0)<t+11000 then out("SCENE_SHORT_WINDOW",t,c.detailMs or 0) return end
        if t==c.bannerMs and c.finishMs and g:HasMatchEnded() and c.tally and g:GetMatchState():ToString()=="WaitingPostMatch" then
            local x,y=c.tally.teams[0],c.tally.teams[1]
            if x and y then depart(g,p,x>y and 1 or x==y and 1 or 0) end
        end
        if c.bannerMs and t==c.bannerMs+5000 and c.finishMs and g:HasMatchEnded() and c.tally and g:GetMatchState():ToString()=="WaitingPostMatch" then
            release("handoff")
            local x,y=c.tally.teams[0],c.tally.teams[1]
            if x and y then out("NO_MANUAL_OUTRO",t) end
        end
        if t==2000 or (c.bannerMs and (t==c.bannerMs+2000 or t==c.bannerMs+7000)) then
            local ok,err=pcall(models,t,g,p)
            if not ok then out("SCENE_MODELS_ERROR",t,tostring(err)) end
        end
        if t<=15000 or c.finishMs then
            local cam=p.PlayerCameraManager
            local a,b=cam:GetCameraLocation(),p.Pawn:K2_GetActorLocation()
            out("SCENE_CAMERA",t,name(p:GetViewTarget()),math.floor(math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2)),name(cam))
        end
    end
    return function(t,g,p)
        if not done.fx then
            local ok,msg=pcall(effects,t,g)
            if not ok then done.fx=true out("FX_ERROR",t,tostring(msg)) end
        end
        local ok,msg=pcall(inspect,t,g,p)
        if not ok and (not done.error or t==1500 or t==c.bannerMs) then out("SCENE_ERROR",t,tostring(msg)) done.error=true end
    end
end
