-- Request a bot's class on the game thread and restore the human selection
-- before the next event. Do not touch the loadout in a networked world.
return function(c,out,m,a,i,spot)
    local function valid(x) return x and x:IsValid() end
    local function same(x,y) return valid(x) and valid(y) and x:GetAddress()==y:GetAddress() end
    assert(i>=1 and i<=7 and c.sys:IsStandalone(m) and m:GetWorld():GetFullName()==c.map.world)
    assert(valid(a) and not valid(a.Pawn) and a.PlayerState.bIsABot and same(a.PlayerState:GetOwner(),a))
    local gi,home=c.gi,c.plane
    local spec=c.lineup and c.lineup[i] or home
    assert(gi:GetSelectedPlaneID()==home.id and gi:GetSelectedPlaneSWP()==home.slot and gi:GetMissionID()==c.map.id)
    local skin=gi:GetSelectedPlaneSkinNo()
    local change=spec.id~=home.id or spec.slot~=home.slot
    local ok,err=pcall(function()
        if skin~=0 then gi:SetSelectedPlaneSkinNo(0) end
        if change then gi:SetPlaneAndSWP(spec.id,spec.slot) end
        local k=m:GetDefaultPawnClassForController(a)
        local name=valid(k) and k:GetFName():ToString() or "-"
        out("BOT_REQUEST",i,spec.id,spec.slot,name)
        assert(name==spec.class,"game returned "..name.." for "..spec.class)
        out("ALLOCATE",i,spot:GetFName():ToString(),tostring(spot.InTeamA),name)
        m:RestartPlayerAtPlayerStart(a,spot)
    end)
    if change then gi:SetPlaneAndSWP(home.id,home.slot) end
    assert(gi:GetSelectedPlaneID()==home.id and gi:GetSelectedPlaneSWP()==home.slot)
    if skin~=0 then gi:SetSelectedPlaneSkinNo(skin) end
    if not ok then error(err) end
    assert(valid(a.Pawn) and a.Pawn:GetClass():GetFName():ToString()==spec.class)
end
