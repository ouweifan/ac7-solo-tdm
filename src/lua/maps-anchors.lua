-- Only count persistent, named, non-respawn team anchors. Other sublevels
-- legitimately contribute additional starts to the active UWorld.
return function(starts,pawn,world,out,cfg)
    local function position(a)
        local v=a:K2_GetActorLocation()
        return {v.X,v.Y,v.Z}
    end
    local function distance(a,b)
        return math.sqrt((a[1]-b[1])^2+(a[2]-b[2])^2+(a[3]-b[3])^2)
    end
    local previous={{"phase03",4800,-161160,38190},{"clock07",66245,-124085,38190},{"watch07",184705,-173760,38190}}
    if cfg.stage~=1 then previous={} end
    local here=position(pawn)
    local known,groups,nearest={},{},{}
    for _,a in ipairs(starts) do
        local origin=a:GetFullName():match(" /Game/([^:]+):PersistentLevel%.") or "-"
        local team,side,respawn=a.IsTeam,a.InTeamA,a.IsRespawn
        local group=table.concat({origin,tostring(team),tostring(side),tostring(respawn)},"\t")
        local label=a.PlayerStartTag:ToString()
        local xyz=position(a)
        groups[group]=(groups[group] or 0)+1
        local id=tonumber(label:match("^TeamPlayer([0-7])$"))
        if origin==cfg.origin and id then
            assert(a:GetWorld():GetAddress()==world:GetAddress() and not known[id],"anchor identity")
            assert(team==true and side==(id%2==0) and respawn==false,"anchor flags")
            known[id]=distance(xyz,here)
            out("TEAM_START",label,tostring(side),string.format("%.3f",known[id]))
        end
        for _,ref in ipairs(previous) do
            local d=distance(xyz,{ref[2],ref[3],ref[4]})
            if not nearest[ref[1]] or nearest[ref[1]].d>d then
                nearest[ref[1]]={d=d,group=group,label=label}
            end
        end
    end
    local keys={}
    for key in pairs(groups) do keys[#keys+1]=key end
    table.sort(keys)
    for _,key in ipairs(keys) do out("START_GROUP",key,groups[key]) end
    for _,ref in ipairs(previous) do
        local hit=nearest[ref[1]]
        if hit then out("PREVIOUS",ref[1],hit.group,hit.label,string.format("%.2f",hit.d)) end
    end
    for i=0,7 do assert(known[i],"missing TeamPlayer"..i) end
    assert(known[0]<1,"local pawn not at TeamPlayer0")
end
