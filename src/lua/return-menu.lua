local dir,world,log,show=...
log("LOBBY_VIEW")
local gs=StaticFindObject("/Script/Engine.Default__GameplayStatics")
local gm=gs:GetGameMode(world)
local pc=gs:GetPlayerController(gm,0)
local sys=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
assert(pc:IsLocalController() and sys:IsStandalone(gm))
local ctx={gm=gm,pc=pc,sys=sys,gs=gs,dir=dir,log=log}
-- Keep the native room and hangar visible. Only intercept a new local
-- sortie from the retired session, after the result has returned to Menu.
-- Called only after two successful local LOBBY_RETURN samples. The flight
-- HUD no longer restores the inbound overlay. Also guard against a stale
-- viewport widget above a fully working menu when the room is retained.
local function clearLoading(w,attempt)
    if not gm:IsValid() or not pc:IsValid() or not w:IsValid() or not w:IsVisible()
        or not world:IsValid() or not sys:IsStandalone(gm) or not pc:IsLocalController()
        or gm:GetWorld():GetAddress()~=world:GetAddress() or
        world:GetFullName()~="World /Game/UI/Menu/Menu.Menu" then return end
    local gi=gs:GetGameInstance(gm)
    if not gi:IsValid() or not gi.MapChangeManager:IsValid() then return end
    local q=gi.MapChangeManager
    local function valid(o) return o and o:IsValid() end
    local busy=valid(q.CurrentRequestInfo.TransitionDelay) or valid(q.PendingRequestInfo.TransitionDelay)
    local mgr=gi.LoadingScreenManager
    local current=valid(mgr) and mgr.LoadingScreenWidget
    if attempt==1 or attempt==5 then
        log("RETURN_SCREEN",attempt,busy,w:IsEnableControl(),valid(current) and current:GetClass():GetFName():ToString() or "-",
            valid(current) and current:GetVisibility() or -1)
    end
    if not busy then
        local function hide(v)
            if not valid(v) or not v:IsVisible() then return end
            local kind=v:GetClass():GetFName():ToString()
            if not kind:match("^MultiLoadingTransition%d*_C$") then return end
            if not v:IsInViewport() then return end
            local before=v:GetVisibility()
            v:SetVisibility(2)
            log("RETURN_LOAD_HIDDEN",kind,before,v:GetVisibility())
        end
        hide(current)

    end
    if attempt<10 then
        ExecuteInGameThreadWithDelay(400,function() ExecuteInGameThread(function()
            local ok,msg=pcall(clearLoading,w,attempt+1)
            if not ok then log("RETURN_SCREEN_ERROR",msg) end
        end) end)
    end
end
local function waitRoom()
    if not gm:IsValid() or not pc:IsValid() or not sys:IsStandalone(gm) then return end
    for _,w in ipairs(FindAllOf("MultiLobbyWidget") or {}) do
        if w:IsValid() and w:IsVisible() and w:GetClass():GetFName():ToString()=="MultiMenuLobby_C" then
            log("LOBBY_WIDGET","MultiMenuLobby_C",w:GetVisibility())
            local ok,msg=pcall(clearLoading,w,1)
            if not ok then log("RETURN_SCREEN_ERROR",msg) end
            show(ctx,w)
            return
        end
    end
    ExecuteInGameThreadWithDelay(450,function() ExecuteInGameThread(waitRoom) end)
end
waitRoom()
