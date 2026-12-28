-- Resolve the equipped special weapon from the aircraft's zero-based slot.
-- No save, unlock, or online-set fields. Read live game data, never select here.
local function asString(v)
    if type(v)=="userdata" then return v:ToString() end
    if type(v)=="string" then return v end
    return ""
end
local function key(v)
    local s=asString(v)
    if #s>80 or not s:match("^[a-zA-Z0-9_.%-]+$") then return nil end
    return s:lower()
end
local function integer(v,low,high)
    return math.type(v)=="integer" and v>=low and v<=high
end
local function lookup(info,emit,ids)
    local weapons={}
    local n=0
    for _,name in ipairs(info.WeaponDataTable:GetRowNames()) do
        local row=info.WeaponDataTable:FindRow(name)
        local k=row and key(row.WeaponStringID)
        if k then
            n=n+1
            local id,price=row.WeaponID,row.WeaponCost
            if weapons[k]~=nil or not integer(id,0,100000) or not integer(price,0,100000) then
                weapons[k]=false
            else
                weapons[k]={id=id,price=price}
            end
        end
    end
    emit("LOADOUT_TABLE",n)
    local result={}
    for _,id in ipairs(ids) do
        local aircraft=assert(info.PlaneDataTable:FindRow("Row_"..id))
        assert(aircraft.PlaneID==id and integer(aircraft.AircraftCost,0,100000))
        local options={}
        result[id]=options
        for j=1,3 do
            local k=key(aircraft["SpWeaponID"..j])
            local rounds=aircraft["SpWeaponLoadCount"..j]
            local e=k and weapons[k]
            local ready=e and integer(rounds,1,100000)
            if ready then
                options[j-1]={name=k,rounds=rounds,planeCost=aircraft.AircraftCost,weaponCost=e.price,id=e.id}
            end
            emit("LOADOUT_OPTION",id,j-1,k or "-",rounds or -1,aircraft.AircraftCost,
                e and e.id or -1,e and e.price or -1,ready and "unique" or "unresolved")
        end
    end
    return result
end
local function schema(obj,label,emit)
    if not (obj and obj:IsValid()) then return end
    local class=obj:GetClass()
    local function relevant(s)
        local k=s:lower()
        return label=="parts" or k:find("specialweapon",1,true) or k:find("spweapon",1,true)
            or k:find("swp",1,true) or k:find("weaponid",1,true) or k:find("cost",1,true)
    end
    class:ForEachProperty(function(p)
        local k=p:GetFName():ToString()
        if relevant(k) then emit("LOADOUT_FIELD",label,k,p:GetClass():GetFName():ToString()) end
    end)
    class:ForEachFunction(function(f)
        local k=f:GetFName():ToString()
        if relevant(k) then emit("LOADOUT_API",label,k) end
    end)
end
local function bind(c,out,m,r)
    local function localMode()
        assert(c.sys:IsStandalone(m) and r.same(c.gs:GetGameInstance(m),c.gi)
            and c.gi:GetMissionID()==c.map.id and m:GetWorld():GetFullName()==c.map.world)
        assert(m.NumPlayers==1 and m.GameState.PlayerArray:GetArrayNum()==8 and not r.valid(c.gs:GetPlayerController(m,1)))
    end
    localMode()
    local ids,used={},{}
    for i=0,7 do
        local a=c.lineup[i]
        if not used[a.id] then ids[#ids+1]=a.id used[a.id]=true end
        local p=r.planes[i]
        assert(r.safe(i) and r.same(p.PlayerWeaponActivator:GetOwner(),p))
        local main=p.PlayerWeaponActivator.MainWeaponClass:GetFName():ToString()
        assert(main:match("^plwp_msl_[%w_]+_C$"),main)
        a.missile=main
        local cl=p.PlayerWeaponActivator.SpecialWeaponClass
        if i==0 then
            p.PlayerWeaponActivator:GetClass():ForEachProperty(function(prop)
                if prop:GetFName():ToString()=="SpecialWeaponClass" then out("SPECIAL_CLASS_SLOT",prop:GetOffset_Internal()) end
            end)
        end
        if r.valid(cl) then out("EQUIPPED_CLASS",i,a.id,a.slot,a.weapon,cl:GetFName():ToString()) end
    end
    local tableByModel=lookup(c.gi.GameInformation,out,ids)
    c.equipped={}
    local function inspect(i,t)
        localMode()
        local p=r.planes[i]
        assert(r.safe(i) and r.slot(p)==i and p.PlayerState:GetAddress()==c.slots[i].state)
        local a=p.PlayerWeaponActivator
        assert(r.valid(a) and r.same(a:GetOwner(),p))
        local id,slot=p.PlaneTypeID,p.PlaneSWP
        local choice=tableByModel[id] and tableByModel[id][slot]
        local count,max=a:GetSpecialWeaponCount(),a.MaxSpecialWeaponCount
        local selected=c.gi:GetSelectedPlaneSWP()
        local spec=c.lineup and c.lineup[i] or c.plane
        local match=choice and spec.id==id and c.gi:GetSelectedPlaneID()==c.plane.id and selected==c.plane.slot and slot==spec.slot
            and choice.rounds==max and count==max
        c.equipped[i]=match and choice or nil
        out("LOADOUT_LIVE",t,i,id,slot,selected,count,max,choice and choice.name or "-",
            choice and choice.rounds or -1,choice and choice.planeCost or -1,choice and choice.weaponCost or -1,
            match and "verified" or "unresolved")
    end
    local function sample(i,t)
        c.equipped[i]=nil
        local ok,why=pcall(inspect,i,t)
        if not ok then out("LOADOUT_SKIP",t,i,tostring(why)) end
    end
    for i=0,7 do sample(i,3000) end
    if c.dir and c.gi and c.gi.GameInformation then dofile(c.dir.."parts-tables.lua")(c,out,"battle") end
    local p=r.planes[0]
    for _,pair in ipairs({{p.UpgradeParts,"parts"},{p.PlayerWeaponActivator,"activator"}}) do
        local ok=pcall(schema,pair[1],pair[2],out)
        out("LOADOUT_SCHEMA",pair[2],tostring(ok))
    end
    return sample
end
return {bind=bind,lookup=lookup}
