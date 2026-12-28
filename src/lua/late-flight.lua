-- Read only. Per-round evidence for misses in the final polling interval.
-- Never return these observations to weapon or damage processing.
return function(c,out,r)
    local records,sequence={},0
    return function(w,slot,a,t,now,count,ticking,collision,known)
        local key=w:GetAddress()
        local owner,target=w:GetOwner(),w.TargetToHome
        local q=records[key]
        if not q then
            sequence=sequence+1
            q={n=sequence,owner=owner,missile=w,seen=now,time=w.LifeTime,start=t}
            records[key]=q
        end
        if count~=8 or not r.same(owner,q.owner) or not r.same(owner,r.planes[slot]) or not r.same(q.missile,w)
            or (w.LifeTime~=9 and w.LifeTime~=10.5) or (w.Damage~=40 and w.Damage~=60) or not c.lineup[slot] or w:GetClass():GetFName():ToString()~=c.lineup[slot].missile
            or (q.last and (t<q.last or t-q.last>650)) then q.invalid=true end
        if q.invalid then return nil,q.n,"uncertain" end
        local j=r.slot(target)
        if r.valid(target) then
            if type(j)~="number" or j%2==slot%2 or not r.same(target,r.planes[j])
                or (q.target and not r.same(q.target,target)) or q.lost then
                q.invalid=true
                return nil,q.n,"retarget"
            end
            if not q.target and t<=c.zeroMs+600 and ticking and collision and not w.bHidden and r.safe(j) then
                q.target=target
                q.x,q.y,q.z,q.begin=a.X,a.Y,a.Z,t
                out("CEASE_TRACK",t,q.n,slot,j,tostring(known))
            elseif q.target and not q.observed and t>q.begin and t-q.begin<=1250 and
                ticking and collision and not w.bHidden and r.safe(j) and
                (a.X-q.x)^2+(a.Y-q.y)^2+(a.Z-q.z)^2>10000 then
                q.observed=true
                out("CEASE_FLIGHT",t,q.n,slot,j,tostring(known))
            end
        elseif q.target then
            q.lost=true
        end
        q.last=t
        if q.observed and q.lost then return q,q.n,"released" end
        return nil,q.n,q.target and "tracking" or "unknown"
    end
end
