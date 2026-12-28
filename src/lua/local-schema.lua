-- Read only reflected declarations in the local AC7 module. Never enumerate
-- Steam data, player handles, network IDs, room contents, or actual sessions.
return function(c)
    assert(c.sys:IsStandalone(c.gm) and c.gi:GetMissionID()==-1)
    local patterns={"offline","localmatch","localplayer","localpilot","localteam","localplane",
        "debugmulti","multidebug","debugsession","simulat","training","practice","dummy","mock",
        "bot","multiplayer","teammember","participant","multiteam","sortie","lobby","matchmember",
        "matchplayer","matchdata","playerstate","playerlist","battledata","battleplayer","battlemember",
        "clientplane","sessionobject","teamplayer","planeinfo","hangar","aircraftselect","planeselect",
        "selectplane","multibattle","deathmatch","matchresult","multimission","networkplayer"}
    local function name(o) return o:GetFName():ToString() end
    local function relevant(s)
        s=s:lower()
        for _,k in ipairs(patterns) do if s:find(k,1,true) then return true end end
        return false
    end
    local rows={}
    local function add(...) rows[#rows+1]=table.concat({...},"\t") end
    local function gather(ty)
        local list=FindAllOf(ty) or {}
        local n,dropped=0,0
        for _,obj in ipairs(list) do
            if obj:IsValid() and obj:GetFullName():match("^"..ty.." /Script/Nimbus%.") then
                n=n+1
                local ok=pcall(function()
                    local k=name(obj)
                    local all=relevant(k)
                    if all then add("SCHEMA_TYPE",ty,k) end
                    obj:ForEachProperty(function(p)
                        local label=name(p)
                        if all or relevant(label) then add("SCHEMA_FIELD",k,label,name(p:GetClass())) end
                    end)
                    if ty=="Class" then
                        obj:ForEachFunction(function(fn)
                            local key=name(fn)
                            if all or relevant(key) then
                                local a={}
                                fn:ForEachProperty(function(p) a[#a+1]=name(p)..":"..name(p:GetClass()) end)
                                add("SCHEMA_API",k,key,table.concat(a,","))
                            end
                        end)
                    end
                end)
                if not ok then dropped=dropped+1 end
            end
        end
        add("SCHEMA_TOTAL",ty,#list,n,dropped)
    end
    gather("Class")
    gather("ScriptStruct")
    local f=assert(io.open(c.dir.."wing-menu.tsv","a"))
    local stamp=os.time()
    for _,row in ipairs(rows) do f:write(stamp,"\t",row,"\n") end
    f:close()
end
