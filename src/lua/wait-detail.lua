-- Render local points in a separate, temporary TD detail widget. No session writes.
return function(c,out,m,pc,r)
    local valid=r.valid
    local function name(o) return valid(o) and o:GetFName():ToString() or "-" end
    local function class(o) return valid(o) and name(o:GetClass()) or "-" end
    local panel,backdrop
    local function hide()
        local bg=backdrop
        backdrop=nil
        if valid(bg) and valid(pc) and r.same(bg:GetOwningPlayer(),pc) and bg:IsInViewport() then
            bg:RemoveFromParent()
            out("BACKDROP_OFF",tostring(bg:IsInViewport()))
        end
        local w=panel
        panel=nil
        if valid(w) and r.valid(pc) and r.same(w:GetOwningPlayer(),pc) and w:IsInViewport() then
            w:RemoveFromParent()
            out("DETAIL_OFF",tostring(w:IsInViewport()))
        end
    end
    local function inspect(t)
        if not r.safe(0) or not m:HasMatchEnded() or m:GetMatchState():ToString()~="WaitingPostMatch" then return end
        local k="MultiMenuResultsTD_Detail_C"
        local list=FindAllOf(k) or {}
        assert(#list>0 and class(list[1])==k)
        local ty=list[1]:GetClass()
        assert(name(ty:GetSuperStruct())=="MultiResultDetailBWidget")
        local lib=StaticFindObject("/Script/UMG.Default__WidgetBlueprintLibrary")
        local create=StaticFindObject("/Script/UMG.WidgetBlueprintLibrary:Create")
        assert(valid(lib) and valid(create))
        local args={}
        create:ForEachProperty(function(p)args[#args+1]=p:GetFName():ToString().."="..p:GetClass():GetFName():ToString() end)
        out("TEMPLATE_API",t,table.concat(args,","))
        assert(table.concat(args,",")=="WorldContextObject=ObjectProperty,WidgetType=ClassProperty,OwningPlayer=ObjectProperty,ReturnValue=ObjectProperty")
        out("TEMPLATE_NEW",t,#list)
        local w=lib:Create(m,ty,pc)
        assert(valid(w) and class(w)==k and r.same(w:GetOwningPlayer(),pc))
        for _,ex in ipairs(list) do assert(not r.same(w,ex)) end
        assert(not valid(w:GetParent()) and not w:IsInViewport() and valid(w.WidgetTree))
        out("TEMPLATE_OWNER",t,tostring(r.same(w:GetOwningPlayer(),pc)),class(w.WidgetTree.RootWidget),w:GetVisibility())
        local parts={}
        for _,widgetClass in ipairs({"TextBlock","PanelWidget","Image","UserWidget"}) do
            for _,x in ipairs(FindAllOf(widgetClass) or {}) do
                if valid(x) and r.same(x:GetOuter(),w.WidgetTree) then parts[name(x)]=x end
            end
        end
        local num=0
        for _,prefix in ipairs({"Callsign_","TotalScore_","KILL_COUNT_","HIT_COUNT_","HIT_SCORE_","KILL_SCORE_","DOWNED_COUNT_"}) do
            for i=1,8 do
                local item=parts[prefix..i]
                if valid(item) and class(item)=="TextBlock" then num=num+1 end
            end
        end
        out("TEMPLATE_READY",t,num,class(parts.DetailsTitle),class(parts.TEAM_1_SCORE),class(parts.TEAM_2_SCORE),tostring(w:IsInViewport()))
        assert(num==56 and c.ledger and c.tally and r.safe(0))
        c.ueTable.observe(m,"results",c.finishMs)
        local ok,count,kind,initial,total=pcall(function()
            return dofile(c.dir.."pilot-column.lua")(c)
        end)
        local player=c.ledger[0].hit
        if ok and count~=nil then
            player=count
            out("PLAYER_HITS",c.round,kind,initial,total,count)
        else out("PLAYER_HITS",c.round,"local","-","-",player) end
        local function show(key,value)
            local x=parts[key]
            assert(valid(x) and class(x)=="TextBlock" and r.same(x:GetOuter(),w.WidgetTree),key)
            x:SetText(FText(tostring(value)))
            x:SetVisibility(4)
            assert(x:GetText():ToString()==tostring(value),key)
        end
        local scores=c.ueTable.finish(m)
        out("SCORE_SOURCE",scores and "PlayerArray" or "local")
        local rows,event,labelsBySeat=dofile(c.dir.."standings.lua")(c,out,scores)
        local function seatText(i)
            local call=i==0 and "PLAYER" or "BOT "..i
            return labelsBySeat and (labelsBySeat[i].." "..call) or call
        end
        local playerName="Callsign_"..rows[0]
        local totals={[0]=0,[1]=0}
        for i=0,7 do
            local stats=c.ledger[i]
            local side=i%2
            local j=assert(rows[i])
            local points=stats.hitPoints+stats.killPoints+stats.assistPoints
            assert(points==c.tally.players[i] and r.safe(i))
            totals[side]=totals[side]+points
            show("Callsign_"..j,seatText(i))
            show("TotalScore_"..j,points)
            show("HIT_COUNT_"..j,i==0 and player or stats.hit)
            show("HIT_SCORE_"..j,stats.hitPoints)
            show("KILL_COUNT_"..j,stats.kills)
            show("KILL_SCORE_"..j,stats.killPoints)
            show("DOWNED_COUNT_"..j,stats.deaths)
            show("ASSIST_COUNT_"..j,stats.assists)
            show("ASSIST_SCORE_"..j,stats.assistPoints)
            out("ASSIST_ROW",i,j,stats.assists,stats.assistPoints)
            -- Crash penalties are not tracked in local mode.
            show("PEANALTY_COUNT_"..j,"-")
            out("LOCAL_ROW",i,j,stats.hit,stats.kills,stats.deaths,stats.hitPoints,stats.killPoints,points)
        end
        assert(totals[0]==c.tally.teams[0] and totals[1]==c.tally.teams[1])
        local labels={[11]="WIN",[12]="LOSE",[13]="DRAW"}
        local caption="LOCAL TDM  /  "..(labels[event] or "RESULTS")
        out("SHARED_VERDICT",c.round,totals[0],totals[1],event or 0,labels[event] or "RESULTS")
        show("DetailsTitle",caption)
        show("TEAM_1_NAME","ALPHA")
        show("TEAM_2_NAME","BRAVO")
        show("TEAM_1_SCORE",totals[0])
        show("TEAM_2_SCORE",totals[1])
        for _,k in ipairs({"Buttons","Detail_Button","Trophy_1","Trophy_2","DetailButtonText","NextButtonText"}) do if valid(parts[k]) then parts[k]:SetVisibility(1) end end
        for i=1,8 do
            for _,prefix in ipairs({"MVP_","emblem_","Transition_Image_"}) do
                local x=parts[prefix..i]
                if valid(x) then x:SetVisibility(1) end
            end
        end
        assert(r.safe(0) and m:HasMatchEnded() and not panel)
        local bgList=FindAllOf("MultiBackgroundCover_C") or {}
        assert(#bgList>0 and class(bgList[1])=="MultiBackgroundCover_C")
        local bg=lib:Create(m,bgList[1]:GetClass(),pc)
        assert(valid(bg) and r.same(bg:GetOwningPlayer(),pc) and not valid(bg:GetParent()) and not bg:IsInViewport())
        for _,ex in ipairs(bgList) do assert(not r.same(ex,bg)) end
        backdrop=bg
        bg:SetVisibility(4)
        bg:AddToViewport(44)
        out("BACKDROP_ON",t,tostring(bg:IsInViewport()),bg:GetVisibility(),class(bg.WidgetTree.RootWidget))
        local shadow=0
        for _,x in pairs(parts) do
            if class(x)=="TextBlock" and x:GetVisibility()~=1 then
                if pcall(function()
                    x:SetShadowColorAndOpacity({R=0.0,G=0.01,B=0.04,A=0.9})
                    x:SetShadowOffset({X=1.5,Y=1.5})
                end) then shadow=shadow+1 end
            end
        end
        out("SHADOW",shadow)
        panel=w
        out("DETAIL_ATTACH",t)
        w:SetVisibility(4)
        w:AddToViewport(45)
        out("DETAIL_ON",t,tostring(w:IsInViewport()),w:GetVisibility())
        ExecuteInGameThreadWithDelay(3100,function()
            if not valid(panel) or not panel:IsInViewport() then return end
            local function read()
                assert(parts.DetailsTitle:GetText():ToString()==caption)
                assert(parts.TEAM_1_SCORE:GetText():ToString()==tostring(totals[0]))
                assert(parts.TEAM_2_SCORE:GetText():ToString()==tostring(totals[1]))
                out("VERDICT_VISIBLE",c.round,caption,totals[0],totals[1],tostring(parts.DetailsTitle:IsVisible()))
                for seat=0,7 do
                    local j=rows[seat]
                    local label=assert(parts["Callsign_"..j])
                    local score=assert(parts["TotalScore_"..j])
                    assert(label:GetText():ToString()==seatText(seat))
                    if labelsBySeat then
                        out("ALL_RANK",seat,j,labelsBySeat[seat],c.tally.players[seat],
                            label:GetText():ToString(),tostring(label:IsVisible()),label:GetDesiredSize().X)
                    end
                    assert(score:GetText():ToString()==tostring(c.tally.players[seat]))
                    out("ROW_VISIBLE",seat,j,tostring(label:IsVisible()),tostring(score:IsVisible()))
                end
                if valid(backdrop) then out("BACKDROP_CHECK",tostring(backdrop:IsVisible()),backdrop:GetVisibility()) end
                for _,k in ipairs({"DetailsTitle",playerName,"TotalScore_"..rows[0],"TEAM_1_SCORE","TEAM_2_SCORE","HIT_COUNT_"..rows[0]}) do
                    local x=parts[k]
                    if valid(x) then
                        out("PANEL_LAYOUT",k,x:GetVisibility(),tostring(x:IsVisible()),x:GetDesiredSize().X,
                            tostring(x:GetText():ToString()==(k==playerName and seatText(0) or k=="DetailsTitle" and caption or "-")))
                    end
                end
            end
            local ok=pcall(read)
            out("PANEL_VALID",tostring(ok))
        end)
        local born=c.gs:GetRealTimeSeconds(m)
        ExecuteInGameThreadWithDelay(c.visibleMs,function()
            if not panel or not valid(m) or c.departed then return end
            local dt=c.gs:GetRealTimeSeconds(m)-born
            hide()
            out("DETAIL_ELAPSED",t,c.visibleMs,dt)
        end)
    end
    return function(t)
        if c.detailMs and t==c.detailMs+1500 and valid(panel) then
            out("DETAIL_CHECK",t,tostring(panel:IsInViewport()),panel:GetVisibility(),tostring(panel:IsVisible()),tostring(r.same(panel:GetOwningPlayer(),pc)))
        end
        if c.detailMs and t==c.detailMs then
            local ok,err=pcall(inspect,t)
            if not ok then out("TEMPLATE_STOP",t,tostring(err):gsub("[\r\n\t]"," "):sub(1,260)) end
        end
    end,hide
end
