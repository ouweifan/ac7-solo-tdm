-- This only updates existing numeric text on a verified replacement plane.
-- No scoring, damage, ammo, loadout or save fields are changed here.
return function(c,out,m,pc,r)
    local valid,same=r.valid,r.same
    local panel=StaticFindObject("/Script/UMG.PanelWidget")
    local text=StaticFindObject("/Script/UMG.TextBlock")
    local function collect(widget)
        local found={}
        local wanted={MainWeaponCountTextBP=true,SpecialWeaponCountTextBP=true,DamagePercentageTextBP=true,FlareCountTextBP=true,GunCountTextBP=true}
        local function walk(v,depth)
            if not valid(v) or depth>10 then return end
            if v:IsA(text) then
                local key=v:GetFName():ToString()
                if wanted[key] then
                    assert(not found[key])
                    found[key]=v
                end
            elseif v:IsA(panel) then
                for j=0,v:GetChildrenCount()-1 do walk(v:GetChildAt(j),depth+1) end
            end
        end
        walk(widget.WidgetTree.RootWidget,0)
        for key in pairs(wanted) do assert(valid(found[key]),key) end
        return found
    end
    return function(t,p,hud,widget)
        assert(widget:GetClass():GetFName():ToString()=="CombinedStatsWidget_C")
        local fields=collect(widget)
        local w=p.PlayerWeaponActivator
        local flare=StaticFindObject("/Script/Nimbus.PlayerWeaponActivator:GetFlareCount")
        local canReadFlare=false
        if valid(flare) then
            local props={}
            flare:ForEachProperty(function(pr) props[#props+1]=pr:GetFName():ToString().."="..pr:GetClass():GetFName():ToString() end)
            canReadFlare=table.concat(props,",")=="ReturnValue=IntProperty"
        end
        out("READOUT_BOUND",t,tostring(canReadFlare))
        local nextTime=0
        local last
        local function refresh(ms)
            if not r.safe(0) or not same(p,pc.Pawn) or not m:IsMatchInProgress() or not same(p:GetNimbusHUD(),hud) or
               not same(hud.PlayerPlane,p) or not same(widget.HUD,hud) or not same(widget.PlayerPlane,p) or
               not same(widget.PlayerWeaponActivator,w) or not same(p.PlayerWeaponActivator,w) or not same(w:GetOwner(),p) then return end
            local now=c.gs:GetTimeSeconds(m)
            if now<nextTime then return end
            nextTime=now+0.085
            local hp,max=p:GetHealth(),p:GetMaxHealth()
            local a,b,g=w:GetMainWeaponCount(),w:GetSpecialWeaponCount(),w:GetGunCount()
            if not (max>0 and hp>0 and hp<=max and a>=0 and a<=w.MaxMainWeaponCount and b>=0 and b<=w.MaxSpecialWeaponCount) then return end
            local f=canReadFlare and w:GetFlareCount() or -1
            local dmg=math.floor(100*(1-hp/max)+0.5)
            local function update(key,value)
                local node=fields[key]
                if not valid(node) or node:GetFName():ToString()~=key then return end
                local current=node:GetText():ToString()
                if current~=value and #current<10 and current:match("^[%d%% -]+$") then
                    node:SetText(FText(value))
                    out("READOUT_CHANGE",ms,key,current,value,node:GetText():ToString())
                end
            end
            update("MainWeaponCountTextBP",tostring(a))
            update("SpecialWeaponCountTextBP",tostring(b))
            update("DamagePercentageTextBP",dmg.."%")
            if g>=0 and w.MaxGunCount>0 and g<=w.MaxGunCount then update("GunCountTextBP",tostring(g)) end
            if f>=0 and f<=w.MaxFlareCount then update("FlareCountTextBP",tostring(f)) end
            local mark=table.concat({a,b,g,f,hp,dmg},",")
            if last~=mark then out("READOUT_SIGNAL",ms,a,b,g,f,hp,max,dmg) last=mark end
        end
        c.updateReadout=function(ms)
            local ok,msg=pcall(refresh,ms)
            if not ok then c.updateReadout=nil out("READOUT_STOP",ms,tostring(msg)) end
        end
        c.updateReadout(t)
    end
end
