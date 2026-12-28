-- Rank only validated level actors returned by UE. Never construct an actor from an address.
return function(c,out,m,r)
    local order=assert(package.loadlib(c.dir.."wing.dll","startOrder"))
    local input,answer=c.dir.."starts.tmp",c.dir.."order.tmp"
    local check=dofile(c.dir.."check-pick.lua")
    local function read(pool,refs)
        assert(#pool>0 and #pool<=2048)
        local lines={tostring(#pool)}
        for _,v in ipairs(pool) do lines[#lines+1]=string.format("%x",v:get():GetAddress()) end
        lines[#lines+1]=tostring(#refs)
        for _,v in ipairs(refs) do lines[#lines+1]=string.format("%.9g %.9g %.9g",v[1],v[2],v[3]) end
        local f=assert(io.open(input,"wb"))
        local ok=f:write(table.concat(lines,"\n"),"\n")
        local closed=f:close()
        assert(ok and closed)
        order()
        f=assert(io.open(answer,"rb"))
        local s=f:read("*a")
        f:close()
        local raw=s:match("\nPICK ([^\n]+)\n$")
        s=s:match("^(.-)\nPICK ") or s
        local data={}
        for v in s:gmatch("%d+") do data[#data+1]=tonumber(v) end
        local n,distance=data[1],data[2]
        assert(n and n<=#pool and #data==n+2 and distance==m.MinimumRespawnDistanceInMeter*10)
        if n==0 then return pool,distance,"empty" end
        local used,sorted={},{}
        for i=3,#data do
            local idx=data[i]
            assert(not used[idx] and pool[idx] and r.valid(pool[idx]:get()))
            used[idx]=true
            sorted[#sorted+1]=pool[idx]
        end
        return sorted,distance,"native",raw
    end
    return function(seat,refs)
        local all,pool={},{}
        assert(c.sys:IsStandalone(m) and m:GetWorld():GetFullName()==c.map.world)
        c.gs:GetAllActorsOfClass(m,StaticFindObject("/Script/Nimbus.MultiPlayerStart"),all)
        for _,v in ipairs(all) do
            local o=v:get()
            if r.valid(o) and o.IsRespawn and not o.IsTeam and
                o:GetFullName():find(c.map.respawnLevel,1,true) and
                r.same(c.gs:GetGameMode(o),m) and r.same(c.gs:GetGameInstance(o),c.gi) and c.sys:IsStandalone(o) then
                pool[#pool+1]=v
            end
        end
        os.remove(answer)
        local ok,sorted,minimum,source,raw=pcall(read,pool,refs)
        os.remove(input)
        os.remove(answer)
        if not ok then sorted,minimum,source=pool,math.max(60000,m.MinimumRespawnDistanceInMeter*12),"unavailable" end
        out("START_POOL",seat,#all,#pool,#sorted,minimum,source)
        if ok and source=="native" then
            out("PICK_RESPONSE",seat,raw or "-")
            local good,pick=pcall(check,out,seat,sorted,refs,minimum,r.spawnFloor,raw)
            if not good then out("PICK_SKIP",seat,"parse")
            elseif pick then return sorted,minimum,pick end
        end
        return sorted,minimum
    end
end
