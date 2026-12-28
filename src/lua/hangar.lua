-- Hangar file is local to the running build. It contains no identity fields.
return function(dir)
    local A,P,all={},{},{}
    for line in io.lines(dir.."catalog.tsv") do
        local b={}
        for word in line:gmatch("[^\t]+") do b[#b+1]=word end
        if b[1]=="A" then
            local id,slot,tag=tonumber(b[2]),tonumber(b[3]),b[4]
            assert(id>=100 and id<=147 and id~=144 and slot>=0 and slot<=2 and tag:match("^[a-z0-9]+$"))
            local idx=id*10+slot
            assert(not A[idx])
            all[#all+1]=idx
            A[idx]={id=id,slot=slot,tag=tag,row="Row_"..id,class="AcePlayerPawn_"..tag.."_C",weapon=b[5],
                main=tonumber(b[6]),ammo=tonumber(b[7]),cost=tonumber(b[8])+tonumber(b[9]),
                limits={tonumber(b[10]),tonumber(b[11]),tonumber(b[12])}}
        elseif b[1]=="P" then
            P[tonumber(b[2])]={group=tonumber(b[3]),category=tonumber(b[4])+1,slots=tonumber(b[5]),cost=tonumber(b[6])}
        end
    end
    assert(#all==141)
    local function get(id,slot,parts)
        local o=assert(A[id*10+slot],"invalid aircraft or weapon")
        local a={parts={},partCost=0}
        for k,v in pairs(o) do a[k]=v end
        local groups,used={},{0,0,0}
        for _,i in ipairs(parts) do
            local v=assert(P[i],"unavailable part")
            local k=v.category
            assert(not groups[v.group] and #a.parts<8,"conflicting parts")
            groups[v.group]=true
            used[k]=used[k]+v.slots
            assert(used[k]<=o.limits[k],"slot limit")
            a.parts[#a.parts+1]=i
            a.partCost=a.partCost+v.cost
        end
        return a
    end
    local plan=dofile(dir.."balance.lua")(A,P,all,get)
    local function lineup(seed,emit,lead,cap)
        local lines={}
        for line in io.lines(dir.."roster.ini") do
            assert(#line<=100 and #lines<8)
            lines[#lines+1]=line
        end
        return plan(lines,seed,lead,cap,emit)
    end
    return {get=get,lineup=lineup,all=all,plan=plan}
end
