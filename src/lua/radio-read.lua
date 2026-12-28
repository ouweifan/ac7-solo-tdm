-- Reflected component query, scoped to the already verified local roster.
return function(c,m,r,out)
    local first=true
    return function(t)
        if not c.sys:IsStandalone(m) then return end
        local cl=StaticFindObject("/Script/Nimbus.PlaneRadioStateComponent")
        if not r.valid(cl) then out("RADIO_NO_CLASS",t) return end
        if first then
            first=false
            cl:ForEachProperty(function(p)
                out("RADIO_FIELD",p:GetFName():ToString(),p:GetClass():GetFName():ToString(),p:GetOffset_Internal())
            end)
        end
        for i=0,7 do
            local p=r.planes[i]
            if r.valid(p) then
                local x=p:GetComponentByClass(cl)
                if r.valid(x) then
                    out("RADIO_CHECK",t,i,x:GetClass():GetFName():ToString(),tostring(r.same(x:GetOwner(),p)),
                        tostring(r.same(x.TeamDeathMatchGameMode,m)))
                else out("RADIO_ABSENT",t,i) end
            end
        end
    end
end
