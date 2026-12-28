-- Resolve only the visible player's score and radar under this world's HUD.
-- Never enumerate reflected fields or inactive widgets from previous worlds.
return function(c,out,m,pc,r)
    local valid,same=r.valid,r.same
    local function name(o)return valid(o) and o:GetFName():ToString() or "-" end
    local function class(o)return valid(o) and name(o:GetClass()) or "-" end
    local panel=StaticFindObject("/Script/UMG.PanelWidget")
    local user=StaticFindObject("/Script/UMG.UserWidget")
    local text=StaticFindObject("/Script/UMG.TextBlock")
    local function refresh(t)
        local p=pc.Pawn
        assert(c.sys:IsStandalone(m) and pc:IsLocalController() and same(p,r.planes[0]) and p:IsPlayerControlled())
        local hud=p:GetNimbusHUD()
        if not valid(hud) or not same(hud.PlayerPlane,p) then return end
        local root=hud.HudWidget
        if class(root)~="AceMainFlightHUD_C" then return end
        local x=r.selectors[0]
        out("CONTACT_HUD",t,x.TargetCandidates:GetArrayNum(),x.AllyGameObjects:GetArrayNum(),
            r.slot(x:GetSelectedTarget()),r.slot(p:GetLockedOnTarget()),tostring(hud:GetHUDEnabled()))
        local seen,n={},0
        local score,radar
        local function walk(v,depth)
            if depth>12 or n>=750 or (score and radar) or not valid(v) or seen[v:GetAddress()] then return end
            n=n+1
            seen[v:GetAddress()]=true
            local id=name(v)
            if id=="ScoreInfo" and v:IsA(text) and name(v:GetParent())=="ScoreHBox" and v:IsVisible() then
                score=v
            elseif id=="MiniMapSearchWidget" and class(v)=="MiniMapSearch_C" and v:IsVisible() and
                same(v:GetOwningPlayer(),pc) then
                radar=v
            elseif v:IsA(user) then
                local tree=v.WidgetTree
                if valid(tree) then walk(tree.RootWidget,depth+1) end
            elseif v:IsA(panel) then
                local count=v:GetChildrenCount()
                if count<0 or count>750 then return end
                for i=0,count-1 do
                    if n>=750 or (score and radar) then break end
                    walk(v:GetChildAt(i),depth+1)
                end
            end
        end
        walk(root,0)
        if not r.safe(0) or not same(p,pc.Pawn) or not same(root,p:GetNimbusHUD().HudWidget) then return end
        if score then
            c.personalWidget={widget=score,root=root}
            out("PERSONAL_FOUND",t,class(score),name(score:GetParent()),tostring(score:IsVisible()))
        end
        if radar then
            c.radar=radar
            out("CONTACT_MAP",t,class(radar),radar:GetVisibility())
            out("CONTACT_VALUE",t,"MiniMapWidget","IconPool",radar.IconPool:GetArrayNum())
        end
        out("HUD_BINDINGS",t,n,score and 1 or 0,radar and 1 or 0)
    end
    return function(t)
        if (t==4000 or t==10000 or t==20000 or t==35000 or t==40000 or t==50000 or t==60000 or
            t==70000 or t==c.zeroMs-500 or t==c.zeroMs+2500) and r.safe(0) then
            c.personalWidget=nil
            c.radar=nil
            local ok,err=pcall(refresh,t)
            if not ok then out("LAYER_SKIP",t,tostring(err):sub(1,200)) end
        end
    end
end
