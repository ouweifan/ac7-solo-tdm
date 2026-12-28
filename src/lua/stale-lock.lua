-- A dead aircraft can remain selected when the guarded AI seeker stops on
-- a roster change. Only ask the stock selector to switch away from that body.
return function(c,out,m,r)
    local attempts={}
    local valid,same=r.valid,r.same
    return function(i,j,t,d,dot)
        if i<1 or i>7 or j<0 or j>7 or i%2==j%2 or not r.safe(i) or not r.safe(j)
            or not c.sys:IsStandalone(m) or not m:IsMatchInProgress() or m.GameState.PlayerArray:GetArrayNum()~=8 then return end
        local p,x,v=r.planes[i],r.selectors[i],r.planes[j]
        local old=x:GetSelectedTarget()
        if r.slot(old)~="other" then return end
        local seat=r.retired[old:GetAddress()]
        if not seat or seat%2==i%2 or not same(old:GetClass(),v:GetClass()) or not same(old:GetWorld(),m:GetWorld())
            or old:IsAlive() or old:GetHealth()~=0 or old:IsActivated() or valid(old:GetController())
            or x.LockedTargets:GetArrayNum()~=1 or not same(x:GetFirstLockedOnTarget(),old)
            or not same(p:GetLockedOnTarget(),old) then return end
        local w=p.PlayerWeaponActivator
        if not p.PlayerState.bIsABot or p:IsPlayerControlled() or not same(w,x.PlayerWeaponActivator)
            or not same(w:GetOwner(),p) or valid(x.HUD) or p:IsWeaponSystemDisabled() or p:IsSpecialWeaponArmed()
            or not valid(w:GetArmedWeapon()) or w:GetArmedWeapon():GetClass():GetFName():ToString()~=(c.lineup and c.lineup[i] or c.plane).missile
            or (valid(x.NextTarget) and not same(x.NextTarget,old)) then return end
        local key=i.."/"..p:GetAddress().."/"..old:GetAddress()
        local s=attempts[key]
        if not s then
            s={since=t}
            attempts[key]=s
            out("OLD_LOCK",t,i,seat,j,math.floor(d),dot)
        end
        if s.done or t-s.since<0.5 or not (d>4800 and d<math.min(x.TargetDistanceLimit,30000) and dot>0.9) then return end
        s.done=true
        x.NextTarget=v
        x:StartSelectTarget()
        local picked=x:SelectTarget(true)
        out("NEW_LOCK_REQUEST",t,i,seat,j,r.slot(picked),r.slot(x:GetSelectedTarget()),
            r.slot(x:GetFirstLockedOnTarget()),r.slot(p:GetLockedOnTarget()),x.LockedTargets:GetArrayNum())
        return true
    end
end
