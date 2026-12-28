-- Observe only. Timers never change world pause, mode tick or mission state.
return function(c,out,m)
    local id=m:GetAddress()
    local function valid(v) return v and v:IsValid() end
    local function name(v) return valid(v) and v:GetClass():GetFName():ToString() or "-" end
    local function sample(ms)
        if c.departed or ms>c.zeroMs+32000 then return end
        if c.watchPilot and c.watchPilot(ms) then return end
        if ms>3000 and ms%500~=0 then
            if c.observeShot and ms<9000 then c.observeShot(ms-3000) end
            return
        end
        local all=FindAllOf("TeamDeathMatchGameMode") or {}
        if #all~=1 then return end
        local mode=all[1]
        if not valid(mode) or mode:GetAddress()~=id or not c.sys:IsStandalone(mode) then return end
        assert(mode:GetWorld():GetFullName()==c.map.world and c.gi:GetMissionID()==c.map.id)
        local pc=c.gs:GetPlayerController(mode,0)
        assert(valid(pc) and pc:IsLocalController() and not valid(c.gs:GetPlayerController(mode,1)))
        local mission=(FindAllOf("Mission") or {})[1]
        assert(valid(mission) and valid(mission.StateManager))
        local st=mission.StateManager
        local stack={}
        st.MissionStateStack:ForEach(function(_,v) stack[#stack+1]=name(v:get()) end)
        local p=pc.Pawn
        assert(valid(p) and p:GetAddress()==mode.LocalPlayerPlane:GetAddress())
        local a=p:K2_GetActorLocation()
        local v=p:GetVelocity()
        local mc=c.gi.MapChangeManager
        local hud=mode.InGameHudWidget
        out("CLOCK",ms,c.gs:GetTimeSeconds(mode),c.gs:GetRealTimeSeconds(mode),tostring(c.gs:IsGamePaused(mode)),
            tostring(mode:IsActorTickEnabled()),tostring(mission:IsMissionStarted()),tostring(p:IsActivated()),
            mode:GetMatchState():ToString(),table.concat(stack,","),st.RequestedMissionStateQueue:GetArrayNum(),
            st.InterruptMissionStateQueue:GetArrayNum(),tostring(valid(mc.PendingRequestInfo.TransitionDelay)),
            tostring(valid(mc.CurrentRequestInfo.TransitionDelay)),name(hud),valid(hud) and tostring(hud:IsInViewport()) or "-",
            mode.GameState.PlayerArray:GetArrayNum(),string.format("%.1f,%.1f,%.1f",a.X,a.Y,a.Z),
            string.format("%.1f",math.sqrt(v.X*v.X+v.Y*v.Y+v.Z*v.Z)))
        if c.extra then c.extra(ms,mode,pc,mission) end
    end
    local steps={100,300,600,1000,1500,2000}
    for ms=3000,c.zeroMs+32000,250 do steps[#steps+1]=ms end
    for _,ms in ipairs(steps) do
        local due=ms
        ExecuteInGameThreadWithDelay(due,function()
            if ms==100 then out('ENTER_CLOCK',ms) end
            local ok,why=pcall(sample,ms)
            if not ok then out("CLOCK_ERROR",ms,tostring(why)) end
        end)
    end
end
