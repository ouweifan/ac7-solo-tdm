-- Preserve a closing interception, not a fixed seat assignment. The usual
-- ranking resumes after the merge or if a closer opponent threatens us.
return function()
    local tracks={}
    return function(i,elapsed,self,prev,candidates,best)
        local last=tracks[i]
        tracks[i]=nil
        if not best or not candidates[best] or elapsed<0 or elapsed>=55 then return best end
        local cur=prev and candidates[prev]
        local retained=false
        local closure=0
        if last and cur and last.self==self and last.target==cur.actor and prev==last.seat then
            local dt=elapsed-last.time
            if dt>=0.20 and dt<=0.55 then
                closure=(last.distance-cur.d)/dt
                if prev~=best and not cur.covered and cur.d>=6500 and cur.d<=200000 and
                   cur.dot>=0.88 and cur.reverse>0.25 and closure>1450 and closure<14000 and
                   (cur.d-6500)/closure<26 then
                    local urgent=false
                    for j,v in pairs(candidates) do
                        if j~=prev and v.d<11500 and v.reverse>0.88 and v.dot<0.58 then urgent=true end
                    end
                    if not urgent then best,retained=prev,true end
                end
            end
        end
        local q=candidates[best]
        tracks[i]={self=self,target=q.actor,seat=best,time=elapsed,distance=q.d}
        return best,retained,closure
    end
end
