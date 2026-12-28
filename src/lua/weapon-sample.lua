-- Only sample the currently controlled aircraft throughout play, including after respawn.
return function(c,out,m,pc,r)
    local nextAt,contactAt=0,0
    local function kind(o)
        return r.valid(o) and o:GetClass():GetFName():ToString() or "-"
    end
    -- Sample the local warning state separately from outgoing seeker locks.
    -- The recipient of an inbound lock is determined from the game, not HUD colour.
    local lastWarning,alertError
    local function warnings(t,p,first)
        local function state(plane)
            local a=plane.MissileAlert
            local mode=type(a)=="number" and tostring(a) or type(a)
            local list=plane.LockonAttackerPlayerPlanes
            local n=list and list:GetArrayNum() or -1
            return table.concat({mode,plane.bIsMissileAlertedByAI and 1 or 0,n},",")
        end
        local others={}
        for i=1,7,2 do
            if r.safe(i) then
                local enemy=r.planes[i]
                if r.same(enemy:GetLockedOnTarget(),p) then others[#others+1]=i end
            end
        end
        local target="-"
        if type(first)=="number" and first>0 and first<8 and first%2==1 and r.safe(first) then
            target=state(r.planes[first])
        end
        local row=table.concat({tostring(first),state(p),table.concat(others,","),target},"|")
        if row~=lastWarning then
            out("ALERT_OWNER",math.floor(t),row)
            lastWarning=row
        end
    end
    -- Only use current, verified seats. The engine regards every standalone
    -- AIController as local. Never infer the human seat from IsLocallyControlled.
    local hooks,known={},{}
    local now,closed,wasReady=0,false,false
    -- Keep all text, fonts, cutout masks and animations on the game's retainer.
    -- Keep the original punched-out glyphs and animation. Tint only the
    -- stock backing image while a confirmed local combat caption is visible.
    local backing,prior,failed
    local wanted={HIT=true,MISSED=true,DESTROYED=true,ASSIST=true,["TARGET DESTROYED"]=true}
    local function releaseTint()
        local v,color=backing,prior
        backing,prior=nil,nil
        if not color or not r.valid(v) then return end
        local live=v.ColorAndOpacity
        if live.G>1.59 and live.G<1.61 and live.R==color.R and live.B==color.B and live.A==color.A then
            v:SetColorAndOpacity(color)
        end
    end
    local function notice(p)
        if not c.sys:IsStandalone(m) or not r.same(p,m.LocalPlayerPlane) or p.PlayerState.bIsABot then return releaseTint() end
        local hud=p:GetNimbusHUD()
        if not r.valid(hud) or not r.same(hud.PlayerPlane,p) or not r.valid(hud.HudWidget) then return releaseTint() end
        local widget=hud.HudWidget.HUDMessageWidget
        if not r.valid(widget) or not r.same(widget:GetOwningPlayer(),pc) then return releaseTint() end
        local box=widget.MessageLayerTwoRetainerBox
        if not r.valid(box) or box:GetChildrenCount()~=1 then return releaseTint() end
        local layer=box:GetChildAt(0)
        if not r.valid(layer) or not layer:IsVisible() or layer:GetFName():ToString()~="MessageLayerTwo" then return releaseTint() end
        local label,bg
        for n=0,math.min(layer:GetChildrenCount(),6)-1 do
            local v=layer:GetChildAt(n)
            if r.valid(v) then
                local key=v:GetFName():ToString()
                if key=="LayerTwoText" and kind(v)=="TextBlock" then label=v end
                if key=="LayerTwoBackground" and kind(v)=="Image" then bg=v end
            end
        end
        local text=label and label:GetText():ToString()
        if not bg or not wanted[text] then return releaseTint() end
        if backing and r.same(bg,backing) then return end
        releaseTint()
        local col=bg.ColorAndOpacity
        if col.R~=1 or col.G~=1 or col.B~=1 or col.A<=0 then return end
        backing,prior=bg,{R=col.R,G=col.G,B=col.B,A=col.A}
        bg:SetColorAndOpacity({R=col.R,G=1.60,B=col.B,A=col.A})
        out("NOTICE_BACKGROUND",now,text,bg.ColorAndOpacity.G)
    end
    local function stopFeedback()
        pcall(releaseTint)
        if closed then return end
        closed=true
        known={}
        for path,ids in pairs(hooks) do
            local ok=pcall(UnregisterHook,path,ids[1],ids[2])
            if not ok then c.unhookFailed=true end
            out("FEEDBACK_STOP",path,tostring(ok))
        end
        hooks={}
        c.stopFeedback=nil
    end
    c.stopFeedback=stopFeedback
    local function seat(obj)
        if not obj then return -1 end
        local addr=obj:GetAddress()
        if not addr or addr==0 then return -1 end
        local i=known[addr]
        if i==nil or not c.slots[i] or c.slots[i].pawn~=addr then return -1 end
        if not c.slots[0] or c.slots[0].pawn~=pc.Pawn:GetAddress() or
            c.slots[0].pawn~=m.LocalPlayerPlane:GetAddress() then return -1 end
        return i
    end
    local named={}
    local function pilotLabel(i,p)
        if i==0 or named[i]==p:GetAddress() then return end
        named[i]=p:GetAddress()
        local ps=p.PlayerState
        local label="BOT "..tostring(i)
        local previous=ps.PlayerName:ToString()
        if previous=="" and ps.bIsABot and p:GetAddress()~=pc.Pawn:GetAddress() then
            ps.PlayerName=label
        end
        out("BOT_LABEL",now,i,previous=="" and 0 or 1,ps.PlayerName:ToString()==label and 1 or 0)
    end
    local called={}
    local function pre(name,handler)
        local path="/Script/Nimbus."..name
        local failed=false
        local ok,a,b=pcall(RegisterHook,path,function(...)
            if failed or closed or now<3000 or now>=c.zeroMs or not wasReady then return end
            if not called[name] then called[name]=true out("FEEDBACK_CALL",now,name) end
            local good,reason=pcall(handler,...)
            if not good then
                failed=true
                out("FEEDBACK_ERROR",name,tostring(reason):sub(1,130))
            end
        end)
        if ok and type(a)=="number" and type(b)=="number" and a>=0 then
            hooks[path]={a,b}
            out("FEEDBACK_LISTEN",name,a,b)
        else
            failed=true
            if ok and type(a)=="number" and type(b)=="number" and b>=0 then
                pcall(UnregisterHook,path,a,b)
            end
            out("FEEDBACK_MISSING",name)
        end
    end
    local function camera(_,world,kind)
        local k=kind:get()
        if not called["shake"..tostring(k)] then
            called["shake"..tostring(k)]=true
            out("SHAKE_KIND",now,tostring(k),seat(world:get()))
        end
        -- Verified ENimbusCameraShakeType on this build. None = 0.
        -- Preserve recoil, explosions (incl. nearby targets), weather and crash.
        if k~=10 and k~=11 and k~=12 and k~=13 then return end
        local i=seat(world:get())
        local action="keep"
        if i>=1 and i<=7 then
            kind:set(0)
            action=kind:get()==0 and "bot-only" or "unchanged"
        end
        out("RECEIVER_SHAKE",now,i,k,action)
    end
    local function sound(_,event)
        local e=event:get()
        if not e or e:GetAddress()==0 then return end
        local key=e:GetFName():ToString()
        if not key:match("^HUD_MISL") then return end
        -- PostEvent2D carries no recipient. Never mute by event name alone.
        local p=pc.Pawn
        if seat(p)~=0 then return end
        out("RECEIVER_2D",now,key,p.MissileAlert,p.bIsMissileAlertedByAI and 1 or 0)
    end
    local function actorSound(_,event,actor,_,eventName)
        local e=event:get()
        local key
        if e and e:GetAddress()~=0 then key=e:GetFName():ToString()
        else
            local n=eventName:get()
            key=type(n)=="string" and n or n:ToString()
        end
        if not key:match("^HUD_MISL") then return end
        local i=seat(actor:get())
        out("RECEIVER_AUDIO",now,key,i)
    end
    local function sampleReceivers(t)
        if closed then return end
        now=math.floor(t)
        if now>=c.zeroMs then stopFeedback() return end
        wasReady=false
        known={}
        if not r.safe(0) or not m:IsMatchInProgress() then return end
        for i=0,7 do
            local row=c.slots[i]
            if row and r.safe(i) then
                local p=r.planes[i]
                if p:GetAddress()~=row.pawn or known[row.pawn]~=nil or
                    p.PlayerState.bIsABot~=(i~=0) then known={} return end
                known[row.pawn]=i
                local ok,why=pcall(pilotLabel,i,p)
                if not ok then out("BOT_LABEL_ERROR",now,i,tostring(why):sub(1,120)) end
            end
        end
        wasReady=known[c.slots[0].pawn]==0
        if wasReady and not called.ready then
            called.ready=true
            out("FEEDBACK_READY",now,seat(pc.Pawn),seat(r.planes[1]))
        end
    end
    pre("NimbusBlueprintLibrary:PlayNimbusCameraShake",camera)
    pre("NimbusBlueprintLibrary:PlayNimbusCameraShake_DistanceLocation",camera)
    pre("NimbusBlueprintLibrary:PostEvent2D",sound)
    pre("NimbusSoundManager:PostEvent",actorSound)
    return function(t)
        if t<nextAt or t<3000 or t>=c.zeroMs then return end
        nextAt=t+75
        local ready,why=pcall(sampleReceivers,t)
        if not ready then
            wasReady=false
            if not called.invalid then called.invalid=true out("FEEDBACK_INVALID",t,tostring(why)) end
        end
        if not r.safe(0) or not m:IsMatchInProgress() or not pc.Pawn:IsPlayerControlled() then return end
        local p,x=pc.Pawn,r.selectors[0]
        if not failed then
            local ok,msg=pcall(notice,p)
            if not ok then failed=true pcall(releaseTint) out("NOTICE_ERROR",t,tostring(msg)) end
        end
        local w=p.PlayerWeaponActivator
        if not r.same(w:GetOwner(),p) or not r.same(x.PlayerWeaponActivator,w) then return end
        local selected,first,locked=r.slot(x:GetSelectedTarget()),r.slot(x:GetFirstLockedOnTarget()),r.slot(p:GetLockedOnTarget())
        if not alertError then
            local ok,why=pcall(warnings,t,p,first)
            if not ok then alertError=true out("ALERT_OBSERVER",math.floor(t),tostring(why)) end
        end
        local main,special=w:GetMainWeaponCount(),w:GetSpecialWeaponCount()
        local armed=p:IsSpecialWeaponArmed()
        local fire=p.bEnableWeaponInput and not p:IsWeaponSystemDisabled()
        local range,cos=-1,-1
        local hp=-1
        local hostile=type(selected)=="number" and selected>=1 and selected<=7 and selected%2==1
            and c.teamSide[selected]~=c.teamSide[0] and r.safe(selected)
        if hostile then
            range,cos=r.sight(0,selected)
            hp=r.planes[selected]:GetHealth()
        end
        if t>=contactAt and t<68000 then
            contactAt=t+200
            for j=1,7,2 do
                if c.teamSide[j]~=c.teamSide[0] and r.safe(j) then
                    local dist,dot=r.sight(0,j)
                    out("CONTACT",math.floor(t),j,math.floor(dist),dot,selected,first,locked)
                end
            end
        end
        if fire and armed and kind(w:GetArmedWeapon())=="plwp_admm_x0_C" and type(first)=="number"
            and first%2==1 and r.safe(first) and x.LockedTargets:GetArrayNum()>0 then
            local d,a=r.sight(0,first)
            out("MULTI_LOCK",math.floor(t),first,x.LockedTargets:GetArrayNum(),math.floor(d),a,
                special,r.planes[first]:GetHealth(),selected,locked)
        end
        local ready=fire and hostile and first==selected and locked==selected and range>=5000 and range<24500 and cos>0.95
        if fire and hostile and not armed and first==selected and locked==selected and hp>0
            and range>=5000 and range<24000 and cos>0.84 and kind(w:GetArmedWeapon())=="plwp_msl_r0_C" then
            out("LOCKED_STD",math.floor(t),selected,main,math.floor(range),cos,ready and 1 or 0)
        end
        out("PILOT_WEAPON",math.floor(t),p.PlaneSWP,armed and 1 or 0,main,special,selected,first,locked,
            x.LockedTargets:GetArrayNum(),math.floor(range),cos,hp,kind(w:GetArmedWeapon()),ready and 1 or 0)
    end
end
