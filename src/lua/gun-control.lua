-- Short, unguided bursts. Leave the local controller's triggers entirely alone.
return function(c,out,m,pc,r,plans)
    local held,ready={},{}
    local function stop(i,ms)
        local h=held[i]
        if not h then return end
        held[i]=nil
        local w=h.weapon
        if r.valid(m) and c.sys:IsStandalone(m) and r.valid(w) and r.slot(w:GetOwner())==i
            and not r.same(w:GetOwner(),pc.Pawn) then
            w:MachineGunReleased()
            out("GUN_CLOSE",ms or -1,i,h.j,w:GetGunCount())
        end
    end
    local function tick(i,ms,armed)
        if i<1 or i>7 then return end
        local j,h=plans[i],held[i]
        if not h and ms<(ready[i] or 0) then return end
        if not armed or ms>=c.zeroMs-1400 or type(j)~="number" or j<0 or j>7 or i%2==j%2
            or (h and (ms>=h.untilMs or h.j~=j)) or not r.safe(i) or not r.safe(j) then return stop(i,ms) end
        local p,t=r.planes[i],r.planes[j]
        local d,dot=r.sight(i,j)
        if not (d>=500 and d<=12800 and dot>=(h and 0.977 or 0.993)) then return stop(i,ms) end
        local w=p.PlayerWeaponActivator
        if not (p.PlayerState.bIsABot and not p:IsPlayerControlled() and not r.same(pc.Pawn,p)
            and p.bEnableWeaponInput and not p:IsWeaponSystemDisabled() and not p:IsSpecialWeaponArmed()
            and r.valid(w) and r.same(w:GetOwner(),p) and r.valid(w.MachineGunClass)
            and (not h or (r.same(h.weapon,w) and r.same(h.target,t)))) then return stop(i,ms) end
        if h then return end
        local ammo=w:GetGunCount()
        if ammo<=0 and w.MaxGunCount~=-1 then return end
        ready[i]=ms+1650
        held[i]={weapon=w,untilMs=ms+540,j=j,target=t}
        out("GUN_OPEN",ms,i,j,math.floor(d),dot,w.MachineGunClass:GetFName():ToString(),ammo,w.MaxGunCount)
        w:MachineGunPressed()
    end
    return tick,stop
end
