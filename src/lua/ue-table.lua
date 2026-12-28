-- A local match participant is the engine PlayerState, never a session/user ID.
-- Addresses are compared only to objects that the engine returned for this world.
return function(c,out)
    local function id(x) return x and x:IsValid() and x:GetAddress() or nil end
    local function same(x,y) return id(x)~=nil and id(x)==id(y) end
    local index,record={},{}
    local seq=0
    local function observe(m,phase,t,seats)
        assert(c.sys:IsStandalone(m) and same(c.gs:GetGameMode(m),m) and same(c.gs:GetGameInstance(m),c.gi))
        assert(m:GetWorld():GetFullName()==c.map.world and m.NumPlayers==1 and m.NumSpectators==0 and m.NumBots==c.engineBots)
        local pc=c.gs:GetPlayerController(m,0)
        assert(pc:IsLocalController() and not id(c.gs:GetPlayerController(m,1)))
        local gs=m.GameState
        assert(gs.PlayerArray:GetArrayNum()==8)
        local seen,linked,scored,total,starts={},0,0,0,{}
        local order,points={},{}
        gs.PlayerArray:ForEach(function(_,e)
            local state=e:get()
            local k=assert(id(state))
            local seat=assert(index[k])
            local p=assert(record[seat])
            assert(not seen[seat] and state.bIsABot==(seat~=0) and not state.bIsSpectator)
            local owner=state:GetOwner()
            assert(id(owner)==p.controller and same(owner.PlayerState,state) and same(owner,pc)==(seat==0))
            local pawn=owner.Pawn
            if id(pawn) and same(pawn.PlayerState,state) and same(pawn:GetController(),owner) then
                linked=linked+1
            end
            if seats then seats[seat]=state end
            local s=state.Score
            assert(type(s)=="number")
            if s~=0 then scored=scored+1 end
            order[#order+1]=seat
            starts[seat+1]=tostring(state.StartTime)
            points[seat+1]=tostring(s)
            total=total+s
            seen[seat]=true
        end)
        assert(#order==8)
        seq=seq+1
        out("UE_TABLE",seq,phase,t,m:GetMatchState():ToString(),gs.ElapsedTime,c.gs:GetTimeSeconds(m),
            table.concat(order,","),linked,scored,total,table.concat(starts,","),table.concat(points,","))
        local method=({preEnd="resultsPre",postEnd="resultsPost",results="resultsView"})[phase]
        if method then
            local probe=package.loadlib(c.dir.."wing.dll",method)
            local ok=probe and pcall(probe)
            out("RESULT_OBSERVED",seq,phase,t,tostring(ok))
        end
        return record
    end
    local function open(m,pc,ai)
        assert(not next(index))
        for i=0,7 do
            local a=i==0 and pc or ai[i]
            local k=assert(id(a.PlayerState))
            assert(not index[k])
            index[k]=i
            record[i]={controller=assert(id(a)),state=k}
        end
        observe(m,"prepared",0)
    end
    local function participant(i)
        local p=assert(record[i])
        local slot=assert(c.slots[i])
        assert(p.state==slot.state and p.controller==slot.controller and index[p.state]==i)
        return p
    end
    -- Refetch states from GameState on every change. No account, profile or session IDs.
    local last,round,world,sequence={},nil,nil,0
    local disabled,cleared=false,false
    local function showFailure(stage,t)
        disabled=true
        out("UE_SCORE_DISABLED",stage,t,sequence)
    end
    local function states(m,stage,t)
        assert(not c.departed and not cleared and round==c.round and world==id(m))
        assert(c.engineBots==7 and m:GetClass():GetFName():ToString()=="AceTeamDeathMatchGameMode_C")
        assert(c.gi:GetMissionID()==c.map.id and not id(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay))
        assert(m:GetMatchState():ToString()==stage)
        local seats={}
        observe(m,"scoreCheck",t,seats)
        for i=0,7 do
            local v=assert(seats[i])
            assert(id(v)==participant(i).state and v.Score==last[i])
        end
        return seats
    end
    local function beginScores(m)
        assert(not round and c.round and c.sys:IsStandalone(m))
        round,world=c.round,assert(id(m))
        for i=0,7 do last[i]=0 end
        states(m,"InProgress",3000)
        out("UE_SCORE_BEGIN",round)
    end
    local function commit(m,t,n,a,b)
        assert(sequence+1==n and n<=512 and t>=5000 and t<=c.zeroMs+12000)
        assert(a%2~=b%2 and not c.finishMs)
        local seats=states(m,"InProgress",t)
        local updates,totals={}, {[0]=0,[1]=0}
        for i=0,7 do
            local row=participant(i).stats
            local nextScore=row.hitPoints+row.killPoints+row.assistPoints
            assert(math.type(nextScore)=="integer" and nextScore>=last[i] and nextScore<=999999)
            assert(nextScore==c.tally.players[i])
            if nextScore~=last[i] then
                assert(i%2==a%2 and (i==a or row.assists>0))
                updates[#updates+1]={i,nextScore}
            end
            totals[i%2]=totals[i%2]+nextScore
        end
        assert(totals[0]==c.tally.teams[0] and totals[1]==c.tally.teams[1])
        for _,entry in ipairs(updates) do
            local i,score=entry[1],entry[2]
            local before=last[i]
            seats[i].Score=score
            assert(seats[i].Score==score)
            last[i]=score
            out("UE_SCORE_ADD",t,n,i,before,score)
        end
        sequence=n
        out("UE_SCORE_HIT",t,n,a,b,#updates,totals[0],totals[1])
    end
    local function apply(m,t,n,a,b)
        if not disabled and not pcall(commit,m,t,n,a,b) then showFailure("hit",t) end
    end
    local function totals(m)
        if disabled or cleared or not round or round~=c.round or world~=id(m) then return end
        local sums={[0]=0,[1]=0}
        local seen={}
        m.GameState.PlayerArray:ForEach(function(_,field)
            local seat=field:get()
            local i=assert(index[id(seat)])
            local v=assert(math.tointeger(seat.Score))
            assert(not seen[i] and v==last[i] and v>=0 and v<=999999)
            seen[i]=true
            sums[i%2]=sums[i%2]+v
        end)
        for i=0,7 do assert(seen[i]) end
        return sums[0],sums[1]
    end
    local function finish(m,decision)
        if disabled or cleared then return end
        local function check()
            local values={}
            local seats=states(m,"WaitingPostMatch",c.finishMs)
            for i=0,7 do
                values[i]=assert(math.tointeger(seats[i].Score))
                assert(values[i]==c.tally.players[i])
            end
            return values
        end
        local ok,values=pcall(check)
        if not ok then showFailure("end",c.finishMs) return end
        out(decision and "UE_SCORE_DECISION" or "UE_SCORE_END",round,sequence,table.concat(values,",",0,7))
        return values
    end
    local function reset(m,t)
        if not round or cleared then return end
        local function release()
            local seats=states(m,"WaitingPostMatch",t)
            for i=0,7 do
                if last[i]>0 then
                    seats[i].Score=0
                    assert(seats[i].Score==0)
                end
            end
            cleared=true
            observe(m,"scoreCleared",t)
            out("UE_SCORE_CLEAR",round,sequence,t)
        end
        if not pcall(release) then showFailure("release",t) end
    end
    local function ledger(m)
        observe(m,"start",3000)
        for i=0,7 do
            local p=participant(i)
            assert(not p.stats)
            p.stats={hit=0,kills=0,deaths=0,assists=0,assistPoints=0,hitPoints=0,killPoints=0}
        end
        if not pcall(beginScores,m) then showFailure("open",3000) end
        return setmetatable({},{
            __index=function(_,i) return assert(participant(i).stats) end,
            __newindex=function() error("cannot replace a participant") end
        })
    end
    return {open=open,observe=observe,ledger=ledger,apply=apply,totals=totals,finish=finish,reset=reset}
end
