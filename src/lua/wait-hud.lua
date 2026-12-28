-- Display the current standalone tally only in the live mode-owned TDM HUD.
-- Preserve native field widths. The standalone report retains the LOCAL TDM caption.
return function(c,out,m,pc,r)
    local shown={}
    local function label(v)
        return v:GetText():ToString()
    end
    local changed={}
    local function restore()
        for _,row in ipairs(changed) do
            if r.valid(row.v) then
                row.v:SetColorAndOpacity(row.before)
                out("TINT_RESTORE",row.i,row.v.ColorAndOpacity.SpecifiedColor.A)
            end
        end
        changed={}
    end
    local function color(row,blue)
        if not r.valid(row) or row:GetClass():GetFName():ToString()~="HorizontalBox" or row:GetChildrenCount()>5 then return end
        for i=0,row:GetChildrenCount()-1 do
            local v=row:GetChildAt(i)
            if r.valid(v) and v:GetClass():GetFName():ToString()=="TextBlock" then
                local src=v.ColorAndOpacity.SpecifiedColor
                local rgba={R=src.R,G=src.G,B=src.B,A=src.A}
                local rule=v.ColorAndOpacity.ColorUseRule
                out("TINT",i,src.R,src.G,src.B,src.A,type(rule))
                if (src.A==0 or blue) and type(rule)=="number" then
                    changed[#changed+1]={v=v,i=i,before={SpecifiedColor=rgba,ColorUseRule=rule}}
                    local red={R=0.80,G=0.035,B=0.025,A=0.86}
                    if blue then red={R=0.14,G=0.46,B=1.0,A=1.0} end
                    v:SetColorAndOpacity({SpecifiedColor=red,ColorUseRule=0})
                    out("TINT_APPLY",i,v.ColorAndOpacity.SpecifiedColor.A)
                end
            end
        end
    end
    local function tint(h)
        color(h.BravoTeamScore:GetParent(),false)
        color(h.AlphaTeamScore:GetParent(),true)
    end
    -- Only the local HUD text is ours. Never write a PlayerState score.
    local active
    local function resetPersonal()
        local old=active
        active=nil
        if old and r.valid(old.v) and label(old.v)==old.text then
            old.v:SetText(FText(old.original))
            out("PERSONAL_CLEAR",tostring(label(old.v)==old.original))
        end
    end
    local function personal(ms)
        local entry=c.personalWidget
        if not entry or not r.valid(entry.widget) or not r.valid(entry.root) then return end
        local v=entry.widget
        local hud=pc.Pawn:GetNimbusHUD()
        if not r.valid(hud) or not r.same(hud.HudWidget,entry.root) or not r.same(hud.PlayerPlane,pc.Pawn)
            or not v:IsVisible() or not r.valid(v:GetParent()) or v:GetParent():GetFName():ToString()~="ScoreHBox"
            or v:GetFName():ToString()~="ScoreInfo" or not pc.Pawn:IsPlayerControlled() then return end
        local score=c.tally.players[0]
        local row=c.ledger[0]
        if math.type(score)~="integer" or score<=0 or score>999999 or score~=row.hitPoints+row.killPoints+row.assistPoints then return end
        if active and not r.same(active.v,v) then resetPersonal() end
        local before=label(v)
        if before~="000000" and (not active or before~=active.text) then return end
        local text=string.format("%06d",score)
        if before~=text then
            active={v=v,text=text,original="000000"}
            v:SetText(FText(text))
            out("PERSONAL_SET",ms,score,row.hit,row.kills)
        end
        out("PERSONAL_READ",ms,score,tostring(label(v)==text),tostring(v:IsVisible()),pc.PlayerState.Score)
    end
    local function clear()
        local ok,err=pcall(resetPersonal)
        if not ok then out("PERSONAL_ERROR","reset",tostring(err)) end
        c.personalWidget=nil
        restore()
        for i,v in pairs(shown) do
            if r.valid(v.widget) and label(v.widget)==v.text then
                v.widget:SetText(FText(v.original))
                out("LABEL_CLEAR",i,tostring(label(v.widget)==v.original))
            end
        end
        shown={}
    end
    local function update(ms)
        if ms==c.zeroMs+21500 then clear() return end
        if not c.tally or not r.safe(0) or ms<5000 or ms>c.zeroMs+21000 then return end
        local h=m.InGameHudWidget
        if not (r.valid(h) and h:IsVisible() and r.same(h:GetOwningPlayer(),pc) and r.same(h.MultiPlayerGameMode,m)
            and h:GetClass():GetFName():ToString()=="MultiHudTD_C" and m.GameState.PlayerArray:GetArrayNum()==8) then return end
        local ok,err=pcall(personal,ms)
        if not ok then out("PERSONAL_ERROR",ms,tostring(err)) end
        if ms>=5000 and #changed==0 then tint(h) end
        for i=0,1 do
            local widget=i==0 and h.AlphaTeamScore or h.BravoTeamScore
            local total=c.tally.teams[i]
            if r.valid(widget) and (label(widget)=="00000000" or (shown[i] and label(widget)==shown[i].text and shown[i].total~=total)) and total>=0 and total<1000000 then
                local text=string.format("%08d",total)
                shown[i]={widget=widget,text=text,original="00000000",total=total}
                widget:SetText(FText(text))
            end
            if ms==9500 then
                local function value(fn)
                    local ok,v=pcall(fn)
                    if ok and type(v)=="number" then return v end
                    return "-"
                end
                local v=widget
                for level=1,4 do
                    if not r.valid(v) then break end
                    out("LAYOUT",i,level,v:GetClass():GetFName():ToString(),v:GetVisibility(),
                        value(function() return v.ColorAndOpacity.SpecifiedColor.A end),
                        value(function() return v:GetRenderOpacity() end),
                        value(function() return v.RenderTransform.Translation.Y end),
                        value(function() return v.RenderTransform.Scale.Y end),
                        value(function() return v.Slot:GetPosition().Y end),
                        value(function() return v:GetDesiredSize().Y end))
                    v=v:GetParent()
                end
            end
            if shown[i] then
                out("VISIBLE_VALUE",ms,i,total,tostring(label(widget)==shown[i].text),
                    tostring(widget:IsVisible()),widget:GetVisibility())
            end
        end
    end
    return update,clear
end
