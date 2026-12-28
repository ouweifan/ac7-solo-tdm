-- Far from the merge, unload a steep unintended climb before asking for
-- another high-bank turn. No control over the player's aircraft.
return function(s,t,target,dt,distance,clearance,pitch,roll,elevation)
    local was=s.levelTarget
    if was and (was~=target or dt>0.4 or distance<30000 or clearance<1800 or
       t>=s.levelUntil or pitch<=9 or pitch-elevation<=10 or elevation>12 or
       s.climb or s.extend) then
        s.levelTarget,s.levelUntil=nil,nil
        s.levelRetry=t+2
        return nil,"end"
    end
    if not was then
        if s.climb or s.extend or dt>0.4 or distance<42000 or clearance<2500 or
           pitch<24 or pitch-elevation<20 or elevation>6 or t<(s.levelRetry or 0) then return end
        s.levelTarget,s.levelUntil=target,t+5
    end
    -- Positive InputPitch lowers the nose when upright. With high bank,
    -- neutralise pitch to avoid pulling away from the line of sight.
    local align=math.max(0,math.min(1,(64-math.abs(roll))/36))
    local push=math.min(0.65,math.max(0,(pitch-5)*0.042))*align
    return push,was and "hold" or "begin"
end
