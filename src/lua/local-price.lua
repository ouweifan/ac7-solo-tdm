-- Resolve every seat from this flight. The stock quote is only available
-- before the original player collections have been consumed. Later in the
-- same tick use the live aircraft/weapon tables and the exact fitted kit.
return function(c,out)
    local function quote()
        local slot=c.plane.slot
        local path=c.dir.."cost.tmp"
        os.remove(path)
        local old=io.open(path,"rb")
        if old then old:close() error("stale price") end
        local symbol=slot==1 and "quoteQaam" or slot==2 and "quoteSasm" or "quoteLoadout"
        assert(package.loadlib(c.dir.."wing.dll",symbol))()
        local f=io.open(path,"rb")
        if not f then return nil end
        local line=f:read(512)
        f:close()
        assert(os.remove(path))
        local round,id,weapon,amount,n,bySeat=line:match("^COST (%d+) (%d+) (%d+) (%d+) (%d+)\n([%d\n]+)$")
        assert(tonumber(round)==c.round and tonumber(id)==c.plane.id and tonumber(weapon)==slot)
        assert(tonumber(n)==#c.plane.parts)
        local prices={}
        for v in bySeat:gmatch("(%d+)\n") do prices[#prices+1]=tonumber(v) end
        assert(#prices==8 and prices[1]==tonumber(amount))
        return prices
    end
    local function verify()
        assert(c.gi:GetSelectedPlaneSWP()==c.plane.slot and c.gi:GetSelectedPlaneID()==c.plane.id)
        local prices=quote()
        local hangar=dofile(c.dir.."hangar.lua")(c.dir)
        local seats={}
        for i=0,7 do
            local row=assert(c.equipped[i],"unverified live loadout")
            local kit=assert(c.lineup[i])
            local item=hangar.get(kit.id,kit.slot,kit.parts)
            assert(row.rounds>0 and row.name==item.weapon and row.weaponCost>=0 and
                row.planeCost+row.weaponCost==item.cost and item.partCost==kit.partCost,"equipment mismatch")
            seats[i]=row.planeCost+row.weaponCost+item.partCost
            if prices then assert(seats[i]==prices[i+1],"native price mismatch") end
        end
        c.seatPrice=seats
        c.priceSource=prices and "native" or "live-kit"
        out("PRICE_SOURCE",c.round,c.priceSource)
        out("PRICE_PART",c.round,#c.plane.parts,c.plane.partCost)
        for i=0,7 do out("PRICE_SEAT",i,seats[i]) end
        return seats[0],c.equipped[0].planeCost,c.equipped[0].weaponCost+c.plane.partCost
    end
    c.seatPrice,c.priceSource=nil,nil
    local ok,total,base,extra=pcall(verify)
    if not ok then out("NO_PRICE",tostring(total)) return nil end
    out("PRICE_VERIFIED",c.round,c.plane.id,c.plane.slot,base,extra,total,8)
    return total
end
