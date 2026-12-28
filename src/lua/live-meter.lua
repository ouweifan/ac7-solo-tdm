-- Preserve final fractions until the local flight HUD is hidden.
-- After EndMatch no further scoring writes are permitted.
return function(c,out,m,pc,r)
    local owner,slots,closed=nil,{},false
    local function valid(o) return o and o:IsValid() end
    local function name(o) return o:GetFName():ToString() end
    local function class(o) return valid(o) and name(o:GetClass()) or "-" end
    local function near(x,y) return type(x)=="number" and type(y)=="number" and math.abs(x-y)<0.00001 end
    local function dim(fn)
        local ok,n=pcall(fn)
        if ok and (type(n)=="number" or type(n)=="string" or type(n)=="boolean") then return tostring(n) end
        return "-"
    end
    local function widget(v)
        if not valid(v) then return false end
        local cl=v:GetClass()
        for k=1,18 do
            if not valid(cl) then return false end
            if name(cl)=="Widget" then return true end
            cl=cl:GetSuperStruct()
        end
        return false
    end
    local function inspect(v,tag)
        if not valid(v) then out("METER_MISSING",tag) return end
        out("METER_TYPE",tag,class(v),name(v),class(v:GetOuter()))
        local cur=widget(v) and v or nil
        for k=1,4 do
            if not valid(cur) then break end
            out("METER_NODE",tag,k,class(cur),name(cur),dim(function()return cur:GetVisibility()end),
                dim(function()return cur:GetDesiredSize().X end),dim(function()return cur:GetDesiredSize().Y end),
                dim(function()return cur.RenderTransform.Scale.X end),dim(function()return cur.RenderTransform.Scale.Y end),
                dim(function()return cur.RenderTransformPivot.X end),dim(function()return cur.Percent end),
                dim(function()return class(cur.Brush.ResourceObject) end),dim(function()return class(cur.Slot) end))
            if not valid(StaticFindObject("/Script/UMG.Widget:GetParent")) then break end
            cur=cur:GetParent()
        end
        local ty=v:GetClass()
        if class(v)~="Image" and class(v)~="ProgressBar" then
            ty:ForEachProperty(function(p) out("METER_PROP",tag,name(p),name(p:GetClass())) end)
            ty:ForEachFunction(function(fn) out("METER_METHOD",tag,name(fn)) end)
        end
    end
    local function choose(v,i,h)
        if not widget(v) or not v:IsVisible() then return end
        if class(v)=="ProgressBar" and near(v.Percent,0) and valid(StaticFindObject("/Script/UMG.ProgressBar:SetPercent")) then
            return {widget=v,kind="percent",initial=v.Percent,value=v.Percent,
                get=function()return v.Percent end, put=function(p)v:SetPercent(p)end}
        end
        -- Only the measured AC7 score fill, never the sibling max line or a shared brush.
        local goal=i==0 and h.TEAM_1_Max or h.TEAM_2_Max
        if class(v)=="Image" and class(goal)=="Image" and name(v)==(i==0 and "AlphaTeamScoreProgress" or "BravoTeamScoreProgress") and
            name(goal)==("TEAM_"..(i+1).."_Max") and class(v:GetParent())=="Overlay" and
            name(v:GetParent())==("TEAM_"..(i+1).."_ScoreBar") and r.same(v:GetParent(),goal:GetParent()) and
            r.same(v:GetOuter(),goal:GetOuter()) and class(v:GetOuter())=="WidgetTree" and
            near(v:GetDesiredSize().X,340) and near(v:GetDesiredSize().Y,10) and
            near(goal:GetDesiredSize().X,340) and near(goal:GetDesiredSize().Y,1) and
            near(v.RenderTransformPivot.X,0) and near(v.RenderTransform.Scale.X,1) and near(v.RenderTransform.Scale.Y,1) then
            local set=valid(StaticFindObject("/Script/UMG.Widget:SetRenderScale"))
            out("FILL_SHAPE",i,tostring(set),dim(function()return v.ColorAndOpacity.A end),
                dim(function()return v:GetRenderOpacity()end),dim(function()return v.Brush.TintColor.SpecifiedColor.A end),
                dim(function()return v.Slot.Padding.Left end),dim(function()return v.Slot.Padding.Right end))
            if set then
                return {widget=v,kind="stock",initial=1,value=1,
                    get=function()return v.RenderTransform.Scale.X end,
                    put=function(p)v:SetRenderScale({X=p,Y=1})end}
            end
        end
        if class(v)=="Image" and valid(StaticFindObject("/Script/UMG.Widget:SetRenderScale")) and
           near(v.RenderTransform.Scale.X,0) and near(v.RenderTransform.Scale.Y,1) and
           near(v.RenderTransformPivot.X,i) and v:GetDesiredSize().X>5 then
            return {widget=v,kind="scale",initial=v.RenderTransform.Scale.X,value=0,
                get=function()return v.RenderTransform.Scale.X end, put=function(p)v:SetRenderScale({X=p,Y=1})end}
        end
    end
    local function release(reason,hidden)
        if not closed and owner then out("METER_RELEASE",reason or "abort") end
        if closed then return end
        closed=true
        for i=0,1 do
            local s=slots[i]
            if s and valid(s.widget) then
                local ok,res=pcall(function()
                    if not r.valid(m) or not c.sys:IsStandalone(m) or not r.valid(pc)
                        or not pc:IsLocalController() or not valid(owner) or not r.same(owner,m.InGameHudWidget)
                        or not r.same(owner.MultiPlayerGameMode,m) or not r.same(owner:GetOwningPlayer(),pc) then return "owner" end
                    if reason=="hidden" and (not r.same(hidden,owner) or owner:GetVisibility()~=1) then return "visible" end
                    local current=owner.AlphaTeamScoreProgress
                    if i==1 then current=owner.BravoTeamScoreProgress end
                    if not r.same(current,s.widget) then return "replaced" end
                    out("METER_FINAL",i,s.get(),s.value)
                    if not near(s.get(),s.value) then return "changed" end
                    s.put(s.initial)
                    return near(s.get(),s.initial) and "restored" or "refused"
                end)
                out("METER_RESTORE",i,ok and res or "unavailable")
            end
        end
        slots={}
        owner=nil
    end
    local pending
    local function refresh(ms,a,b,left,goal,atEnd)
        pending=nil
        if closed or c.finishMs or ms<5000 or ms>c.zeroMs+16500 or ms%500~=0 or not r.safe(0) then return end
        if not c.sys:IsStandalone(m) or not m:IsMatchInProgress() or not r.valid(pc) or not pc:IsLocalController()
            or not c.ruleDataVerified or c.pointLimit~=250000 or not c.tally or c.tally.teams[0]~=a or c.tally.teams[1]~=b
            or left~=(a>b and 0 or a<b and 1 or 2) or goal~=(math.max(a,b)>=c.pointLimit and 1 or 0) then return end
        -- A death can hide the last hit until the pilot respawns after zero.
        -- Only resume an existing pair during ceasefire, never bind a new one.
        if ms>c.zeroMs and not owner then return end
        local h=m.InGameHudWidget
        if not (valid(h) and r.same(h:GetOwningPlayer(),pc) and r.same(h.MultiPlayerGameMode,m)
            and class(h)=="MultiHudTD_C" and m.GameState.PlayerArray:GetArrayNum()==8) then return end
        local bars={[0]=h.AlphaTeamScoreProgress,[1]=h.BravoTeamScoreProgress}
        if atEnd then
            -- A folded HUD may only receive the final verified result before EndMatch.
            -- Preflight both original image widgets before touching either.
            if not owner or ms<=c.zeroMs or not r.same(owner,h) or h:IsVisible() or
               h:GetVisibility()~=1 or not m:IsMatchInProgress() then return end
            for i=0,1 do
                local s=slots[i]
                if not s or s.kind~="stock" or not valid(bars[i]) or not r.same(s.widget,bars[i])
                    or not near(s.widget.RenderTransform.Scale.Y,1) or not near(s.get(),s.value) then return end
            end
            out("METER_FOLDED_END",ms,a,b)
        elseif not h:IsVisible() then
            if owner and ms>c.zeroMs and r.same(owner,h) and h:GetVisibility()==1 then
                pending={ms,a,b,left,goal}
            end
            return
        end
        if not owner then
            owner=h
            for i=0,1 do
                inspect(bars[i],i)
                inspect(i==0 and h.TEAM_1_Max or h.TEAM_2_Max,i+2)
                slots[i]=choose(bars[i],i,h)
            end
            if not slots[0] or not slots[1] or slots[0].kind~=slots[1].kind or r.same(bars[0],bars[1]) then
                slots={}
                out("METER_UNSUPPORTED",ms)
            else out("METER_BOUND",ms,slots[0].kind) end
        end
        if not r.same(owner,h) then release() return end
        local value={[0]=a,[1]=b}
        for i=0,1 do
            local s=slots[i]
            if s then
                if not r.same(s.widget,bars[i]) then release() return end
                local before=s.get()
                if not near(before,s.value) and not near(before,s.initial) then
                    out("METER_EXTERNAL",ms,i)
                    release() return
                end
                local p=math.min(1,value[i]/c.pointLimit)
                if not near(before,p) then
                    s.put(p)
                    if ms>c.zeroMs then out("METER_CATCHUP",ms,i,value[i],before,p) end
                end
                s.value=p
                local actual=s.get()
                out("FILL_READ",ms,i,before,actual,s.widget.RenderTransform.Scale.Y)
                assert(near(actual,p))
                out("METER_VALUE",ms,i,value[i],p,actual,tostring(s.widget:IsVisible()))
            end
        end
    end
    local function tick(...)
        local ok,reason=pcall(refresh,...)
        if not ok then
            out("METER_STOP",tostring(reason))
            release()
        end
    end
    local function finish(ms)
        local packet=pending
        pending=nil
        if not packet or packet[1]~=ms or closed or c.finishMs then return end
        tick(ms,packet[2],packet[3],packet[4],packet[5],true)
    end
    return tick,release,finish
end
