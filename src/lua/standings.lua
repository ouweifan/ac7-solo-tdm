-- Rank by actual local points. No online tie data is available.
return function(c,out,scores)
    local output=c.dir.."sorted.tmp"
    local totals=scores or c.tally.players
    local function rank()
        local sort=assert(package.loadlib(c.dir.."wing.dll","rankLocal"))
        local list={}
        for i=0,7 do
            local score=totals[i]
            local r=c.ledger[i]
            assert(math.type(score)=="integer" and score==r.hitPoints+r.killPoints+r.assistPoints)
            list[#list+1]=tostring(score)
        end
        os.remove(output)
        local old=io.open(output,"rb")
        if old then old:close();error("stale output") end
        assert(scores,"PlayerArray required")
        sort()
        local f=assert(io.open(output,"rb"))
        local data=f:read("*a")
        f:close()
        assert(data and data:sub(-1)=="\n")
        local sequence,alpha,bravo,event,scores=data:match("^RESULT (%d+) (%d+) (%d+) (%d+)\n(.*)$")
        event=tonumber(event)
        assert(tonumber(sequence)==c.round and tonumber(alpha)==c.tally.teams[0] and tonumber(bravo)==c.tally.teams[1])
        assert(event==11 or event==12 or event==13)
        local seats
        seats,scores=scores:match("^SEATS ([%d ]+)\n(.+)$")
        assert(seats==table.concat(list," ") and scores,"board mismatch")
        local all
        data,all=scores:match("^(.-\n)ALL\n(.+)$")
        assert(data and all)
        local rows,prev,j={},nil,0
        for token in data:gmatch("([^\n]*)\n") do
            j=j+1
            local v=tonumber(token:match("^%d+$") or "")
            assert(j<=8 and v and (j==1 or j==5 or prev>=v))
            local side=(j-1)//4
            local seat
            -- Within a tie keep local seat order. No ID or online tie field is guessed.
            for i=side,7,2 do if not rows[i] and totals[i]==v then seat=i;break end end
            rows[assert(seat)]=j
            prev=v
        end
        assert(j==8)
        -- Competition ranks: equal scores share a place. No network tie keys.
        local merged,places,counts={},{},{}
        for token in all:gmatch("([^\n]*)\n") do
            local value=tonumber(token:match("^%d+$") or "")
            assert(value and #merged<8 and (#merged==0 or merged[#merged]>=value))
            merged[#merged+1]=value
            places[value]=places[value] or #merged
            counts[value]=(counts[value] or 0)+1
        end
        assert(#merged==8)
        local labels,remaining={},{}
        for i=0,7 do
            local value=totals[i]
            local n=assert(counts[value])
            remaining[value]=(remaining[value] or n)-1
            assert(remaining[value]>=0)
            labels[i]=(n>1 and "=" or "#")..places[value]
        end
        return rows,event,labels
    end
    local ok,rows,event,labels=pcall(rank)
    os.remove(output)
    if not ok then
        rows={}
        for i=0,7 do rows[i]=i%2*4+1+i//2 end
    end
    out("RESULT_ORDER",ok and "native" or "seat",rows[0])
    return rows,ok and event or nil,ok and labels or nil
end
