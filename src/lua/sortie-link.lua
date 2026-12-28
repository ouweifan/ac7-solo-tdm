-- Resolve the active entry against AC7's own menu and localized help.
-- bIsItemSelected is a toggle value, not the cursor position.
local function valid(v) return v and v:IsValid() end
local function text(v) return type(v)=="string" and v or v:ToString() end
local function focused(w,key,allowStaleStatus)
    if not valid(w) or not w:IsVisible() or not w:IsEnableControl() or
        w:GetClass():GetFName():ToString()~="MultiMenuLobby_C" then return false end
    local item=w.ItemList[1]
    if item.bIsItemHidden or (item.bIsItemLocked and not allowStaleStatus) or item.DialogID~=0 or
        text(item.ItemText)~="MultiLobbyRoomaction_Select_Sortie" then return false end
    local desc=text(item.DescriptionText)
    local short=desc=="MultiLobbyRoomaction_Description_Playershortagecommon"
    if desc~="MultiLobbyRoomaction_Description_Sortie" and not (short and allowStaleStatus) then return false end
    local label=w.UmgList[1].UmgItemText
    if not valid(label) or not label:IsVisible() or text(label:GetText())~="SORTIE" then return false end
    local help=w.UmgDescriptionText
    if not valid(help) or not help:IsVisible() then return false end
    local line=text(help:GetText()):match("^%s*([^\r\n]+)") or ""
    -- The native help can still show zero ready even after all eight
    -- local seats have reached the lobby. The caller checks the roster
    -- independently and a separate fallback can only request a new room.
    local stale=allowStaleStatus and (line:find("尚未到达可出击人数",1,true)==1 or
        line:lower():find("not enough players",1,true)==1)
    if short and not stale then return false end
    if not (stale or line:find("开始对战",1,true)==1 or line:find("開始對戰",1,true)==1 or
        line:lower():match("^start %a+ match") or line:lower():match("^begin %a+ match")) then return false end
    return key~="LEFT_MOUSE_BUTTON" or label:IsHovered()
end
return function(w,key,allowStaleStatus)
    return (key=="RETURN" or key=="SPACE" or key=="PAD_CONFIRM" or key=="LEFT_MOUSE_BUTTON") and focused(w,key,allowStaleStatus)
end
