-- Complete the aircraft field left unset by the engine for an offline AI pawn.
-- Keep class, ownership and full health as independent checks. Never change a selected model.
return function(c,out)
    local function valid(p) return p and p:IsValid() end
    local function same(a,b) return valid(a) and valid(b) and a:GetAddress()==b:GetAddress() end
    local function kind(o) return valid(o) and o:GetClass():GetFName():ToString() or "-" end
    local known={[109]={"AcePlayerPawn_f16c_C",89},[128]={"AcePlayerPawn_su30sm_C",125},[140]={"AcePlayerPawn_fa44_C",120}}
    return function(m,seat,p,stage)
        local spec=c.lineup and c.lineup[seat] or c.plane
        local id=spec.id
        local model={spec.class,p:GetMaxHealth()}
        assert(model[2]>=50 and model[2]<=200 and model[2]%1==0)
        assert(c.sys:IsStandalone(m) and kind(m)=="AceTeamDeathMatchGameMode_C" and
            m:GetWorld():GetFullName()==c.map.world and c.gi:GetMissionID()==c.map.id)
        assert(seat>=1 and seat<=7 and (stage=="initial" or stage=="respawn"))
        local a=p:GetController()
        assert(kind(a)=="AIController" and a:GetAddress()==c.slots[seat].controller and same(a.Pawn,p))
        assert(valid(a.PlayerState) and a.PlayerState.bIsABot and same(a.PlayerState,p.PlayerState) and
            same(a.PlayerState:GetOwner(),a) and a.PlayerState:GetAddress()==c.slots[seat].state)
        assert(same(p:GetWorld(),m:GetWorld()) and not p:IsPlayerControlled() and p:IsAlive() and not p:IsActivated())
        assert(kind(p)==model[1] and spec.class==model[1] and p:GetMaxHealth()==model[2] and
            p:GetHealth()==model[2] and c.gi:GetSelectedPlaneID()==c.plane.id)
        local before=p.PlaneTypeID
        assert(before==-1 or before==id,"unexpected bot plane")
        if before==-1 then p.PlaneTypeID=id end
        assert(p.PlaneTypeID==id)
        out("BOT_MODEL",stage,seat,before,p.PlaneTypeID,kind(p),p:GetHealth())
    end
end
