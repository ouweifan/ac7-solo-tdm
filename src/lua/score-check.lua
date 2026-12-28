return function(c,t)
    if t<8000 or t>=c.zeroMs or t%500~=0 or c.stopSeconds or c.finishMs or not c.tally then return false end
    local tally=c.tally
    local a,b=tally.teams[0],tally.teams[1]
    if c.pointLimit~=250000 or (a<c.pointLimit and b<c.pointLimit) or a>999999 or b>999999 then return false end
    local sums={[0]=0,[1]=0}
    for i=0,7 do
        local p=tally.players[i]
        if math.type(p)~="integer" or p<0 then return false end
        sums[i%2]=sums[i%2]+p
    end
    return sums[0]==a and sums[1]==b
end
