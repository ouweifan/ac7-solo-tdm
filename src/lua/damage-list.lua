return function(c,out)
    local sync=assert(package.loadlib(c.dir.."wing.dll","syncHits"))
    local path=c.dir.."hits.tmp"
    local seen,misses={},0
    local function read(consumed)
        os.remove(path)
        local stale=io.open(path,"rb")
        if stale then stale:close();return end
        sync()
        local f=io.open(path,"rb")
        if not f then return end
        local s=f:read("*a")
        f:close()
        os.remove(path)
        if not s or s:sub(-1)~="\n" then return end
        local expected,offset=s:match("^LEDGER\t(%d+)\n()")
        expected=tonumber(expected)
        if not expected or expected<#seen or expected>512 then return end
        local nextSeen,pending={},{}
        for line in s:sub(offset):gmatch("([^\n]*)\n") do
            local row,extra=line:match("^(.-)\tS10(,.*)$")
            local shares
            if extra then
                shares={}
                local count=0
                for v in extra:gmatch(",(%d+)") do
                    shares[count]=tonumber(v)
                    count=count+1
                end
                if count~=8 or ","..table.concat(shares,",",0,7)~=extra then shares=nil
                else for i=0,7 do shares[i]=shares[i]/10 end end
            end
            local n,a,b,d,life,unit,cost,rank=(row or line):match("^DAMAGE\t(%d+)\t([0-7])\t([0-7])\t([0-9.]+)\t(%d+)\t(%d+)\t(%d+%.%d+)\t(%d+%.%d+)$")
            unit,cost,rank=tonumber(unit),tonumber(cost),tonumber(rank)
            if not unit or not cost or not rank or not ((unit==0 and cost==0 and rank==0) or
               (unit>0 and unit<=100000 and cost>0 and cost<=10 and rank>0 and rank<=10)) then return end
            n,a,b,d,life=tonumber(n),tonumber(a),tonumber(b),tonumber(d),tonumber(life)
            if n~=#nextSeen+1 or n>expected or not d or d<=0 or d>200 or a%2==b%2
                or (seen[n] and seen[n]~=line) then return end
            nextSeen[n]=line
            if n>consumed then pending[n]={a,b,d,life,unit,cost,rank,shares} end
        end
        if #nextSeen~=expected then return end
        seen=nextSeen
        return pending
    end
    return function(consumed,t)
        local pending=read(consumed)
        if not pending then
            misses=misses+1
            if misses==1 or misses%20==0 then out("LEDGER_DEFER",t,misses,consumed) end
        elseif misses>0 then
            out("LEDGER_RECOVER",t,misses,consumed,#seen)
            misses=0
        end
        return pending
    end
end
