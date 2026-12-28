-- Only initialise a fresh local Bot. Let the native game populate both magazines.
return function(c,out,m,seat,p,stage)
    local function valid(x) return x and x:IsValid() end
    local function same(a,b) return valid(a) and valid(b) and a:GetAddress()==b:GetAddress() end
    assert(seat>=1 and seat<=7 and (stage=="initial" or stage=="respawn"))
    assert(c.sys:IsStandalone(m) and m.NumPlayers==1 and m.NumBots==7 and m.GameState.PlayerArray:GetArrayNum()==8)
    assert(m:GetWorld():GetFullName()==c.map.world and c.gi:GetMissionID()==c.map.id)
    local pilot=c.gs:GetPlayerController(m,0)
    assert(valid(pilot) and pilot:IsLocalController() and not valid(c.gs:GetPlayerController(m,1)))
    local lead=pilot.Pawn
    local ai=p:GetController()
    assert(valid(ai) and ai:GetAddress()==c.slots[seat].controller and same(ai.Pawn,p))
    assert(p.PlayerState.bIsABot and same(ai.PlayerState,p.PlayerState) and not p:IsPlayerControlled())
    assert(same(m.LocalPlayerPlane,lead) and lead:IsPlayerControlled() and same(p:GetWorld(),m:GetWorld()))
    local spec=c.lineup and c.lineup[seat] or c.plane
    local id,slot=spec.id,spec.slot
    assert(p:IsAlive() and not p:IsActivated() and not same(p,lead))
    assert(c.gi:GetSelectedPlaneID()==c.plane.id and lead.PlaneTypeID==c.plane.id and lead.PlaneSWP==c.plane.slot)
    assert(c.gi:GetSelectedPlaneSWP()==c.plane.slot and p.PlaneTypeID==id)
    if not c.lineup then assert(same(p:GetClass(),lead:GetClass()))
    else assert(p:GetClass():GetFName():ToString()==spec.class) end
    assert(slot>=0 and slot<=2 and id==spec.id)
    local a,b=lead.PlayerWeaponActivator,p.PlayerWeaponActivator
    assert(valid(a) and valid(b) and not same(a,b) and same(a:GetOwner(),lead) and same(b:GetOwner(),p))
    assert(same(a:GetClass(),b:GetClass()) and (id~=c.plane.id or same(a.MainWeaponClass,b.MainWeaponClass)))
    local main,sp=spec.main,spec.ammo
    if id==c.plane.id and slot==c.plane.slot then assert(main==a.MaxMainWeaponCount and sp==a.MaxSpecialWeaponCount) end
    assert(main>=1 and sp>=1)
    local before={b:GetMainWeaponCount(),b.MaxMainWeaponCount,b:GetSpecialWeaponCount(),b.MaxSpecialWeaponCount}
    local pristine=before[1]==-1 and before[2]==-1 and before[3]==-1 and before[4]==-1
    out("BOT_SLOT",stage,seat,id,p.PlaneSWP,slot,tostring(pristine))
    if pristine and slot>0 and p.PlaneSWP==0 then p.PlaneSWP=slot end
    assert(p.PlaneSWP==slot)
    local issued=false
    if pristine then
        out("BOT_INIT_START",stage,seat,id,slot)
        p:InitializeWeaponSystem(slot)
        issued=true
    end
    assert(p.PlaneSWP==slot and same(b,p.PlayerWeaponActivator) and same(b:GetOwner(),p) and same(ai.Pawn,p))
    out("BOT_STOCK",stage,seat,id,slot,issued and "issued" or "existing",
        before[1],before[2],before[3],before[4],
        b:GetMainWeaponCount(),b.MaxMainWeaponCount,b:GetSpecialWeaponCount(),b.MaxSpecialWeaponCount)
    assert(b:GetMainWeaponCount()==main and b.MaxMainWeaponCount==main and
        b:GetSpecialWeaponCount()==sp and b.MaxSpecialWeaponCount==sp)
end
