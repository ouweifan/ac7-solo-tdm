-- Local re-entry using the original player controller and the TDM override.
return function(c,out,m,pc,r)
    local relink=dofile(c.dir.."current-link.lua")(c,out,m,pc,r)
    local original=r.planes[0]
    local state=pc.PlayerState
    local valid,same=r.valid,r.same
    local function kind(o) return valid(o) and o:GetClass():GetFName():ToString() or "-" end
    local model
    local first,full,gun,special,loadout
    local last
    local function flag(x)return x and "1" or "0" end
    local replaced,attempted,keySent,spawnAt,linked,reopened
    local lives,recheck=0,0
    c.confirmLoss=function()
        local row=c.deaths[0]
        return row and not row.new and c.loss and not row.credit and
            valid(original) and not original:IsAlive() and original:GetHealth()==0 and
            same(pc.Pawn,original) and same(pc.PlayerState,state) and same(state:GetOwner(),pc) and
            same(m.LocalPlayerPlane,original) and same(original:GetController(),pc) and
            m:GetWorld():GetFullName()==c.map.world and same(c.gs:GetGameMode(m),m) and c.sys:IsStandalone(m) and
            m.GameState.PlayerArray:GetArrayNum()==8 and m:IsMatchInProgress() and not c.gs:IsGamePaused(m)
    end
    local function replace(t)
        if attempted or not c.loss or t<recheck then return end
        local delay=math.max(5.5,m.MinRespawnDelay)
        if t-c.loss<delay*1000 then return end
        local death=c.deaths[0]
        if not death or not death.credit or death.new then return end
        local elapsed=c.gs:GetTimeSeconds(m)-death.when
        assert(elapsed>=0)
        if elapsed<delay then
            out("PILOT_DELAY",t,t-c.loss,elapsed,delay)
            return
        end
        recheck=t+500
        out("PILOT_READY",t,t-c.loss,elapsed,delay)
        assert(valid(original) and not original:IsAlive() and original:GetHealth()==0)
        assert(same(pc.Pawn,original) and same(m.LocalPlayerPlane,original) and same(original:GetController(),pc))
        assert(same(pc.PlayerState,state) and same(state:GetOwner(),pc) and not state.bIsABot and not state.bIsSpectator)
        assert(m.GameState.PlayerArray:GetArrayNum()==8 and m.NumPlayers==1 and m.NumBots==c.engineBots)
        assert(not valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay) and not valid(c.gi.MapChangeManager.CurrentRequestInfo.TransitionDelay))
        assert(not c.gs:IsGamePaused(m) and m:IsMatchInProgress() and m:GetWorld():GetFullName()==c.map.world)
        local refs={}
        for i=1,7 do
            local other=r.planes[i]
            if valid(other) and other:IsAlive() then
                local p=other:K2_GetActorLocation()
                local v=other:GetVelocity()
                refs[#refs+1]={p.X,p.Y,p.Z,v.X,v.Y,v.Z,i}
            end
        end
        assert(#refs>=1)
        local spots,minimum,pick=r.starts(0,refs)
        local spot,closest,rank=nil,nil,math.huge
        local goal
        local function heading(a,q)
            local dx,dy,dz=a.X-q[1],a.Y-q[2],a.Z-q[3]
            local d=math.sqrt(dx^2+dy^2+dz^2)
            local speed=math.sqrt(q[4]^2+q[5]^2+q[6]^2)
            if speed<1000 or speed>4000 or d<1 then return end
            local dot=(dx*q[4]+dy*q[5]+dz*q[6])/(speed*d)
            local dt=(d-15000)/(speed+1666)
            local x,y,z=q[1]+q[4]*dt-a.X,q[2]+q[5]*dt-a.Y,q[3]+q[6]*dt-a.Z
            local pitch=math.deg(math.atan(z,math.sqrt(x^2+y^2)))
            local cost=(1-dot)*180000+math.abs(dt-13)*2100+math.abs(pitch)*350
            if dt>7 and dt<17 and dot>0.79 and math.abs(pitch)<17 then
                return {cost=cost,when=dt,yaw=math.deg(math.atan(y,x)),pitch=pitch,slot=q[7],dot=dot}
            end
        end
        for _,entry in ipairs(pick and {} or spots) do
            local o=entry:get()
            if valid(o) and o.IsRespawn and not o.IsTeam and
                o:GetFullName():find(c.map.respawnLevel,1,true) and
                same(c.gs:GetGameMode(o),m) and same(c.gs:GetGameInstance(o),c.gi) and c.sys:IsStandalone(o) then
                local a=o:K2_GetActorLocation()
                local f=o:GetActorForwardVector()
                local d,dot=math.huge,0
                for _,q in ipairs(refs) do
                    local x,y,z=q[1]-a.X,q[2]-a.Y,q[3]-a.Z
                    local u=math.sqrt(x*x+y*y+z*z)
                    if u>0 and u<d then d,dot=u,(f.X*x+f.Y*y+f.Z*z)/u end
                end
                local v=d+20000*(1-dot)
                if a.Z>=r.spawnFloor and d>=minimum then
                    local q=#refs==1 and refs[1] or nil
                    local line=q and q[7]%2==1 and heading(a,q) or nil
                    local cost=line and line.cost or v+1000000
                    if cost<rank then spot,closest,rank,goal=o,d,cost,line end
                end
            end
        end
        if pick then spot,closest=pick.o,pick.d end
        out("STREAM_STARTS",t,#spots,#refs,tostring(valid(spot)))
        if not valid(spot) then out("WAIT_SPOT",0) return end
        assert(closest>=minimum)
        lives=lives+1
        attempted=true
        out("PILOT_SPOT",t,math.floor(closest),m.MinimumRespawnDistanceInMeter,m.MinRespawnDelay,spot:GetFName():ToString())
        local ty=m:GetDefaultPawnClassForController(pc)
        out("PILOT_TYPE",t,valid(ty) and ty:GetFName():ToString() or "-",kind(original))
        assert(same(ty,original:GetClass()))
        out("PILOT_RETIRE",t)
        c.retire(0)
        if original:IsActivated() then original:SetActive(false,false) end
        assert(same(pc.Pawn,original) and not original:IsAlive())
        out("PILOT_DETACH",t)
        pc:UnPossess()
        assert(not valid(pc.Pawn) and same(pc.PlayerState,state) and same(state:GetOwner(),pc))
        out("PILOT_RESTART",t,kind(m.LocalPlayerPlane))
        m:RestartPlayer(pc)
        local p=pc.Pawn
        out("PILOT_BOUND",t,kind(p),flag(same(m.LocalPlayerPlane,p)),flag(same(original,m.LocalPlayerPlane)))
        assert(valid(p) and not same(p,original) and same(p.PlayerState,state) and same(p:GetController(),pc))
        assert(kind(p)==c.plane.class and same(p:GetWorld(),m:GetWorld()) and p:IsAlive() and p:IsPlayerControlled())
        local ms=(FindAllOf("Mission") or {})[1]
        assert(valid(ms) and same(c.gs:GetGameMode(ms),m) and same(c.gs:GetGameInstance(ms),c.gi) and same(p,m.LocalPlayerPlane))
        local function info(stage)
            local hud=p:GetNimbusHUD()
            local x=p:GetComponentByClass(StaticFindObject("/Script/Nimbus.TargetSelectionComponent"))
            out("PILOT_LINK",stage,flag(same(ms.PlayerPlane,original)),flag(same(ms.PlayerPlane,p)),
                flag(same(hud,original:GetNimbusHUD())),flag(same(x.HUD,hud)),flag(p:GetNimbusHUDEnabled()),
                valid(hud) and flag(hud:GetHUDEnabled()) or "-",p.PlaneSWP,original.PlaneSWP,c.gi:GetSelectedPlaneSWP(),
                p.PlayerWeaponActivator:GetMainWeaponCount(),kind(p.PlayerWeaponActivator:GetArmedWeapon()),kind(p.PlayerHUDModeManager))
        end
        info("before")
        assert(same(ms.PlayerPlane,p) or same(ms.PlayerPlane,original))
        if same(ms.PlayerPlane,original) then ms.PlayerPlane=p end
        assert(same(ms.PlayerPlane,p))
        info("linked")
        if not p:IsActivated() then
            local rot=spot:K2_GetActorRotation()
            if pick then rot.Yaw,rot.Pitch,rot.Roll=pick.yaw,0,0
            elseif goal then
                rot.Yaw,rot.Pitch,rot.Roll=goal.yaw,goal.pitch,0
                out("INTERCEPT",t,goal.slot,goal.when,goal.dot,rot.Pitch,rot.Yaw)
            end
            local moved=p:K2_TeleportTo(spot:K2_GetActorLocation(),rot)
            out("START_ADJUST",t,flag(moved),spot:GetFName():ToString())
            p:SetActive(true,false)
        end
        assert(same(pc.PlayerState,state) and same(p.PlayerState,state) and same(state:GetOwner(),pc))
        info("active")
        local a=p:K2_GetActorLocation()
        local d=math.huge
        for _,q in ipairs(refs) do d=math.min(d,math.sqrt((q[1]-a.X)^2+(q[2]-a.Y)^2+(q[3]-a.Z)^2)) end
        if pick then
            local b=spot:K2_GetActorLocation()
            out("PICK_ACTUAL",0,math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2),p:K2_GetActorRotation().Yaw,pick.yaw)
        end
        out("PILOT_ACTUAL",t,math.floor(d),math.floor(a.Z))
        replaced=p
        spawnAt=t
        local fresh=p.PlayerWeaponActivator
        if (loadout==1 or loadout==2) and c.plane.slot==loadout and original.PlaneSWP==loadout and p.PlaneSWP==0 and
            c.gi:GetSelectedPlaneSWP()==loadout and same(pc.Pawn,p) and p:IsLocallyControlled() and
            valid(fresh) and same(fresh:GetOwner(),p) and fresh:GetMainWeaponCount()==-1 and fresh.MaxMainWeaponCount==-1 and
            fresh:GetSpecialWeaponCount()==-1 and fresh.MaxSpecialWeaponCount==-1 then
            p.PlaneSWP=loadout
        end
        assert(p.PlaneSWP==c.plane.slot,"respawn slot mismatch")
        if p.PlayerWeaponActivator:GetMainWeaponCount()==-1 and p.PlaneSWP==original.PlaneSWP and p.PlaneSWP>=0 and p.PlaneSWP<=2 then
            out("PILOT_INIT",t,p.PlaneSWP)
            assert(model==c.plane.id and full==c.plane.main and special==c.plane.ammo and loadout==p.PlaneSWP and gun>=-1)
            local old,new=original.PlayerWeaponActivator,p.PlayerWeaponActivator
            assert(valid(old) and valid(new) and not same(old,new) and same(old:GetClass(),new:GetClass()))
            out("CAPACITY",old.MaxGunCount,old.MaxMainWeaponCount,old.MaxSpecialWeaponCount,old.MaxFlareCount,
                new.MaxGunCount,new.MaxMainWeaponCount,new.MaxSpecialWeaponCount,new.MaxFlareCount)
            assert(old.MaxMainWeaponCount==full and old.MaxSpecialWeaponCount==special and old.MaxGunCount==gun)
            assert(same(p:GetClass(),original:GetClass()) and same(old.MainWeaponClass,new.MainWeaponClass))
            out("MODEL",model,original.PlaneTypeID,p.PlaneTypeID,c.gi:GetSelectedPlaneID(),
                kind(original.UpgradeParts),kind(p.UpgradeParts),flag(same(original.PlayerParamDataTable,p.PlayerParamDataTable)))
            assert(model==original.PlaneTypeID and model>=0 and same(pc.Pawn,p) and p:IsLocallyControlled())
            if p.PlaneTypeID~=model then
                p.PlaneTypeID=model
                out("MODEL_REBOUND",t,p.PlaneTypeID)
            end
            assert(p.PlaneTypeID==model)
            p:InitializeWeaponSystem(loadout)
            out("AFTER_CAP",new.MaxGunCount,new.MaxMainWeaponCount,new.MaxSpecialWeaponCount,new:GetMainWeaponCount(),new:GetSpecialWeaponCount())
            info("equipped")
        end
        local sel=p:GetComponentByClass(StaticFindObject("/Script/Nimbus.TargetSelectionComponent"))
        assert(valid(sel) and same(sel:GetOwner(),p) and same(sel.PlayerWeaponActivator,p.PlayerWeaponActivator))
        assert(same(pc.Pawn,p) and same(ms.PlayerPlane,p) and same(m.LocalPlayerPlane,p) and p:IsActivated() and p:IsAlive())
        assert(p.PlayerWeaponActivator:GetMainWeaponCount()==full and same(p:GetController(),pc))
        r.planes[0],r.selectors[0]=p,sel
        c.slots[0].pawn=p:GetAddress()
        assert(r.safe(0))
        c.bindPilot()
        c.deaths[0].new=true
        r.remember(0,original)
        local radioOK=pcall(function()
            local cl=StaticFindObject("/Script/Nimbus.PlaneRadioStateComponent")
            local old=valid(original) and original:GetComponentByClass(cl)
            local freshRadio=p:GetComponentByClass(cl)
            out("RADIO_TRANSFER",t,flag(valid(original)),flag(valid(old)),flag(valid(old) and same(old:GetOwner(),original)),
                flag(valid(old) and same(old.TeamDeathMatchGameMode,m)),flag(valid(original) and original:IsAlive()),
                flag(valid(original) and original:IsActivated()),flag(valid(original) and same(original:GetController(),pc)),
                flag(valid(freshRadio) and same(freshRadio:GetOwner(),p)),flag(valid(freshRadio) and same(freshRadio.TeamDeathMatchGameMode,m)))
        end)
        if not radioOK then out("TRANSFER_UNKNOWN",t) end
        out("PILOT_SLOT",t,r.slot(p),r.slot(original),flag(r.safe(0)))
        out("PILOT_SPAWN",t,p:GetHealth(),flag(p:IsActivated()),flag(same(m.LocalPlayerPlane,p)),flag(p:IsPlayerControlled()))
    end
    local function observe(t)
        if not valid(replaced) or t%500~=0 then return end
        local p=replaced
        local w=p.PlayerWeaponActivator
        local hud=p:GetNimbusHUD()
        local v=p:GetVelocity()
        local sel=p:GetComponentByClass(StaticFindObject("/Script/Nimbus.TargetSelectionComponent"))
        if not linked and t>=spawnAt+1000 and r.safe(0) then
            local ms=(FindAllOf("Mission") or {})[1]
            assert(same(ms.PlayerPlane,p) and same(ms.NimbusHUD,hud) and same(hud,first) and same(hud:GetOwner(),pc))
            assert(same(sel:GetOwner(),p) and not valid(sel.HUD) and not original:IsActivated())
            local f=assert(io.open(c.dir..c.key.."-meta.tsv","r"))
            local matches=0
            for line in f:lines() do if line=="SENSOR_OWNER\t1" then matches=matches+1 end end
            local found=matches==lives
            f:close()
            out("OWNER_READY",t,flag(found))
            if not found then return end
            assert(same(hud.PlayerPlane,original) and same(pc.Pawn,p))
            out("HUD_OWNER",t,flag(same(hud.OwningPlayer,original)),flag(same(hud.OwningPlayerController,pc)))
            assert(same(hud.OwningPlayer,original) and same(hud.OwningPlayerController,pc))
            hud.OwningPlayer=p
            assert(same(hud.OwningPlayer,p))
            hud.PlayerPlane=p
            assert(same(hud.PlayerPlane,p))
            sel.HUD=hud
            linked=t
            local ok,msg=pcall(relink,t,original,p,hud)
            if not ok then out("RELINK_SKIP",t,tostring(msg)) end
            out("SENSOR_LINK",t,flag(same(sel.HUD,hud)),flag(same(hud.PlayerPlane,p)),flag(same(hud.PlayerPlane,original)))
        end
        if linked and not reopened and t>=linked+1500 and r.safe(0) and same(sel.HUD,hud) and same(hud.PlayerPlane,p) and same(hud,first) then
            hud:ChangeHUDMode(0)
            reopened=t
            c.resumePanel()
            out("HUD_REOPEN",t,flag(hud:GetHUDEnabled()),flag(p:GetNimbusHUDEnabled()))
        end
        if reopened and t==reopened+2500 then
            local function inspect(who,widget)
                if not valid(widget) then return end
                local cl=widget:GetClass()
                for i=1,10 do
                    if not valid(cl) or cl:GetFName():ToString()=="Actor" or cl:GetFName():ToString()=="UserWidget" then break end
                    cl:ForEachProperty(function(prop)
                        local name=prop:GetFName():ToString()
                        if prop:GetClass():GetFName():ToString()=="ObjectProperty" then
                            local ok,v=pcall(function() return widget[name] end)
                            if ok and valid(v) and (same(v,p) or same(v,original) or same(v,original.PlayerWeaponActivator)
                                or name:lower():find("speed") or name:lower():find("weapon") or name:lower():find("altitude")
                                or name:lower():find("player") or name:lower():find("plane")) then
                                out("PANEL_MEMBER",who,name,kind(v),flag(same(v,original)),flag(same(v,p)),flag(same(v,original.PlayerWeaponActivator)))
                            end
                        end
                    end)
                    cl=cl:GetSuperStruct()
                end
            end
            inspect("HUD",hud)
            inspect("FLIGHT",hud.HudWidget)
            inspect("CONTROL",p.PlayerHUDModeManager)
            out("FLIGHT_LAYER",t,flag(hud.HudWidget:IsInViewport()),hud.HudWidget:GetVisibility(),flag(hud:GetHUDEnabled()))
        end
        if t%1000==0 then
            out("TRACK",t,flag(r.safe(0)),flag(same(sel.HUD,hud)),flag(hud:GetHUDEnabled()),flag(sel:IsComponentTickEnabled()),
                r.slot(sel:GetSelectedTarget()),r.slot(p:GetLockedOnTarget()),flag(p:GetNimbusHUDEnabled()),w:GetSpecialWeaponCount())
        end
        out("PILOT_FLY",t,p:GetHealth(),flag(p:IsAlive()),flag(p:IsActivated()),flag(same(p,pc.Pawn)),flag(same(p,m.LocalPlayerPlane)),
            flag(p.bEnableWeaponInput),flag(p:IsWeaponSystemDisabled()),valid(w) and w:GetMainWeaponCount() or -2,kind(hud),
            math.floor(math.sqrt(v.X^2+v.Y^2+v.Z^2)),valid(sel) and sel.TargetCandidates:GetArrayNum() or -1,
            valid(sel) and sel.AllyGameObjects:GetArrayNum() or -1,flag(p.bIsIGCMode))
        local aim=r.slot(p:GetLockedOnTarget())
        local range,cosine=r.sight(0,7)
        out("PLANE_RANGE",t,range,cosine,r.slot(sel:GetSelectedTarget()),aim)
        if not keySent and t>=30500 and t<=c.zeroMs-4000 and type(aim)=="number" and aim%2==1 and r.safe(aim) and
            same(sel:GetFirstLockedOnTarget(),r.planes[aim]) and same(p,pc.Pawn) and same(m.LocalPlayerPlane,p) and p:IsActivated() and p:IsAlive() and
          p.bEnableWeaponInput and not p:IsWeaponSystemDisabled() and valid(w) and w:GetMainWeaponCount()==full and m:IsMatchInProgress() then
            local d,dot=r.sight(0,aim)
            if d>=6000 and d<24200 and dot>0.88 then
                keySent=true
                out("LOCK_AFTER",t,aim,d,dot)
                out("PILOT_KEY",t,full)
            end
        end
    end
    local function comparePanel(t)
        local root=pc.Pawn:GetNimbusHUD()
        local function walk(widget,depth,idx)
            if depth>5 or not valid(widget) or idx.n>120 then return end
            local name=widget:GetFName():ToString()
            local cl=kind(widget)
            idx.n=idx.n+1
            local code=(cl.." "..name):lower()
            if depth<3 or code:find("weapon") or code:find("alt") or code:find("speed") or code:find("plane") or code:find("flight") then
                out("WIDGET_STATE",t,depth,cl,name,widget:GetVisibility(),flag(widget:IsVisible()))
            end
            if widget:IsA(StaticFindObject("/Script/UMG.PanelWidget")) then
                for j=0,widget:GetChildrenCount()-1 do walk(widget:GetChildAt(j),depth+1,idx) end
            end
        end
        local ok,msg=pcall(function()
            local w=root.HudWidget
            out("FLIGHT_INFO",t,flag(w:IsInViewport()),w:GetVisibility(),flag(root:GetHUDEnabled()),flag(pc.Pawn:GetNimbusHUDEnabled()),
                flag(same(root.OwningPlayer,pc.Pawn)),flag(same(root.PlayerPlane,pc.Pawn)),flag(pc.Pawn:IsActorTickEnabled()))
            walk(w.WidgetTree.RootWidget,0,{n=0})
        end)
        if not ok then out("OBS_SKIPPED",t,tostring(msg)) end
    end
    c.watchPilot=function(t)
        if not valid(m) or not c.sys:IsStandalone(m) or not valid(pc) or not pc:IsLocalController() or
            not same(c.gs:GetGameMode(m),m) or not same(c.gs:GetPlayerController(m,0),pc) or
            valid(c.gs:GetPlayerController(m,1)) or c.gi:GetMissionID()~=c.map.id then return true end
        if (t==4000 or t==34000) and r.safe(0) then comparePanel(t) end
        if t==3000 and r.safe(0) then
            local w=original.PlayerWeaponActivator
            model=original.PlaneTypeID
            first=original:GetNimbusHUD()
            out("FIRST_MODEL",model,c.gi:GetSelectedPlaneID(),kind(original.UpgradeParts),kind(original.PlayerParamDataTable),r.planes[1].PlaneTypeID)
            full,gun,special,loadout=w:GetMainWeaponCount(),w:GetGunCount(),w:GetSpecialWeaponCount(),original.PlaneSWP
            assert(model==c.plane.id and model==c.gi:GetSelectedPlaneID() and full==w.MaxMainWeaponCount and special==w.MaxSpecialWeaponCount)
            assert(loadout==c.plane.slot and special==c.plane.ammo and full==c.plane.main)
            c.issued=full
            out("ISSUE",t,full,gun,special,loadout,flag(same(first.PlayerPlane,original)),flag(same(first,r.selectors[0].HUD)))
        end
        local p=pc.Pawn
        if replaced and reopened and c.deaths[0] and not c.deaths[0].new and valid(replaced) and not replaced:IsAlive() then
            original=replaced
            replaced,attempted,keySent,spawnAt,linked,reopened,c.loss=nil,nil,nil,nil,nil,nil,nil
            out("PILOT_CYCLE",t,lives)
        end
        local alive=valid(original) and original:IsAlive()
        if t<15000 and alive then return false end
        local function flag(x)return x and "1" or "0" end
        local value=table.concat({flag(alive),flag(valid(original) and original:IsActivated()),
            flag(valid(original) and same(original:GetController(),pc)),flag(same(p,original)),flag(same(m.LocalPlayerPlane,original)),
            flag(same(p,m.LocalPlayerPlane)),flag(same(state,pc.PlayerState)),flag(c.gs:IsGamePaused(m)),flag(r.safe(0))},"")
        if value~=last or t%500==0 then
            out("PILOT",t,value,kind(p),kind(m.LocalPlayerPlane),valid(original) and original:GetHealth() or "-",
                m:GetMatchState():ToString(),m.GameState.PlayerArray:GetArrayNum(),kind(pc.PlayerCameraManager),kind(m.InGameHudWidget),
                flag(valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay)),c.gs:GetTimeSeconds(m))
            last=value
        end
        if c.loss and not attempted and alive and r.safe(0) and same(original,p) and
           same(p,m.LocalPlayerPlane) and same(p:GetController(),pc) and
           same(pc.PlayerState,state) and same(p.PlayerState,state) and
           m:IsMatchInProgress() and p:GetHealth()>0 then
            -- The game reused its own pilot pawn after a terrain loss. Keep
            -- the controller and the game-owned flight object, never respawn twice.
            local row=c.deaths[0]
            if row and not row.credit and not row.new then
                row.reset=true
                out("NATIVE_RESPAWN",t,t-c.loss,p:GetHealth())
                c.loss=nil
                return false
            end
        end
        if c.loss then
            local ok,err=pcall(function()
                if c.confirmLoss() then c.consumeLast(t) end
                replace(t)
                if t<=c.zeroMs+7000 then observe(t) end
            end)
            if not ok then out("PILOT_REFUSED",t,tostring(err):gsub("[\r\n\t]"," "):sub(1,280)) end
            return not (ok and c.deaths[0] and c.deaths[0].new and r.safe(0))
        end
        if not alive or not same(original,p) then
            if not c.loss then
                c.loss=t
                out("PILOT_LOST",t)
                local cl=pc:GetClass()
                for i=1,8 do
                    if not valid(cl) then break end
                    cl:ForEachFunction(function(fn)
                        local k=fn:GetFName():ToString()
                        if k:find("Respawn") or k:find("Restart") or k:find("Death") or k:find("Dead") or k:find("Spectat") then
                            out("PILOT_API",cl:GetFName():ToString(),k)
                        end
                    end)
                    cl=cl:GetSuperStruct()
                end
            end
            return true
        end
        return false
    end
end
