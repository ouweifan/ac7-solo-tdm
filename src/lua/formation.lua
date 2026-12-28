-- The radar reports contacts, not the entire roster. No forced target on spawn.
return function(side,seen)
    local counts={[0]=0,[1]=0}
    for i=0,7 do assert(side[i]==i%2,"bad map team") end
    for i,value in pairs(seen) do
        assert(math.type(i)=="integer" and i>=1 and i<=7 and value==side[i],"unexpected radar relation")
        counts[value]=counts[value]+1
    end
    return counts[0],counts[1]
end
