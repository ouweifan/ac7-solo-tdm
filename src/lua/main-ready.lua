-- A title screen is also AceUIGameMode_C. Require the actual standalone
-- main menu. Never interpret the absence of sortie history as "not loaded".
return function(pc)
    local function valid(v) return v and v:IsValid() end
    if not valid(pc) or not pc:IsLocalController() then return false,"controller" end
    for _,w in ipairs(FindAllOf("MainTitle_C") or {}) do
        if not valid(w) or w:IsVisible() then return false,"title" end
    end
    local count=0
    for _,w in ipairs(FindAllOf("MainMenu_C") or {}) do
        if not valid(w) then return false,"invalid" end
        if w:IsVisible() then
            local owner=w:GetOwningPlayer()
            if w:GetVisibility()~=4 or not valid(owner) or owner:GetAddress()~=pc:GetAddress() then
                return false,"owner"
            end
            count=count+1
        end
    end
    if count~=1 then return false,"main-count" end
    return true,"main"
end
