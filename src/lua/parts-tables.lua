-- Read the game-supplied definitions only. IDs are matched to the local
-- preset by the offline checker. This module has no save or equip methods.
return function(c,out,where)
    local function name(o) return o:GetFName():ToString() end
    local function valid(o) return o and o:IsValid() end
    local function scalar(v)
        if type(v)=="number" or type(v)=="boolean" then return tostring(v) end
        return "-"
    end
    local function enum()
        for _,e in ipairs(FindAllOf("Enum") or {}) do
            if valid(e) and e:GetFullName():find("/Script/Nimbus.",1,true) and name(e):lower():find("part",1,true) then
                e:ForEachName(function(k,v)
                   out("PART_ENUM",where,name(e),k:ToString(),v)
                end)
            end
        end
    end
    local function scan()
        local info=c.gi.GameInformation
        local seen={}
        local function inspect(dt)
            if not valid(dt) or name(dt:GetClass())~="DataTable" then return end
            local key=dt:GetAddress()
            if seen[key] then return end
            seen[key]=true
            local names=dt:GetRowNames()
            local n=0
            for _,k in ipairs(names) do
                local row=dt:FindRow(k)
                if not row or math.type(row.PartsID)~="integer" then break end
                n=n+1
                out("PART_ROW",where,name(dt),row.PartsID,scalar(row.PartsEnableGameMode),
                    scalar(row.bEnabled),scalar(row.PartsGroup),scalar(row.Category),scalar(row.SlotCost))
            end
            out("PART_TABLE",where,name(dt),n)
        end
        info:GetClass():ForEachProperty(function(p)
            local k=name(p)
            if k:lower():find("part",1,true) then
                out("PART_FIELD",where,k)
                pcall(function() inspect(info[k]) end)
            end
        end)
        for _,dt in ipairs(FindAllOf("DataTable") or {}) do
            if valid(dt) and name(dt):lower():find("part",1,true) then
                local ok=pcall(inspect,dt)
                if not ok then out("PART_SKIP",where,name(dt)) end
            end
        end
        local row=info.PlaneDataTable:FindRow("Row_128")
        if row and row.PlaneID==128 then
            out("PART_SLOTS",where,128,scalar(row.PartsSlotBody),scalar(row.PartsSlotArms),scalar(row.PartsSlotMisc))
        end
    end
    local a=pcall(enum)
    local b=pcall(scan)
    out("PART_READ",where,tostring(a),tostring(b))
end
