-- Exclude known map actors only after confirming level, class and identity.
-- Scope is one round. Neither the level actors nor their states are changed.
return function(stage)
    local known,seenPawn={},{}
    local sealed=false
    local origins={[5]="Maps/Multiplayer/mp05/mp05_Global.mp05_Global",
                   [6]="Maps/Multiplayer/mp06/mp06_Global.mp06_Global"}
    local allowed={
        [5]={mp05_SystemObject_Lightning_C=9},
        [6]={ms06_Bridge_01_C=1,ms06_Bridge_02_C=1,ms06_Bridge_Destructible_C=2}
    }
    local remaining=allowed[stage]
    return function(a)
        if not remaining or a.controller~="AIController" or a.origin~=origins[stage] or
           not a.exact or a.state or a.wants~=false or
           not remaining[a.pawn] or not a.pawnId or not a.id then return false end
        if known[a.id] then return known[a.id][1]==a.pawnId and known[a.id][2]==a.pawn end
        if sealed or seenPawn[a.pawnId] or remaining[a.pawn]<=0 then return false end
        remaining[a.pawn]=remaining[a.pawn]-1
        known[a.id]={a.pawnId,a.pawn}
        seenPawn[a.pawnId]=true
        return true
    end,function() sealed=true end
end
