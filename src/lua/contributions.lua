-- Independent local diagnostics. No game, UI, stat or file access.
-- Only feed applied damage after the kill, if any, has been confirmed.
return function(maxHealth)
    local function total(i)
        local value=type(maxHealth)=="table" and maxHealth[i] or maxHealth
        assert(value>=50 and value<=200 and value%1==0)
        return value
    end
    local seq, seats = 0, {}
    local function fresh(n,i)
        return {life=n,left=total(i),by={}}
    end
    for i=0,7 do seats[i]=fresh(1,i) end
    local function seat(i)
        assert(math.type(i)=="integer" and seats[i], "invalid seat")
        return seats[i]
    end
    local function respawn(i,hp)
        local old=seat(i)
        assert(old.left==0 and hp==total(i), "not a confirmed new life")
        seats[i]=fresh(old.life+1,i)
    end
    local function hit(n,a,b,damage,left,native)
        local old=seat(b)
        seat(a)
        assert(n==seq+1 and a%2~=b%2, "sequence or side")
        local function units(v) return math.floor(v*10+0.5) end
        assert(damage>0 and units(left)+units(damage)==units(old.left), "health mismatch")
        old.by[a]=units((old.by[a] or 0)+damage)/10
        old.left,seq=left,n
        -- Independent acceptance: native sums must agree at every seat.
        local matched=type(native)=="table"
        for i=0,7 do
            if not matched or native[i]~=(old.by[i] or 0) then matched=false break end
        end
        if left~=0 then return nil,matched end
        local by=matched and native or old.by
        local result={life=old.life,finisher=a,target=b,others={}}
        for i=0,7 do
            if (by[i] or 0)>0 and i~=a and i%2==a%2 then
                result.others[#result.others+1]={slot=i,damage=by[i],fraction=by[i]/total(b)}
            end
        end
        return result,matched
    end
    return {hit=hit,respawn=respawn}
end
