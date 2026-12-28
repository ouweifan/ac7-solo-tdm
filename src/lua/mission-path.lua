-- Accept a game mission row only if every part agrees with the offline TDM selection.
return function(config,id,tag,category,rule,stage,test)
    assert(type(tag)=="string" and tag:match("^td0[1-6]$"),"unexpected TDM mission name")
    local n=assert(tonumber(tag:sub(-2)))
    assert(n==stage and category==2 and rule==1 and test==false and id==1100+n,"wrong mission")
    local pkg=string.format("/Game/Maps/Multiplayer/mp%02d/%s",n,tag)
    assert(config.tag==tag and config.stage==n and config.id==id and config.row=="Row_"..(58+n),"selection changed")
    assert(config.pkg==pkg and config.world=="World "..pkg.."."..tag,"package mismatch")
    return pkg
end
