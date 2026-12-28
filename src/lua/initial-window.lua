-- Only the first standard launch may use a 9 degree cone, while closing
-- on the same locked aircraft. The game still has to accept the lock.
local cosine=math.cos(math.rad(9))
return function(previous,now,issued,plane,msl)
    if issued~=0 or plane~=109 or msl~="plwp_msl_a0_C" or not previous or not now then return false end
    if previous.self~=now.self or previous.target~=now.target or not now.self or not now.target then return false end
    local dt=now.ms-previous.ms
    if dt<35 or dt>480 or now.d<10000 or now.d>17000 or now.dot>0.991 or now.dot<cosine then return false end
    local speed=(previous.d-now.d)/dt
    return speed>=1 and speed<=11 and previous.dot>=0.98 and previous.dot<=1 and now.dot>=cosine
end
