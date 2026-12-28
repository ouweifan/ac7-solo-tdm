-- Input is a stationary, uncollided, previously observed missile from this round.
-- Caller verifies the same owner and missile, no target, all eight weapons held,
-- and a local time-up. Do not remove or modify the actor.
return function(age,life,still,near,parked,quiet,standard)
    if not (life>0 and age>life+0.25 and still>=1000) then return false,"pending" end
    if parked or near>30000 then return true,"classic" end
    -- A miss can freeze in midair and stay visible with actor tick still enabled.
    -- No active standard launch can survive an entire lifetime after ceasefire.
    if standard and (life==9 or life==10.5) and quiet>life+0.25 and still>=2000 and near>=0 then
        return true,"still"
    end
    return false,"pending"
end
