return function(c,out,m,pc)
    local r=dofile(c.dir.."rig.lua")(c,out,m,pc)
    local ok=pcall(function()
        if not c.sys:IsStandalone(m) then return end
        local dt=m.MaximumMedalDataTable
        if not dt or not dt:IsValid() then out("MEDAL_TABLE","none") return end
        if dt:GetClass():GetFName():ToString()~="DataTable" then return end
        local keys=dt:GetRowNames()
        out("MEDAL_TABLE",dt:GetFName():ToString(),#keys)
        if dt:GetFName():ToString()=="MultiplayerMedalCountDataTable" and #keys==4 then
            for _,k in ipairs(keys) do
                local row=dt:FindRow(k)
                if row then out("MEDAL_LIMIT",row.PlayerCount,row.MaximumMedal) end
            end
        end
        local ty=dt.RowStruct
        if ty and ty:IsValid() then
            ty:ForEachProperty(function(p) out("MEDAL_FIELD",ty:GetFName():ToString(),p:GetFName():ToString(),p:GetOffset_Internal()) end)
        end
    end)
    out("MEDAL_INSPECT",tostring(ok))
    local rules=pcall(function()
        if not c.sys:IsStandalone(m) then return end
        local info=c.gi.GameInformation
        for _,config in ipairs({{"MultiplayerMedalTable","MultiplayerMedalDataTable",45},
                                {"MultiplayerPerformanceEvaluationDataTable","MultiplayerPerformanceEvaluationDataTable",42}}) do
            local dt=info[config[1]]
            assert(dt and dt:IsValid() and dt:GetClass():GetFName():ToString()=="DataTable")
            assert(dt.RowStruct:GetFName():ToString()==config[2])
            local keys=dt:GetRowNames()
            assert(#keys==config[3])
            for _,k in ipairs(keys) do
                local row=dt:FindRow(k)
                assert(row and type(row.MedalTitle)=="number")
                if config[3]==45 then
                    assert(type(row.LinkedAttribute)=="number" and type(row.GameMode)=="number")
                    out("RULE_ROW",row.MedalTitle,row.LinkedAttribute,row.GameMode,row.ValueLimit,
                        tostring(row.bIsRelative),tostring(row.bIsLargerBetter),tostring(row.bBreakZero))
                else
                    out("DISPLAY_ROW",row.MedalTitle)
                end
            end
        end
    end)
    out("RULE_SCHEMA",tostring(rules))
    local schema=pcall(function()
        if not c.sys:IsStandalone(m) then return end
        for _,kind in ipairs({"MultiPlayerGameMode","TeamDeathMatchGameMode"}) do
            local cl=StaticFindObject("/Script/Nimbus."..kind)
            if cl and cl:IsValid() then
                cl:ForEachProperty(function(p)
                    local off=p:GetOffset_Internal()
                    if (off>=0xad0 and off<=0xb60) or off==0xe40 or off==0xe48 or off==0x1700 then
                        out("COUNT_FIELD",kind,p:GetFName():ToString(),off)
                    end
                end)
            end
        end
    end)
    out("COUNT_SCHEMA",tostring(schema))
    r.starts=dofile(c.dir.."native-starts.lua")(c,out,m,r)
    dofile(c.dir.."wing-pilot.lua")(c,out,m,pc,r)
    local parts,hideDetails=dofile(c.dir.."wait-detail.lua")(c,out,m,pc,r)
    local observe=dofile(c.dir.."long-view.lua")(c,out,m,pc,r)
    local watch=dofile(c.dir.."stats-watch.lua")(c,out,m,pc,r)
    local formation=dofile(c.dir.."formation.lua")
    local plans={}
    local update,clean=dofile(c.dir.."flight-fire.lua")(c,out,m,pc,r,plans)
    local show,clear=dofile(c.dir.."wait-hud.lua")(c,out,m,pc,r)
    local cease,undo=dofile(c.dir.."flight-stop.lua")(c,out,m,pc,r)
    local level=dofile(c.dir.."current-chase.lua")(c,out,m,r,plans)
    local en=StaticFindObject("/Script/Nimbus.ENimbusEvent")
    local eventId,win,loss,draw
    local postMatch=false
    local plan=dofile(c.dir.."result-pace.lua")()
    en:ForEachName(function(k,v)
        if k:ToString()=="ENimbusEvent::MULTI_TIME_UP" then eventId=v end
        if k:ToString()=="ENimbusEvent::MULTI_YOU_WIN" then win=v end
        if k:ToString()=="ENimbusEvent::MULTI_YOU_LOSE" then loss=v end
        if k:ToString()=="ENimbusEvent::MULTI_DRAW" then draw=v end
    end)
    assert(eventId==14 and win==11 and loss==12 and draw==13)
    out("DISPLAY_EVENT",eventId)
    local count
    local compare=assert(package.loadlib(c.dir.."wing.dll","compare"))
    local refreshMeter,stopMeter,finishMeter=dofile(c.dir.."live-meter.lua")(c,out,m,pc,r)
    local titles={}
    local titleRead,reason=pcall(function()
        if not c.sys:IsStandalone(m) then return end
        local tableObj=c.gi.GameInformation.NicknameDataTable
        if not r.valid(tableObj) then return end
        local seen={}
        for _,key in ipairs(tableObj:GetRowNames()) do
            local row=tableObj:FindRow(key)
            local id=row and tonumber(row.NicknameID)
            if #titles<7 and id and math.tointeger(id) and id>0 and id<65535 and not seen[id] then
                titles[#titles+1]=math.tointeger(id)
                seen[id]=true
                if #titles==7 then break end
            end
        end
    end)
    out("TITLE_IDS",#titles,titleRead and "ok" or tostring(reason):sub(1,120))
    local function transmit(addr,t)
        local seen,kinds,admmClass=0,{},0
        addr[36]=0
        if t>=3000 and t<c.zeroMs and m:IsMatchInProgress() then
            for _,q in ipairs(c.flying or {}) do
                local w=q.w
                if seen<64 and math.abs(t-q.ms)<750 and r.valid(w) and not w.bCollided and
                    not w.bHidden and w:IsActorTickEnabled() and w:GetActorEnableCollision() and
                    q.family and c.flightKind(c.lineup and c.lineup[q.i] or c.plane,q.i,q.j,w:GetClass():GetFName():ToString(),w.Damage,w.LifeTime)==q.family and
                    r.safe(q.i) and r.safe(q.j) and
                    r.same(w:GetOwner(),r.planes[q.i]) and r.same(w.TargetToHome,r.planes[q.j]) then
                    seen=seen+1
                    if q.i==0 and c.plane.id==140 and q.family==80 and w.LifeTime==11 then
                        local cls=w:GetClass()
                        assert(cls:GetFName():ToString()=="plwp_admm_x0_C")
                        assert(admmClass==0 or admmClass==cls:GetAddress())
                        admmClass=cls:GetAddress()
                    end
                    kinds[seen]=q.family
                    addr[#addr+1]=w:GetAddress()
                    addr[#addr+1]=q.i
                    addr[#addr+1]=q.j
                end
            end
        end
        if addr[2]==1179000 and seen==0 then return end
        addr[36]=seen
        local radar=c.radar
        addr[#addr+1]=t>=4000 and t<=12000 and r.valid(radar) and radar:IsVisible() and
            r.same(radar:GetOwningPlayer(),pc) and r.safe(0) and radar:GetAddress() or 0
        local slot=c.plane.slot
        assert(slot>=0 and slot<=2)
        if t==100 then
            assert(r.planes[0].PlaneSWP==slot and c.gi:GetSelectedPlaneSWP()==slot)
        end
        addr[#addr+1]=slot
        for i=1,seen do addr[#addr+1]=kinds[i] end
        local stage=0
        if t>=3000 and addr[2]~=1179000 and c.ruleDataVerified and c.sys:IsStandalone(m) and
           c.gi:GetMissionID()==c.map.id and m.GameState.PlayerArray:GetArrayNum()==8 then
            local ok,a,b=pcall(c.ueTable.totals,m)
            if t==3000 and addr[31]==0 and not a and m:IsMatchInProgress() then
                -- Timer may be armed immediately before the ledger is opened.
                local count=0
                m.GameState.PlayerArray:ForEach(function(_,v) if v:get().Score==0 then count=count+1 end end)
                if count==8 then ok,a,b=true,0,0 end
            end
            if ok and a and b and (addr[31]==0 or (a==addr[32] and b==addr[33])) then
                stage=c.map.stage
                addr[32],addr[33]=a,b
                out("PRACTICE_INPUT",t,a,b,stage,addr[31])
            end
        end
        addr[#addr+1]=stage
        addr[#addr+1]=admmClass
        for i=0,7 do
            local p=r.planes[i]
            local w=r.valid(p) and p.PlayerWeaponActivator
            local cl=r.valid(w) and w.MachineGunClass
            -- A-10A and jets with a built-in laser use different class names.
            -- The native reader checks this against this aircraft's activator.
            local matched=r.valid(cl) and r.same(w:GetOwner(),p)
            if t==100 and matched then out("PRIMARY_CLASS",i,cl:GetFName():ToString()) end
            addr[#addr+1]=matched and cl:GetAddress() or 0
        end
        for i=0,7 do
            local parts=c.lineup[i].parts
            for j=1,8 do addr[#addr+1]=parts[j] or 0 end
        end
        for i=1,7 do addr[#addr+1]=titles[i] or 0 end
        local len=#addr+1
        addr[len]=0
        if t>=3000 and t<c.zeroMs and r.safe(0) and r.same(pc.Pawn,r.planes[0]) then
            for _,item in ipairs(c.mapFlights or {}) do
                local w,i=item.w,item.i
                if addr[len]<24 and math.abs(t-item.ms)<400 and r.valid(w) and r.safe(i) and
                    r.same(w:GetOwner(),r.planes[i]) and not w.bHidden and not w.bCollided and
                    w:IsActorTickEnabled() and w:GetActorEnableCollision() and
                    (i==0 or (i%2==1 and r.same(w.TargetToHome,pc.Pawn))) then
                    addr[len]=addr[len]+1
                    addr[#addr+1]=w:GetAddress()
                    addr[#addr+1]=i
                end
            end
        end
        local file=c.dir.."planes.tmp"
        local f=assert(io.open(file,"w"))
        for _,v in ipairs(addr) do f:write(string.format("%x\n",v)) end
        f:close()
        local ok,msg=pcall(compare)
        if ok and t>=5000 and t<=c.zeroMs+16500 and t%500==0 and stage~=0 and not c.finishMs then
            local response=io.open(file,"rb")
            if response then
                local line=response:read("*l") or ""
                response:close()
                local idx,stamp,a,b,side,goal=line:match("^METER (%d+) (%d+) (%d+) (%d+) (%d+) (%d+)$")
                if tonumber(idx)==c.round and tonumber(stamp)==t and tonumber(a)==addr[32] and tonumber(b)==addr[33] then
                    out("METER_SAMPLE",idx,t,a,b,side,goal)
                    refreshMeter(t,tonumber(a),tonumber(b),tonumber(side),tonumber(goal))
                end
            end
        end
        assert(os.remove(file))
        assert(ok,msg)
    end
    -- During the player's respawn the usual HUD snapshots stop. Keep recording
    -- AI-to-AI flights while the same local controller still owns its old pawn.
    c.observeDuringLoss=function(ms)
        local loss=c.deaths and c.deaths[0]
        if not loss or loss.new or not r.valid(m) or not c.sys:IsStandalone(m) or
            not r.valid(pc) or not pc:IsLocalController() or not r.same(pc.Pawn,r.planes[0]) or
            not r.same(pc.Pawn,m.LocalPlayerPlane) or pc.Pawn:IsAlive() or
            m:GetWorld():GetFullName()~=c.map.world or m.GameState.PlayerArray:GetArrayNum()~=8 or
            not m:IsMatchInProgress() or ms>=c.zeroMs then return end
        local addr={m:GetAddress(),1179000,pc.Pawn:GetAddress()}
        for k=4,35 do addr[k]=0 end
        transmit(addr,ms)
    end
    local radio=dofile(c.dir.."radio-read.lua")(c,m,r,out)
    local function snapshot(t)
        if t==3000 or (t%5000==0 and t>3000 and t<c.zeroMs) or t==c.zeroMs or t==c.bannerMs then
            local ok,why=pcall(radio,t)
            if not ok then out("RADIO_MISSING",t,tostring(why)) end
        end
        local addr={m:GetAddress(),t}
        for i=0,7 do
            local p,x=r.planes[i],r.selectors[i]
            addr[#addr+1]=p:GetAddress()
            addr[#addr+1]=x:GetAddress()
            addr[#addr+1]=p.PlayerWeaponActivator:GetAddress()
            local locks={}
            x.LockonSeekers:ForEach(function(n,v)
                local s=v:get()
                if r.valid(s) and r.valid(s.LockonTarget) then
                    locks[#locks+1]=n.."="..r.slot(s.LockonTarget)
                end
            end)
            local ok,v=pcall(function() return p:IsLocallyControlled() end)
            out("GUIDANCE",t,i,ok and tostring(v) or "-",tostring(p.bIsIGCMode),p:GetHealth(),
                tostring(p:IsWeaponSystemDisabled()),tostring(r.valid(x.HUD)),#locks,#locks>0 and table.concat(locks,",") or "-")
            if t==600 and i<=1 then
                local cl=p:GetClass()
                for z=1,18 do
                    if not r.valid(cl) then break end
                    out("BASE",i,z,cl:GetFName():ToString())
                    cl=cl:GetSuperStruct()
                end
            end
        end
        local h=pc.Pawn:GetNimbusHUD()
        addr[#addr+1]=r.valid(h) and h:GetAddress() or 0
        addr[#addr+1]=r.valid(h) and r.valid(h.HudWidget) and h.HudWidget:GetAddress() or 0
        addr[#addr+1]=eventId
        addr[#addr+1]=r.valid(m.GameSession) and m.GameSession:GetAddress() or 0
        local event,a,b=0,0,0
        if c.hitLimit(c,t) then
            event,a,b=254,c.tally.teams[0],c.tally.teams[1]
        end
        if c.finishMs and t==c.bannerMs and postMatch and c.tally and r.safe(0) and m:HasMatchEnded() and m:GetMatchState():ToString()=="WaitingPostMatch" then
            local scores=c.ueTable.finish(m,true)
            out("DECISION_SOURCE",scores and "PlayerArray" or "local")
            for i=0,7 do
                local pts=(scores or c.tally.players)[i]
                assert(r.safe(i) and r.planes[i]:IsWeaponSystemDisabled() and math.type(pts)=="integer" and pts>=0)
                if i%2==0 then a=a+pts else b=b+pts end
                out("LOCAL_POINTS",i,pts)
            end
            assert(a==c.tally.teams[0] and b==c.tally.teams[1])
            event=255 -- request the two native team queries after the ledger is final
            out("LOCAL_TOTALS",t,a,b)
        end
        addr[#addr+1]=event
        addr[#addr+1]=a
        addr[#addr+1]=b
        addr[#addr+1]=pc:GetAddress()
        addr[#addr+1]=(c.allowFinish and not c.finishMs and m:IsMatchInProgress() and not m:HasMatchEnded() and t>=c.zeroMs+3500 and t<=c.zeroMs+16500) and 1 or 0
        transmit(addr,t)
        if event==254 then
            local log=assert(io.open(c.dir..c.key.."-meta.tsv","r"))
            local confirmed=false
            for line in log:lines() do
                if line==table.concat({"POINT_LIMIT",t,a,b},"\t") then confirmed=true end
            end
            log:close()
            if confirmed then
                c.stopSeconds,c.zeroMs=(t-3000)/1000,t
                out("LIMIT_END",t,a,b)
                cease(t)
            end
        end
    end
    c.bindPilot=function() snapshot(1176000) c.secondBody(0) end
    c.resumePanel=function() snapshot(1177000) snapshot(1177001) end
    c.rearm=function(i) snapshot(1178000+i) end
    local revive,unhook=dofile(c.dir.."long-seats.lua")(c,out,m,pc,r,snapshot)
    local ty=StaticFindObject("/Script/Nimbus.TargetSelectionComponent")
    ty:ForEachProperty(function(p)
        if p:GetFName():ToString()~="LockonSeekers" then return end
        local inner=p:GetInner()
        local kind=inner:GetClass():GetFName():ToString()
        out("SEEKER_TYPE",kind)
        if kind=="StructProperty" then
            local spec=inner:GetStruct()
            spec:ForEachProperty(function(field)
                out("SEEKER_MEMBER",spec:GetFName():ToString(),field:GetFName():ToString(),field:GetClass():GetFName():ToString())
            end)
        end
    end)
    return function(t,_,__,mission)
        if t>=600 then c.ueTable.observe(m,"tick",t) end
        if t==c.zeroMs+32000 and c.finishMs then c.ueTable.reset(m,t) end
        if t==100 then snapshot(t) return end
        if t<600 then return end
        if (t==600 or t%5000==0 or t==c.zeroMs or t==c.zeroMs+14000) and c.sys:IsStandalone(m) then
            local ok=pcall(function()
                local bots,linked,human,localControl,scores=0,0,0,0,0
                m.GameState.PlayerArray:ForEach(function(_,entry)
                    local s=entry:get()
                    local owner=s:GetOwner()
                    local p=owner.Pawn
                    if s.bIsABot then bots=bots+1 else human=human+1 end
                    if r.valid(p) and r.same(p:GetController(),owner) and r.same(p.PlayerState,s) and type(r.slot(p))=="number" then
                        linked=linked+1
                        if p:IsLocallyControlled() then localControl=localControl+1 end
                    end
                    if type(s.Score)=="number" and s.Score~=0 then scores=scores+1 end
                end)
                out("LOCAL_STATE",t,m:GetMatchState():ToString(),m.NumPlayers,m.NumBots,linked,human,bots,localControl,scores,
                    tostring(mission:IsMissionStarted()))
            end)
            if not ok then out("STATE_FAILED",t) end
        end
        watch(t)
        observe(t)
        parts(t)
        if t>7500 then
            count(t)
            if t<=c.zeroMs+16500 and not c.finishMs then revive(t) end
            if t>=c.zeroMs-500 then cease(t) end
            if t<=(c.bannerMs or c.zeroMs+16500) then snapshot(t) end
            if not c.finishMs and t>=c.zeroMs+3500 and t<=c.zeroMs+16500 and c.allowFinish and r.safe(0) and m.GameState.PlayerArray:GetArrayNum()==8
                and m:IsMatchInProgress() and not m:HasMatchEnded() and r.valid(m.GameSession)
                and m.GameSession:GetClass():GetFName():ToString()=="GameSession" then
                c.allowFinish=false
                local f=assert(io.open(c.dir..c.key.."-meta.tsv","r"))
                local permit,shown=false,nil
                for line in f:lines() do
                    local stamp=tonumber(line:match((c.stopSeconds and "^SCORE_END" or "^TIME_UP_END").."\t(%d+)\t1$"))
                    if stamp and stamp>=c.zeroMs and stamp<=t and stamp%500==0 then shown=stamp end
                    if line:match("^SESSION_TEST\t") then permit=line==("SESSION_TEST\t"..t.."\t0\t1") end
                end
                f:close()
                out("PERMIT",t,tostring(permit),tostring(shown~=nil))
                if permit and shown and r.safe(0) and r.valid(StaticFindObject("/Script/Engine.GameMode:EndMatch")) then
                    out("END_LOCAL_REQUEST",t,m:GetMatchState():ToString())
                    c.ueTable.observe(m,"preEnd",t)
                    -- EndMatch leaves the score strip on screen during the banner.
                    c.releaseHiddenMeter=stopMeter
                    -- The last respawn can reopen the HUD after EndMatch.
                    finishMeter(t)
                    out("METER_HOLD",t)
                    m:EndMatch()
                    postMatch=r.valid(m) and m:HasMatchEnded() and not m:IsMatchInProgress()
                    if postMatch then
                        c.ueTable.observe(m,"postEnd",t)
                        c.finishMs=t
                        local function seconds(key)
                            local ok,v=pcall(function() return m[key.."StateDurationInSeconds"] end)
                            if ok and type(v)=="number" then return v end
                            return -1
                        end
                        local ending=seconds("Ending")
                        local win=seconds("WinLose")
                        local detail=seconds("ResultDetail")
                        out("MODE_DURATIONS",t,shown,ending,win,detail)
                        c.bannerMs,c.detailMs,c.visibleMs=plan(c.zeroMs,t,shown,ending,win,detail)
                        out("RESULT_SCHEDULE",c.bannerMs,c.detailMs,c.visibleMs)
                    end
                    if r.valid(m) then out("END_LOCAL_RETURN",t,m:GetMatchState():ToString(),tostring(m:HasMatchEnded()),tostring(m:IsMatchInProgress())) end
                end
            end
            update(t)
            return
        end
        if c.gs:IsGamePaused(m) then snapshot(t) out("STILL_PAUSED",t) return end
        if t<=3000 then for i=0,7 do assert(r.safe(i)) end end
        if t>3000 then count(t) end
        if t==1000 then
            local x=r.selectors[0]
            local seen={}
            local function scan(list,side)
                list:ForEach(function(_,v)
                    local i=r.slot(v:get())
                    assert(type(i)=="number" and i>0 and i<8 and not seen[i],"invalid contact")
                    seen[i]=side
                end)
            end
            scan(x.AllyGameObjects,0)
            scan(x.TargetCandidates,1)
            local ally,enemy=formation(c.teamSide,seen)
            out("CONTACTS",t,ally,enemy,7-ally-enemy)
        end
        if t==600 or t==1000 or t==1500 or t==2000 or t==3000 or t==4000 or t==5000 or t==6000 or t==6500 or t==7500 then
            snapshot(t)
            for i=0,7 do
                local x=r.selectors[i]
                local function ids(list)
                    local a={}
                    list:ForEach(function(_,v) a[#a+1]=r.slot(v:get()) end)
                    return #a==0 and "-" or table.concat(a,",")
                end
                out("LISTS",t,i,ids(x.TargetCandidates),ids(x.AllyGameObjects),ids(x.LockedTargets),r.slot(x:GetSelectedTarget()),r.planes[i].LockonAttackerPlayerPlanes:GetArrayNum())
                if t==600 and i<2 then
                    x.LockonSeekers:ForEach(function(n,v)
                        local s=v:get()
                        if r.valid(s) then out("SEEKER",i,n,s:GetClass():GetFName():ToString()) end
                    end)
                end
            end
        end
        for i=1,7 do
            local x=r.selectors[i]
            local j=plans[i]
            if j then
                r.report(t,i,j)
            end
        end
        update(t)
        if t==3000 then
            c.roundStart=c.gs:GetTimeSeconds(m)
            local ok,fn=pcall(function() return dofile(c.dir.."aircraft-loadout.lua").bind(c,out,m,r) end)
            if ok then c.readLoadout=fn else out("LOADOUT_UNAVAILABLE",tostring(fn)) end
            c.stockPrice=dofile(c.dir.."local-price.lua")(c,out)
            count=dofile(c.dir.."long-tally.lua")(c,out,m,r,show)
            c.consumeLast=function(t) count(t,true) end
        end
        if t==2000 then dofile(c.dir.."control.lua")(c,out,m,pc,r) end
        if t==4000 and r.safe(0) and r.slot(pc.Pawn:GetLockedOnTarget())==7 and pc.Pawn.PlayerWeaponActivator:GetMainWeaponCount()==c.issued then
            out("HUMAN_LOCK",t,7)
            local p=pc.Pawn
            local w=p.PlayerWeaponActivator
            if r.safe(7) and r.same(r.selectors[0]:GetFirstLockedOnTarget(),r.planes[7])
               and p.bEnableWeaponInput and not p:IsSpecialWeaponArmed() and not p:IsWeaponSystemDisabled()
               and p:IsPlayerControlled() and m:IsMatchInProgress() then
                local d,dot=r.sight(0,7)
                if d>6000 and d<24200 and dot>0.95 then
                    out("PILOT_WINDOW",t,7,w:GetMainWeaponCount(),math.floor(d),dot)
                end
            end
        end
    end,function() stopMeter("cleanup") c.releaseHiddenMeter=nil hideDetails() undo() unhook() level() clean() clear() end
end
