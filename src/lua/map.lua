-- Only canonical local multiplayer TDM maps. No user-supplied URL.
return function(stage)
    assert(math.type(stage)=="integer" and stage>=1 and stage<=6, "stage 1..6")
    local suffix=string.format("%02d",stage)
    local tag="td"..suffix
    local path="Maps/Multiplayer/mp"..suffix.."/"..tag
    local origin=path.."."..tag
    return {
        stage=stage, id=1100+stage, row="Row_"..(58+stage), tag=tag,
        respawnLevel=" /Game/Maps/Multiplayer/mp"..suffix.."/mp"..suffix.."_Global.mp"..suffix.."_Global:PersistentLevel.",
        pkg="/Game/"..path, origin=origin, world="World /Game/"..origin,
        controllerPattern="^AIController /Game/"..path.."%."..tag..":PersistentLevel%.AIController_%d+$"
    }
end
