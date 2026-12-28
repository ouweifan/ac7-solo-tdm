-- Observe only the actual mode-owned HUD. No user names, score values or text are set.
return function(c,out,m,pc)
    local hud=m.InGameHudWidget
    local attached=false
    local function valid(o) return o and o:IsValid() end
    local function same(a,b) return valid(a) and valid(b) and a:GetAddress()==b:GetAddress() end
    local function check()
        return valid(m) and valid(pc) and c.sys:IsStandalone(m) and c.gi:GetMissionID()==c.map.id
           and m:GetWorld():GetFullName()==c.map.world and same(c.gs:GetGameMode(m),m)
           and same(c.gs:GetGameInstance(m),c.gi) and same(hud,m.InGameHudWidget)
           and pc:IsLocalController() and same(m.LocalPlayerPlane,pc.Pawn)
           and not valid(c.gs:GetPlayerController(m,1)) and m.NumPlayers==1
           and m.GameState.PlayerArray:GetArrayNum()==8
    end
    local function read(fn)
        local ok,v=pcall(fn)
        if not ok or v==nil then return "?" end
        local kind=type(v)
        if kind=="string" or kind=="number" or kind=="boolean" then return tostring(v) end
        return "object"
    end
    local function numberText(w)
        if not valid(w) then return "-" end
        return read(function()
            local s=w:GetText():ToString()
            if s=="" then return "empty" end
            return s:match("^[%d: ,%.%-%/'\"]+$") and s or "other"
        end)
    end
    local function class(o) return valid(o) and o:GetClass():GetFName():ToString() or "-" end
    local function size(o)
        return read(function() local d=o:GetDesiredSize() return math.floor(d.X)..","..math.floor(d.Y) end)
    end
    local function status(tag)
        local parent=hud:GetParent()
        out("TREE",tag,class(parent),size(hud),size(hud.AlphaTeamScore),tostring(hud:IsVisible()),
            read(function()return pc.Pawn:GetNimbusHUDEnabled() end),
            read(function()return pc:GetHUD():GetHUDEnabled() end),
            read(function()return hud.RemainingTime:GetVisibility()end),
            read(function()return hud.AlphaTeamScore:GetVisibility()end))
        if tag==1000 then
            local v=hud
            for k=1,12 do
                if not valid(v) then break end
                out("PATH",k,class(v),v:GetVisibility(),class(v:GetOuter()),tostring(v:IsVisible()),size(v))
                v=v:GetParent()
            end
        end
        out("HUD",tag,tostring(hud:IsInViewport()),hud:GetVisibility(),tostring(same(hud.MultiPlayerGameMode,m)),
            tostring(same(hud:GetOwningPlayer(),pc)),read(function()return hud.StartPanel:GetVisibility()end),
            numberText(hud.RemainingTimeTextBlock),numberText(hud.AlphaTeamScore),numberText(hud.BravoTeamScore),
            read(function()return hud.AlphaTeamScoreProgress.Percent end),read(function()return hud.BravoTeamScoreProgress.Percent end))
    end
    local parent,base,fade,start
    local suppressed,oldVis
    local function loading(ms)
        local mgr=c.gi.LoadingScreenManager
        if not valid(mgr) then return end
        local w=mgr.LoadingScreenWidget
        if ms==1500 or ms==3000 then
            out("LOAD_UI",ms,class(w),valid(w) and w:GetVisibility() or -1,
                tostring(valid(w) and w:IsInViewport()),tostring(pc:IsMoveInputIgnored()),tostring(pc:IsLookInputIgnored()))
        end
        if not valid(w) or suppressed or not w:IsVisible() or not c.actualKit or
            not class(w):match("^MultiLoadingTransition%d*_C$") then return end
        local q=c.gi.MapChangeManager
        if c.gs:IsGamePaused(m) or valid(q.CurrentRequestInfo.TransitionDelay) or valid(q.PendingRequestInfo.TransitionDelay) then return end
        if same(w,hud) or same(w,c.gi.FadeManager.FadeWidgetObject) then return end
        oldVis=w:GetVisibility()
        suppressed=w
        w:SetVisibility(2)
        out("LOAD_HIDDEN",ms,class(w),oldVis,w:GetVisibility())
    end
    local saved,marked
    local function clearLabel()
        if saved and valid(hud) and valid(hud.RemainingTimeTextBlock) then
            local v=hud.RemainingTimeTextBlock
            if v:GetText():ToString()==marked then v:SetText(FText(saved)) end
            out("TIME_CAPTION_CLEAR",tostring(v:GetText():ToString()==saved))
            saved=nil
        end
    end
    local function remove()
        clearLabel()
        -- HUD cleanup can run long before PRE_td. The inbound loading
        -- widget belongs to the old flight, not the result or return trip.
        -- Leave it hidden and let LoadingScreenManager dispose of it.
        if suppressed and valid(suppressed) then
            out("FLIGHT_LOAD_RETIRED",class(suppressed),suppressed:GetVisibility())
        end
        suppressed=nil
        if not attached then return end
        if valid(start) and same(start,hud.StartPanel) then start:SetVisibility(1) end
        if valid(fade) and same(fade,c.gi.FadeManager.FadeWidgetObject) and fade:GetVisibility()==2 then fade:SetVisibility(4) end
        if valid(parent) and same(parent,hud:GetParent()) and parent:GetVisibility()==4 then parent:SetVisibility(1) end
        if valid(base) and base:IsInViewport() and not valid(base:GetParent()) then base:RemoveFromParent() end
        if valid(hud) then hud:SetVisibility(1) end
        attached=false
        out("DETACHED",read(function()return fade:GetVisibility()end),read(function()return parent:GetVisibility()end),
            read(function()return base:IsInViewport()end))
        if c.releaseHiddenMeter and valid(hud) and hud:GetVisibility()==1 then
            local release=c.releaseHiddenMeter
            c.releaseHiddenMeter=nil
            release("hidden",hud)
        end
    end
    assert(check() and class(hud)=="MultiHudTD_C")
    local normal
    StaticFindObject("/Script/Nimbus.ENimbusHUDMode"):ForEachName(function(k,v)
        if k:ToString()=="ENimbusHUDMode::Default" then normal=v end
    end)
    assert(normal==0)
    return function(ms,mode,player,mission)
        -- Once EndMatch has returned, stop polling the flight HUD.
        -- Preserve label cleanup and the independent detach deadline.
        if c.finishMs and ms>c.finishMs then
            if saved then
                clearLabel()
                out("FLIGHT_UI_DONE",ms,c.finishMs)
            end
            if attached and ms>=c.zeroMs+21500 then remove() end
            return
        end
        if not check() then return end
        local value,caption=hud.RemainingTime,hud.RemainingTimeTextBlock
        if valid(value) and valid(caption) then
            local function alpha(w) return read(function()return w.ColorAndOpacity.SpecifiedColor.A end) end
            out("DIGITS",ms,class(value),numberText(value),size(value),value:GetVisibility(),alpha(value),class(caption),numberText(caption),alpha(caption),
                tostring(same(value,caption)),read(function()return m.FinishingCountDownDuration end),
                read(function()return m.MinimumBattleTimeToHotJoinInSeconds end))
        end
        if ms==2000 then
            local normal,finishing=hud.NormalTimeLeftAnimation,hud.FinishingTimeLeftAnimation
            out("ANIMATIONS",class(normal),class(finishing),tostring(same(normal,finishing)))
            local ty=pc.Pawn:GetNimbusHUD().HudWidget:GetClass()
            for i=1,8 do
                if not valid(ty) then break end
                ty:ForEachProperty(function(p)
                    local key=p:GetFName():ToString()
                    if p:GetOffset_Internal()==0x868 or key:lower():find("message") or key:lower():find("notice") or key:lower():find("notification") then
                        out("HUD_MEMBER",ty:GetFName():ToString(),key,p:GetClass():GetFName():ToString(),p:GetOffset_Internal(),read(function()return class(pc.Pawn:GetNimbusHUD().HudWidget[key])end))
                    end
                end)
                ty=ty:GetSuperStruct()
            end
        end
        out("ANIMATING",ms,read(function()return hud:IsAnimationPlaying(hud.FinishingTimeLeftAnimation) end),
            read(function()return hud:IsAnimationPlaying(hud.NormalTimeLeftAnimation) end),read(function()return value.RenderTransform.Translation.Y end))
        if ms==2000 and valid(caption) and class(caption)=="TextBlock" then
            saved=caption:GetText():ToString()
            marked="L "..saved
            caption:SetText(FText(marked))
            out("TIME_CAPTION",tostring(caption:GetText():ToString()==marked))
        end

        out("MODE_TIME",ms,m.GameState.ElapsedTime,numberText(value),tostring(saved and caption:GetText():ToString()==marked))
        if ms>=c.zeroMs-500 and c.tally then
            local a,b=c.tally.teams[0],c.tally.teams[1]
            out("TIME_EDGE",ms,a,b,m:GetMatchState():ToString(),tostring(mission:IsMissionStarted()),m.GameState.PlayerArray:GetArrayNum(),
                tostring(valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay) or false))
        end
        if ms==1500 or ms==3000 then
            local ok,why=pcall(loading,ms)
            if not ok then out("LOAD_UI_ERROR",tostring(why)) end
        end
        -- No HUDMessageWidget property walks during gameplay or teardown.
        status(ms)
        if ms==1500 and not c.gs:IsGamePaused(m) and hud:GetVisibility()==3 then
            assert(valid(hud.RemainingTimeTextBlock) and valid(hud.AlphaTeamScore) and valid(hud.BravoTeamScore))
            assert(valid(hud.StartPanel) and same(hud:GetOwningPlayer(),pc))
            local q=c.gi.MapChangeManager
            assert(not valid(q.CurrentRequestInfo.TransitionDelay) and not valid(q.PendingRequestInfo.TransitionDelay))
            local root=pc.Pawn:GetNimbusHUD()
            assert(class(root)=="AceMainHUDParent_C" and same(root:GetOwner(),pc) and root:GetHUDEnabled())
            local f=c.gi.FadeManager.FadeWidgetObject
            assert(class(f)=="FadeWidgetBP_C" and f:IsInViewport() and f:GetVisibility()==4)
            local panel=hud:GetParent()
            assert(class(panel)=="CanvasPanel" and panel:GetVisibility()==3 and same(hud.MultiPlayerGameMode,m))
            attached=true
            local manager=pc.CheatManager
            assert(class(manager)=="NimbusCheatManager" and same(manager:GetOuter(),pc))
            local args={}
            StaticFindObject("/Script/Nimbus.NimbusCheatManager:FadeIn"):ForEachProperty(function(prop)
                args[#args+1]=prop:GetFName():ToString().."="..prop:GetClass():GetFName():ToString()
            end)
            assert(table.concat(args,",")=="Duration=FloatProperty")
            out("FADE_REQUEST",ms,f:GetVisibility())
            manager:FadeIn(0.5)
            out("FADE_RETURN",ms,f:GetVisibility())
            assert(root:GetHUDEnabled())
            local v=root.HudWidget
            assert(class(v)=="AceMainFlightHUD_C")
            if not valid(v:GetParent()) and not v:IsInViewport() and (not valid(v:GetOwningPlayer()) or same(v:GetOwningPlayer(),pc)) then
                base=v
                v:AddToViewport(1)
            end
            out("LAYER",panel:GetChildrenCount(),panel:GetVisibility(),tostring(v:IsInViewport()),tostring(root:GetHUDEnabled()))
            if panel:GetVisibility()==1 then parent=panel panel:SetVisibility(4) end
            local function chain(tag,o)
                for i=1,14 do
                    if not valid(o) then return end
                    out("CONTAINER",tag,i,class(o),o:GetVisibility(),tostring(same(o,hud.StartPanel)),size(o))
                    o=o:GetParent()
                end
            end
            chain("time",hud.RemainingTimeTextBlock)
            chain("score",hud.AlphaTeamScore)
            chain("bravo",hud.BravoTeamScore)
            if hud.StartPanel:GetVisibility()==3 then
                start=hud.StartPanel
                out("START_PANEL",class(start),start:GetVisibility())
            end
            status("shown")
        end
        if ms>=2000 and attached then
            local w=c.gi.FadeManager.FadeWidgetObject
            out("CURTAIN",ms,w:GetVisibility(),tostring(w:IsInViewport()),read(function()return w.RenderOpacity end))
        end
        if ms>=2000 and valid(start) then
            out("LABELS",ms,size(start),size(hud.RemainingTimeTextBlock),size(hud.AlphaTeamScore),size(hud.BravoTeamScore),
                read(function()return hud.RemainingTimeTextBlock:GetText():ToString():gsub("[^0-9:%p ]","?"):sub(1,16) end))
        end
        if ms>=c.zeroMs+21500 then remove() end
    end,remove
end
