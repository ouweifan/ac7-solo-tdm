-- All prices come from AC7's aircraft, weapon and parts tables.
-- R is balanced random, U is unrestricted random within the room budget.
return function(A,P,all,get)
    local missile={["4aam"]=true,["6aam"]=true,["8aam"]=true,hcaa=true,hpaa=true,
        hvaa=true,laam=true,qaam=true,saam=true,sasm=true}
    local dual={plsl=true,tls=true,eml=true,mstm=true,admm=true,uav=true,mgp=true}
    local function relevant(id,w)
        if id>=48 and id<=62 or id>=73 and id<=80 or id==137 then return false end
        if id>=81 and id<=92 and id%2==0 then return missile[w] or w=="mstm" or w=="admm" end
        local j=id>=118 and id<=136 and id-20 or id
        if j>=106 and j<=110 then return missile[w] or w=="mstm" or w=="admm" end
        if j>=111 and j<=113 then return w=="tls" or w=="plsl" end
        if j>=114 and j<=116 then return w=="eml" end
        return true
    end
    local function cost(a) return a.cost+a.partCost end
    local function total(rows)
        local a,b=0,0
        for i=0,7 do
            if rows[i] then
                if i%2==0 then a=a+cost(rows[i]) else b=b+cost(rows[i]) end
            end
        end
        return a,b
    end
    local slots={0,2,4,6,1,3,5,7}
    local function plan(lines,seed,lead,cap,emit)
        assert(#lines==8)
        cap=cap or 10000
        assert(cap==2000 or cap==2250 or cap==2500 or cap==10000,"unknown room cost")
        local rng=seed%2147483646+1
        local function random(n)
            rng=(rng*48271)%2147483647
            return rng%n+1
        end
        local result,free,seen={},{},{}
        local function explicit(entry)
            local id,k,items=entry:match("^(%d%d%d) ([012]) ([%d,%-]+)$")
            assert(id,"malformed seat")
            local parts={}
            if items~="-" then
                for part in items:gmatch("%d+") do parts[#parts+1]=tonumber(part) end
                assert(table.concat(parts,",")==items,"malformed part")
            end
            return get(tonumber(id),tonumber(k),parts)
        end
        local function place(i,v)
            if result[i] then seen[result[i].id]=seen[result[i].id]-1 end
            result[i]=v
            seen[v.id]=(seen[v.id] or 0)+1
        end
        place(0,lead or explicit(lines[1]))
        local target=math.min(cost(result[0]),cap)
        local air,any={},{}
        for _,n in ipairs(all) do
            local v=A[n]
            if v.cost<=cap then
                any[#any+1]=v
                if missile[v.weapon] or dual[v.weapon] then air[#air+1]=v end
            end
        end
        local function build(v,balanced,goal)
            local used,groups,bag,ids={0,0,0},{},{},{}
            for id=1,140 do
                if P[id] and (not balanced or relevant(id,v.weapon)) then bag[#bag+1]=id end
            end
            local price=v.cost
            for n=#bag,1,-1 do
                local k=random(n)
                local id=bag[k]
                bag[k]=bag[n]
                local p=P[id]
                local cat=p.category
                if not groups[p.group] and used[cat]+p.slots<=v.limits[cat] and price+p.cost<=cap
                   and (not balanced or price+p.cost<=goal) then
                    groups[p.group]=true
                    used[cat]=used[cat]+p.slots
                    price=price+p.cost
                    ids[#ids+1]=id
                    if #ids==8 then break end
                end
            end
            return get(v.id,v.slot,ids)
        end
        for j=2,8 do
            local i,e=slots[j],lines[j]
            if e=="R" then free[#free+1]=i
            elseif e=="U" then place(i,build(any[random(#any)],false,cap))
            elseif e=="M" then place(i,get(result[0].id,result[0].slot,result[0].parts))
            else
                local fixed=explicit(e)
                if cost(fixed)>cap then return nil,"BOT "..i.." COST "..cost(fixed).." > "..cap end
                place(i,fixed)
            end
        end
        if #free>0 then
            -- Randomized candidates with a legal, role-appropriate parts list.
            local options={}
            for _,v in ipairs(air) do
                options[#options+1]=build(v,true,math.min(cap,math.max(v.cost+110,target+random(361)-181)))
                options[#options+1]=build(v,true,cap)
                options[#options+1]=get(v.id,v.slot,{})
            end
            for j=#free,2,-1 do local k=random(j) free[k],free[j]=free[j],free[k] end
            for _,i in ipairs(free) do
                local best,low
                for _,v in ipairs(options) do
                    local penalty=math.abs(cost(v)-target)+(seen[v.id] or 0)*185+
                        (missile[v.weapon] and 0 or 55)+(8-#v.parts)*12+random(300)
                    if not low or penalty<low then low,best=penalty,v end
                end
                place(i,best)
            end
            -- Only R seats can move. Respect pinned/clone/free-roll loadouts
            -- even if the caller makes the 5% objective infeasible.
            for _=1,#free*2 do
                local a,b=total(result)
                if math.abs(a-b)*20<=math.min(a,b) then break end
                local choice,who,low
                for _,i in ipairs(free) do
                    local sign=(i%2==0) and 1 or -1
                    for _,v in ipairs(options) do
                        local delta=math.abs(a-b+sign*(cost(v)-cost(result[i])))
                        if delta<math.abs(a-b) then
                            local penalty=delta*100+math.abs(cost(v)-target)+(seen[v.id] or 0)*80+(8-#v.parts)*15+random(90)
                            if not low or penalty<low then low,choice,who=penalty,v,i end
                        end
                    end
                end
                if not choice then break end
                place(who,choice)
            end
        end
        local a,b=total(result)
        if emit then
            for j,i in ipairs(slots) do
                local v=result[i]
                emit("BOT_COST",i,v.id,v.weapon,v.cost,v.partCost,cost(v),j==1 and "player" or lines[j]:sub(1,1),table.concat(v.parts,","))
            end
            emit("TEAM_COST",cap,a,b,math.abs(a-b)*20<=math.min(a,b) and "balanced" or "pinned")
        end
        return result,a,b
    end
    return plan
end
