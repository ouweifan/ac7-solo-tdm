return function(c)
    local sys,gm,gi=c.sys,c.gm,c.gi
    local registry=StaticFindObject("/Script/AssetRegistry.Default__AssetRegistryImpl")
    local helper=StaticFindObject("/Script/AssetRegistry.Default__AssetRegistryHelpers")
    local function str(v)
        if type(v)=="userdata" then return v:ToString() end
        return tostring(v)
    end
    local function rule(key)
        assert(sys:IsStandalone(gm) and gm:GetWorld():GetFullName()=="World /Game/UI/Menu/Menu.Menu")
        -- A returned stock lobby may still have a mission selected. Only
        -- accept that state after the same manager rearmed all eight seats.
        assert(gi:GetMissionID()==-1 or (c.sameRoom and c.round>1 and gi:GetMissionID()==c.map.id and
            c.gs:GetGameInstance(gm):GetAddress()==gi:GetAddress() and c.pc:IsLocalController()))
        local path="/Game/Blueprint/Multiplayer/Information/"..key.."."..key
        local row=registry:GetAssetByObjectPath(FName(path),true)
        assert(row and str(row.ObjectPath)==path and str(row.AssetClass)=="DataTable")
        local dt=helper:GetAsset(row)
        assert(dt and dt:IsValid() and dt:GetFullName()=="DataTable "..path)

        return dt
    end
    local time=rule("MultiTimeLimitTable")
    local goal=rule("MultiPointToVictoryTable")
    local seats=rule("MultiPlayerCountTable")
    local seconds=time:FindRow("Row_2").Value*60
    local points=goal:FindRow("Row_2").Value
    local size=seats:FindRow("Row_6")
    assert(seconds==300 and points==250000 and size.Value==8 and size.RealGameMode==1 and not size.bNeedExactPlayerCount,"TDM rules")
    local check=assert(package.loadlib(c.dir.."wing.dll","verifyRules"))
    local tmp=c.dir.."transfer.tmp"
    local f=assert(io.open(tmp,"wb"))
    f:write(string.format("%x %x\n",time:GetAddress(),goal:GetAddress()))
    f:close()
    check()
    local answer=assert(io.open(tmp,"rb"))
    local proof=answer:read("*l")
    answer:close()
    assert(os.remove(tmp))
    c.log("STOCK_RULES",seconds,points,size.Value,proof=="verified" and "verified" or "unconfirmed")
    c.ruleDataVerified=proof=="verified"
    if c.seconds==300 then c.seconds=seconds end
    c.pointLimit=points
    c.hitLimit=dofile(c.dir.."score-check.lua")
end
