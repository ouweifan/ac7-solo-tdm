-- Reuse only widgets under the local flight layer whose object fields still point at the retired pawn.
return function(c,out,m,pc,r)
    local display=dofile(c.dir.."readout.lua")(c,out,m,pc,r)
    local valid,same=r.valid,r.same
    local panel=StaticFindObject("/Script/UMG.PanelWidget")
    local user=StaticFindObject("/Script/UMG.UserWidget")
    local nimbus=StaticFindObject("/Script/Nimbus.NimbusUserWidget")
    local persistent=StaticFindObject("/Script/Nimbus.PersistentUserWidget")
    return function(t,old,p,hud)
        assert(r.safe(0) and same(pc.Pawn,p) and not same(p,old) and valid(old) and not old:IsAlive() and not old:IsActivated())
        assert(same(hud.PlayerPlane,p) and same(hud.OwningPlayer,p) and same(p:GetNimbusHUD(),hud) and same(hud:GetOwner(),pc))
        assert(same(p:GetClass(),old:GetClass()) and same(old:GetWorld(),p:GetWorld()) and m:IsMatchInProgress())
        local oldw,neww=old.PlayerWeaponActivator,p.PlayerWeaponActivator
        assert(valid(oldw) and same(oldw:GetClass(),neww:GetClass()) and same(neww:GetOwner(),p) and same(oldw:GetOwner(),old))
        assert(valid(panel) and valid(user) and valid(nimbus) and valid(persistent))
        local root=hud.HudWidget
        assert(valid(root) and root:IsInViewport() and root:GetClass():GetFName():ToString()=="AceMainFlightHUD_C")
        local seen,items,n,planes,weapons={},{},0,0,0
        local function walk(v,depth)
            if not valid(v) or seen[v:GetAddress()] then return end
            n=n+1
            assert(n<=850 and depth<=14)
            seen[v:GetAddress()]=true
            if v:IsA(user) then
                if v:IsA(nimbus) and same(v.HUD,hud) then
                    local a=same(v.PlayerPlane,old)
                    local b=v:IsA(persistent) and same(v.PlayerWeaponActivator,oldw)
                    if a or b then
                        assert(not valid(v:GetOwningPlayer()) or same(v:GetOwningPlayer(),pc))
                        if a then planes=planes+1 end
                        if b then weapons=weapons+1 end
                        items[#items+1]={w=v,a=a,b=b}
                        out("STALE_LAYER",t,v:GetClass():GetFName():ToString(),tostring(a),tostring(b))
                    end
                end
                if valid(v.WidgetTree) then walk(v.WidgetTree.RootWidget,depth+1) end
            elseif v:IsA(panel) then
                for i=0,v:GetChildrenCount()-1 do walk(v:GetChildAt(i),depth+1) end
            end
        end
        walk(root,0)
        out("RELINK_PLAN",t,n,planes,weapons)
        assert(planes==8 and weapons==2 and #items==8 and r.safe(0))
        for _,item in ipairs(items) do
            local w=item.w
            if item.a then w.PlayerPlane=p end
            if item.b then w.PlayerWeaponActivator=neww end
            assert(same(w.PlayerPlane,p) and (not item.b or same(w.PlayerWeaponActivator,neww)))
        end
        out("RELINK_DONE",t,planes,weapons)
        local selector=StaticFindObject("/Script/Nimbus.TargetSelectionComponent")
        local a,b=old:GetComponentByClass(selector),p:GetComponentByClass(selector)
        assert(valid(a) and valid(b) and same(a:GetOwner(),old) and same(b:GetOwner(),p) and same(b.HUD,hud) and same(b,r.selectors[0]))
        for _,item in ipairs(items) do
            if item.b then
                local widget=item.w
                local id=widget:GetClass():GetFName():ToString()
                out("SENSOR_OLD",t,id,tostring(same(widget.TargetSelectionComp,a)),tostring(same(widget.TargetSelectionComp,b)))
                if same(widget.TargetSelectionComp,a) then
                    widget.TargetSelectionComp=b
                    out("SENSOR_NEW",t,id,tostring(same(widget.TargetSelectionComp,b)))
                end
                if id=="CombinedStatsWidget_C" then display(t,p,hud,widget) end
            end
        end
    end
end
