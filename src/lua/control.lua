-- Read only game action bindings relevant to missile fire, never user keystrokes.
return function(c,out,m,pc,r)
    if not r.safe(0) then return end
    local function inspect(label,x)
        if not r.valid(x) then return end
        local list=x.ActionMappings
        if not list then return end
        out("ACTION_COUNT",label,list:GetArrayNum())
        list:ForEach(function(_,value)
            local row=value:get()
            local id=row.ActionName:ToString()
            local key=row.Key.KeyName:ToString()
            if id:lower():find("missile") or id:lower():find("weapon") or key=="SpaceBar" then
                out("BINDING",label,id,key)
            end
        end)
    end
    local a=pcall(function() inspect("runtime",pc.PlayerInput) end)
    local b=pcall(function() inspect("default",StaticFindObject("/Script/Engine.Default__InputSettings")) end)
    out("INPUT_MAP",tostring(a),tostring(b))
end
