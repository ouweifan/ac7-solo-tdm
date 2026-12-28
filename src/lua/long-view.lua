-- Observe gameplay/UI definitions and counts only. No account values or online requests.
return function(c,out,m,pc,r)
    local valid=r.valid
    local function name(x) return valid(x) and x:GetFName():ToString() or "-" end
    local function relevant(n)
        n=n:lower()
        for _,k in ipairs({"result","victory","winlose","winning","losing","teamwin","teamlose","finish","scoreboard","ranking","battleend","endbattle","endingigc","endmatch","matchend","standings","endgame","gameend","multiplayerstate","multiplayermission","teamdeathmatch","deathmatchgame","multihud","battlescore"}) do
            if n:find(k,1,true) then return true end
        end
        return false
    end
    local function inspect(t)
        if not r.safe(0) or not valid(m.GameState) then return end
        out("RESULT_STATE",t,m:GetMatchState():ToString(),tostring(m:HasMatchEnded()),m.GameState.PlayerArray:GetArrayNum())
        local file=assert(io.open(c.dir..c.key.."-view.tsv","a"))
        local function row(...) file:write(t,"\t",table.concat({...},"\t"),"\n") end
        if t==2000 or t==c.zeroMs+10000 then
            local function describe(cl)
                if not valid(cl) then return end
                local k=name(cl)
                row("CLASS",k,name(cl:GetSuperStruct()))
                cl:ForEachProperty(function(p)
                    row("FIELD",k,p:GetFName():ToString(),p:GetClass():GetFName():ToString(),p:GetOffset_Internal())
                end)
                cl:ForEachFunction(function(fn)
                    local f=name(fn)
                    row("FN",k,f)
                    fn:ForEachProperty(function(p)row("PARAM",k,f,p:GetFName():ToString(),p:GetClass():GetFName():ToString())end)
                end)
            end
            for _,key in ipairs({"TeamDeathMatchResult","DeathMatchResult","MultiPlayerResult","TeamDeathMatchGameMode",
                "TeamDeathMatchInGameUIElements","MultiPlayerGameMode","MultiPlayerInGameWidget","MissionMultiTransitionState","MultiplayerGameState"}) do
                local cl=StaticFindObject("/Script/Nimbus."..key)
                if valid(cl) then describe(cl) else row("ABSENT",key) end
            end
            for _,key in ipairs({"MultiMenuResultTDPR_C","MultiMenuResultsTD_Detail_C","MultiHudIgcTD_C","MultiHudTD_C","common_TeamDeathMatch_C","MultiDetailedPlayerListWidget_C"}) do
                local list=FindAllOf(key) or {}
                if valid(list[1]) then
                    local cl=list[1]:GetClass()
                    for i=1,3 do
                        if not valid(cl) or name(cl)=="UserWidget" or name(cl)=="LevelScriptActor" then break end
                        describe(cl)
                        cl=cl:GetSuperStruct()
                    end
                end
            end
            for _,cl in ipairs(FindAllOf("Enum") or {}) do
                local k=name(cl)
                if valid(cl) and cl:GetFullName():find("/Script/Nimbus.",1,true) then
                    cl:ForEachName(function(n,v)
                        local f=n:ToString()
                        if k=="ENimbusEvent" or k=="EMissionCondition_MultiplayerEvent" or relevant(f) then row("VALUE",k,f,v) end
                    end)
                end
            end
        end
        for _,k in ipairs({"TeamDeathMatchResult","DeathMatchResult","MultiPlayerResult","TeamDeathMatchInGameUIElements","MultiHudTD_C","common_TeamDeathMatch_C","MissionMultiTransitionState","MultiPlayerGameState","AceGameState_C","MissionEventManager"}) do
            local list=FindAllOf(k) or {}
            row("COUNT",k,#list)
        end
        local seen={}
        for _,w in ipairs(FindAllOf("UserWidget") or {}) do
            if valid(w) then
                local n=name(w:GetClass())
                if not seen[n] and (relevant(n) or n:lower():find("multi")) then
                    seen[n]=true
                    row("WIDGET",n,w:GetVisibility(),tostring(w:IsInViewport()))
                end
            end
        end
        file:close()
        out("RESULT_DONE",t)
    end
    return function(t)
        if t==2000 or t==c.zeroMs-500 or t==c.zeroMs+1500 or t==c.zeroMs+8000 or t==c.zeroMs+10000 or t==c.zeroMs+12000 then
            local ok,err=pcall(inspect,t)
            if not ok then out("VIEW_ERROR",t,tostring(err):gsub("[\r\n\t]"," "):sub(1,300)) end
        end
    end
end
