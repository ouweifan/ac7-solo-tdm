-- Accept confirmed hits only after observing their health change on this pawn.
return function(c,out,m,r,show)
    assert(not c.tally and r.safe(0) and m.GameState.PlayerArray:GetArrayNum()==8)
    local hp,initial={},{}
    for i=0,7 do
        local p=r.planes[i]
        local spec=c.lineup and c.lineup[i] or c.plane
        assert(r.safe(i) and p:GetClass():GetFName():ToString()==spec.class)
        hp[i],initial[i]=p:GetMaxHealth(),p:GetHealth()
        out("HEALTH_MODEL",i,hp[i],initial[i])
        assert(initial[i]==hp[i] and hp[i]>=50 and hp[i]<=200 and hp[i]%1==0,"unsupported hull")
    end
    local plane=assert(c.gi.GameInformation.PlaneDataTable:FindRow(c.plane.row))
    local function step(tableObj,key,input,value)
        local best,threshold
        for _,k in ipairs(tableObj:GetRowNames()) do
            local row=assert(tableObj:FindRow(k))
            if row[key]<=input and (threshold==nil or row[key]>threshold) then
                best,threshold=row[value],row[key]
            end
        end
        return assert(best)
    end
    local subtotal=c.stockPrice or plane.AircraftCost
    local bare=step(m.ScoreBasePointDataTable,"MinimumAircraftCost",plane.AircraftCost,"BasePoint")
    local unit=step(m.ScoreBasePointDataTable,"MinimumAircraftCost",subtotal,"BasePoint")
    local tiers={}
    if c.seatPrice then
        for i=0,7 do
            local tier=step(m.ScoreBasePointDataTable,"MinimumAircraftCost",c.seatPrice[i],"BasePoint")
            tiers[i]=tier
            out("SEAT_TIER",i,c.seatPrice[i],tier)
        end
    end
    for _,k in ipairs(m.ScoreBasePointDataTable:GetRowNames()) do
        local row=assert(m.ScoreBasePointDataTable:FindRow(k))
        out("PRICE_TIER",row.MinimumAircraftCost,row.BasePoint)
    end
    out("PRICE_TIER_USED",plane.AircraftCost,bare,subtotal,unit,c.priceSource or "airframe")
    local cost=step(m.AircraftCostModifierDataTable,"MinimumAircraftCostDifference",0,"CostDifferenceModifier")
    local calc=m.ScoreCalculator
    out("MODEL_INPUT",subtotal,unit,cost,"per-hit")
    local players,teams,victims={},{[0]=0,[1]=0},{}
    for i=0,7 do players[i]=0 end
    c.tally={players=players,teams=teams}
    local damage=dofile(c.dir.."contributions.lua")(hp)
    local lines=c.ueTable.ledger(m)
    c.ledger=lines
    local snapshot=dofile(c.dir..'damage-list.lua')(c,out)
    local consumed,lives=0,{}
    return function(t,finalLoss)
        if not r.safe(0) and not (finalLoss and c.confirmLoss and c.confirmLoss()) then return end
        if not r.same(calc,m.ScoreCalculator) or t<5000 or t>c.zeroMs+12000 then return end
        for i,death in pairs(c.deaths) do
            if death.new and not death.reset then
                assert(death.credit and r.safe(i) and initial[i]==0 and r.planes[i]:GetHealth()==hp[i])
                initial[i],victims[i],death.reset=hp[i],0,true
                damage.respawn(i,hp[i])
                lives[i]=(lives[i] or 0)+1
                c.ueTable.observe(m,"life",t)
                if c.readLoadout then c.readLoadout(i,t) end
                out("NEW_LIFE",t,i,hp[i])
            end
        end
        local pending=snapshot(consumed,t)
        if not pending then return end
        while pending[consumed+1] do
            local a,b,amount,life,nativeUnit,nativeCost,nativeRank,shares=table.unpack(pending[consumed+1])
            if life~=(lives[b] or 0) then return end
            local target=r.planes[b]
            if not (r.valid(target) and r.slot(target)==b and r.slot(r.planes[a])==a) then return end
            assert(a%2~=b%2 and (victims[b] or 0)<math.ceil(hp[b]))
            local outstanding=0
            for _,v in pairs(pending) do
                if v[2]==b then outstanding=outstanding+v[3] end
            end
            local measured=target:GetHealth()
            local due=math.max(0,initial[b]-outstanding)
            if math.floor(measured*10+0.5)~=math.floor(due*10+0.5) then break end
            assert(amount>0 and amount<=200 and initial[b]>0)
            local reported=amount
            amount=math.min(initial[b],reported)
            local now=math.floor((initial[b]-amount)*10+0.5)/10
            local unit=tiers[b] or unit
            local cost=cost
            if c.seatPrice and c.seatPrice[a]~=c.seatPrice[b] then
                local diff=c.seatPrice[a]-c.seatPrice[b]
                cost=step(m.AircraftCostModifierDataTable,"MinimumAircraftCostDifference",diff,"CostDifferenceModifier")
            end
            -- Retain the verified local equipment tier when the session lookup has no roster entry.
            local queried=nativeUnit>0 and (not c.seatPrice or math.abs(nativeCost-cost)<0.000001)
            out("PAIR_COST",consumed+1,a,b,c.seatPrice and c.seatPrice[a] or -1,c.seatPrice and c.seatPrice[b] or -1,
                nativeCost,cost,queried and "matched" or "review")
            local price,rank=queried and nativeCost or cost,queried and nativeRank or 1.0
            local useBase=queried and (not c.seatPrice or nativeUnit==unit)
            local hitUnit=useBase and nativeUnit or unit
            out("BASE_SOURCE",consumed+1,nativeUnit,unit,hitUnit,useBase and "matched" or "table")
            local shot=calc:CalculateShootScore(amount/hp[b],hitUnit,price,rank)
            local kill=0
            if now==0 then
                if target:IsAlive() or not c.deaths[b] or c.deaths[b].reset then return end
                kill=calc:CalculateKillScore(hitUnit,price,rank)
                out("CONFIRMED_KILL",t,a,b,shot,kill)
                c.deaths[b].credit=true
            end
            out("SCORE_INPUT",consumed+1,a,b,nativeUnit,unit,price,rank,queried and "game" or "fallback",shot,kill)
            out("APPLIED",consumed+1,b,initial[b],reported,amount,now,measured)
            local shared,matched=damage.hit(consumed+1,a,b,amount,now,shares)
            out("CREDIT_SOURCE",consumed+1,b,life,matched and "airframe" or "local")
            if shared then
                assert(now==0 and shared.target==b and shared.finisher==a)
                for _,part in ipairs(shared.others) do
                    local i=part.slot
                    assert(i~=a and i%2==a%2 and part.fraction>0 and part.fraction<1)
                    local bonus=calc:CalculateAssistScore(part.fraction,hitUnit)
                    assert(math.type(bonus)=="integer" and bonus>=0 and bonus<=unit)
                    out("LOCAL_CONTRIBUTION",t,consumed+1,a,b,shared.life,i,part.damage,hp[b],unit,bonus)
                    if bonus>0 then
                        local s=lines[i]
                        s.assists=s.assists+1
                        s.assistPoints=s.assistPoints+bonus
                        players[i]=players[i]+bonus
                        teams[i%2]=teams[i%2]+bonus
                    end
                end
            end
            local score=shot+kill
            assert(math.type(score)=="integer" and score>=0)
            local row=lines[a]
            row.hit=row.hit+1
            row.hitPoints=row.hitPoints+shot
            if now==0 then
                row.kills=row.kills+1
                row.killPoints=row.killPoints+kill
                lines[b].deaths=lines[b].deaths+1
            end
            players[a]=players[a]+score
            teams[a%2]=teams[a%2]+score
            victims[b]=(victims[b] or 0)+1
            initial[b]=now
            consumed=consumed+1
            pending[consumed]=nil
            c.ueTable.apply(m,t,consumed,a,b)
            c.ueTable.observe(m,"hit",t)
            out("OFFLINE_HIT",t,consumed,a,b,amount,hp[b],now,score)
            out("OFFLINE_TOTAL",t,teams[0],teams[1])
        end
        if not finalLoss then show(t) end
    end
end
