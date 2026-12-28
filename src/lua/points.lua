-- Standalone TDM, only while the currently loaded world is owned by this mode.
return function(c,out)
    local function valid(v) return v and v:IsValid() end
    local function cls(v) return valid(v) and v:GetClass():GetFName():ToString() or "-" end
    local counts={}
    local index=0
    c.sample=function(event,stage,subject,first)
        local m=c.localMode
        if stage~="POST_"..c.map.tag or not valid(m) then return end
        local n=(counts[event] or 0)+1
        counts[event]=n
        if n>3 and event:match("%.ReceiveTick$") and not m:IsActorTickEnabled() then return end
        if n>12 and not event:match("%.ReceiveTick$") then return end
        if n>500 or index>=120 then return end
        index=index+1
        local manager=c.gi.MapChangeManager
        local state=m.GameState
        out("POINT",index,event,subject or "-",first or "-",n,c.gs:GetTimeSeconds(m),
            c.gs:GetRealTimeSeconds(m),tostring(m:IsActorTickEnabled()),tostring(c.gs:IsGamePaused(m)),
            m:GetMatchState():ToString(),cls(manager.CurrentRequestInfo.TransitionDelay),
            cls(manager.PendingRequestInfo.TransitionDelay),state.PlayerArray:GetArrayNum(),m.NumPlayers,m.NumBots)
    end
    c.summary=function()
        local keys={}
        for k in pairs(counts) do keys[#keys+1]=k end
        table.sort(keys)
        for _,k in ipairs(keys) do out("CALLS",k,counts[k]) end
    end
end
